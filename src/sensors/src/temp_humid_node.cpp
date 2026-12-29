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
#include "sensor_msgs/msg/relative_humidity.hpp"
#include "sensor_msgs/msg/temperature.hpp"
#include "sensors/aht20/driver.hpp"
#include "sensors/aht20/measure_timeout.hpp"

namespace sensors
{
  /// Drives the AHT20 with wall timers and publishes temperature and relative humidity.
  class TempHumidSensorNode : public rclcpp::Node
  {
   public:
    explicit TempHumidSensorNode(const rclcpp::NodeOptions& options)
        : Node("temp_humid_node", options)
    {
      rcl_interfaces::msg::ParameterDescriptor publish_rate_descriptor;
      rcl_interfaces::msg::IntegerRange publish_rate_range;
      publish_rate_range.from_value = 1;
      publish_rate_range.to_value = 10;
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

      const auto timeout_milliseconds =
          declare_parameter("measurement_timeout_ms", kDefaultMeasurementTimeoutMilliseconds);
      const auto poll_period_milliseconds =
          declare_parameter("measurement_poll_period_ms", kDefaultPollPeriodMilliseconds);
      const auto minimum_conversion_milliseconds =
          std::chrono::duration_cast<std::chrono::milliseconds>(
              aht20::MeasureTimeout::kMinimumConversionTime
          )
              .count();
      const auto maximum_timeout_milliseconds = 1'000 / publish_rate;
      // Reserve at least one millisecond for polling after the minimum conversion delay.
      const auto minimum_timeout_milliseconds = minimum_conversion_milliseconds + 1;
      if (timeout_milliseconds < minimum_timeout_milliseconds
          || timeout_milliseconds > maximum_timeout_milliseconds)
      {
        throw std::invalid_argument(
            std::format(
                "measurement_timeout_ms must be between {} and {}",
                minimum_timeout_milliseconds,
                maximum_timeout_milliseconds
            )
        );
      }
      const auto maximum_poll_period_milliseconds =
          timeout_milliseconds - minimum_conversion_milliseconds;
      if (poll_period_milliseconds < 1
          || poll_period_milliseconds > maximum_poll_period_milliseconds)
      {
        throw std::invalid_argument(
            std::format(
                "measurement_poll_period_ms must be positive and leave at least {} ms "
                "for conversion within measurement_timeout_ms",
                minimum_conversion_milliseconds
            )
        );
      }
      const auto measurement_timeout =
          aht20::MeasureTimeout::create(std::chrono::milliseconds(timeout_milliseconds));
      if (!measurement_timeout)
        throw std::invalid_argument(measurement_timeout.error().message());

      rcl_interfaces::msg::ParameterDescriptor variance_descriptor;
      rcl_interfaces::msg::FloatingPointRange variance_range;
      variance_range.from_value = 0.0;
      variance_range.to_value = std::numeric_limits<double>::max();
      variance_range.step = 0.0;
      variance_descriptor.floating_point_range = {variance_range};
      temperature_variance_ =
          declare_parameter("temp_variance", kDefaultTemperatureVariance, variance_descriptor);
      variance_descriptor.floating_point_range.front().to_value = 1.0;
      humidity_variance_ =
          declare_parameter("humid_variance", kDefaultHumidityVariance, variance_descriptor);

      const auto temperature_topic =
          declare_parameter<std::string>("temperature_topic", "temphumid/temp");
      const auto humidity_topic =
          declare_parameter<std::string>("humidity_topic", "temphumid/humid");
      link_ = declare_parameter<std::string>("link", "temp_humid_sensor_link");

      auto bus = I2cBus::get_instance(bus_number);
      if (!bus) {
        const auto message = std::format("Failed to get I2C bus handle: {}", bus.error().message());
        RCLCPP_FATAL(get_logger(), "%s", message.c_str());
        throw std::runtime_error(message);
      }

      auto sensor = aht20::Driver::create(std::move(*bus), *measurement_timeout);
      if (!sensor) {
        const auto message =
            std::format("Failed to create the AHT20 driver: {}", sensor.error().message());
        RCLCPP_FATAL(get_logger(), "%s", message.c_str());
        throw std::runtime_error(message);
      }
      sensor_ = std::move(*sensor);

      temperature_publisher_ =
          create_publisher<sensor_msgs::msg::Temperature>(temperature_topic, 5);
      humidity_publisher_ = create_publisher<sensor_msgs::msg::RelativeHumidity>(humidity_topic, 5);

      // Both timers use the default mutually exclusive callback group.
      driver_timer_ =
          create_wall_timer(std::chrono::milliseconds(poll_period_milliseconds), [this] {
            advance_driver();
          });
      const auto measurement_period = std::chrono::duration<double>(1.0 / publish_rate);
      measurement_timer_ = create_wall_timer(measurement_period, [this] { start_measurement(); });
    }

