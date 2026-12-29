Kinematics and command handling
===============================

The component publishes at a nominal 100 Hz once it has seen valid feedback
or a valid motion target. Its published message depends on the target mode.

Position targets
----------------

The leader arm sends one absolute angle per joint. The component clamps each
angle independently to its configured range and publishes a position target.
Position mode does not use the Jacobian or require joint feedback. The
component's velocity solver cap does not set the speed of a downstream
position controller. How quickly a joint reaches its goal depends on that
controller.

Tool velocity targets
---------------------

``KinematicChain`` applies each joint's translation and rotation in order,
starting from the arm base. It then computes the tool position and a
three-row translational Jacobian from the current joint angles. The columns
give the tool's linear velocity per unit joint speed. The chain has no
separate fixed orientation parameter for each link transform.

The solver uses damped least squares to map a requested tool velocity
to joint velocities. Damping reduces large joint speeds near singularities,
where some requested tool directions may be unavailable. It locks joints
whose current angle is already at or beyond a configured limit and whose
computed velocity would push farther out, then solves again. If the fastest
joint exceeds the speed cap, the solver scales all joint velocities by the
same factor. The solver does not predict future limit crossings, command
tool orientation, or check for collisions.

Handoff and stopping
--------------------

Topside gives an engaged leader arm priority over the gamepad in the WebRTC
command frame. The browser switches back to gamepad tool velocity when the
leader is released and the gamepad's arm modifier is held. The component
itself does not arbitrate publishers. It accepts the stream sent by WebRTC
and the separate direct Twist input. Use one commanding publisher at a time.

An explicit stop, invalid motion payload, or expired target clears the
active target. Missing or stale feedback produces zero joint velocity in
tool velocity mode. The component publishes a velocity array filled with
zeros when stopping after it has begun publishing. Before it has valid
feedback or a valid target, it publishes nothing. This is a ROS command
contract. The actuator driver must implement the response to each command
kind and handle loss of the ROS publisher.
