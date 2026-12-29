Driver design and API
=====================

The C++23 drivers are header-only. Use ``find_package(sensors REQUIRED)``
and link the corresponding target when consuming them from another ROS
package. The targets propagate their public dependencies.

.. list-table::
   :header-rows: 1
   :widths: 36 39 25

   * - CMake target
     - Primary header
     - Purpose
   * - ``sensors::sensors_aht20``
     - ``sensors/aht20/driver.hpp``
     - Air temperature and humidity
   * - ``sensors::sensors_bno055``
     - ``sensors/bno055/driver.hpp``
     - Bosch vendor API adapter
   * - ``sensors::sensors_ld``
     - ``sensors/ld/driver.hpp``
     - Keller pressure and temperature
   * - ``sensors::sensors_checksum``
     - ``checksum/cr8.hpp``
     - CRC-8 used by the AHT20

Each driver accepts a shared ``i2c::Transport``. Vehicle nodes obtain an
``I2cBus`` for the selected device. Tests supply a scripted transport so they
can assert the bus operations and inject failures. The AHT20 and Keller drivers
also accept a steady-clock function so tests can move time forward directly.
See the generated C++ API on the package landing page for class and method
signatures.

AHT20 and Keller LD lifecycle
-----------------------------

#. Call ``sensors::aht20::Driver::create()`` or
   ``sensors::ld::Driver::create()``. Each validates its inputs and starts in
   recovery. The AHT20 resets the sensor, initializes it, and checks the
   calibration flag. The Keller LD loads registers ``0x12`` through ``0x16``
   and decodes calibration metadata and the pressure range.
#. Advance setup with ``sensors::aht20::Driver::recover_step()`` or
   ``sensors::ld::Driver::recover_step()`` until it reports ``recovered``. A
   failed setup attempt restarts after a one-second backoff. The Keller LD
   exposes ``sensors::ld::Driver::next_action_time()`` so callers can wait
   until a register or measurement response is due.
#. Once ready, call ``sensors::aht20::Driver::trigger_measurement()`` or
   ``sensors::ld::Driver::trigger_measurement()`` to start one conversion.
   The driver rejects a second trigger while that conversion is active.
#. Call ``sensors::aht20::Driver::try_read()`` or
   ``sensors::ld::Driver::try_read()`` for converted values. Call
   ``sensors::aht20::Driver::try_read_raw()`` or
   ``sensors::ld::Driver::try_read_raw()`` for sensor counts. These methods return
   ``std::expected<std::optional<T>, std::error_code>``. An empty optional
   means the conversion is pending, a value is a completed measurement, and
   an error ends the attempt.
#. Five consecutive measurement failures restart recovery. A successful
   measurement clears the failure count.

The AHT20 waits at least 80 ms before reading. It checks the busy bit and
validates the CRC before decoding humidity and temperature. The Keller LD
waits 8 ms, then checks the busy and memory-error status bits. A busy response
at that point is a timeout. The ROS nodes use wall timers to advance these
sequences without sleeping in a measurement callback. Their timers share the
default mutually exclusive callback group.

The ``sensors/aht20/blocking_reader.hpp`` and
``sensors/ld/blocking_reader.hpp`` adapters provide synchronous reads for
callers that can wait on the calling thread. They drive the same state
machines and return errors through ``std::expected``.

BNO055 lifecycle
----------------

The BNO055 driver wraps a blocking C library. Creation connects its bus and
delay callbacks, initializes the sensor, sets normal power mode and the gyro
unit selector to radians per second, then selects the requested operation
mode. The vendor library stores a global active device pointer, so the driver
allows one live instance per process. Keep the instance alive throughout
vendor calls and serialize those calls. The alternate I²C address changes
which device a process uses. It does not allow two active instances in the
same process.

Once construction succeeds, use the vendor read functions for acquisition.
The ROS component polls them from one timer. It logs a failed read and waits
for the next scheduled poll. Initialization failure prevents component load.
