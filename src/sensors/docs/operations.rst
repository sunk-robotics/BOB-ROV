Bring-up and verification
=========================

Vehicle setup
-------------

Use a configured vehicle with the sensors connected. Use the Jazzy
environment on your development host to build and the vehicle's sourced
workspace to launch the nodes.

#. In a Jazzy shell at the workspace root, build and source the workspace.

   .. code-block:: bash

      colcon build --symlink-install --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3
      source install/setup.bash

#. On the vehicle, check that the selected ``/dev/i2c-*`` device is readable
   and writable by the account running ROS. The sensors select bus 1 by
   default and support buses 0 and 1. Set startup parameters in
   ``src/bringup/config/hardware/{imu,temp_humid,depth}.yaml``.
#. In the sourced vehicle workspace, launch the hardware components.
   Restart the affected node after changing startup parameters.

   .. code-block:: bash

      ros2 launch bringup hardware.launch.py

#. Confirm that the nodes loaded and samples arrive by following the
   inspection procedure below.

To run only an individual component during bench work, use its standalone
executable. The depth example uses the same parameters and topic names as the
hardware launch. Stop any instance already accessing that sensor on the same
bus before starting a standalone node.

.. code-block:: bash

   ros2 run sensors depth_node_exe --ros-args \
     --params-file src/bringup/config/hardware/depth.yaml

Inspection
----------

#. In a second sourced shell, use ``ros2 node list`` and ``ros2 topic list``
   to confirm the loaded nodes and resolved topics.
#. Check the effective pressure node parameters and wait for one sample
   from each sensor. Each ``echo --once`` exits after receiving a sample.

   .. code-block:: bash

      ros2 param dump /depth_node
      ros2 topic echo /imu/imu --once
      ros2 topic echo /temphumid/humid --once
      ros2 topic echo /pressure/pressure --once

#. Run ``ros2 topic hz /pressure/pressure`` to see the observed pressure rate.
   Compare it with the configured scheduling target. Press Ctrl+C to stop.

.. list-table::
   :header-rows: 1
   :widths: 35 65

   * - Symptom
     - What to check
   * - The component fails to load and logs a bus error.
     - Check ``i2c_bus``, the matching device path, and its permissions. For
       BNO055 initialization errors, also check ``use_alternate_i2c_addr`` against
       the hardware address selection.
   * - AHT20 or Keller topics exist without messages.
     - Check the node logs for initialization, calibration, and measurement
       errors. These nodes can advertise topics while their driver is recovering.
   * - A topic exists but changed names are ignored.
     - Compare the YAML node key and namespace with ``ros2 node list`` and use
       ``ros2 param dump`` to check the effective configuration. See
       :doc:`nodes` for the current IMU YAML namespace caveat.
   * - ROS samples appear but pressure or environmental telemetry is missing.
     - Match the sensor topics to ``pressure_topic``, ``exterior_temp_topic``,
       ``interior_temp_topic``, and ``relative_humidity_topic`` in the hardware
       WebRTC configuration.

Driver tests
------------

Run these checks at the workspace root in Jazzy. The tests use scripted I²C
transactions with no attached sensor.

#. Build the sensors package and dependencies with testing enabled.

   .. code-block:: bash

      colcon build --packages-up-to sensors --symlink-install \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3 -DBUILD_TESTING=ON

#. Run the driver checks and confirm that CTest reports four passing tests.

   .. code-block:: bash

      ctest --test-dir build/sensors --output-on-failure \
        -R '^(aht20_driver|aht20_blocking_reader|bno055_driver|ld_driver)$'

To include the registered lint checks, run ``colcon test --packages-select sensors``
and inspect ``colcon test-result --verbose``. The documentation review verified the
generated guide and the four scripted driver tests in Jazzy. Physical sensor
readings and publish rates were outside this verification.
