Configure and inspect the arm component
=======================================

Configure the installed arm
---------------------------

Start with the actual actuator and joint-feedback interface for the arm.
The example geometry shipped with BOB is for development. Replace it before
operating a powered arm.

#. Edit ``src/bringup/config/hardware/arm.yaml``. Set the joint names in
   base-to-tip order, then set their axes, pivot offsets, limits, and the tool
   offset. Check the array lengths and frame conventions in :doc:`reference`.
#. Match that joint order in ``leader_arm.joints`` in
   ``src/topside/config/input.yaml``. Set the USB device name, axis indices,
   calibrated angle endpoints in degrees, and engage button for the leader
   device. The browser converts its mapped angles to radians.
#. To accept WebRTC arm inputs, set ``arm_enabled: true`` in both topside
   ``input.yaml`` and ``src/bringup/config/hardware/webrtc.yaml``. The WebRTC
   ``arm_maximum_speed_metres_per_second`` parameter scales normalized gamepad
   inputs into m/s. The checked-in gamepad uses Y as the arm modifier, and
   the checked-in leader configuration uses button index 0 to engage.
#. Source the rebuilt workspace or the updated symlink install and restart
   the relevant nodes. Reconnect the browser so it reads the new input YAML.
   Check the effective geometry with ``ros2 param dump /end_effector_node``.

The gamepad's vehicle throttle multiplier applies to the vehicle axes only.
The current WebRTC-to-arm path forwards neither gamepad gripper rate nor
leader gripper position.

Inspect the component without actuator hardware
-----------------------------------------------

Run these steps in a Jazzy workspace with ``bringup`` built and the overlay
sourced. Use an isolated ROS domain with no connected actuator driver or
other controller. The empty container and arm component can be inspected
without starting the full vehicle launch.

#. In the workspace root, build the arm package and its dependencies, then
   source the overlay.

   .. code-block:: bash

      colcon build --packages-up-to arm --symlink-install \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3
      source install/setup.bash

#. In the first shell, start the empty component container.

   .. code-block:: bash

      ros2 launch bringup container.launch.py

#. In a second shell with the same ROS domain and overlay, load only the
   arm component. Confirm the launch log reports ``/end_effector_node`` as
   loaded into ``/rov_container``.

   .. code-block:: bash

      ros2 launch bringup arm.launch.py container:=rov_container

#. In another sourced shell, inspect the node and its interfaces. Confirm
   the command topic has a publisher. Until feedback or a valid motion
   command is supplied, the component does not publish command samples.

   .. code-block:: bash

      ros2 component list
      ros2 param dump /end_effector_node
      ros2 topic info /arm/joint_command --verbose

The documentation review built the guide, checked the Jazzy package build,
and exercised the component with synthetic targets and feedback in an
isolated ROS domain. It did not operate an actuator or test physical motion.
