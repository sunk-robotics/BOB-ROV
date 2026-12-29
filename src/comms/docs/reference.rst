ROS and HTTP interface reference
================================

ROS parameters
--------------

The following values apply to ``/webrtc_node``. The hardware launch reads
``src/bringup/config/hardware/webrtc.yaml``. The bridge applies parameters
during construction. Restart the standalone node or reload the component
to apply changes.

.. list-table::
   :header-rows: 1
   :widths: 31 20 12 37

   * - Parameter
     - Type and source default
     - Hardware
     - Contract
   * - ``port``
     - Integer, ``8080``
     - Default
     - HTTP TCP port, 1024–49151 inclusive.
   * - ``sdp_gathering_timeout_ms``
     - Integer, ``5000``
     - Default
     - Wait for server ICE gathering in milliseconds, 100–65535 inclusive.
   * - ``pub_rate_hz``
     - Integer, ``50``
     - ``100``
     - Telemetry snapshot rate in Hz, 1–200 inclusive.
   * - ``command_timeout_ms``
     - Integer, ``250``
     - ``250``
     - Accepted control frame timeout in milliseconds, 50–2000 inclusive.
   * - ``arm_enabled``
     - Boolean, ``true``
     - ``false``
     - Enables forwarding topside arm commands.
   * - ``arm_maximum_speed_metres_per_second``
     - Double, ``0.05``
     - ``0.05``
     - Per-axis tool speed scale in m/s. Set a finite, nonnegative
       value. The node declares no range constraint.

ROS topics
----------

The node subscribes to the following topics with reliable, volatile,
keep-last depth 1 QoS. Topic parameters are strings. The source defaults
are relative names without the leading slash shown in the table.
Hardware YAML explicitly uses the same names.

.. list-table::
   :header-rows: 1

   * - Parameter
     - Root namespace topic
     - ROS message type
     - Forwarded values
   * - ``pose_topic``
     - ``/rov/pose``
     - ``geometry_msgs/msg/PoseStamped``
     - Position in m and unitless quaternion in x, y, z, w order.
   * - ``twist_topic``
     - ``/rov/twist``
     - ``geometry_msgs/msg/TwistStamped``
     - Linear velocity in m/s and angular velocity in rad/s.
   * - ``accel_topic``
     - ``/rov/accel``
     - ``geometry_msgs/msg/AccelStamped``
     - Linear acceleration in m/s² and angular acceleration in rad/s².
   * - ``pressure_topic``
     - ``/pressure/pressure``
     - ``sensor_msgs/msg/FluidPressure``
     - Pressure in Pa.
   * - ``exterior_temp_topic``
     - ``/pressure/temp``
     - ``sensor_msgs/msg/Temperature``
     - Exterior temperature in °C.
   * - ``interior_temp_topic``
     - ``/temphumid/temp``
     - ``sensor_msgs/msg/Temperature``
     - Interior temperature in °C.
   * - ``relative_humidity_topic``
     - ``/temphumid/humid``
     - ``sensor_msgs/msg/RelativeHumidity``
     - Relative humidity as a fraction from 0 to 1.
   * - ``motor_rpm_topic``
     - ``/motor/RPM``
     - ``interfaces/msg/MotorRpm``
     - Mechanical revolutions per minute in controller channel order.
       NaN represents an unavailable measurement.
   * - ``motor_status_topic``
     - ``/motor/status``
     - ``interfaces/msg/MotorStatus``
     - Interlocks, counters, voltage in V, current in A, and raw
       12-bit ADC counts.

The bridge copies telemetry components in their source frames without
applying transforms or unit conversions. For a REP 103 body frame,
x points forward, y left, and z up. The input producer owns the frame
choice. For example, hardware depth readings arrive with
``frame_id=depth_sensor_link``. The wire format omits frame IDs and
sensor variances. Agree on the frames with the ROS publishers before
interpreting wire vectors. Motor RPM and raw ADC counts retain the units
of the ROS message contracts.

The browser receives the ROS publisher's measurement time from
``header.stamp`` or, for motor messages, ``stamp``, as integer
nanoseconds. A negative second or an out-of-range nanosecond field maps
to zero. The bridge timestamps each snapshot with the node's ROS clock
and schedules snapshots with a wall timer.

The node publishes ``interfaces/msg/ArmCommand`` to
``/arm/operator_command`` with the same QoS. This unstamped message
uses the arm base frame. The receiver measures command age from receipt
time.

* ``JOINT_POSITIONS`` carries absolute angles in radians in configured
  base-to-tip order. The arm node validates the joint count and values.
* ``TOOL_VELOCITY`` carries linear velocity in m/s. The bridge clamps
  each finite input fraction to [-1, 1], multiplies it by the speed
  parameter, and maps forward, left, and up to x, y, and z.
* ``STOP`` has no active payload. The bridge uses it for an empty arm
  command or a non-finite velocity component.

.. _comms-http:

HTTP and WebRTC
---------------

The server listens on ``0.0.0.0`` using plain HTTP. The package implements
no HTTP authentication. Use a trusted network for signaling and control.

* ``GET /`` serves the installed ``topside/webgui/index.html``.
  ``GET /config/input.yaml`` serves the installed input configuration.
  Missing assets can return 404 while signaling remains available.
* ``POST /offer`` takes a raw SDP offer and returns a plain-text SDP
  answer with HTTP 200. The body limit is 64 KiB. Status codes include
  400 for invalid offers, 409 for an offer already in progress, 413
  for oversized requests, 500 for negotiation failures or a missing
  local description, 503 for an unavailable or replaced peer, and
  504 for an ICE gathering timeout.
* ``POST /disconnect`` replaces the current peer. It returns 200 on
  replacement, 409 for a concurrent disconnect, 503 when replacement is
  unavailable or fails, or 504 after waiting five seconds.

The peer accepts client-created channels labeled ``unreliable`` and
``reliable``. The browser configures ``unreliable`` as unordered with zero
retransmissions. It carries binary Protobuf ``ControlFrame`` messages
to the bridge and ``TelemetryFrame`` messages to the browser. The
``reliable`` receive handler is a stub. The ``protocol`` package
defines these messages in ``proto/control.proto`` and
``proto/telemetry.proto``.
