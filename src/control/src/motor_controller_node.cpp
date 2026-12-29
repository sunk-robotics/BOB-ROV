#include <array>
#include <chrono>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

#include "control/current_sensor.hpp"
#include "control/motor_controller.hpp"
#include "interfaces/msg/motor_status.hpp"
#include "interfaces/msg/motor_rpm.hpp"
#include "interfaces/msg/motor_throttle.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "spi/spi_bus.hpp"
#include "std_srvs/srv/trigger.hpp"

namespace control
{
  class MotorControllerNode : public rclcpp::Node
  {
   public:
    MotorControllerNode(const rclcpp::NodeOptions& options) : Node("motor_controller_node", options)
    {
      rcl_interfaces::msg::ParameterDescriptor motor_pole_pairs_desc;
      rcl_interfaces::msg::IntegerRange motor_pole_pairs_range;
      motor_pole_pairs_range.from_value = 1;
      motor_pole_pairs_range.to_value = 255;
      motor_pole_pairs_range.step = 1;
      motor_pole_pairs_desc.integer_range = {motor_pole_pairs_range};
      this->declare_parameter("motor_pole_pairs", kDefaultMotorPolePairs, motor_pole_pairs_desc);

      rcl_interfaces::msg::ParameterDescriptor bus_desc;
      rcl_interfaces::msg::IntegerRange bus_range;
      bus_range.from_value = 0;
      bus_range.to_value = SpiBus::kMaxBusNum;
      bus_range.step = 1;
      bus_desc.integer_range = {bus_range};
      this->declare_parameter("spi_bus", kDefaultSpiBus, bus_desc);

      rcl_interfaces::msg::ParameterDescriptor cs_desc;
      rcl_interfaces::msg::IntegerRange cs_range;
      cs_range.from_value = 0;
      cs_range.to_value = SpiBus::kMaxCsNum;
      cs_range.step = 1;
      cs_desc.integer_range = {cs_range};
      this->declare_parameter("cs", kDefaultCs);

      rcl_interfaces::msg::ParameterDescriptor spi_speed_desc;
      rcl_interfaces::msg::IntegerRange spi_speed_range;
      // The firmware drops a frame if its CRC byte takes over 1 ms, so keep the clock fast.
      spi_speed_range.from_value = 100'000;
      spi_speed_range.to_value = 1'000'000;
      spi_speed_range.step = 1;
      spi_speed_desc.integer_range = {spi_speed_range};
      this->declare_parameter("spi_speed", kDefaultSpiSpeed, spi_speed_desc);

      // A limits or rearm frame can leave two send periods between throttle frames.
      rcl_interfaces::msg::ParameterDescriptor rate_desc;
      rcl_interfaces::msg::IntegerRange rate_range;
      rate_range.from_value = 25;
      rate_range.to_value = 500;
      rate_range.step = 1;
      rate_desc.integer_range = {rate_range};
      this->declare_parameter("send_rate_hz", kDefaultSendRateHz, rate_desc);
      this->declare_parameter("command_timeout_ms", kDefaultCommandTimeoutMs);

      declare_parameter(
          "soft_current_limit_milliamps",
          ThrottleLimits::kMaximumSoftCurrentMilliamps
      );
      declare_parameter(
          "thruster_cap",
          std::vector<int64_t>(8, ThrottleLimits::kMaximumThrusterCap)
      );
      declare_parameter("full_scale_rise_time_ms", ThrottleLimits::kMinimumRiseTimeMilliseconds);
      const auto limits = read_limits();

      this->declare_parameter("throttle_topic", kDefaultThrottleTopic);
      this->declare_parameter("rpm_topic", kDefaultRpmTopic);

      declare_parameter("status_topic", kDefaultStatusTopic);
      internal_reference_volts_ =
          static_cast<float>(declare_parameter("internal_reference_volts", 1.21));
      supply_current_sensor_ = declare_current_sensor("supply_current");
      esc_current_sensors_ = {
          declare_current_sensor("esc_1_current"), declare_current_sensor("esc_2_current")
      };

      const uint8_t pole_pairs = this->get_parameter("motor_pole_pairs").as_int();

      const auto bus_num = static_cast<SpiBus::BusNum>(this->get_parameter("spi_bus").as_int());
      const uint8_t cs = this->get_parameter("cs").as_int();
      const uint32_t spi_speed = this->get_parameter("spi_speed").as_int();

      const auto throttle_topic = this->get_parameter("throttle_topic").as_string();
      const auto rpm_topic = this->get_parameter("rpm_topic").as_string();
      RCLCPP_INFO(get_logger(), "Loaded motor_controller_node params");

      auto bus = SpiBus::get_instance(bus_num, cs);
      if (!bus) {
        auto msg = std::format("Failed to initialize SPI bus! Error: {}", bus.error().message());
        RCLCPP_FATAL(get_logger(), "%s", msg.c_str());
        throw std::runtime_error(msg);
      }

      const auto command_timeout =
          std::chrono::milliseconds(get_parameter("command_timeout_ms").as_int());
      auto controller =
          MotorController::create(std::move(*bus), spi_speed, pole_pairs, command_timeout, limits);
      if (!controller) {
        auto msg = std::format(
            "Failed to initialize motor controller driver! Error: {}",
            controller.error().message()
        );
        RCLCPP_FATAL(get_logger(), "%s", msg.c_str());
        throw std::runtime_error(msg);
      }
      controller_ = std::move(*controller);

      validate_limits_callback_ = add_on_set_parameters_callback(validate_limits);
      update_limits_callback_ =
          add_post_set_parameters_callback([this](const std::vector<rclcpp::Parameter>&) {
            controller_->set_limits(read_limits());
          });

      rpm_publisher_ = create_publisher<interfaces::msg::MotorRpm>(rpm_topic, 10);
      throttle_subscription_ = create_subscription<interfaces::msg::MotorThrottle>(
          throttle_topic,
          1,
          [this](const interfaces::msg::MotorThrottle& message) { on_throttle(message); }
      );
      status_publisher_ = create_publisher<interfaces::msg::MotorStatus>(
          get_parameter("status_topic").as_string(), 10
      );
      rearm_service_ = create_service<std_srvs::srv::Trigger>(
          "~/rearm",
          [this](
              const std::shared_ptr<std_srvs::srv::Trigger::Request>,
              std::shared_ptr<std_srvs::srv::Trigger::Response> response
          ) {
            if (controller_->limits_status() != MotorController::LimitsStatus::applied) {
              response->success = false;
              response->message = "Rearm requires acknowledged throttle limits";
            } else {
              response->success = controller_->request_rearm();
              response->message = response->success ? "Rearm queued" : "Rearm already in progress";
            }
          }
      );

      const auto period =
          std::chrono::microseconds(1'000'000 / get_parameter("send_rate_hz").as_int());
      send_timer_ = create_wall_timer(period, [this]() { send_frame(); });
    }

