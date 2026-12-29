#include <cstdio>
#include <cstdlib>
#include <memory>
#include <source_location>
#include <system_error>

#include "i2c/testing/scripted_transport.hpp"
#include "sensors/bno055/driver.hpp"

namespace
{
  using Driver = sensors::bno055::Driver;
  using ErrorCode = sensors::bno055::ErrorCode;
  using Transport = i2c::testing::ScriptedTransport;
  using Operation = Transport::Operation;

  constexpr uint8_t kPrimaryAddress = 0x28;
  constexpr uint8_t kAlternateAddress = 0x29;

  void require(bool condition, std::source_location location = std::source_location::current())
  {
    if (!condition) {
      std::fprintf(
          stderr,
          "%s:%u: BNO055 driver check failed\n",
          location.file_name(),
          location.line()
      );
      std::abort();
    }
  }

  void expect_identification(Transport& bus, uint8_t address)
  {
    bus.expect(Operation::write, address, {0x07, 0}, {});
    bus.expect(Operation::transfer, address, {0x00}, {0xA0});
    bus.expect(Operation::transfer, address, {0x01}, {0xFB});
    bus.expect(Operation::transfer, address, {0x02}, {0x32});
    bus.expect(Operation::transfer, address, {0x03}, {0x0F});
    bus.expect(Operation::transfer, address, {0x06}, {0x15});
    bus.expect(Operation::transfer, address, {0x04}, {0x11, 0x03});
    bus.expect(Operation::transfer, address, {0x07}, {0});
  }

  void expect_normal_power(Transport& bus, uint8_t address)
  {
    bus.expect(Operation::transfer, address, {0x3D}, {0});
    bus.expect(Operation::transfer, address, {0x3E}, {1});
    bus.expect(Operation::write, address, {0x3E, 0}, {});
  }
}  // namespace

int main()
{
  const auto missing_bus = Driver::create(nullptr);
  require(!missing_bus && missing_bus.error() == ErrorCode::null_bus);

  auto bus = std::make_shared<Transport>();
  const auto transfer_error = std::make_error_code(std::errc::io_error);
  expect_identification(*bus, kPrimaryAddress);
  expect_normal_power(*bus, kPrimaryAddress);
  bus->expect(Operation::transfer, kPrimaryAddress, {0x3D}, {0});
  bus->expect(Operation::transfer, kPrimaryAddress, {0x3B}, {0}, transfer_error);
  const auto failed_configuration = Driver::create(bus);
  require(!failed_configuration && failed_configuration.error() == ErrorCode::set_gyro_unit_failed);

  // A failed setup must release the singleton so the driver can be retried.
  expect_identification(*bus, kAlternateAddress);
  expect_normal_power(*bus, kAlternateAddress);
  bus->expect(Operation::transfer, kAlternateAddress, {0x3D}, {0});
  bus->expect(Operation::transfer, kAlternateAddress, {0x3B}, {0x80});
  bus->expect(Operation::write, kAlternateAddress, {0x3B, 0x82}, {});
  bus->expect(Operation::transfer, kAlternateAddress, {0x3D}, {0});
  bus->expect(Operation::transfer, kAlternateAddress, {0x3D}, {0});
  bus->expect(Operation::write, kAlternateAddress, {0x3D, 0x03}, {});
  auto driver = Driver::create(
      bus,
      {.i2c_address = sensors::bno055::I2cAddress::alternate,
       .operation_mode = sensors::bno055::OperationMode::gyroscope_only}
  );
  require(driver.has_value());

  const auto duplicate_driver = Driver::create(bus);
  require(!duplicate_driver && duplicate_driver.error() == ErrorCode::another_instance_exists);

  bno055_gyro_t sample{};
  bus->expect(Operation::transfer, kAlternateAddress, {0x14}, {0x34, 0x12, 0xFE, 0xFF, 0, 0});
  require(bno055_read_gyro_xyz(&sample) == BNO055_SUCCESS);
  require(sample.x == 0x12'34 && sample.y == -2 && sample.z == 0);
  bus->expect(Operation::transfer, kAlternateAddress, {0x14}, {0, 0, 0, 0, 0, 0}, transfer_error);
  require(bno055_read_gyro_xyz(&sample) == BNO055_ERROR);

  driver->reset();
  expect_identification(*bus, kPrimaryAddress);
  bus->expect(Operation::transfer, kPrimaryAddress, {0x3D}, {0}, transfer_error);
  const auto new_driver = Driver::create(bus);
  require(!new_driver && new_driver.error() == ErrorCode::set_power_mode_failed);
}
