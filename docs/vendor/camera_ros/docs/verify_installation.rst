Verify the installed camera package
===================================

After building the workspace, use this check to confirm that ROS can
find the intended package and its installed entry points without
starting a camera. Run the commands in Bash from the workspace root
inside the ``ros-jazzy`` Distrobox.

1. Source ROS and the workspace overlay.

   .. code-block:: bash

      source /opt/ros/jazzy/setup.bash
      source install/setup.bash

2. Find the package and list its registered entry points.

   .. code-block:: bash

      ros2 pkg prefix camera_ros
      ros2 pkg executables camera_ros
      ros2 component types camera_ros

   Check that the prefix is in the workspace's ``install`` directory,
   the executable is ``camera_node``, and the component type is
   ``camera::CameraNode``.

3. Inspect the installed package launch arguments.

   .. code-block:: bash

      ros2 launch camera_ros camera.launch.py --show-args

   Check that the output lists ``camera`` and ``format``.
   This checks launch discovery and argument declaration. Verifying
   image capture requires a separate hardware test.
