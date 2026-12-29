ROS interface and parameter reference
=====================================

The node name is ``end_effector_node``. The topics below assume the root
namespace used by the hardware launch. All four endpoints use queue depth
one. The topic names are fixed relative names and can be remapped through ROS.

.. list-table::
   :header-rows: 1
   :widths: 24 25 14 37

   * - Topic
     - Message type
     - Direction
     - Contract
   * - ``/arm/operator_command``
     - ``interfaces/msg/ArmCommand``
     - Input
     - WebRTC arm mode and target. ``STOP`` clears the target.
       ``TOOL_VELOCITY`` takes a finite x/y/z vector in m/s.
       ``JOINT_POSITIONS`` takes absolute angles in radians, one finite
       angle per configured joint in base-to-tip order.
   * - ``/arm/end_effector_velocity``
     - ``geometry_msgs/msg/TwistStamped``
     - Input
     - Direct ROS input for tool velocity. The node uses ``twist.linear`` in
       m/s in the arm base frame. It does not transform the vector based
       on ``header.frame_id`` or use ``twist.angular``.
   * - ``/arm/joint_states``
     - ``sensor_msgs/msg/JointState``
     - Input
     - Measured joint positions in radians. The node matches them by name,
       so feedback can use a different order than ``joint_names``. A sample
       missing a configured joint or its finite position does not replace
       the last valid feedback.
   * - ``/arm/joint_command``
     - ``sensor_msgs/msg/JointState``
     - Output
     - Configured joint names in base-to-tip order, with either ``position``
       in radians or ``velocity`` in rad/s. The unused command arrays are
       empty. The node sets ``header.stamp`` to current ROS time when it
       publishes and leaves ``header.frame_id`` empty.

The arm base frame uses x forward, y left, and z up, in keeping with
`REP 103 <https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst>`_.
Freshness is measured using a steady clock at receipt, independent of input
header timestamps. The arm operator topic and the direct Twist input share
one target. A later received command can replace a target from either input.

Startup parameters
------------------

All parameters below are read at construction. Restart the component after
changing them. The geometry arrays have no built-in defaults. The launch
loads an example chain from ``src/bringup/config/hardware/arm.yaml``.

.. list-table::
   :header-rows: 1
   :widths: 34 20 46

   * - Parameter
     - Node default
     - Meaning
   * - ``joint_names``
     - Required
     - Nonempty array of joint names in base-to-tip order. Use names that
       uniquely identify joints in feedback and actuator commands.
   * - ``joint_origins_metres``
     - Required
     - Flat array of x/y/z triples in metres. Each is the offset from the
       preceding joint frame to this joint's pivot. The first offset is
       measured from the arm base.
   * - ``joint_axes``
     - Required
     - Flat array of rotation-axis x/y/z triples in each joint's local frame
       at zero angle. The model normalizes each valid, nonzero axis.
   * - ``joint_minimum_radians``, ``joint_maximum_radians``
     - Required
     - One lower and upper angle per joint. Each lower value must be less
       than its upper value.
   * - ``tool_offset_metres``
     - Required
     - One finite x/y/z triple in metres from the last joint to the tool,
       expressed in the final joint frame.
   * - ``damping``
     - ``0.05``
     - Positive damping value for the inverse velocity solver.
   * - ``maximum_joint_speed_radians_per_second``
     - ``0.5``
     - Positive speed cap in rad/s. Applies to solved joint velocities.
   * - ``timeout_ms``
     - ``250``
     - Positive integer milliseconds. The component uses it for both
       command age and joint feedback age.
