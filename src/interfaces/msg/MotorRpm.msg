# ROS time when the host read the controller telemetry over SPI.
builtin_interfaces/Time stamp

# Mechanical speed in revolutions per minute, in controller channel order.
# NaN indicates an unavailable reading. A valid stopped reading is zero.
float32[8] rpm