   private:
    [[nodiscard]] std::optional<LinearCurrentSensor> declare_current_sensor(const std::string& name)
    {
      const auto zero_current_volts = declare_parameter(name + "_zero_volts", 0.0);
      const auto volts_per_amp = declare_parameter(name + "_volts_per_amp", 0.0);
      return LinearCurrentSensor::create(
          static_cast<float>(zero_current_volts), static_cast<float>(volts_per_amp)
      );
    }

    [[nodiscard]] ThrottleLimits read_limits() const
    {
      const auto caps = get_parameter("thruster_cap").as_integer_array();
      const auto limits = ThrottleLimits::create(
          get_parameter("soft_current_limit_milliamps").as_int(),
          caps,
          get_parameter("full_scale_rise_time_ms").as_int()
      );
      if (!limits)
        throw std::invalid_argument(
            "Invalid throttle limits: current must be 1–40000 mA, "
            "caps must be eight values from 0–1000, "
            "and rise time must be 1000–10000 ms"
        );
      return *limits;
    }

    static rcl_interfaces::msg::SetParametersResult validate_limits(
        const std::vector<rclcpp::Parameter>& parameters
    )
    {
      rcl_interfaces::msg::SetParametersResult result;
      result.successful = true;
      for (const auto& parameter : parameters) {
        const auto& name = parameter.get_name();
        if (name == "soft_current_limit_milliamps"
            && (parameter.get_type() != rclcpp::PARAMETER_INTEGER
                || !ThrottleLimits::valid_current(parameter.as_int())))
        {
          result.reason = "soft_current_limit_milliamps must be an integer from 1 to 40000";
        } else if (
            name == "thruster_cap"
            && (parameter.get_type() != rclcpp::PARAMETER_INTEGER_ARRAY
                || !ThrottleLimits::valid_caps(parameter.as_integer_array()))
        )
        {
          result.reason = "thruster_cap must contain eight integers from 0 to 1000";
        } else if (
            name == "full_scale_rise_time_ms"
            && (parameter.get_type() != rclcpp::PARAMETER_INTEGER
                || !ThrottleLimits::valid_rise_time(parameter.as_int()))
        )
        {
          result.reason = "full_scale_rise_time_ms must be an integer from 1000 to 10000";
        }
        if (!result.reason.empty()) {
          result.successful = false;
          return result;
        }
      }
      return result;
    }

