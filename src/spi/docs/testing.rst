Verify an SPI driver
====================

Replay a transfer without hardware
----------------------------------

``ScriptedTransport`` replays one queue of configuration and transfer
expectations on a single thread. It checks configuration values, the
transmitted bytes, and the receive buffer length. On a successful transfer
it copies the expected reply into the receive buffer. An injected error
still requires the expected receive length and leaves that buffer unchanged.
An unexpected, mismatched, or unconsumed operation aborts the test.

The following C++23 example configures the fake transport and checks a
two-byte response. Build it in a target linked against ``spi::spi``. It
returns zero when the calls match the script and the reply is correct.

.. code-block:: cpp

   #include <array>
   #include <cstdint>

   #include "spi/testing/scripted_transport.hpp"

   int main()
   {
     spi::testing::ScriptedTransport transport;
     transport.expect_configuration(0, 8, 100'000);
     transport.expect_transfer({0x12, 0x34}, {0xAB, 0xCD});

     if (!transport.configure(0, 8, 100'000))
       return 1;

     const std::array<uint8_t, 2> command{0x12, 0x34};
     std::array<uint8_t, 2> reply{};
     const auto result = transport.transfer(reply, command);
     return result && reply == std::array<uint8_t, 2>{0xAB, 0xCD} ? 0 : 1;
   }

Run the motor controller's scripted SPI check from the workspace root in
Jazzy. It exercises the transport through the controller's frame encoder and
interlock, without opening a physical SPI device.

#. Build the controller and dependencies with testing enabled.

   .. code-block:: bash

      colcon build --packages-up-to control --symlink-install \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3 -DBUILD_TESTING=ON

#. Run the interlock test and confirm that CTest reports one passing test.

   .. code-block:: bash

      ctest --test-dir build/control --output-on-failure -R '^motor_controller_interlock$'

Standalone hardware check
-------------------------

``test_spi_bus`` opens ``/dev/spidev0.0`` and transmits ``0xB0 0xA0`` while
reading two bytes. It uses the device's current SPI settings. It checks for
an open or ioctl failure and does not compare the received bytes. The program
is a standalone executable built with ``BUILD_TESTING=ON``. It is outside
the tests registered with CTest.

Use the workspace root in a sourced Jazzy shell. Run the executable only
with a known peripheral connected and when that transfer is appropriate
for the peripheral's state.

#. Build the SPI package with testing enabled.

   .. code-block:: bash

      colcon build --packages-select spi \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3 -DBUILD_TESTING=ON

#. Run the hardware executable and check its exit status. It returns zero
   if both the open and the transfer succeed. On failure it prints a system
   or wrapper error.

   .. code-block:: bash

      ./build/spi/test_spi_bus

The documentation review verified the generated guide, the scripted example,
and the downstream motor controller interlock test. The standalone hardware
check was outside this verification.
