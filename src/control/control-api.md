# control C++ API reference

The `control` package bridges ROS motor commands to the STM32F405 motor
controller over SPI. The ROS component handles command receipt and telemetry
publication. The controller applies the host-side interlock, and the driver
handles the SPI frame format.

## Motor control

- @ref control::MotorControllerNode "MotorControllerNode" is the ROS component
  that receives throttle and rearm requests and publishes motor telemetry.
- @ref control::MotorController "MotorController" manages command freshness,
  throttle limits, and rearm state. Each exchange advances the interlock and
  transfers one SPI frame.
- @ref MotorControllerDriver "MotorControllerDriver" encodes throttle, rearm,
  and limits commands and decodes telemetry from the SPI response.

## Throttle and telemetry

- @ref Throttle "Throttle" represents one validated, normalized throttle value.
  @ref MotorThrottles "MotorThrottles" contains eight values in controller channel order.
- @ref control::ThrottleLimits "ThrottleLimits" holds the validated current limit,
  per-thruster caps, and rise time sent to the firmware.
- @ref MotorTelemetry "MotorTelemetry" contains status flags, a sequence number,
  mechanical RPM readings, and raw ADC codes.
- @ref control::AdcReference "AdcReference" and
  @ref control::LinearCurrentSensor "LinearCurrentSensor" convert ADC readings
  into voltage and current measurements.

## Integration guides

- <a href="../../../ros_interface.html">ROS topics, parameters, and services</a>
- <a href="../../../interlock.html">Throttle interlock and recovery</a>
- <a href="../../../spi_protocol.html">STM32 SPI protocol</a>

<a href="../../../index.html">Back to the package guide</a>
