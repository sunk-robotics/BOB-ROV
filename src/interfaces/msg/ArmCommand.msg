# Operator target in the arm base frame. The receiver measures age from receipt time.
uint8 STOP=0
uint8 TOOL_VELOCITY=1
uint8 JOINT_POSITIONS=2

# Selects the active payload. STOP has no payload.
uint8 mode
# TOOL_VELOCITY only. Linear velocity in m/s with x forward, y left, and z up.
geometry_msgs/Vector3 tool_velocity
# JOINT_POSITIONS only. One finite absolute angle in radians per configured joint, base to tip.
float64[] joint_positions
