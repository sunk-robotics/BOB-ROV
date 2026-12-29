Input configuration reference
=============================

The browser fetches ``/config/input.yaml`` each time the operator clicks
**Connect**. The shipped values below come from ``src/topside/config/input.yaml``.
An HTTP, parsing, or input validation error displays **Controls disabled**
while the browser can still receive telemetry.

General settings
----------------

* ``send_rate_hz`` is a finite number from 10 to 100 Hz, inclusive.
  The shipped value is 100 Hz. This sets the sampling interval.
* ``arm_enabled`` is a required Boolean and ships as ``false``.
  When true, the browser configures both arm inputs. The bridge has a
  separate ``arm_enabled`` ROS parameter.

Gamepad
-------

Topside reads the first connected gamepad reporting the browser's
``standard`` mapping. Set ``gamepad.deadzone`` from 0 inclusive to 1
exclusive. The shipped value is 0.1. An axis reads zero inside the
deadzone and rescales the rest of its travel to the full signed range.

Use an ``axis`` binding with optional ``inverted: true``, or provide
both ``positive_button`` and ``negative_button`` to subtract their
analog button values. Axis names are ``left_x``, ``left_y``,
``right_x``, and ``right_y``. Button names are ``a``, ``b``,
``x``, ``y``, ``left_bumper``, ``right_bumper``,
``left_trigger``, and ``right_trigger``.

.. list-table::
   :header-rows: 1

   * - Binding
     - Shipped control
   * - ``vehicle.surge``, ``vehicle.sway``
     - ``left_y``, ``left_x``
   * - ``vehicle.heave``, ``vehicle.yaw``
     - ``right_y``, ``right_x``
   * - ``arm_modifier``
     - Hold ``y`` to switch the gamepad to arm input.
   * - ``arm.forward``, ``arm.left``, ``arm.up``
     - Inverted ``left_y``, ``left_x``, and ``right_y``, respectively.
   * - ``arm.gripper``
     - Right trigger minus left trigger, with positive input requesting
       closure.

The optional ``gamepad.throttle_multiplier`` scales all four vehicle
inputs. Without this block the multiplier stays at 1. With it, set
``initial`` in [0, 1] and ``step`` in (0, 1]. Both must be finite
numbers. The shipped values are 1 and 0.1. Set ``decrease_button``
and ``increase_button`` to distinct buttons, also distinct from
``arm_modifier`` when arm input is enabled. The shipped bindings
are the left and right bumpers, respectively.

A new press changes the multiplier by one step and clamps it to
[0, 1]. Holding a bumper does not repeat the step. Simultaneous
presses and presses in gamepad arm mode leave the multiplier unchanged.
The first sample after detecting a device establishes the button
baseline. Reconnecting the browser restores ``initial``.

Leader arm
----------

* ``leader_arm.device_name`` is a nonempty, case-sensitive substring
  of the browser-reported device ID. The first connected match wins.
  The shipped value is ``Leader Arm``.
* ``engage_button`` and ``gripper_axis`` are zero-based, nonnegative
  integer indices. The shipped values are 0 and 6. Hold the engage button
  to send joint targets.
* ``joints`` is a nonempty sequence in the configured arm's base-to-tip
  order. Each entry specifies a zero-based, nonnegative integer ``axis``
  and two finite angles, ``degrees_at_minimum`` and
  ``degrees_at_maximum``. They correspond to input axis values -1 and
  +1. The shipped list maps axes 0–3 from -90° to +90°.

Topside clamps the axis input, interpolates between the angle endpoints,
and converts degrees to radians for the wire message. The gripper axis
maps from [-1, 1] to a closure fraction from 0 (open) to 1 (closed).
The device must expose every configured joint axis and the gripper axis
before it can send a target.
