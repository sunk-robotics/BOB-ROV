#include <chrono>
#include <cstdint>
#include <format>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "i2c/i2c_bus.hpp"
#include "rcl_interfaces/msg/floating_point_range.hpp"
#include "rcl_interfaces/msg/integer_range.hpp"
#include "rcl_interfaces/msg/parameter_descriptor.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "sensor_msgs/msg/fluid_pressure.hpp"
#include "sensor_msgs/msg/temperature.hpp"
#include "sensors/ld/driver.hpp"

namespace sensors
{
  class DepthSensorNode : public rclcpp::Node
  {
   public:
    explicit DepthSensorNode(const rclcpp::NodeOptions& options) : Node("depth_node", options)
    {
      rcl_interfaces::msg::ParameterDescriptor publish_rate_descriptor;
      rcl_interfaces::msg::IntegerRange publish_rate_range;
      publish_rate_range.from_value = 1;
      publish_rate_range.to_value = 100;
      publish_rate_range.step = 1;
      publish_rate_descriptor.integer_range = {publish_rate_range};
      const auto publish_rate =
          declare_parameter("pub_rate_hz", kDefaultPublishRateHertz, publish_rate_descriptor);

      rcl_interfaces::msg::ParameterDescriptor bus_descriptor;
      rcl_interfaces::msg::IntegerRange bus_range;
      bus_range.from_value = 0;
      bus_range.to_value = I2cBus::kMaxBusNum;
      bus_range.step = 1;
      bus_descriptor.integer_range = {bus_range};
      const auto bus_number =
          static_cast<I2cBus::BusNum>(declare_parameter("i2c_bus", kDefaultI2cBus, bus_descriptor));

      rcl_interfaces::msg::ParameterDescriptor variance_descriptor;
      rcl_interfaces::msg::FloatingPointRange variance_range;
      variance_range.from_value = 0.0;
      variance_range.to_value = std::numeric_limits<double>::max();
      variance_range.step = 0.0;
      variance_descriptor.floating_point_range = {variance_range};
      pressure_variance_ = declare_parameter("pressure_variance", 0.0, variance_descriptor);
      temperature_variance_ = declare_parameter("temp_variance", 0.0, variance_descriptor);

      const auto pressure_topic =
          declare_parameter<std::string>("pressure_topic", "depth/pressure");
      const auto temperature_topic =
          declare_parameter<std::string>("temperature_topic", "depth/temp");
      link_ = declare_parameter<std::string>("link", "depth_sensor_link");

      auto bus = I2cBus::get_instance(bus_number);
      if (!bus) {
        const auto message = std::format("Failed to get I2C bus handle: {}", bus.error().message());
        RCLCPP_FATAL(get_logger(), "%s", message.c_str());
        throw std::runtime_error(message);
      }

      auto sensor = ld::Driver::create(std::move(*bus));
      if (!sensor) {
        const auto message =
            std::format("Failed to create depth sensor driver: {}", sensor.error().message());
        RCLCPP_FATAL(get_logger(), "%s", message.c_str());
        throw std::runtime_error(message);
      }
      sensor_ = std::move(*sensor);

      pressure_publisher_ = create_publisher<sensor_msgs::msg::FluidPressure>(pressure_topic, 5);
      temperature_publisher_ =
          create_publisher<sensor_msgs::msg::Temperature>(temperature_topic, 5);

      // Both timers use the node's default mutually exclusive callback group.
      driver_timer_ = create_wall_timer(std::chrono::milliseconds(1), [this] { advance_driver(); });
      const auto measurement_period = std::chrono::duration<double>(1.0 / publish_rate);
      measurement_timer_ = create_wall_timer(measurement_period, [this] { start_measurement(); });
    }

   private:
    void start_measurement()
    {
      if (!driver_timer_->is_canceled())
        return;

      if (!sensor_->is_ready()) {
        if (ld::Driver::SteadyClock::now() >= sensor_->next_action_time())
          driver_timer_->reset();
        return;
      }

      const auto measurement_started_at = now();
      if (const auto result = sensor_->trigger_measurement(); !result) {
        RCLCPP_WARN_THROTTLE(
            get_logger(),
            *get_clock(),
            1'000,
            "Failed to trigger depth measurement: %s",
            result.error().message().c_str()
        );
        return;
      }

      measurement_stamp_ = measurement_started_at;
      driver_timer_->reset();
    }

    void advance_driver()
    {
      if (ld::Driver::SteadyClock::now() < sensor_->next_action_time())
        return;

      if (!sensor_->is_ready()) {
        const auto recovery = sensor_->recover_step();
        if (!recovery) {
          driver_timer_->cancel();
          RCLCPP_WARN(
              get_logger(),
              "Failed to load depth sensor calibration: %s",
              recovery.error().message().c_str()
          );
        } else if (*recovery == ld::Driver::RecoveryProgress::recovered) {
          driver_timer_->cancel();
        }
        return;
      }

      const auto reading = sensor_->try_read();
      if (!reading) {
        driver_timer_->cancel();
        RCLCPP_WARN_THROTTLE(
            get_logger(),
            *get_clock(),
            1'000,
            "Failed to read depth measurement: %s",
            reading.error().message().c_str()
        );
        return;
      }
      if (!*reading)
        return;

      driver_timer_->cancel();
      const auto& measurement = **reading;

      sensor_msgs::msg::FluidPressure pressure;
      pressure.header.stamp = measurement_stamp_;
      pressure.header.frame_id = link_;
      pressure.fluid_pressure = measurement.pressure_bar * kPascalsPerBar;
      pressure.variance = pressure_variance_;
      pressure_publisher_->publish(pressure);

      sensor_msgs::msg::Temperature temperature;
      temperature.header = pressure.header;
      temperature.temperature = measurement.temperature_celsius;
      temperature.variance = temperature_variance_;
      temperature_publisher_->publish(temperature);
    }

    static constexpr int64_t kDefaultPublishRateHertz = 100;
    static constexpr int64_t kDefaultI2cBus = 1;
    static constexpr double kPascalsPerBar = 100'000.0;

    double pressure_variance_;
    double temperature_variance_;
    std::string link_;
    std::unique_ptr<ld::Driver> sensor_;
    rclcpp::Publisher<sensor_msgs::msg::FluidPressure>::SharedPtr pressure_publisher_;
    rclcpp::Publisher<sensor_msgs::msg::Temperature>::SharedPtr temperature_publisher_;
    rclcpp::TimerBase::SharedPtr driver_timer_;
    rclcpp::Time measurement_stamp_;
    rclcpp::TimerBase::SharedPtr measurement_timer_;
  };
}  // namespace sensors

RCLCPP_COMPONENTS_REGISTER_NODE(sensors::DepthSensorNode);
