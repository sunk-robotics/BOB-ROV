Read telemetry in the browser
=============================

Use a bench bridge to identify an open connection, a fresh reading, and
a stale reading. Start with vehicle hardware disconnected, arm forwarding
disabled, and a synthetic pressure publisher. The ``comms`` guide's
**Send a synthetic pressure reading to topside** tutorial supplies this
fixture. Use a browser on the development machine.

1. Open ``http://127.0.0.1:8080/`` and click **Connect**.
   Wait for **Connected**, which means the WebRTC data channel is open.

2. Find **Pressure** in the telemetry panel. With the synthetic publisher
   running, expect a reading near ``101325.00 Pa`` with an age in seconds.
   Rows for sensors that have never published show **No reading yet**.

3. Stop the synthetic publisher with **Ctrl+C** in its terminal. Observe
   the age increase and the same pressure value become **stale** at two
   seconds. This shows why a connected session can still display old data.

4. Click **Disconnect** and check that the status returns to
   **Disconnected** and the telemetry panel clears.
