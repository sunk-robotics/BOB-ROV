#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <source_location>

#include "i2c/testing/scripted_transport.hpp"
#include "sensors/ld/driver.hpp"

namespace
{
  using namespace std::chrono_literals;
  using Driver = sensors::ld::Driver;
  using ErrorCode = sensors::ld::ErrorCode;
  using RecoveryProgress = Driver::RecoveryProgress;
  using Transport = i2c::testing::ScriptedTransport;
  using Operation = Transport::Operation;

  constexpr uint8_t kAddress = 0x40;
  Driver::SteadyClock::time_point current_time{};

  Driver::SteadyClock::time_point read_clock() noexcept
  {
    return current_time;
  }

  void require(bool condition, std::source_location location = std::source_location::current())
  {
    if (!condition) {
      std::fprintf(
          stderr,
          "%s:%u: LD driver check failed\n",
          location.file_name(),
          location.line()
      );
      std::abort();
    }
  }

  auto load_calibration(Driver& sensor, Transport& bus, const std::array<uint16_t, 5>& words)
  {
    constexpr std::array<uint8_t, 5> registers{0x12, 0x13, 0x14, 0x15, 0x16};
    std::expected<RecoveryProgress, std::error_code> progress = RecoveryProgress::in_progress;
    for (std::size_t register_index = 0; register_index < registers.size(); ++register_index) {
      bus.expect(Operation::write, kAddress, {registers[register_index]}, {});
      require(sensor.recover_step() == RecoveryProgress::in_progress);
      require(sensor.next_action_time() == current_time + 600us);
      current_time += 599us;
      require(sensor.recover_step() == RecoveryProgress::in_progress);
      current_time += 1us;

      const auto word = words[register_index];
      bus.expect(
          Operation::read,
          kAddress,
          {},
          {0, static_cast<uint8_t>(word >> 8), static_cast<uint8_t>(word)}
      );
      progress = sensor.recover_step();
      if (register_index + 1 < registers.size())
        require(progress == RecoveryProgress::in_progress);
    }
    return progress;
  }
}  // namespace

int main()
{
  const auto missing_bus = Driver::create(nullptr);
  require(!missing_bus && missing_bus.error() == ErrorCode::null_bus);
  auto bus = std::make_shared<Transport>();
  auto driver = Driver::create(bus, read_clock);
  require(driver.has_value());
  auto& sensor = **driver;
  require(sensor.calibration() == nullptr);
  const auto early_trigger = sensor.trigger_measurement();
  require(!early_trigger && early_trigger.error() == ErrorCode::not_ready);

  constexpr std::array<uint16_t, 5> invalid_words{3, 0, 0, 0x40'00, 0};
  const auto invalid_calibration = load_calibration(sensor, *bus, invalid_words);
  require(!invalid_calibration && invalid_calibration.error() == ErrorCode::invalid_pressure_mode);
  require(sensor.next_action_time() == current_time + 1s);
  current_time += 999ms;
  require(sensor.recover_step() == RecoveryProgress::in_progress);
  current_time += 1ms;

  // Absolute pressure, calibrated 2026-12-23, with a 0–2 bar span.
  constexpr std::array<uint16_t, 5> calibration_words{0x86'5E, 0, 0, 0x40'00, 0};
  require(load_calibration(sensor, *bus, calibration_words) == RecoveryProgress::recovered);
  const auto* calibration = sensor.calibration();
  require(calibration != nullptr);
  require(calibration->info().year == 2'026);
  require(calibration->info().month == 12);
  require(calibration->info().day == 23);
  require(calibration->info().pressure_mode == sensors::ld::PressureMode::absolute);

  const auto trigger = [&] {
    bus->expect(Operation::write, kAddress, {0xAC}, {});
    require(sensor.trigger_measurement().has_value());
    require(sensor.next_action_time() == current_time + 8ms);
  };
  trigger();
  const auto duplicate_trigger = sensor.trigger_measurement();
  require(
      !duplicate_trigger && duplicate_trigger.error() == ErrorCode::measurement_already_in_progress
  );
  current_time += 7'999us;
  const auto converting = sensor.try_read();
  require(converting && !*converting);
  current_time += 1us;
  bus->expect(Operation::read, kAddress, {}, {0, 0x80, 0, 0x60, 0});
  const auto measurement = sensor.try_read();
  require(measurement && measurement->has_value());
  require((*measurement)->pressure_bar == 1.0);
  require(std::abs((*measurement)->temperature_celsius - 25.6) < 1e-9);
  const auto no_measurement = sensor.try_read();
  require(!no_measurement && no_measurement.error() == ErrorCode::no_measurement_in_progress);

  trigger();
  current_time += 8ms;
  bus->expect(Operation::read, kAddress, {}, {0x20, 0, 0, 0, 0});
  const auto timed_out = sensor.try_read();
  require(!timed_out && timed_out.error() == ErrorCode::response_timed_out);
  for (unsigned failure_index = 0; failure_index < 4; ++failure_index) {
    trigger();
    current_time += 8ms;
    bus->expect(Operation::read, kAddress, {}, {0x04, 0, 0, 0, 0});
    const auto memory_failure = sensor.try_read();
    require(!memory_failure && memory_failure.error() == ErrorCode::memory_error);
  }
  require(!sensor.is_ready());
  require(sensor.calibration() == nullptr);
  require(load_calibration(sensor, *bus, calibration_words) == RecoveryProgress::recovered);
}