    void on_throttle(const interfaces::msg::MotorThrottle& message)
    {
      const auto received_at = MotorController::Clock::now();
      const auto received_stamp = now().nanoseconds();
      constexpr int64_t kNanosecondsPerSecond = 1'000'000'000;
      const int64_t source_stamp =
          message.stamp.sec * kNanosecondsPerSecond + message.stamp.nanosec;

      if (message.stamp.sec < 0 || message.stamp.nanosec >= kNanosecondsPerSecond
          || source_stamp <= last_accepted_stamp_ || source_stamp > received_stamp)
      {
        RCLCPP_WARN_THROTTLE(
            get_logger(),
            *get_clock(),
            1'000,
            "Ignored throttle with a missing, invalid, future, or non-increasing timestamp"
        );
        return;
      }

      MotorThrottles desired_throttle{};
      static_assert(
          std::tuple_size_v<MotorThrottles> == std::tuple_size_v<decltype(message.throttle)>
      );
      for (std::size_t motor_index = 0; motor_index < desired_throttle.size(); ++motor_index) {
        const auto throttle = Throttle::from_value(message.throttle[motor_index]);

        if (!throttle) {
          RCLCPP_WARN_THROTTLE(
              get_logger(),
              *get_clock(),
              1'000,
              "Throttle needs 8 values in [-1, 1]; ignored"
          );
          return;
        }

        desired_throttle[motor_index] = *throttle;
      }

      if (controller_->set_desired_throttle(
              desired_throttle,
              std::chrono::nanoseconds(received_stamp - source_stamp),
              received_at
          ))
      {
        last_accepted_stamp_ = source_stamp;
      }
    }

    void send_frame()
    {
      const auto result = controller_->exchange();
      const auto telemetry_stamp = now();
      const auto limits_status = controller_->limits_status();
      if (limits_status == MotorController::LimitsStatus::applied
          && limits_status != previous_limits_status_)
        RCLCPP_INFO(get_logger(), "Firmware acknowledged throttle limits");
      previous_limits_status_ = limits_status;
      if (limits_status == MotorController::LimitsStatus::rejected
          || limits_status == MotorController::LimitsStatus::unconfirmed)
      {
        RCLCPP_ERROR_THROTTLE(
            get_logger(),
            *get_clock(),
            1'000,
            "Motor output inhibited: firmware %s throttle limits",
            limits_status == MotorController::LimitsStatus::rejected ? "rejected"
                                                                     : "has not acknowledged"
        );
      } else if (
          limits_status == MotorController::LimitsStatus::applied && controller_->requires_rearm()
      )
      {
        RCLCPP_ERROR_THROTTLE(
            get_logger(),
            *get_clock(),
            1'000,
            "Motor output inhibited; call ~/rearm"
        );
      }

      if (!result) {
        RCLCPP_WARN_THROTTLE(
            get_logger(),
            *get_clock(),
            1'000,
            "Motor controller transfer failed: %s",
            result.error().message().c_str()
        );
        return;
      }
      handle_telemetry(result.value(), telemetry_stamp);
    }

    void handle_telemetry(const MotorTelemetry& telemetry, const rclcpp::Time& telemetry_stamp)
    {
      // Each of these is reported in one frame only.
      if (telemetry.has(MotorTelemetry::kFrameDropped)) {
        ++dropped_frames_;
        RCLCPP_WARN_THROTTLE(
            get_logger(),
            *get_clock(),
            1'000,
            "Controller has reported %zu dropped frames",
            dropped_frames_
        );
      }
      if (telemetry.has(MotorTelemetry::kCommandTimeout)) {
        ++command_timeouts_;
        RCLCPP_WARN(get_logger(), "Controller stopped the motors: command timeout");
      }
      if (telemetry.has(MotorTelemetry::kWatchdogReset)) {
        ++watchdog_resets_;
        RCLCPP_WARN_ONCE(get_logger(), "Controller has been reset by its watchdog");
      }

      interfaces::msg::MotorRpm rpm;
      rpm.stamp = telemetry_stamp;
      rpm.rpm = telemetry.rpm;
      rpm_publisher_->publish(rpm);

      publish_status(telemetry, telemetry_stamp);
    }

