#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <source_location>

#include "i2c/testing/scripted_transport.hpp"
#include "sensors/aht20/blocking_reader.hpp"

namespace
{
  using namespace std::chrono_literals;
  using sensors::aht20::BlockingReader;
  using sensors::aht20::ErrorCode;
  using sensors::aht20::MeasureTimeout;
  using sensors::aht20::PollPeriod;
  using sensors::aht20::RawMeasurement;
  using Transport = i2c::testing::ScriptedTransport;
  using Operation = Transport::Operation;

  constexpr uint8_t kAddress = 0x38;
  constexpr std::array<uint8_t, 5> packed_measurement{0xAB, 0xCD, 0xE1, 0x23, 0x45};
  constexpr auto raw_measurement = RawMeasurement::from_data(packed_measurement);
  static_assert(raw_measurement.relative_humidity() == 0xA'BC'DE);
  static_assert(raw_measurement.temperature() == 0x1'23'45);

  void require(bool condition, std::source_location location = std::source_location::current())
  {
    if (!condition) {
      std::fprintf(
          stderr,
          "%s:%u: AHT20 blocking reader check failed\n",
          location.file_name(),
          location.line()
      );
      std::abort();
    }
  }
}  // namespace

int main()
{
  const auto short_timeout = MeasureTimeout::create(80ms - 1ns);
  require(!short_timeout && short_timeout.error() == ErrorCode::invalid_measure_timeout);
  const auto timeout = MeasureTimeout::create(80ms);
  require(timeout && timeout->duration() == 80ms);

  const auto zero_poll_period = PollPeriod::create(0ms);
  require(!zero_poll_period && zero_poll_period.error() == ErrorCode::invalid_poll_period);
  const auto negative_poll_period = PollPeriod::create(-1ms);
  require(!negative_poll_period && negative_poll_period.error() == ErrorCode::invalid_poll_period);
  const auto poll_period = PollPeriod::create(5ms);
  require(poll_period && poll_period->duration() == 5ms);
  const auto missing_bus = BlockingReader::create(nullptr, *timeout, *poll_period);
  require(!missing_bus && missing_bus.error() == ErrorCode::null_bus);

  auto bus = std::make_shared<Transport>();
  auto reader = BlockingReader::create(bus, *timeout, *poll_period);
  require(reader.has_value());

  bus->expect(Operation::write, kAddress, {0xBA}, {});
  bus->expect(Operation::transfer, kAddress, {0x71}, {0x08});
  bus->expect(Operation::write, kAddress, {0xAC, 0x33, 0x00}, {});
  bus->expect(Operation::read, kAddress, {}, {0x88, 0, 0, 0, 0, 0, 0});
  const auto timed_out = reader->read_raw();
  require(!timed_out && timed_out.error() == ErrorCode::measurement_timed_out);

  bus->expect(Operation::write, kAddress, {0xAC, 0x33, 0x00}, {});
  bus->expect(Operation::read, kAddress, {}, {0x08, 0x80, 0, 0x04, 0, 0, 0x2A});
  const auto measurement = reader->read();
  require(measurement && measurement->temperature_celsius == 0.0);
  require(measurement->relative_humidity_fraction == 0.5);
}
