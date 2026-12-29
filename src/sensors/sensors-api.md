# sensors C++ API reference

The `sensors` package reads three I²C sensors and publishes their measurements
as ROS 2 messages. Each component handles polling and publication. Its
C++23 driver handles the device protocol through a shared I²C transport.

## Bosch BNO055 IMU

- @ref sensors::ImuNode "ImuNode" publishes orientation, angular velocity,
  linear acceleration, and magnetic field readings.
- @ref sensors::bno055::Driver "bno055::Driver" adapts the Bosch C library
  to the I²C transport. The vendor library uses one active device per process.

## Aosong AHT20 temperature and humidity

- @ref sensors::TempHumidSensorNode "TempHumidSensorNode" publishes interior
  air temperature and relative humidity.
- @ref sensors::aht20::Driver "aht20::Driver" handles initialization,
  recovery, conversion timing, and CRC validation.
- @ref sensors::aht20::BlockingReader "aht20::BlockingReader" runs the
  same measurement sequence for callers that can block.

## Keller LD pressure and temperature

- @ref sensors::DepthSensorNode "DepthSensorNode" publishes pressure and
  exterior temperature. A consumer can use the pressure to estimate depth
  given a reference pressure and fluid density.
- @ref sensors::ld::Driver "ld::Driver" loads calibration data and drives
  the measurement sequence.
- @ref sensors::ld::BlockingReader "ld::BlockingReader" provides a
  synchronous read for callers that can block.

## Integration guides

- <a href="../../../nodes.html">ROS topics, frames, and parameters</a>
- <a href="../../../drivers.html">Driver lifecycles and CMake targets</a>
- <a href="../../../operations.html">Run, troubleshoot, and test sensors</a>

<a href="../../../index.html">Back to the package guide</a>
