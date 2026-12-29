Launching and inspecting the vehicle
====================================

Workspace preparation
---------------------

Use a Jazzy shell in the ``ros-jazzy`` Distrobox on the development host or
the system Jazzy installation on the vehicle. For a fresh checkout, import
the external sources listed in ``dependencies.repos`` and install their
system dependencies before building.

#. In the workspace root, source ROS and build the workspace.

   .. code-block:: bash

      source /opt/ros/jazzy/setup.bash
      colcon build --symlink-install --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3

#. Source the overlay and confirm that ROS resolves the ``bringup`` package
   to the install tree for this workspace.

   .. code-block:: bash

      source install/setup.bash
      ros2 pkg prefix --share bringup

Build the whole workspace for the vehicle launch. The launch also loads
``camera_ros`` and ``control``, which the current ``bringup`` manifest does
not declare as execution dependencies. A build selected only by the
dependency graph of ``bringup`` may omit them.

Full hardware launch
--------------------

On the configured vehicle, ``hardware.launch.py`` starts the root-namespace
``/rov_container`` using the ``rclcpp_components`` executable
``component_container``. It includes all seven hardware component launches.
Each include uses ``LoadComposableNodes`` to load its plugin into the same
process. The top-level launch has a fixed container name. The ``container``
argument defaults to ``rov_container`` on each individual component launch.

.. code-block:: bash

   source install/setup.bash
   ros2 launch bringup hardware.launch.py

.. list-table:: Hardware includes
   :header-rows: 1
   :widths: 25 32 22 21

   * - Launch file
     - Component
     - Node name
     - Parameter file
   * - ``imu.launch.py``
     - ``sensors::ImuNode``
     - ``imu_node``
     - ``imu.yaml``
   * - ``temp_humid.launch.py``
     - ``sensors::TempHumidSensorNode``
     - ``temp_humid_sensor_node``
     - ``temp_humid.yaml``
   * - ``depth.launch.py``
     - ``sensors::DepthSensorNode``
     - ``depth_node``
     - ``depth.yaml``
   * - ``webrtc.launch.py``
     - ``comms::WebRtcNode``
     - ``webrtc_node``
     - ``webrtc.yaml``
   * - ``arm.launch.py``
     - ``arm::EndEffectorNode``
     - ``end_effector_node``
     - ``arm.yaml``
   * - ``camera.launch.py``
     - ``camera::CameraNode``
     - ``camera_node``
     - ``camera.yaml``
   * - ``motor_controller.launch.py``
     - ``control::MotorControllerNode``
     - ``motor_controller_node``
     - ``motor_controller.yaml``

Individual components and simulation
------------------------------------

Use two shells with the workspace overlay sourced when you want to inspect
WebRTC on its own. Sensor and motor telemetry appear only when publishers
supply their topics.

#. In the first shell, start the empty ``/rov_container``.

   .. code-block:: bash

      ros2 launch bringup container.launch.py

#. In the second shell, load WebRTC and wait for the launch log to report
   that ``/webrtc_node`` loaded into the container.

   .. code-block:: bash

      ros2 launch bringup webrtc.launch.py container:=rov_container

Use the ``container`` argument with another already running component
container if needed. Avoid loading the same component twice under the same
node name. ``launch/sim/sim.launch.py`` is currently an empty placeholder.
The package provides no simulator launch or simulated sensor graph.

Deployment and configuration updates
------------------------------------

The repository's ``scripts/setup.sh`` provisions the Pi through
``scripts/setup_pi.sh`` and then calls ``scripts/deploy.sh``. Provisioning
changes system configuration and reboots the Pi. ``deploy.sh`` syncs the
source workspace and runs a symlink-install build on the target.
``scripts/update_config.sh`` syncs only ``src/bringup/config/``. It neither
builds the workspace nor restarts running nodes. Both sync scripts use
``rsync --delete`` within their destination scope. Their targets are set
separately in the scripts, so confirm the target host and workspace before
running either script.

Inspection and troubleshooting
------------------------------

Run these checks from a shell with the workspace overlay sourced.

#. Inspect launch arguments without starting any component. The individual
   component launch should show ``container`` with a default of
   ``rov_container``.

   .. code-block:: bash

      ros2 launch bringup hardware.launch.py --show-args
      ros2 launch bringup depth.launch.py --show-args

#. If the vehicle or a development container is already running, inspect the
   actual components and topics. Dump the depth parameters if that node is
   running and compare them with :doc:`hardware_configuration`.

   .. code-block:: bash

      ros2 component list
      ros2 node list
      ros2 topic list -t
      ros2 param dump /depth_node

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Symptom
     - What to check
   * - A launch file, package, or plugin cannot be found.
     - Build the full workspace and source ``install/setup.bash`` in the
       current shell. Use ``ros2 pkg prefix --share bringup`` to identify the
       selected overlay and ``ros2 component types`` to list plugin types.
   * - An individual launch waits for a service.
     - Check that the container has started and that ``container`` matches
       its name and namespace. Use ``ros2 component list`` to see which
       containers respond.
   * - The container starts but one of the hardware nodes is absent.
     - Read the component-load logs and check the bus device, camera
       availability, or node-specific initialization error. A container with
       one or more loaded components can still be missing others.
   * - A YAML change is ignored.
     - Confirm the installed copy, the node name and namespace in the file,
       and the value reported by ``ros2 param dump``. Restart the component
       after changing startup configuration.
   * - The browser connects but a reading is absent.
     - Confirm that a ROS publisher produces the topic configured on
       ``webrtc_node``. Check the publisher and subscriber topic names in
       :doc:`hardware_configuration`.

The documentation review verified the guide build, installed launch files
with ``--show-args``, and parsing of the hardware YAML. It did not start the
vehicle or verify its live ROS graph.
