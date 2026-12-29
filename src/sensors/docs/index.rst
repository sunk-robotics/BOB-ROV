Sensor package guide
====================

The ``sensors`` package reads the three I²C devices on the ROV and publishes
standard ``sensor_msgs`` messages. The ``bringup`` package loads the sensor
components into ``rov_container`` and provides the vehicle configuration.

.. list-table::
   :header-rows: 1
   :widths: 20 16 27 37

   * - Device
     - I²C address
     - Component
     - Hardware topics
   * - Bosch BNO055
     - ``0x28`` or ``0x29``
     - ``sensors::ImuNode``
     - ``/imu/imu``, ``/imu/mag``
   * - Aosong AHT20
     - ``0x38``
     - ``sensors::TempHumidSensorNode``
     - ``/temphumid/temp``, ``/temphumid/humid``
   * - Keller LD
     - ``0x40``
     - ``sensors::DepthSensorNode``
     - ``/pressure/pressure``, ``/pressure/temp``

These topic names assume the root namespace and the checked-in hardware
configuration. Pressure and environmental readings feed the WebRTC telemetry
node through its topic parameters. The Keller LD component publishes pressure
and temperature. A consumer that needs depth in metres must supply its own
pressure reference and fluid density.

Open the `C++ API reference <generated/doxygen/html/index.html>`_.

.. toctree::
   :maxdepth: 2

   operations
   nodes
   drivers
   Package license <standards>
