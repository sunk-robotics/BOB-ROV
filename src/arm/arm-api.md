# arm C++ API reference

The `arm` package converts operator targets into commands for a serial chain
of revolute joints. A leader arm supplies absolute joint positions. A gamepad
supplies linear tool velocity in the arm base frame.

## Operator commands

@ref arm::EndEffectorNode "EndEffectorNode" is the ROS 2 component that handles
both modes. It bounds joint position targets to the configured angle limits.
For tool velocity targets it uses fresh joint feedback to compute joint
velocities. It publishes the result on `/arm/joint_command`.

## Kinematics and velocity solver

- @ref arm::RevoluteJoint "RevoluteJoint" describes a joint's origin, rotation
  axis, and angle limits.
- @ref arm::KinematicChain "KinematicChain" validates the chain geometry and
  computes the tool position and translational Jacobian.
- @ref arm::KinematicChain::Pose "KinematicChain::Pose" holds the position and
  Jacobian in the arm base frame.
- @ref arm::solve_joint_velocities "solve_joint_velocities" uses damped least
  squares to convert linear tool velocity into joint velocities. It blocks
  outward motion at joint limits and scales the result to the joint speed cap.

## Integration guides

- <a href="../../../operations.html">Configure and check the arm controller</a>
- <a href="../../../reference.html">ROS topics and startup parameters</a>
- <a href="../../../kinematics.html">Command modes, kinematics, and timeouts</a>

<a href="../../../index.html">Back to the package guide</a>
