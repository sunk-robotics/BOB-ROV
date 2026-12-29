SPI package guide
=================

The ``spi`` package is a header-only C++23 library for synchronous Linux
``spidev`` transactions. The motor controller uses it to exchange commands
and telemetry with the STM32F405. The ``control`` package owns the frame
format, CRC, and throttle interlock. The ``spi`` package provides the
transport beneath that protocol.

.. list-table:: Public headers
   :header-rows: 1
   :widths: 37 63

   * - Header
     - Role
   * - ``spi/spi_bus.hpp``
     - ``SpiBus`` opens a Linux SPI device and serializes transfers across
       chip selects on the same bus within a process.
   * - ``spi/transport.hpp``
     - ``spi::Transport`` lets a driver configure the link and exchange
       bytes independently of the Linux file descriptor.
   * - ``spi/spi_err.hpp``
     - ``SpiErrorCode`` identifies wrapper errors such as an invalid bus or
       unequal transmit and receive lengths.
   * - ``spi/testing/scripted_transport.hpp``
     - ``spi::testing::ScriptedTransport`` checks a queue of expected
       configuration and transfer calls without opening a device.

Open the `C++ API reference <generated/doxygen/html/index.html>`_.

.. toctree::
   :maxdepth: 2

   usage
   testing
   transactions
   Package license <standards>
