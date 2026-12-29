I²C package guide
=================

The ``i2c`` package is a header-only C++23 library. The ROV's sensor drivers
use it to share a Linux I²C adapter in production and to replay expected
transactions during tests. It provides the bus layer beneath the device
drivers. Sensor initialization, register maps, recovery, and ROS topics
belong to the consuming packages.

.. list-table::
   :header-rows: 1
   :widths: 37 63

   * - Header
     - Role
   * - ``i2c/i2c_bus.hpp``
     - ``I2cBus`` owns a Linux ``/dev/i2c-*`` device and serializes access
       to it within a process.
   * - ``i2c/transport.hpp``
     - ``i2c::Transport`` defines read, write, and combined transactions
       independently of Linux file descriptors.
   * - ``i2c/testing/scripted_transport.hpp``
     - ``i2c::testing::ScriptedTransport`` checks a sequence of expected calls
       and supplies test replies or injected errors.

Open the `C++ API reference <generated/doxygen/html/index.html>`_.

.. toctree::
   :maxdepth: 2

   usage
   testing
   transactions
   Package license <standards>
