#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <mutex>
#include <string>
#include <system_error>
#include <vector>

#include "comms/command_watchdog.hpp"
#include "comms/http_server.hpp"
#include "control.pb.h"
#include "geometry_msgs/msg/accel_stamped.hpp"
#include "geometry_msgs/msg/pose_stamped.hpp"
#include "geometry_msgs/msg/twist_stamped.hpp"
#include "interfaces/msg/arm_command.hpp"
#include "interfaces/msg/motor_rpm.hpp"
#include "interfaces/msg/motor_status.hpp"
#include "rcl_interfaces/msg/integer_range.hpp"
#include "rcl_interfaces/msg/parameter_descriptor.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "rtc/common.hpp"
#include "sensor_msgs/msg/fluid_pressure.hpp"
#include "sensor_msgs/msg/relative_humidity.hpp"
#include "sensor_msgs/msg/temperature.hpp"
#include "telemetry.pb.h"

namespace comms
{
  /// Bridges ROS telemetry and operator arm commands over a single WebRTC session.
  class WebRtcNode : public rclcpp::Node
  {
   public:
    /// Start HTTP signaling and set up ROS publishers, subscriptions, and timers.
    /// @param options ROS node options, including startup parameter overrides.
    /// @throws std::runtime_error If the HTTP server fails to start.
    WebRtcNode(const rclcpp::NodeOptions& options)
        : Node("webrtc_node", options),
          command_watchdog_(declare_command_timeout()),
          http_srv_(make_http_server())
    {
      RCLCPP_INFO(get_logger(), "Setup HTTP server");

      rcl_interfaces::msg::ParameterDescriptor pub_rate_desc;
      rcl_interfaces::msg::IntegerRange pub_rate_range;
      pub_rate_range.from_value = 1;
      pub_rate_range.to_value = 200;
      pub_rate_range.step = 1;
      pub_rate_desc.integer_range = {pub_rate_range};
      this->declare_parameter("pub_rate_hz", kDefaultPubRateHz, pub_rate_desc);

      this->declare_parameter("pose_topic", "rov/pose");
      this->declare_parameter("twist_topic", "rov/twist");
      this->declare_parameter("accel_topic", "rov/accel");
      this->declare_parameter("pressure_topic", "pressure/pressure");
      this->declare_parameter("exterior_temp_topic", "pressure/temp");
      this->declare_parameter("interior_temp_topic", "temphumid/temp");
      this->declare_parameter("relative_humidity_topic", "temphumid/humid");
      this->declare_parameter("motor_rpm_topic", "motor/RPM");
      this->declare_parameter("motor_status_topic", "motor/status");

      const auto pub_rate_hz = this->get_parameter("pub_rate_hz").as_int();
      arm_enabled_ = this->declare_parameter("arm_enabled", true);
      maximum_tool_speed_ = this->declare_parameter("arm_maximum_speed_metres_per_second", 0.05);
      arm_command_publisher_ =
          this->create_publisher<interfaces::msg::ArmCommand>("arm/operator_command", 1);

      const auto pose_topic = this->get_parameter("pose_topic").as_string();
      const auto twist_topic = this->get_parameter("twist_topic").as_string();
      const auto accel_topic = this->get_parameter("accel_topic").as_string();
      const auto pressure_topic = this->get_parameter("pressure_topic").as_string();
      const auto exterior_temp_topic = this->get_parameter("exterior_temp_topic").as_string();
      const auto interior_temp_topic = this->get_parameter("interior_temp_topic").as_string();
      const auto humidity_topic = this->get_parameter("relative_humidity_topic").as_string();
      const auto motor_rpm_topic = this->get_parameter("motor_rpm_topic").as_string();
      RCLCPP_INFO(get_logger(), "Loaded webrtc_node params");

      if (!http_srv_.start()) {
        static constexpr auto msg = "Failed to start HTTP server!";
        RCLCPP_FATAL(get_logger(), msg);
        throw std::runtime_error(msg);
      }
      RCLCPP_INFO(get_logger(), "Started HTTP server!");

      pose_sub_ = make_subscription<geometry_msgs::msg::PoseStamped>(
          pose_topic,
          &wire::TelemetryFrame::mutable_pose,
          [](auto& sample, const auto& message) {
            assign_vector(*sample.mutable_position(), message.pose.position);
            assign_vector(*sample.mutable_orientation(), message.pose.orientation);
            sample.mutable_orientation()->set_w(message.pose.orientation.w);
          }
      );
      twist_sub_ = make_subscription<geometry_msgs::msg::TwistStamped>(
          twist_topic,
          &wire::TelemetryFrame::mutable_velocity,
          [](auto& sample, const auto& message) {
            assign_vector(*sample.mutable_linear(), message.twist.linear);
            assign_vector(*sample.mutable_angular(), message.twist.angular);
          }
      );
      accel_sub_ = make_subscription<geometry_msgs::msg::AccelStamped>(
          accel_topic,
          &wire::TelemetryFrame::mutable_acceleration,
          [](auto& sample, const auto& message) {
            assign_vector(*sample.mutable_linear(), message.accel.linear);
            assign_vector(*sample.mutable_angular(), message.accel.angular);
          }
      );
      pressure_sub_ = make_subscription<sensor_msgs::msg::FluidPressure>(
          pressure_topic,
          &wire::TelemetryFrame::mutable_pressure_pa,
          [](auto& sample, const auto& message) { sample.set_value(message.fluid_pressure); }
      );
      exterior_temp_sub_ = make_subscription<sensor_msgs::msg::Temperature>(
          exterior_temp_topic,
          &wire::TelemetryFrame::mutable_exterior_temperature_celsius,
          [](auto& sample, const auto& message) { sample.set_value(message.temperature); }
      );
      interior_temp_sub_ = make_subscription<sensor_msgs::msg::Temperature>(
          interior_temp_topic,
          &wire::TelemetryFrame::mutable_interior_temperature_celsius,
          [](auto& sample, const auto& message) { sample.set_value(message.temperature); }
      );
      humidity_sub_ = make_subscription<sensor_msgs::msg::RelativeHumidity>(
          humidity_topic,
          &wire::TelemetryFrame::mutable_relative_humidity_fraction,
          [](auto& sample, const auto& message) { sample.set_value(message.relative_humidity); }
      );
      motor_rpm_sub_ = make_subscription<interfaces::msg::MotorRpm>(
          motor_rpm_topic,
          &wire::TelemetryFrame::mutable_motor_rpm,
          [](auto& sample, const auto& message) {
            sample.mutable_rpm()->Assign(message.rpm.begin(), message.rpm.end());
          }
      );

      motor_status_sub_ = make_subscription<interfaces::msg::MotorStatus>(
          this->get_parameter("motor_status_topic").as_string(),
          &wire::TelemetryFrame::mutable_motor_status,
          [](auto& sample, const auto& message) {
            sample.set_fault_latched(message.fault_latched);
            sample.set_zero_throttle_required(message.zero_throttle_required);
            sample.set_rearm_required(message.rearm_required);
            sample.set_limits_status(static_cast<wire::LimitsStatus>(message.limits_status));
            sample.set_dropped_frame_count(message.dropped_frame_count);
            sample.set_command_timeout_count(message.command_timeout_count);
            sample.set_watchdog_reset_count(message.watchdog_reset_count);
            sample.set_controller_supply_volts(message.controller_supply_volts);
            sample.set_supply_current_amps(message.supply_current_amps);
            sample.mutable_esc_current_amps()->Assign(
                message.esc_current_amps.begin(), message.esc_current_amps.end()
            );
            sample.mutable_adc_raw()->Assign(message.adc_raw.begin(), message.adc_raw.end());
          }
      );

      RCLCPP_INFO(get_logger(), "Created web_rtc_node callbacks");

      auto telemetry_period = std::chrono::duration<double>(1.0 / pub_rate_hz);
      telemetry_timer_ =
          this->create_wall_timer(telemetry_period, [this] { telemetry_timer_callback(); });
      command_watchdog_timer_ = this->create_wall_timer(std::chrono::milliseconds(50), [this] {
        std::lock_guard lock(control_frame_mutex_);
        if (command_watchdog_.expired()) {
          if (arm_command_active_)
            publish_arm_command({});
          // TODO: zero the thrusters once their command output exists.
        }
      });
      RCLCPP_INFO(get_logger(), "Started web_rtc_node!");
    }

