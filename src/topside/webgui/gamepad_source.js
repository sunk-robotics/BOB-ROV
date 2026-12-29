"use strict";

// Turns a standard-layout pad into robot commands, using the mapping from input.yaml.
function createGamepadSource(mapping, armEnabled) {
  // The browser's standard layout. These are facts about it, not preferences.
  const axisIndices = { left_x: 0, left_y: 1, right_x: 2, right_y: 3 };
  const buttonIndices = {
    a: 0, b: 1, x: 2, y: 3,
    left_bumper: 4, right_bumper: 5, left_trigger: 6, right_trigger: 7,
  };

  function lookUp(table, name, setting) {
    if (!Object.hasOwn(table, name)) throw new Error(`input.yaml: unknown ${setting} "${name}"`);
    return table[name];
  }

  const deadzone = mapping?.deadzone;
  if (!(deadzone >= 0 && deadzone < 1)) {
    throw new Error("input.yaml: gamepad.deadzone must be at least 0 and below 1");
  }

  function applyDeadzone(value) {
    const magnitude = Math.abs(value);
    if (magnitude <= deadzone) return 0;
    return Math.sign(value) * Math.min(1, (magnitude - deadzone) / (1 - deadzone));
  }

  // Resolves names once, so a typo fails at load time instead of mid-dive.
  function bind(control, setting) {
    if (control?.axis !== undefined) {
      const index = lookUp(axisIndices, control.axis, `${setting} axis`);
      const sign = control.inverted ? -1 : 1;
      return (gamepad) => sign * applyDeadzone(gamepad.axes[index]);
    }
    const positive = lookUp(buttonIndices, control?.positive_button, `${setting} button`);
    const negative = lookUp(buttonIndices, control?.negative_button, `${setting} button`);
    return (gamepad) => gamepad.buttons[positive].value - gamepad.buttons[negative].value;
  }

  const armModifier = armEnabled ? lookUp(buttonIndices, mapping.arm_modifier, "arm_modifier") : null;
  const throttle = mapping.throttle_multiplier;
  let throttleMultiplier = 1;
  let increaseThrottleButton;
  let decreaseThrottleButton;
  let previousThrottleButtons = null;
  if (throttle !== undefined) {
    if (!Number.isFinite(throttle?.initial) || throttle.initial < 0 || throttle.initial > 1) {
      throw new Error("input.yaml: gamepad.throttle_multiplier.initial must be from 0 to 1");
    }
    if (!Number.isFinite(throttle.step) || throttle.step <= 0 || throttle.step > 1) {
      throw new Error("input.yaml: gamepad.throttle_multiplier.step must be greater than 0 and at most 1");
    }
    increaseThrottleButton = lookUp(buttonIndices, throttle.increase_button, "throttle increase button");
    decreaseThrottleButton = lookUp(buttonIndices, throttle.decrease_button, "throttle decrease button");
    if (increaseThrottleButton === decreaseThrottleButton ||
        increaseThrottleButton === armModifier || decreaseThrottleButton === armModifier) {
      throw new Error("input.yaml: throttle increase, decrease, and any enabled arm modifier need distinct buttons");
    }
    throttleMultiplier = throttle.initial;
  }

  const surge = bind(mapping.vehicle?.surge, "surge");
  const sway = bind(mapping.vehicle?.sway, "sway");
  const heave = bind(mapping.vehicle?.heave, "heave");
  const yaw = bind(mapping.vehicle?.yaw, "yaw");
  const bindArm = (name) => (armEnabled ? bind(mapping.arm?.[name], `arm ${name}`) : null);
  const forward = bindArm("forward");
  const left = bindArm("left");
  const up = bindArm("up");
  const gripper = bindArm("gripper");

  function updateThrottleMultiplier(gamepad, armEngaged) {
    const increasePressed = Boolean(gamepad.buttons[increaseThrottleButton]?.pressed);
    const decreasePressed = Boolean(gamepad.buttons[decreaseThrottleButton]?.pressed);
    const previousButtons = previousThrottleButtons;
    previousThrottleButtons = {
      gamepadIndex: gamepad.index, gamepadId: gamepad.id, increasePressed, decreasePressed,
    };
    if (armEngaged || !previousButtons || previousButtons.gamepadIndex !== gamepad.index ||
        previousButtons.gamepadId !== gamepad.id) return;

    const increasing = increasePressed && !previousButtons.increasePressed && !decreasePressed;
    const decreasing = decreasePressed && !previousButtons.decreasePressed && !increasePressed;
    if (!increasing && !decreasing) return;
    const nextMultiplier = throttleMultiplier + (increasing ? throttle.step : -throttle.step);
    // Snap at the limits even when a fractional step accumulates floating-point error.
    if (nextMultiplier <= Number.EPSILON) throttleMultiplier = 0;
    else if (nextMultiplier >= 1 - Number.EPSILON) throttleMultiplier = 1;
    else throttleMultiplier = nextMultiplier;
  }

  function read() {
    const gamepad = Array.from(navigator.getGamepads?.() ?? [])
      .find((candidate) => candidate?.connected && candidate.mapping === "standard");
    if (!gamepad) {
      previousThrottleButtons = null;
      return null;
    }

    const armEngaged = armEnabled && gamepad.buttons[armModifier].pressed;
    if (throttle !== undefined) updateThrottleMultiplier(gamepad, armEngaged);

    if (armEngaged) {
      return {
        vehicle: { surge: 0, sway: 0, heave: 0, yaw: 0 },
        arm: {
          endEffectorVelocity: {
            forward: forward(gamepad),
            left: left(gamepad),
            up: up(gamepad),
            gripper: gripper(gamepad),
          },
        },
      };
    }
    return {
      vehicle: {
        surge: surge(gamepad) * throttleMultiplier,
        sway: sway(gamepad) * throttleMultiplier,
        heave: heave(gamepad) * throttleMultiplier,
        yaw: yaw(gamepad) * throttleMultiplier,
      },
      arm: null,
    };
  }

  return { read };
}
