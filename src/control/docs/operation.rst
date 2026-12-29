Inspect the motor controller
============================

The hardware launch loads ``motor_controller_node`` with parameters from
``src/bringup/config/hardware/motor_controller.yaml``. The standalone
executable is ``motor_controller_node_exe`` in package ``control``. The SPI
transport needs read and write access to the configured ``/dev/spidev`` device.
Only one node should own the controller's SPI device during operation.

Inspect telemetry
-----------------

Use a shell with the Jazzy underlay sourced and an already running controller.
These commands only read configuration and telemetry.

#. From the workspace root, source the overlay and inspect the node's
   effective parameters.

   .. code-block:: bash

      source install/setup.bash
      ros2 param dump /motor_controller_node

#. Read one status and one RPM sample. Both messages should have a populated
   ``stamp`` on a successful SPI exchange. See :doc:`ros_interface` for the
   meaning of the status fields and unavailable readings.

   .. code-block:: bash

      ros2 topic echo /motor/status --once
      ros2 topic echo /motor/RPM --once

.. list-table:: Troubleshooting
   :header-rows: 1
   :widths: 34 66

   * - Symptom
     - What to check
   * - The node fails during startup.
     - Check the bus and chip select, the device path and permissions, and
       whether another node already owns the device.
   * - The node logs CRC, empty reply, or transfer errors.
     - Check the configured SPI device, signal connections, and whether the
       firmware on the board implements the layout in :doc:`spi_protocol`.
   * - Limits are rejected or unconfirmed.
     - Compare the host parameter values and ranges with the firmware build.
       Inspect transfer and dropped-frame reports if the acknowledgement is
       missing. The host holds neutral in both states.
   * - Limits are applied, but throttle has no effect.
     - Check the fault, rearm, and zero-throttle flags and whether the
       publisher is sending fresh, increasing ROS timestamps. A nonzero
       demand accepted before a fault or limit change is cleared.
   * - Current or RPM reads ``NaN``.
     - For current, inspect the ADC reference code, firmware build variant,
       and ROS calibration. For RPM, check whether that motor has a valid
       DShot telemetry reply.

Verify the interlock
--------------------

From the workspace root in a sourced Jazzy shell, run the checks with the
scripted SPI transport and test clock.

#. Build the package and its test executable.

   .. code-block:: bash

      colcon build --packages-up-to control --symlink-install \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3 -DBUILD_TESTING=ON

#. Run the interlock test and confirm that CTest reports one passing test.

   .. code-block:: bash

      ctest --test-dir build/control --output-on-failure -R '^motor_controller_interlock$'

The test covers frame encoding, command age, acknowledgement, transfer loss,
rearm, and firmware reset feedback. The companion firmware's ``tests/README.md``
describes its Linux register-model tests and optional linked-image checks.
The documentation review verified the generated guide and this ROS test in
Jazzy. The SPI layout was checked against the companion firmware source.
Physical SPI timing and motor behavior were outside this verification.
