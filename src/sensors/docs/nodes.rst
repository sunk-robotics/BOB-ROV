Node reference
==============

All three nodes read their configuration at construction. Topic parameters
are relative names unless they start with ``/``. The publishers use a queue
depth of five. The AHT20 and Keller LD nodes give both messages in a pair the
same ROS timestamp, taken when the measurement was triggered, and the same
frame ID from ``link``. The BNO055 node stamps the IMU and magnetometer
messages separately when it publishes them.

The IMU topics use the ``sensor_msgs`` layout. Consumers normally expect
acceleration in m/s², angular velocity in rad/s, magnetic field in tesla, and
a unit quaternion under `REP 103 <https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst>`_.
See the IMU notes below for the fields that currently carry raw readings.

BNO055 IMU
----------

``sensors::ImuNode`` runs standalone as ``imu_node_exe``. With the default
sensor enables, it publishes ``sensor_msgs/msg/Imu`` on ``imu/imu`` and
``sensor_msgs/msg/MagneticField`` on ``imu/mag``. The first topic carries the
enabled orientation, acceleration, and angular velocity fields. The second
topic carries the magnetic field. An IMU read failure skips that IMU sample.
The magnetometer is read independently and can still publish on that tick.

.. list-table::
   :header-rows: 1
   :widths: 30 25 45

   * - Parameter
     - Node default
     - Meaning
   * - ``pub_rate_hz``
     - ``100``
     - Polling rate, integer from 1 to 400 Hz.
   * - ``i2c_bus``
     - ``1``
     - Linux I²C bus (0 or 1).
   * - ``use_alternate_i2c_addr``
     - ``false``
     - Selects ``0x29`` instead of ``0x28`` when true.
   * - ``enable_orientation``
     - ``false``
     - Enables the fused quaternion and selects NDOF mode. When disabled,
       the node selects a hardware mode from the enabled raw sensors and
       marks orientation unavailable with ``orientation_covariance[0] = -1``.
   * - ``enable_accel``, ``enable_gyro``, ``enable_mag``
     - ``true`` for each
     - Controls which sensor readings are fetched. The IMU topic publishes
       samples when at least one of orientation, acceleration, or gyro is enabled.
   * - ``imu_data_topic``, ``mag_data_topic``
     - ``imu/imu``, ``imu/mag``
     - IMU and magnetic-field output topics.
   * - ``accel_variance``, ``gyro_variance``, ``mag_variance``
     - Approx. ``2.164e-4``, ``3.046e-6``, ``9e-14``
     - Nonnegative values copied to the corresponding covariance diagonals.
       The acceleration and gyro defaults are calculated at 100 Hz and stay
       fixed if you change the polling rate. There is no orientation variance
       parameter.
   * - ``link``
     - ``imu/imu``
     - Declared as a parameter. Both published frame IDs currently use
       the hard-coded value ``imu_link``.

.. note::

   The checked-in IMU YAML is scoped to ``/sensors/imu_node``, while the hardware
   launch loads ``/imu_node``. Use a YAML node key that matches the actual
   namespace when overriding the defaults. The current node copies raw vendor
   acceleration, gyro, and quaternion values into the ROS message without
   applying their scale factors. It multiplies raw magnetometer values by
   ``1e-6`` without first converting the counts to microtesla. Account for
   this limitation before relying on these fields as SI-scaled measurements.

AHT20 temperature and humidity
------------------------------

``sensors::TempHumidSensorNode`` runs standalone as ``temp_humid_exe`` with
node name ``temp_humid_node``. Hardware bring-up names it
``temp_humid_sensor_node`` to match its YAML file. The node publishes air
temperature in degrees Celsius as ``sensor_msgs/msg/Temperature`` and
relative humidity as a fraction in ``sensor_msgs/msg/RelativeHumidity``.
For example, a humidity reading of ``0.5`` means 50% relative humidity.

.. list-table::
   :header-rows: 1
   :widths: 32 25 43

   * - Parameter
     - Node default
     - Meaning
   * - ``pub_rate_hz``
     - ``10``
     - Measurement trigger rate, integer from 1 to 10 Hz.
   * - ``i2c_bus``
     - ``1``
     - Linux I²C bus (0 or 1). The sensor address is fixed at ``0x38``.
   * - ``measurement_timeout_ms``
     - ``100``
     - Integer from 81 ms to the trigger period rounded down to whole
       milliseconds.
   * - ``measurement_poll_period_ms``
     - ``5``
     - Integer from 1 ms to the configured timeout minus 80 ms.
   * - ``temperature_topic``, ``humidity_topic``
     - ``temphumid/temp``, ``temphumid/humid``
     - Temperature and relative humidity output topics.
   * - ``link``
     - ``temp_humid_sensor_link``
     - Frame ID on both outputs.
   * - ``temp_variance``, ``humid_variance``
     - ``4 / 3``, ``0.0025 / 3``
     - Temperature variance in °C² and humidity variance in fraction squared.
       Both are nonnegative. Humidity variance is at most 1.

The timeout and polling constraints reserve 80 ms for sensor conversion plus
at least one polling interval. The node skips a trigger if the previous read
or recovery is still in progress.

Keller LD pressure and temperature
----------------------------------

``sensors::DepthSensorNode`` runs standalone as ``depth_node_exe``. It
publishes ``sensor_msgs/msg/FluidPressure`` in pascals and
``sensor_msgs/msg/Temperature`` in degrees Celsius. The driver converts the
raw pressure using the device's calibration range and returns bar. The ROS
node multiplies by 100,000 to obtain pascals. The device calibration specifies
the pressure reference, which can be vented gauge, sealed gauge, or absolute.

.. list-table::
   :header-rows: 1
   :widths: 30 28 42

   * - Parameter
     - Standalone default
     - Meaning
   * - ``pub_rate_hz``
     - ``100``
     - Measurement trigger rate, integer from 1 to 100 Hz.
   * - ``i2c_bus``
     - ``1``
     - Linux I²C bus (0 or 1). The driver uses address ``0x40``.
   * - ``pressure_topic``, ``temperature_topic``
     - ``depth/pressure``, ``depth/temp``
     - Hardware bring-up sets these to ``pressure/pressure`` and
       ``pressure/temp`` for the WebRTC subscriber.
   * - ``link``
     - ``depth_sensor_link``
     - Frame ID on both outputs.
   * - ``pressure_variance``, ``temp_variance``
     - ``0.0`` for both
     - Nonnegative configured variances in Pa² and °C². The node copies
       these values directly into the messages.

The node waits for calibration before publishing. Its 1 ms driver timer
advances calibration and reads completed conversions. The trigger timer skips
an opportunity if the driver is already working, so the measured topic rate
can be lower than ``pub_rate_hz``.
