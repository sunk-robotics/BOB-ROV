Message reference
=================

Topics below assume the default root namespace and the checked-in hardware
configuration. Motor topic names can be changed in the motor controller and
WebRTC parameters. These are ROS messages. The browser uses the separate
Protobuf definitions under ``src/protocol/proto/``, and the STM32 motor
controller uses its SPI protocol.

.. list-table:: Topic routing
   :header-rows: 1
   :widths: 25 19 28 28

   * - Message
     - Topic
     - Publisher
     - Subscriber
   * - ``interfaces/msg/ArmCommand``
     - ``/arm/operator_command``
     - ``/webrtc_node`` when remote arm input is enabled
     - ``/end_effector_node``
   * - ``interfaces/msg/MotorThrottle``
     - ``/motor/throttle``
     - No publisher in the hardware launch. The manual test publisher is
       ``src/control/test/send_commands.py``.
     - ``/motor_controller_node``
   * - ``interfaces/msg/MotorRpm``
     - ``/motor/RPM``
     - ``/motor_controller_node``
     - ``/webrtc_node``
   * - ``interfaces/msg/MotorStatus``
     - ``/motor/status``
     - ``/motor_controller_node``
     - ``/webrtc_node``

ArmCommand
----------

``mode`` selects one active payload. The end-effector node ignores the unused
payload fields and uses a stop if the active payload is invalid or the mode
is unknown. The message carries no timestamp or frame ID. The receiver tracks
freshness by receipt time and uses the arm base frame configured by the
kinematic chain.

.. list-table:: Arm modes
   :header-rows: 1
   :widths: 25 25 50

   * - Mode
     - Active field
     - Meaning
   * - ``STOP`` (0)
     - None
     - Clears the active target. The arm node requests zero joint velocity
       when its command loop is publishing.
   * - ``TOOL_VELOCITY`` (1)
     - ``tool_velocity``
     - Finite linear velocity in m/s. The base axes are x forward, y left,
       and z up. The end-effector node needs fresh joint feedback to compute
       joint velocities.
   * - ``JOINT_POSITIONS`` (2)
     - ``joint_positions``
     - Absolute position in radians for each configured joint, base to tip.
       The receiver requires one finite value per ``joint_names`` entry and
       clamps targets to its own joint limits.

WebRTC scales the gamepad's normalized tool velocity into m/s before it
publishes this message. Leader-arm positions already arrive in radians. The
arm node's downstream output is ``sensor_msgs/msg/JointState`` on
``/arm/joint_command``. It does not use ``ArmCommand`` for actuator feedback.

MotorThrottle
-------------

``stamp`` is the ROS time when the demand was generated. Use the same ROS
clock as the receiver, including the same simulated-time setting if used.
The controller rejects zero, invalid, future, stale, and non-increasing
accepted stamps. Demand must have been generated during the current ready
period. See the motor controller guide for how readiness is established.

``throttle`` contains eight finite, unitless values in ``[-1, 1]`` in
controller channel order. Zero requests stop. The sign selects a direction
in the controller's DShot mapping. Physical direction depends on the vehicle
and electronic speed controller (ESC) setup. This is a per-motor input.
The current WebRTC bridge decodes the browser's vehicle commands without
publishing ``MotorThrottle``.

MotorRpm
--------

``rpm`` contains eight mechanical speeds in revolutions per minute in
controller channel order. A valid stopped report is zero. An unavailable
or invalid reading is ``NaN``. The readings describe speed magnitude and
carry no direction field.

``stamp`` is taken on the host after reading the SPI telemetry. The
controller publishes ``MotorRpm`` and ``MotorStatus`` with the same stamp
for a successful exchange. The stamp indicates host receipt, while the
STM32 can have prepared the telemetry before the SPI transaction.

MotorStatus
-----------

The three Boolean fields track different stages of the interlock.

.. list-table::
   :header-rows: 1

   * - Field
     - Meaning
   * - ``fault_latched``
     - The firmware reported a latched fault.
   * - ``zero_throttle_required``
     - The firmware is waiting for an all-zero throttle frame, such as after
       rearm.
   * - ``rearm_required``
     - The host interlock is waiting for an explicit rearm request.

``limits_status`` reports the host's view of the throttle limits exchange.
``LIMITS_PENDING`` (0) means it is sending or waiting for feedback on the
update. ``LIMITS_APPLIED`` (1) means the firmware acknowledged the update.
``LIMITS_REJECTED`` (2) means the host observed rejection. ``LIMITS_UNCONFIRMED``
(3) means an outstanding update has not been acknowledged within 100 ms.
A limits acknowledgement alone does not clear a motor fault.

The counters start at zero when the ROS node starts.

.. list-table::
   :header-rows: 1

   * - Field
     - What the node counts
   * - ``dropped_frame_count``
     - Received reports of a dropped frame from the firmware.
   * - ``command_timeout_count``
     - Received firmware command-timeout reports.
   * - ``watchdog_reset_count``
     - Telemetry frames that carry the watchdog-reset flag. The firmware
       keeps that flag set for the boot after a watchdog reset, so this
       counter is not a count of distinct resets.

``controller_supply_volts`` estimates the analog supply voltage of the
controller ADC from its internal reference. ``supply_current_amps`` and
``esc_current_amps`` report calibrated current in amperes. The ESC array is
ordered ESC 1, then ESC 2. Unavailable voltage estimates and unavailable or
uncalibrated current readings are ``NaN``. ``adc_raw`` contains four 12-bit
codes in order ``VREFINT``, supply current, ESC 1 current, and ESC 2 current.
Its values are ADC counts, not volts or amperes.
