# spi C++ API reference

The `spi` package provides a header-only C++23 transport for synchronous SPI
transactions. The motor controller uses it to exchange bytes with the
STM32F405. The `control` package defines the contents of those frames.

## Configure and exchange bytes

@ref spi::Transport "Transport" defines the configuration and transfer
interface used by drivers. Configure the mode, word size, and clock rate
before transferring. Each transfer sends and receives the same number of
bytes. Check the `std::expected` result before reading the receive buffer.
See @ref SpiErrorCode "SpiErrorCode" for errors reported by the wrapper.

## Hardware and test transports

- @ref SpiBus "SpiBus" owns a Linux `spidev` handle. Use
  @ref SpiBus::get_instance "get_instance()" to open a bus and chip-select
  pair. Handles on the same bus serialize SPI messages within the process.
- @ref spi::testing::ScriptedTransport "ScriptedTransport" verifies the order
  and contents of configuration and transfer calls without hardware. Use
  @ref spi::testing::ScriptedTransport::expect_configuration "expect_configuration()"
  and @ref spi::testing::ScriptedTransport::expect_transfer "expect_transfer()"
  to set up a script.

## Integration guides

- <a href="../../../usage.html">Link and troubleshoot the transport</a>
- <a href="../../../transactions.html">Device selection and transfer reference</a>
- <a href="../../../testing.html">Test with a scripted transport or an SPI device</a>

<a href="../../../index.html">Back to the package guide</a>
