"use strict";

// Loads the topside controls and builds the input sources. A bad file disables all input.
async function loadInputConfiguration() {
  const response = await fetch("config/input.yaml", { cache: "no-store" });
  if (!response.ok) throw new Error(`Could not load input.yaml (HTTP ${response.status})`);
  const configuration = jsyaml.load(await response.text());

  const sendRateHz = configuration?.send_rate_hz;
  if (!Number.isFinite(sendRateHz) || sendRateHz < 10 || sendRateHz > 100) {
    throw new Error("input.yaml: send_rate_hz must be from 10 to 100");
  }
  const armEnabled = configuration.arm_enabled;
  if (typeof armEnabled !== "boolean") throw new Error("input.yaml: arm_enabled must be true or false");

  return {
    sendRateHz,
    // Later sources take priority.
    sources: [
      createGamepadSource(configuration.gamepad, armEnabled),
      ...(armEnabled ? [createLeaderArmSource(configuration.leader_arm)] : []),
    ],
  };
}
