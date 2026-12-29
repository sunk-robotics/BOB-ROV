"use strict";

// Reads the leader arm, a USB HID joystick with one axis per joint plus one for the gripper.
function createLeaderArmSource(settings) {
  const isIndex = (value) => Number.isInteger(value) && value >= 0;
  const valid =
    typeof settings?.device_name === "string" && settings.device_name !== "" &&
    isIndex(settings.engage_button) && isIndex(settings.gripper_axis) &&
    Array.isArray(settings.joints) && settings.joints.length > 0 &&
    settings.joints.every((joint) => isIndex(joint.axis) &&
      Number.isFinite(joint.degrees_at_minimum) && Number.isFinite(joint.degrees_at_maximum));
  if (!valid) throw new Error("input.yaml: leader_arm is incomplete or has a wrong type");

  const radiansPerDegree = Math.PI / 180;
  const requiredAxisCount =
    1 + Math.max(settings.gripper_axis, ...settings.joints.map((joint) => joint.axis));

  const axisFraction = (axisValue) => (Math.min(1, Math.max(-1, axisValue)) + 1) / 2;

  function read() {
    const leaderArm = Array.from(navigator.getGamepads?.() ?? [])
      .find((candidate) => candidate?.connected && candidate.id.includes(settings.device_name));
    // No command unless the whole arm is readable and the operator is holding engage.
    if (!leaderArm || leaderArm.axes.length < requiredAxisCount) return null;
    if (!leaderArm.buttons[settings.engage_button]?.pressed) return null;

    const radians = settings.joints.map((joint) => radiansPerDegree * (
      joint.degrees_at_minimum +
      axisFraction(leaderArm.axes[joint.axis]) *
        (joint.degrees_at_maximum - joint.degrees_at_minimum)));

    return {
      arm: {
        positions: { radians, gripperClosedFraction: axisFraction(leaderArm.axes[settings.gripper_axis]) },
      },
    };
  }

  return { read };
}
