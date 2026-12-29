How the browser session works
=============================

Assets and connection
---------------------

CMake copies the npm manifest and lockfile to the build directory. Its
dependency target runs ``npm ci --ignore-scripts --no-audit --no-fund``
and records a stamp. The asset target runs ``pbjs`` against the installed
``protocol`` schemas, then stages the page, scripts, generated bindings,
and browser runtimes together under ``build/topside/webgui`` with the
default colcon build base. The package installs the staged directory
under ``share/topside/webgui`` and the YAML under ``share/topside/config``.
To change dependencies, update the source manifest and lockfile together.

The browser loads its assets from ``comms`` and posts its WebRTC offer
to the same host. It uses a single unordered data channel with zero
retransmissions. **Connected** reports that channel's state. **Disconnect**
closes the local peer and requests a fresh peer from the bridge.

Input selection and command units
---------------------------------

While the gamepad arm modifier is held, the browser sends normalized
tool velocity and zeroes the vehicle portion of that gamepad's input.
An engaged leader arm overrides only the arm portion of the command.
It can send joint positions while an unmodified gamepad continues to
provide vehicle input.

Tool velocity uses forward, left, and up fractions in [-1, 1]. The
bridge scales them to m/s along x forward, y left, and z up in the
arm base frame, consistent with REP 103. Leader joint targets are
absolute angles in radians. Vehicle values are dimensionless in
[-1, 1]. The wire vehicle convention is positive surge forward, sway
right, heave up, and yaw clockwise viewed from above. Its positive
sway and yaw differ from REP 103 body axes and yaw. The browser ships
the bindings as configured, including their polarity.

The client skips sends while the page is hidden or unfocused, when the
channel is closed or still opening, and when it already has data
buffered. After sending an arm target, it can send a frame with no arm
payload when the operator releases both arm controls. The bridge publishes
a ROS ``STOP`` command when an active arm target is dropped or when the
command watchdog expires.
The current bridge decodes vehicle fields and both gripper fields
without forwarding them to ROS. The page renders telemetry and has no
camera display.

Telemetry display
-----------------

The browser displays x, y, z components as received, and quaternions
in x, y, z, w order. The ROS sources use metres, m/s, m/s², rad/s, and
rad/s² for the corresponding position, linear velocity, linear
acceleration, angular velocity, and angular acceleration. The wire
messages omit frame IDs. The browser performs no coordinate transform
or frame inference. It displays pressure in Pa, temperature in °C,
humidity as percent after multiplying the incoming fraction by 100,
motor speed in RPM, supply voltage in V, current in A, and raw ADC counts.

Each reading's displayed age uses the bridge's ROS-clock send time minus
the source measurement time, plus elapsed browser time since receiving
the packet. This estimate excludes time in transit. The browser labels a
reading **stale** at two seconds, **age unavailable** when the timestamp
is zero or later than the send time, and **No reading yet** when the
sample is absent. It discards older and duplicate telemetry sequences
and keeps aging the latest accepted reading between updates. The bundled
Protobuf runtime can round nanosecond timestamps above JavaScript's
safe integer limit before the display converts them to ``BigInt``.