   private:
    void start_measurement()
    {
      if (!driver_timer_->is_canceled())
        return;

      if (!sensor_->is_ready()) {
        driver_timer_->reset();
        return;
      }

      const auto measurement_started_at = now();
      if (const auto result = sensor_->trigger_measurement(); !result) {
        RCLCPP_WARN_THROTTLE(
            get_logger(),
            *get_clock(),
            1'000,
            "Failed to trigger AHT20 measurement: %s",
            result.error().message().c_str()
        );
        return;
      }

      measurement_stamp_ = measurement_started_at;
      driver_timer_->reset();
    }

    void advance_driver()
    {
      if (!sensor_->is_ready()) {
        const auto recovery = sensor_->recover_step();
        if (!recovery) {
          RCLCPP_WARN_THROTTLE(
              get_logger(),
              *get_clock(),
              1'000,
              "Failed to initialize AHT20: %s",
              recovery.error().message().c_str()
          );
        } else if (*recovery == aht20::Driver::RecoveryProgress::recovered) {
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
            "Failed to read AHT20 measurement: %s",
            reading.error().message().c_str()
        );
        return;
      }
      if (!*reading)
        return;

      driver_timer_->cancel();
      const auto& measurement = **reading;

      sensor_msgs::msg::Temperature temperature;
      temperature.header.stamp = measurement_stamp_;
      temperature.header.frame_id = link_;
      temperature.temperature = measurement.temperature_celsius;
      temperature.variance = temperature_variance_;
      temperature_publisher_->publish(temperature);

      sensor_msgs::msg::RelativeHumidity humidity;
      humidity.header = temperature.header;
      humidity.relative_humidity = measurement.relative_humidity_fraction;
      humidity.variance = humidity_variance_;
      humidity_publisher_->publish(humidity);
    }

    static constexpr int64_t kDefaultPublishRateHertz = 10;
    static constexpr int64_t kDefaultI2cBus = 1;
    static constexpr int64_t kDefaultMeasurementTimeoutMilliseconds = 100;
    static constexpr int64_t kDefaultPollPeriodMilliseconds = 5;

    // Datasheet maximum errors assuming a uniform distribution.
    static constexpr double kDefaultTemperatureVariance = (2.0 * 2.0) / 3.0;
    static constexpr double kDefaultHumidityVariance = (0.05 * 0.05) / 3.0;

    double temperature_variance_;
    double humidity_variance_;
    std::string link_;
    std::unique_ptr<aht20::Driver> sensor_;
    rclcpp::Publisher<sensor_msgs::msg::Temperature>::SharedPtr temperature_publisher_;
    rclcpp::Publisher<sensor_msgs::msg::RelativeHumidity>::SharedPtr humidity_publisher_;
    rclcpp::TimerBase::SharedPtr driver_timer_;
    rclcpp::Time measurement_stamp_;
    rclcpp::TimerBase::SharedPtr measurement_timer_;
  };
}  // namespace sensors

RCLCPP_COMPONENTS_REGISTER_NODE(sensors::TempHumidSensorNode);
