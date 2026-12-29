# ROS time when the throttle values were generated. Use the same ROS clock as the receiver.
builtin_interfaces/Time stamp

# Desired throttle in controller channel order. Values are finite in [-1, 1], with 0 for stop.
float32[8] throttle
