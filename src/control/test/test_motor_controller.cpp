#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <source_location>
#include <vector>

#include "control/motor_controller.hpp"
#include "spi/testing/scripted_transport.hpp"

namespace
{
  using Clock = control::MotorController::Clock;
  using namespace std::chrono_literals;
  Clock::time_point current_time{};

  Clock::time_point read_clock() noexcept
  {
    return current_time;
  }

  void require(bool condition, std::source_location location = std::source_location::current())
  {
    if (!condition) {
      std::fprintf(
          stderr,
          "%s:%u: motor controller check failed\n",
          location.file_name(),
          location.line()
      );
      std::abort();
    }
  }

  void append_checksum(std::vector<uint8_t>& frame)
  {
    uint8_t checksum = 0;
    for (std::size_t byte_index = 0; byte_index < frame.size() - 1; ++byte_index) {
      checksum ^= frame[byte_index];
      for (unsigned bit_index = 0; bit_index < 8; ++bit_index)
        checksum = (checksum & 0x80) ? (checksum << 1) ^ 0x83 : checksum << 1;
    }
    frame.back() = checksum;
  }

  std::vector<uint8_t> telemetry_frame(uint8_t status)
  {
    std::vector<uint8_t> frame(22);
    frame[0] = status;
    frame[2] = 1;
    append_checksum(frame);
    return frame;
  }
}  // namespace

