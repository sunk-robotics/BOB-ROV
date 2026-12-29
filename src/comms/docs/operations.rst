Diagnose a topside connection
=============================

Use these checks when an existing bridge is running. Run shell commands
in Bash from the workspace root on the bridge host inside the
``ros-jazzy`` Distrobox. Source ROS and ``install/setup.bash`` and use the
same ROS domain as the running node. The commands assume the default
node name and HTTP port.

1. Inspect the node and identify the configured HTTP port.

   .. code-block:: bash

      ros2 node info /webrtc_node
      ros2 param get /webrtc_node port

   Check that the node appears with the subscriptions in :doc:`reference`.
   If startup failed, check the bridge log for an HTTP bind error.

2. On the bridge host, check that the HTTP server can serve the page and
   input configuration. Replace ``8080`` with the configured port if needed.

   .. code-block:: bash

      curl --fail --silent --show-error --output /dev/null http://127.0.0.1:8080/
      curl --fail --silent --show-error --output /dev/null http://127.0.0.1:8080/config/input.yaml

   Both commands exit successfully when the assets are served. If either
   returns HTTP 404, check that ``ros2 pkg prefix --share topside`` resolves
   and that its ``webgui/index.html`` and ``config/input.yaml`` are readable.
   Restart the bridge after restoring the installed assets so it mounts
   them at startup.

3. On the topside machine, open the bridge page using the bridge host's
   network address and click **Connect**. Inspect ``POST /offer`` in the
   browser's Network panel if the connection fails. Match its response
   to :ref:`comms-http`. If the offer succeeds but **Connected** never
   appears, check connectivity between the WebRTC peers. HTTP reachability
   verifies only the signaling path.

4. If the channel opens but a reading is missing or stale, check the
   corresponding ROS subscription on the bridge host. For example, for
   pressure at the default topic, inspect one sample.

   .. code-block:: bash

      ros2 topic echo --once /pressure/pressure

   Check the value and ``header.stamp`` against :doc:`reference`. Press
   **Ctrl+C** if no sample arrives. Check the sensor publisher, topic
   remapping, and QoS compatibility.
