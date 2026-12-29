Send a synthetic pressure reading to topside
============================================

Use the standalone bridge to see how a ROS publisher, the WebRTC
connection, and the browser fit together. Use a development machine with
the workspace built in ROS 2 Jazzy, including the installed ``topside``
assets. Keep vehicle hardware disconnected and use a local ROS discovery
range and an unused domain. Run the commands from the workspace root in
Bash inside the ``ros-jazzy`` Distrobox.

1. In the first terminal, start the bridge with arm command forwarding
   disabled. The HTTP server opens TCP port 8080 on all IPv4 interfaces.
   Run the tutorial on a trusted development network.

   .. code-block:: bash

      source /opt/ros/jazzy/setup.bash
      source install/setup.bash
      export ROS_DOMAIN_ID=77 ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST
      ros2 run comms webrtc_node_exe --ros-args -p arm_enabled:=false

2. In a browser on the development machine, open
   ``http://127.0.0.1:8080/`` and click **Connect**. Wait for **Connected**.
   The pressure row shows **No reading yet** until a ROS sample arrives.

3. In a second terminal, publish synthetic pressure. Use the same ROS
   domain and discovery range as the bridge.

   .. code-block:: bash

      source /opt/ros/jazzy/setup.bash
      source install/setup.bash
      export ROS_DOMAIN_ID=77 ROS_AUTOMATIC_DISCOVERY_RANGE=LOCALHOST
      ros2 topic pub --rate 1 /pressure/pressure sensor_msgs/msg/FluidPressure \
        '{header: {stamp: now, frame_id: depth_sensor_link}, fluid_pressure: 101325.0}'

4. Check that the pressure row shows approximately ``101325 Pa`` with a
   reading age. Stop the publisher with **Ctrl+C** and watch the age
   increase. The bridge keeps sending the last sample with its original
   measurement timestamp.

5. Click **Disconnect** in the browser, then press **Ctrl+C** in the first
   terminal to stop the bridge.
