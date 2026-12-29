Testing with and without hardware
=================================

Scripted driver tests
---------------------

``ScriptedTransport`` replays a FIFO queue of operations on one thread. Each
expectation specifies the operation, address, transmitted bytes, expected
read length, and optional error. The reply vector sets the expected length
even for an injected failure. On success the transport copies that vector
into the caller's receive buffer. On failure it returns the scripted error.
Unexpected calls, mismatches, and unsatisfied expectations at destruction
abort the test. For a queued mismatch it prints the source location where
the next expectation was created.

This example exercises a combined transaction without opening a device.
Sensor driver tests use the same interface to validate register traffic.

.. code-block:: cpp

   #include <array>
   #include <cstdint>

   #include "i2c/testing/scripted_transport.hpp"

   int main()
   {
     using i2c::testing::ScriptedTransport;
     constexpr uint8_t device_address = 0x28;
     ScriptedTransport transport;
     transport.expect(ScriptedTransport::Operation::transfer, device_address, {0x00}, {0xA0});

     const std::array<uint8_t, 1> register_request{0x00};
     std::array<uint8_t, 1> reply{};
     const auto result = transport.transfer(device_address, register_request, reply);
     return result && reply.front() == 0xA0 ? 0 : 1;
   }

Run the downstream scripted I²C tests from the workspace root in Jazzy.

#. Build the sensor package and dependencies with tests enabled.

   .. code-block:: bash

      colcon build --packages-up-to sensors --symlink-install \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3 -DBUILD_TESTING=ON

#. Run the sensor driver checks and confirm that CTest reports four passing
   tests.

   .. code-block:: bash

      ctest --test-dir build/sensors --output-on-failure \
        -R '^(aht20_driver|aht20_blocking_reader|bno055_driver|ld_driver)$'

The documentation review verified the generated guide, the example program
above, and the four sensor driver tests. The standalone hardware check was
outside this verification.

Standalone hardware check
-------------------------

With ``BUILD_TESTING=ON``, the ``i2c`` package builds ``test_i2c_bus``. It is
a standalone hardware executable, so ``colcon test --packages-select i2c``
runs registered lint checks rather than this executable. The hardware check
opens ``/dev/i2c-1`` and sends the bytes ``0xB0 0xA0`` to address ``0x28``.
It tests whether the selected adapter and device accept that write. It does
not inspect the device identity or any response data.

Use the workspace root in Jazzy. The device must be connected, and the write
must be appropriate for its current state.

#. Build the I²C package with testing enabled.

   .. code-block:: bash

      colcon build --packages-select i2c \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3 -DBUILD_TESTING=ON

#. Run the hardware executable. Success is a zero exit status. On failure,
   the program prints whether opening the bus or writing to the device failed.

   .. code-block:: bash

      ./build/i2c/test_i2c_bus
