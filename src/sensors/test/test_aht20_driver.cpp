#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <source_location>

#include "i2c/testing/scripted_transport.hpp"
#include "sensors/aht20/driver.hpp"

namespace
{
  using namespace std::chrono_literals;
  using Driver = sensors::aht20::Driver;
  using ErrorCode = sensors::aht20::ErrorCode;
  using RecoveryProgress = Driver::RecoveryProgress;
  using Operation = i2c::testing::ScriptedTransport::Operation;

  constexpr uint8_t kAddress = 0x38;
  std::chrono::steady_clock::time_point current_time{};

  std::chrono::steady_clock::time_point read_clock() noexcept
  {
    return current_time;
  }

  void require(bool condition, std::source_location location = std::source_location::current())
  {
    if (!condition) {
      std::fprintf(stderr, "%s:%u: AHT20 check failed\n", location.file_name(), location.line());
      std::abort();
    }
  }
}  // namespace

int main()
{
  auto bus = std::make_shared<i2c::testing::ScriptedTransport>();
  const auto timeout = sensors::aht20::MeasureTimeout::create(100ms);
  require(timeout.has_value());
  auto driver = Driver::create(bus, *timeout, read_clock);
  require(driver.has_value());
  auto& sensor = **driver;

  const auto early_trigger = sensor.trigger_measurement();
  require(!early_trigger && early_trigger.error() == ErrorCode::not_ready);
  const auto early_read = sensor.try_read_raw();
  require(!early_read && early_read.error() == ErrorCode::no_measurement_in_progress);

  current_time += 39ms;
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 1ms;
  bus->expect(Operation::write, kAddress, {0xBA}, {});
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 19ms;
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 1ms;
  bus->expect(Operation::transfer, kAddress, {0x71}, {0x00});
  bus->expect(Operation::write, kAddress, {0xBE, 0x08, 0x00}, {});
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 10ms;
  bus->expect(Operation::transfer, kAddress, {0x71}, {0x08});
  require(sensor.recover_step() == RecoveryProgress::recovered);

  const auto trigger = [&] {
    bus->expect(Operation::write, kAddress, {0xAC, 0x33, 0x00}, {});
    require(sensor.trigger_measurement().has_value());
  };
  const auto require_busy = [&] {
    const auto measurement = sensor.try_read();
    require(measurement && !*measurement);
  };

  trigger();
  const auto duplicate_trigger = sensor.trigger_measurement();
  require(
      !duplicate_trigger && duplicate_trigger.error() == ErrorCode::measurement_already_in_progress
  );
  current_time += 79ms;
  require_busy();
  current_time += 1ms;
  bus->expect(Operation::read, kAddress, {}, {0x88, 0, 0, 0, 0, 0, 0});
  require_busy();
  current_time += 1ms;
  bus->expect(Operation::read, kAddress, {}, {0x08, 0x80, 0x00, 0x04, 0x00, 0x00, 0x2A});
  const auto measurement = sensor.try_read();
  require(measurement && measurement->has_value());
  require((*measurement)->temperature_celsius == 0.0);
  require((*measurement)->relative_humidity_fraction == 0.5);

  trigger();
  current_time += 100ms;
  bus->expect(Operation::read, kAddress, {}, {0x88, 0, 0, 0, 0, 0, 0});
  const auto timed_out = sensor.try_read();
  require(!timed_out && timed_out.error() == ErrorCode::measurement_timed_out);

  for (unsigned failure_index = 0; failure_index < 4; ++failure_index) {
    trigger();
    current_time += 80ms;
    bus->expect(Operation::read, kAddress, {}, {0x08, 0x80, 0x00, 0x04, 0x00, 0x00, 0x2B});
    const auto corrupt = sensor.try_read();
    require(!corrupt && corrupt.error() == ErrorCode::crc_mismatch);
  }
  require(!sensor.is_ready());

  const auto transfer_error = std::make_error_code(std::errc::io_error);
  bus->expect(Operation::write, kAddress, {0xBA}, {}, transfer_error);
  const auto failed_reset = sensor.recover_step();
  require(!failed_reset && failed_reset.error() == transfer_error);
  current_time += 999ms;
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 1ms;
  bus->expect(Operation::write, kAddress, {0xBA}, {});
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 20ms;
  bus->expect(Operation::transfer, kAddress, {0x71}, {0x08});
  require(sensor.recover_step() == RecoveryProgress::recovered);

  trigger();
  sensor.request_recovery();
  require(!sensor.is_ready());
  const auto abandoned = sensor.try_read_raw();
  require(!abandoned && abandoned.error() == ErrorCode::no_measurement_in_progress);
  bus->expect(Operation::write, kAddress, {0xBA}, {});
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 20ms;
  bus->expect(Operation::transfer, kAddress, {0x71}, {0x00});
  bus->expect(Operation::write, kAddress, {0xBE, 0x08, 0x00}, {});
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 9ms;
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 1ms;
  bus->expect(Operation::transfer, kAddress, {0x71}, {0x00});
  const auto calibration_failed = sensor.recover_step();
  require(!calibration_failed && calibration_failed.error() == ErrorCode::initialization_failed);
  current_time += 999ms;
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 1ms;
  bus->expect(Operation::write, kAddress, {0xBA}, {});
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 20ms;
  bus->expect(Operation::transfer, kAddress, {0x71}, {0x08});
  require(sensor.recover_step() == RecoveryProgress::recovered);

  bus->expect(Operation::write, kAddress, {0xAC, 0x33, 0x00}, {}, transfer_error);
  const auto failed_trigger = sensor.trigger_measurement();
  require(!failed_trigger && failed_trigger.error() == transfer_error);
  trigger();
  current_time += 80ms;
  bus->expect(Operation::read, kAddress, {}, {0, 0, 0, 0, 0, 0, 0}, transfer_error);
  const auto failed_read = sensor.try_read_raw();
  require(!failed_read && failed_read.error() == transfer_error);
  require(sensor.is_ready());
}