   private:
    static void assign_vector(auto& destination, const auto& source)
    {
      destination.set_x(source.x);
      destination.set_y(source.y);
      destination.set_z(source.z);
    }

    template<typename Message, typename Sample, typename Update>
    typename rclcpp::Subscription<Message>::SharedPtr make_subscription(
        const std::string& topic, Sample* (wire::TelemetryFrame::*sample_accessor)(), Update update
    )
    {
      // Only the latest sample from each topic is needed.
      return this->create_subscription<Message>(
          topic,
          1,
          [this, sample_accessor, update](const Message& message) {
            const auto& stamp = [&]() -> const auto& {
              if constexpr (requires { message.header.stamp; })
                return message.header.stamp;
              else
                return message.stamp;
            }();
            const auto measured_at =
                stamp.sec >= 0 && stamp.nanosec < 1'000'000'000
                    ? rclcpp::Time(stamp).nanoseconds()
                    : 0;
            std::lock_guard lock(telemetry_mutex_);
            auto& sample = *(telemetry_frame_.*sample_accessor)();
            update(sample, message);
            sample.set_measured_at_ns(measured_at);
          }
      );
    }

    [[nodiscard]] std::chrono::milliseconds declare_command_timeout()
    {
      rcl_interfaces::msg::ParameterDescriptor description;
      rcl_interfaces::msg::IntegerRange range;
      range.from_value = 50;
      range.to_value = 2'000;
      range.step = 1;
      description.integer_range = {range};
      return std::chrono::milliseconds(
          this->declare_parameter("command_timeout_ms", 250, description));
    }