    void publish_status(const MotorTelemetry& telemetry, const rclcpp::Time& telemetry_stamp)
    {
      using Status = interfaces::msg::MotorStatus;
      using LimitsStatus = MotorController::LimitsStatus;
      static_assert(static_cast<int>(LimitsStatus::pending) == Status::LIMITS_PENDING);
      static_assert(static_cast<int>(LimitsStatus::applied) == Status::LIMITS_APPLIED);
      static_assert(static_cast<int>(LimitsStatus::rejected) == Status::LIMITS_REJECTED);
      static_assert(static_cast<int>(LimitsStatus::unconfirmed) == Status::LIMITS_UNCONFIRMED);

      Status status;
      status.stamp = telemetry_stamp;
      status.fault_latched = telemetry.has(MotorTelemetry::kFaultLatched);
      status.zero_throttle_required = telemetry.has(MotorTelemetry::kZeroThrottleRequired);
      status.rearm_required = controller_->requires_rearm();
      status.limits_status = static_cast<uint8_t>(controller_->limits_status());
      status.dropped_frame_count = static_cast<uint32_t>(dropped_frames_);
      status.command_timeout_count = command_timeouts_;
      status.watchdog_reset_count = watchdog_resets_;

      const auto [internal_reference_code, supply_current_code, first_esc_code, second_esc_code] =
          telemetry.adc;
      const auto reference = AdcReference::from_internal_reference(
          internal_reference_code, internal_reference_volts_
      );
      status.controller_supply_volts =
          reference ? reference->supply_volts() : std::numeric_limits<float>::quiet_NaN();
      status.supply_current_amps =
          current_or_nan(supply_current_sensor_, reference, supply_current_code);
      status.esc_current_amps = {
          current_or_nan(esc_current_sensors_[0], reference, first_esc_code),
          current_or_nan(esc_current_sensors_[1], reference, second_esc_code)
      };
      status.adc_raw = telemetry.adc;
      status_publisher_->publish(status);
    }

    std::unique_ptr<MotorController> controller_;
    OnSetParametersCallbackHandle::SharedPtr validate_limits_callback_;
    PostSetParametersCallbackHandle::SharedPtr update_limits_callback_;
    rclcpp::Publisher<interfaces::msg::MotorRpm>::SharedPtr rpm_publisher_;
    rclcpp::Subscription<interfaces::msg::MotorThrottle>::SharedPtr throttle_subscription_;
    rclcpp::Service<std_srvs::srv::Trigger>::SharedPtr rearm_service_;
    rclcpp::TimerBase::SharedPtr send_timer_;

    rclcpp::Publisher<interfaces::msg::MotorStatus>::SharedPtr status_publisher_;

    float internal_reference_volts_ = 0.0F;
    std::optional<LinearCurrentSensor> supply_current_sensor_;
    std::array<std::optional<LinearCurrentSensor>, 2> esc_current_sensors_;

    size_t dropped_frames_ = 0;
    uint32_t command_timeouts_ = 0;
    uint32_t watchdog_resets_ = 0;
    int64_t last_accepted_stamp_ = 0;
    MotorController::LimitsStatus previous_limits_status_ = MotorController::LimitsStatus::pending;

    static constexpr int kDefaultSpiSpeed = 1'000'000;
    static constexpr int kDefaultSendRateHz = 100;
    static constexpr int kDefaultCommandTimeoutMs = 500;
    // corect value for T200
    // see https://discuss.bluerobotics.com/t/full-caracteristics-of-the-t100-and-t200/5226/6
    static constexpr uint8_t kDefaultMotorPolePairs = 7;
    static constexpr uint8_t kDefaultSpiBus = 0;
    static constexpr uint8_t kDefaultCs = 0;

    static constexpr char kDefaultThrottleTopic[] = "motor/throttle";
    static constexpr char kDefaultRpmTopic[] = "motor/RPM";
    static constexpr char kDefaultStatusTopic[] = "motor/status";
  };
}  // namespace control

RCLCPP_COMPONENTS_REGISTER_NODE(control::MotorControllerNode);
