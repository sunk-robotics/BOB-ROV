# i2c C++ API reference

The `i2c` package provides a header-only C++23 transport for the ROV's sensor
drivers. A driver can use the same interface with a Linux adapter on the
vehicle and a scripted transport in tests.

## Driver interface

@ref i2c::Transport "Transport" defines read, write, and combined write/read
operations. Combined operations support devices that require a repeated
start between sending a register address and reading data. Check each
`std::expected` result before using the received bytes.

## Hardware and test transports

- @ref I2cBus "I2cBus" opens and shares a Linux `/dev/i2c-*` adapter and
  serializes individual transactions within the process. Use
  @ref I2cBus::get_instance "get_instance()" to obtain a shared handle.
- @ref i2c::testing::ScriptedTransport "ScriptedTransport" checks the order and
  contents of driver calls and supplies scripted replies or errors without
  hardware. Use @ref i2c::testing::ScriptedTransport::expect "expect()"
  to describe each call.

## Integration guides

- <a href="../../../usage.html">Link and troubleshoot the transport</a>
- <a href="../../../transactions.html">Bus selection and transaction reference</a>
- <a href="../../../testing.html">Test drivers with or without hardware</a>

<a href="../../../index.html">Back to the package guide</a>