    // we can't copy the server into a local variable so we do some weird magic in the initializer
    // list
    // i hate c++ ;-;
    [[nodiscard]] HttpServer make_http_server()
    {
      rcl_interfaces::msg::ParameterDescriptor port_desc;
      rcl_interfaces::msg::IntegerRange port_range;
      port_range.from_value = 1'024;
      port_range.to_value = 49'151;  // restrict to sensible port values
      port_range.step = 1;
      port_desc.integer_range = {port_range};
      this->declare_parameter("port", 8080, port_desc);

      rcl_interfaces::msg::ParameterDescriptor sdp_gathering_timeout_desc;
      rcl_interfaces::msg::IntegerRange sdp_gathering_timeout_range;
      sdp_gathering_timeout_range.from_value = 100;
      sdp_gathering_timeout_range.to_value = std::numeric_limits<uint16_t>::max();
      sdp_gathering_timeout_range.step = 1;
      sdp_gathering_timeout_desc.integer_range = {sdp_gathering_timeout_range};
      this->declare_parameter("sdp_gathering_timeout_ms", 5'000, sdp_gathering_timeout_desc);

      const auto port = this->get_parameter("port").as_int();
      const auto sdp_gathering_timeout = this->get_parameter("sdp_gathering_timeout_ms").as_int();
      RCLCPP_INFO(get_logger(), "Loaded HTTP server params");

      return HttpServer(
          port,
          sdp_gathering_timeout,
          [this]() {
            std::lock_guard lock(control_frame_mutex_);
            command_watchdog_.reset();
            if (arm_command_active_)
              publish_arm_command({});
            RCLCPP_INFO(get_logger(), "Connected to WebRTC remote!");
          },
          [this]() {
            // just a warning; can happen occasionally with a weak connection
            RCLCPP_WARN(get_logger(), "WebRTC remote disconnected, attempting reconnection!");
          },
          [this](rtc::message_variant msg) {
            if (std::holds_alternative<rtc::binary>(msg))
              decode_unreliable_msg(std::get<rtc::binary>(msg));
            else
              handle_string_message();
          },
          [this](rtc::message_variant msg) {
            if (std::holds_alternative<rtc::binary>(msg))
              decode_reliable_msg(std::get<rtc::binary>(msg));
            else
              handle_string_message();
          },
          [this](std::error_code err) {
            RCLCPP_ERROR(
                get_logger(),
                "HTTP server encountered an error! Error: %s",
                err.message().c_str()
            );
          }
      );
    }

    inline void handle_string_message() noexcept
    {
      RCLCPP_ERROR(
          get_logger(),
          "Recieved string message over WebRTC. Check web client implementation!"
      );
    }

    void decode_unreliable_msg(const std::vector<std::byte>& message)
    {
      wire::ControlFrame frame;
      if (!frame.ParseFromArray(message.data(), static_cast<int>(message.size()))) {
        RCLCPP_WARN(get_logger(), "Received an invalid control frame");
        return;
      }
      std::lock_guard lock(control_frame_mutex_);
      if (!command_watchdog_.accept(frame.sequence()))
        return;

      // TODO: forward frame.vehicle() (talk to miles).
      if (arm_enabled_ && (frame.has_arm() || arm_command_active_))
        publish_arm_command(frame.arm());
    }

    void publish_arm_command(const wire::ArmCommand& command)
    {
      interfaces::msg::ArmCommand message;
      message.mode = interfaces::msg::ArmCommand::STOP;
      if (command.has_positions()) {
        message.mode = interfaces::msg::ArmCommand::JOINT_POSITIONS;
        const auto& radians = command.positions().radians();
        message.joint_positions.assign(radians.begin(), radians.end());
      } else if (command.has_end_effector_velocity()) {
        const auto& velocity = command.end_effector_velocity();
        if (std::isfinite(velocity.forward()) && std::isfinite(velocity.left())
            && std::isfinite(velocity.up()))
        {
          const auto scaled = [this](float fraction) {
            return maximum_tool_speed_ * std::clamp(static_cast<double>(fraction), -1.0, 1.0);
          };
          message.mode = interfaces::msg::ArmCommand::TOOL_VELOCITY;
          message.tool_velocity.x = scaled(velocity.forward());
          message.tool_velocity.y = scaled(velocity.left());
          message.tool_velocity.z = scaled(velocity.up());
        }
      }
      arm_command_active_ = message.mode != interfaces::msg::ArmCommand::STOP;
      arm_command_publisher_->publish(message);
    }

    void decode_reliable_msg(std::vector<std::byte> msg)
    {
      // implementation, talk to miles
    }

    void telemetry_timer_callback()
    {
      std::string payload;
      {
        std::lock_guard lock(telemetry_mutex_);
        telemetry_frame_.set_sequence(telemetry_frame_.sequence() + 1);
        telemetry_frame_.set_sent_at_ns(now().nanoseconds());
        if (!telemetry_frame_.SerializeToString(&payload)) {
          RCLCPP_ERROR(get_logger(), "Failed to serialize telemetry");
          return;
        }
      }
      const auto* bytes = reinterpret_cast<const std::byte*>(payload.data());
      const auto result = http_srv_.send_unreliable(bytes, payload.size());
      if (!result) {
        const auto error = result.error();
        if (error == HttpServerErrorCode::not_ready)
          RCLCPP_WARN(get_logger(), "%s", error.message().c_str());
        else
          RCLCPP_ERROR(get_logger(), "%s", error.message().c_str());
      }
    }

    static constexpr uint16_t kDefaultPubRateHz = 50;

    // Set once in the constructor, before the server can deliver any message.
    bool arm_enabled_ = true;
    double maximum_tool_speed_ = 0.0;
    rclcpp::Publisher<interfaces::msg::ArmCommand>::SharedPtr arm_command_publisher_;

    // Declared before http_srv_ so it outlives the server callbacks that use it.
    CommandWatchdog command_watchdog_;
    std::mutex control_frame_mutex_;
    bool arm_command_active_ = false;
    HttpServer http_srv_;
    std::mutex telemetry_mutex_;
    wire::TelemetryFrame telemetry_frame_;

    rclcpp::TimerBase::SharedPtr telemetry_timer_;
    rclcpp::TimerBase::SharedPtr command_watchdog_timer_;

    rclcpp::Subscription<geometry_msgs::msg::PoseStamped>::SharedPtr pose_sub_;
    rclcpp::Subscription<geometry_msgs::msg::TwistStamped>::SharedPtr twist_sub_;
    rclcpp::Subscription<geometry_msgs::msg::AccelStamped>::SharedPtr accel_sub_;
    rclcpp::Subscription<sensor_msgs::msg::FluidPressure>::SharedPtr pressure_sub_;
    rclcpp::Subscription<sensor_msgs::msg::Temperature>::SharedPtr exterior_temp_sub_;
    rclcpp::Subscription<sensor_msgs::msg::Temperature>::SharedPtr interior_temp_sub_;
    rclcpp::Subscription<sensor_msgs::msg::RelativeHumidity>::SharedPtr humidity_sub_;
    rclcpp::Subscription<interfaces::msg::MotorRpm>::SharedPtr motor_rpm_sub_;
    rclcpp::Subscription<interfaces::msg::MotorStatus>::SharedPtr motor_status_sub_;
  };
}  // namespace comms

RCLCPP_COMPONENTS_REGISTER_NODE(comms::WebRtcNode);