int main()
{
  auto bus = std::make_shared<spi::testing::ScriptedTransport>();
  bus->expect_configuration(0, 8, 1'000'000);
  constexpr std::array<int64_t, 8> caps{0, 50, 100, 200, 400, 600, 800, 1'000};
  constexpr auto limits = control::ThrottleLimits::create(31'000, caps, 1'200);
  static_assert(limits.has_value());
  static_assert(!control::ThrottleLimits::create(40'001, caps, 1'200));
  static_assert(!control::ThrottleLimits::create(31'000, caps, 999));
  static_assert(!control::ThrottleLimits::create(31'000, std::span{caps}.first<7>(), 1'200));
  auto controller = control::MotorController::create(bus, 1'000'000, 7, 100ms, *limits, read_clock);
  require(controller.has_value());
  auto& motor_controller = **controller;

  std::vector<uint8_t> neutral_frame(22);
  neutral_frame.front() = neutral_frame.back() = 0x5A;
  auto thrust_frame = neutral_frame;
  thrust_frame[1] = 0xC1;
  thrust_frame[2] = 0x80;
  std::vector<uint8_t> rearm_frame(22);
  rearm_frame.front() = rearm_frame.back() = 0xA5;
  // The eight caps are packed as 11-bit values in bytes 3-13.
  std::vector<uint8_t> limits_frame{0xC3, 0x79, 0x18, 0x00, 0x00, 0xC8, 0x32, 0x0C,
                                    0x83, 0x20, 0x96, 0x19, 0x03, 0xE8, 0x04, 0xB0};
  limits_frame.resize(22);
  append_checksum(limits_frame);
  bool acknowledgement = false;

  // Every transfer carries the next frame number, including transfers that fail.
  uint32_t frame_counter = 0;
  const auto numbered = [&](std::vector<uint8_t> command) {
    ++frame_counter;
    command[17] = static_cast<uint8_t>(frame_counter >> 24);
    command[18] = static_cast<uint8_t>(frame_counter >> 16);
    command[19] = static_cast<uint8_t>(frame_counter >> 8);
    command[20] = static_cast<uint8_t>(frame_counter);
    append_checksum(command);
    return command;
  };

  const auto exchange = [&](const std::vector<uint8_t>& command,
                            uint8_t status,
                            std::source_location location = std::source_location::current()) {
    if (acknowledgement)
      status |= MotorTelemetry::kLimitsAcknowledgement;
    bus->expect_transfer(numbered(command), telemetry_frame(status), {}, location);
    require(motor_controller.exchange().has_value(), location);
    current_time += 1ms;
  };

  MotorThrottles thrust{};
  thrust.front() = *Throttle::from_value(0.5f);
  const auto submit_fresh = [&](const MotorThrottles& throttle) {
    return motor_controller.set_desired_throttle(throttle, 0ns, read_clock());
  };

  require(!submit_fresh(thrust));
  exchange(neutral_frame, 0);
  exchange(limits_frame, 0);
  require(!motor_controller.request_rearm());
  exchange(neutral_frame, 0);
  require(!submit_fresh(thrust));
  acknowledgement = true;
  exchange(neutral_frame, 0);
  require(motor_controller.limits_status() == control::MotorController::LimitsStatus::applied);
  exchange(neutral_frame, 0);
  exchange(neutral_frame, 0);
  require(submit_fresh(thrust));
  exchange(thrust_frame, 0);

  exchange(thrust_frame, MotorTelemetry::kFaultLatched);
  require(motor_controller.requires_rearm());
  require(!motor_controller.request_rearm());
  exchange(neutral_frame, MotorTelemetry::kFaultLatched);
  exchange(limits_frame, MotorTelemetry::kFaultLatched);
  acknowledgement = !acknowledgement;
  exchange(neutral_frame, MotorTelemetry::kFaultLatched);
  require(motor_controller.request_rearm());
  require(!motor_controller.request_rearm());
  exchange(neutral_frame, MotorTelemetry::kFaultLatched);

  const auto transfer_error = std::make_error_code(std::errc::io_error);
  bus->expect_transfer(numbered(rearm_frame), std::vector<uint8_t>(22), transfer_error);
  const auto failed_exchange = motor_controller.exchange();
  require(!failed_exchange && failed_exchange.error() == transfer_error);
  require(motor_controller.requires_rearm());
  require(!submit_fresh({}));
  require(!submit_fresh(thrust));
  exchange(neutral_frame, 0);
  require(motor_controller.requires_rearm());

  require(motor_controller.request_rearm());
  exchange(neutral_frame, 0);
  exchange(rearm_frame, 0);
  exchange(neutral_frame, MotorTelemetry::kFrameDropped);
  require(motor_controller.requires_rearm());

  const auto generated_before_rearm = read_clock();
  require(motor_controller.request_rearm());
  exchange(neutral_frame, MotorTelemetry::kFaultLatched);
  exchange(rearm_frame, MotorTelemetry::kFaultLatched);
  require(!submit_fresh(thrust));
  exchange(neutral_frame, MotorTelemetry::kZeroThrottleRequired);
  require(!submit_fresh(thrust));
  exchange(neutral_frame, 0);
  exchange(neutral_frame, 0);

  const auto delayed_receipt = read_clock();
  require(!motor_controller.set_desired_throttle(
      thrust,
      delayed_receipt - generated_before_rearm,
      delayed_receipt
  ));
  require(submit_fresh(thrust));
  exchange(thrust_frame, 0);

  bus->expect_transfer(numbered(thrust_frame), std::vector<uint8_t>(22));
  require(!motor_controller.exchange());
  exchange(neutral_frame, 0);
  exchange(limits_frame, 0);
  acknowledgement = !acknowledgement;
  exchange(neutral_frame, 0);
  exchange(neutral_frame, 0);
  current_time += 110ms;
  require(!motor_controller.set_desired_throttle(thrust, 105ms, read_clock()));
  require(!motor_controller.set_desired_throttle(thrust, -1ns, read_clock()));
  require(motor_controller.set_desired_throttle(thrust, 70ms, read_clock()));
  exchange(thrust_frame, 0);
  current_time += 29ms;
  exchange(neutral_frame, 0);

  const auto stricter_limits = control::ThrottleLimits::create(30'000, caps, 1'200);
  require(stricter_limits.has_value());
  auto stricter_frame = limits_frame;
  stricter_frame[1] = 0x75;
  stricter_frame[2] = 0x30;
  append_checksum(stricter_frame);

  require(submit_fresh(thrust));
  motor_controller.set_limits(*stricter_limits);
  require(!submit_fresh(thrust));
  exchange(neutral_frame, 0);
  exchange(stricter_frame, 0);
  motor_controller.set_limits(*limits);
  exchange(neutral_frame, 0);
  acknowledgement = !acknowledgement;
  exchange(neutral_frame, 0);
  exchange(limits_frame, 0);
  exchange(neutral_frame, MotorTelemetry::kFrameDropped);
  require(motor_controller.limits_status() == control::MotorController::LimitsStatus::rejected);
  require(!submit_fresh(thrust));

  motor_controller.set_limits(*stricter_limits);
  exchange(neutral_frame, 0);
  bus->expect_transfer(numbered(stricter_frame), std::vector<uint8_t>(22), transfer_error);
  require(!motor_controller.exchange());
  current_time += 100ms;
  exchange(neutral_frame, 0);
  require(motor_controller.limits_status() == control::MotorController::LimitsStatus::unconfirmed);
  acknowledgement = !acknowledgement;
  exchange(neutral_frame, 0);
  require(motor_controller.limits_status() == control::MotorController::LimitsStatus::applied);
  exchange(neutral_frame, 0);
  exchange(neutral_frame, 0);
  require(submit_fresh(thrust));
  exchange(thrust_frame, 0);

  // The acknowledgement reset on a reboot is not evidence that the old update applied.
  motor_controller.set_limits(*limits);
  exchange(neutral_frame, 0);
  exchange(limits_frame, 0);
  acknowledgement = !acknowledgement;
  constexpr auto watchdog_fault = MotorTelemetry::kWatchdogReset | MotorTelemetry::kFaultLatched;
  exchange(neutral_frame, watchdog_fault);
  require(motor_controller.limits_status() == control::MotorController::LimitsStatus::pending);
  require(!motor_controller.request_rearm());
  exchange(limits_frame, watchdog_fault);
  acknowledgement = !acknowledgement;
  exchange(neutral_frame, watchdog_fault);
  require(motor_controller.limits_status() == control::MotorController::LimitsStatus::applied);
  require(motor_controller.requires_rearm());
}
