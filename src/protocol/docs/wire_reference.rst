Control and telemetry reference
================================

Both directions currently use binary Protobuf on the WebRTC data channel
named ``unreliable``. The browser configures it as unordered with no
retransmits. Each binary data-channel message carries one serialized frame.
The expected message type follows the direction. The separate channel named
``reliable`` has no implemented command protocol. SDP signaling is handled
outside these schemas.

ControlFrame
------------

The browser starts ``sequence`` at 1 on each connection and increments it
for each frame it sends. The ROV rejects a sequence of zero and any sequence
less than or equal to the last accepted value. Gaps are valid. The browser
samples controls at the rate in the topside YAML, 100 Hz by default, and
skips sending when the channel is closed or backed up or the page is hidden
or unfocused. The ROV measures the command watchdog timeout from receipt
using a steady clock. ``ControlFrame`` has no sender timestamp.

.. list-table:: Command fields
   :header-rows: 1
   :widths: 26 74

   * - Message
     - Fields and interpretation
   * - ``VehicleCommand``
     - ``surge``, ``sway``, ``heave``, and ``yaw`` are normalized to
       ``[-1, 1]``. Positive commands are forward, right, up, and clockwise
       viewed from above, respectively. These signs describe the operator
       protocol. They are not a ROS twist expressed in a REP 103 base frame.
   * - ``EndEffectorVelocity``
     - ``forward``, ``left``, and ``up`` are normalized fractions of maximum
       tool speed. ``gripper`` is a normalized rate with positive values
       requesting closure. WebRTC clamps the finite tool components and
       scales them to m/s for the ROS arm command.
   * - ``JointPositions``
     - ``radians`` is the list of absolute joint targets in base-to-tip order.
       ``gripper_closed_fraction`` is 0 for open and 1 for closed.
   * - ``ArmCommand``
     - ``target`` is a Protobuf ``oneof``. Select ``end_effector_velocity``
       for gamepad input or ``positions`` for leader-arm input.

An accepted frame without an arm target clears an active WebRTC arm command
when arm input is enabled. The command watchdog also clears an active arm
command after the timeout in ``webrtc.yaml``. This behavior concerns the
WebRTC arm command stream. The current bridge does not forward
``VehicleCommand`` to motor control or forward either gripper field to ROS.

TelemetryFrame
--------------

``comms`` publishes snapshots at ``pub_rate_hz``, set to 100 Hz by hardware
bring-up. Each snapshot contains the most recent sample available from each
subscribed topic. An absent sample indicates that the bridge has received
no sample for that field. A sample can be present and older than the current
frame. The browser drops zero and non-increasing telemetry sequence values.
Telemetry sequence starts at 1 and advances for the lifetime of the sender.

``sent_at_ns`` is the ROS clock time when the bridge creates the frame.
``measured_at_ns`` preserves the source ROS message's timestamp as signed
nanoseconds. A zero sample timestamp indicates that age is unavailable. The
browser estimates age from the difference between the frame and sample
timestamps and the elapsed browser time since receipt. It marks a sample
stale at 2 seconds by this estimate. The display does not measure time spent
in transit.

The shipped page loads the minimal Protobuf runtime without a ``Long``
implementation. Its decoded 64-bit integers are JavaScript numbers and can
lose precision above ``Number.MAX_SAFE_INTEGER``. The telemetry display
converts decoded timestamps and sequence values to ``BigInt`` for arithmetic.
That conversion cannot recover bits already rounded during decoding.

.. list-table:: Telemetry samples
   :header-rows: 1
   :widths: 28 28 44

   * - Frame field
     - Default hardware topic
     - Values
   * - ``pose``
     - ``/rov/pose``
     - Position in metres and orientation quaternion in x/y/z/w order.
   * - ``velocity``
     - ``/rov/twist``
     - Linear velocity in m/s and angular velocity in rad/s.
   * - ``acceleration``
     - ``/rov/accel``
     - Linear acceleration in m/s² and angular acceleration in rad/s².
   * - ``pressure_pa``
     - ``/pressure/pressure``
     - Fluid pressure in pascals.
   * - ``exterior_temperature_celsius``
     - ``/pressure/temp``
     - Exterior temperature in degrees Celsius.
   * - ``interior_temperature_celsius``
     - ``/temphumid/temp``
     - Interior temperature in degrees Celsius.
   * - ``relative_humidity_fraction``
     - ``/temphumid/humid``
     - Relative humidity as a fraction. The browser displays percent.
   * - ``motor_rpm``
     - ``/motor/RPM``
     - Mechanical RPM in controller channel order. ``NaN`` means unavailable.
   * - ``motor_status``
     - ``/motor/status``
     - Interlock flags, limits state, event counters, supply voltage in volts,
       current in amperes, and raw ADC codes. ``NaN`` marks unavailable or
       uncalibrated voltage or current. The raw order is VREFINT, supply
       current, ESC 1, then ESC 2.

The pose and motion values are copied from their ROS publishers. Those
publishers supply units and frame conventions per
`REP 103 <https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst>`_.
The bridge neither transforms vectors nor includes a frame ID in the wire
message. The hardware launch does not provide a state estimator for the pose,
velocity, or acceleration topics.
