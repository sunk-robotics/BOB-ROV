Build and configure topside
===========================

Build and inspect the browser assets
------------------------------------

Run these commands in Bash from the workspace root inside the
``ros-jazzy`` Distrobox. Have npm and a Node.js version supported by the
lockfile available on ``PATH``. The locked ``glob`` dependency requires
Node.js 20 or 22 and later. A fresh dependency install may contact the
npm registry.

1. Source ROS and build topside with its protocol dependency.

   .. code-block:: bash

      source /opt/ros/jazzy/setup.bash
      colcon build --packages-up-to topside --symlink-install \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3

2. Source the overlay and check the installed page, generated bindings,
   and input configuration.

   .. code-block:: bash

      source install/setup.bash
      topside_share="$(ros2 pkg prefix --share topside)"
      ls "$topside_share/webgui/index.html" \
        "$topside_share/webgui/protocol_pb.js" "$topside_share/config/input.yaml"

   Expect all three paths to resolve under the selected package share.

3. With ``comms`` running, open its HTTP address in the operator's browser.
   Check that the page shows **ROV Telemetry** and **Connect**. If the
   bridge started before the assets existed, restart it to mount them.

Change the throttle buttons or step
-----------------------------------

Make input changes with the vehicle inactive. Use Bash in the workspace
root on the build machine and use the operator's browser for the
reconnection check.

1. Edit ``src/topside/config/input.yaml``. Under
   ``gamepad.throttle_multiplier``, set ``initial``, ``step``,
   ``decrease_button``, and ``increase_button`` using
   :doc:`input_reference`. For example, use ``initial: 0.5`` and
   ``step: 0.05`` with the default bumpers for five percentage point
   changes from a starting value of 50%.

2. Rebuild and check the installed configuration using the build
   procedure above. On the machine serving the page, check
   ``/config/input.yaml`` at the bridge's HTTP address for the updated
   values.

3. In the browser, click **Disconnect**, then **Connect**. Check that
   **Controls disabled** does not appear. Reconnecting reloads the YAML
   and resets the throttle multiplier. The page has no multiplier
   readout, and the current bridge does not forward the vehicle command
   to the motors.

Enable both arm inputs
----------------------

Use an isolated bench setup with actuators disconnected for the first
check. Enabling forwarding lets ``comms`` publish arm commands on ROS.

1. Set ``arm_enabled: true`` in ``src/topside/config/input.yaml``
   and in ``src/bringup/config/hardware/webrtc.yaml`` when using
   bringup. For a standalone bridge, set its startup parameter
   ``arm_enabled`` to ``true``. Match the leader arm's joint list to
   the receiver's configured base-to-tip order.

2. Rebuild the changed packages, source the overlay, and restart or
   reload the bench bridge so it reads the startup settings. Plug in
   the standard-layout gamepad and the leader arm, then reconnect the
   browser. Keep the page visible and focused while operating either
   input.

3. In a second Bash terminal on the bridge host, source the same ROS
   and workspace environment and use the bridge's ROS domain. Observe
   the default arm command topic.

   .. code-block:: bash

      ros2 topic echo /arm/operator_command

   Hold the gamepad's arm modifier and move a stick to see
   ``TOOL_VELOCITY`` (mode 1). Hold the leader arm's engage button
   to see ``JOINT_POSITIONS`` (mode 2), including when the gamepad
   modifier is also held. Release both controls to see ``STOP`` (mode 0).
   If the browser does not expose an input device, check that it
   supports the Gamepad API and that the device has been interacted with
   while the page is focused.
