"use strict";

const connectButton = document.getElementById("connect");
const disconnectButton = document.getElementById("disconnect");
const connectionStatus = document.getElementById("status");
const telemetry = document.getElementById("telemetry");

const { TelemetryFrame } = protobuf.roots.default.comms.wire;
const staleAfterMilliseconds = 2000;
let peer = null;
let latestTelemetry = null;

function formatReading(value) {
  return Number.isFinite(value) ? value.toFixed(2) : "unavailable";
}

function receiveTelemetry(buffer) {
  try {
    const frame = TelemetryFrame.decode(new Uint8Array(buffer));
    const sequence = BigInt(frame.sequence.toString());
    if (sequence === 0n) throw new Error("Missing sequence");
    if (latestTelemetry && sequence <= latestTelemetry.sequence) return;
    latestTelemetry = { frame, sequence, arrivedAt: performance.now() };
    renderTelemetry();
  } catch {
    telemetry.textContent = "Invalid telemetry packet.";
  }
}

function formatMotorStatus(status, withFreshness) {
  if (!status) return ["Motor controller: No reading yet"];

  const limitsDescriptions = ["waiting for acknowledgement", "applied", "rejected", "unconfirmed"];
  const yesOrNo = (flag) => (flag ? "YES" : "no");
  const channelNames = ["VREFINT", "supply current", "ESC 1", "ESC 2"];

  return [
    withFreshness(status, "Motor controller"),
    `  Fault latched: ${yesOrNo(status.faultLatched)}`,
    `  Zero throttle required: ${yesOrNo(status.zeroThrottleRequired)}`,
    `  Rearm required: ${yesOrNo(status.rearmRequired)}`,
    `  Throttle limits: ${limitsDescriptions[status.limitsStatus] ?? "unknown"}`,
    `  Dropped frames: ${status.droppedFrameCount}`,
    `  Command timeouts: ${status.commandTimeoutCount}`,
    `  Watchdog resets: ${status.watchdogResetCount}`,
    `  Controller supply: ${formatReading(status.controllerSupplyVolts)} V`,
    `  Supply current: ${formatReading(status.supplyCurrentAmps)} A`,
    ...status.escCurrentAmps.map((amps, index) => `  ESC ${index + 1} current: ${formatReading(amps)} A`),
    `  Raw ADC: ${status.adcRaw.map((code, index) => `${channelNames[index]} ${code}`).join(", ")}`,
  ];
}

function renderTelemetry() {
  if (!latestTelemetry) return;
  const { frame, arrivedAt } = latestTelemetry;
  const elapsedSinceArrival = performance.now() - arrivedAt;
  const sentAt = BigInt(frame.sentAtNs.toString());

  function withFreshness(sample, reading) {
    if (!sample) return "No reading yet";
    const measuredAt = BigInt(sample.measuredAtNs.toString());
    if (measuredAt <= 0n || measuredAt > sentAt) return `${reading} (age unavailable)`;
    const age = Number(sentAt - measuredAt) / 1_000_000 + elapsedSinceArrival;
    const ageLabel = `${(age / 1000).toFixed(1)} s old`;
    return `${reading} (${age >= staleAfterMilliseconds ? "stale, " : ""}${ageLabel})`;
  }

  function formatVector(vector, axes) {
    return axes.map((axis) => formatReading(vector?.[axis])).join(", ");
  }

  const cartesianAxes = ["x", "y", "z"];
  const lines = [
    `Position (x, y, z): ${withFreshness(frame.pose, formatVector(frame.pose?.position, cartesianAxes))}`,
    `Orientation (x, y, z, w): ${withFreshness(frame.pose, formatVector(frame.pose?.orientation, [...cartesianAxes, "w"]))}`,
    `Linear velocity (x, y, z): ${withFreshness(frame.velocity, formatVector(frame.velocity?.linear, cartesianAxes))}`,
    `Angular velocity (x, y, z): ${withFreshness(frame.velocity, formatVector(frame.velocity?.angular, cartesianAxes))}`,
    `Linear acceleration (x, y, z): ${withFreshness(frame.acceleration, formatVector(frame.acceleration?.linear, cartesianAxes))}`,
    `Angular acceleration (x, y, z): ${withFreshness(frame.acceleration, formatVector(frame.acceleration?.angular, cartesianAxes))}`,
    `Pressure: ${withFreshness(frame.pressurePa, `${formatReading(frame.pressurePa?.value)} Pa`)}`,
    `Exterior temperature: ${withFreshness(frame.exteriorTemperatureCelsius, `${formatReading(frame.exteriorTemperatureCelsius?.value)} °C`)}`,
    `Interior temperature: ${withFreshness(frame.interiorTemperatureCelsius, `${formatReading(frame.interiorTemperatureCelsius?.value)} °C`)}`,
    `Relative humidity: ${withFreshness(frame.relativeHumidityFraction, `${formatReading(frame.relativeHumidityFraction?.value * 100)}%`)}`,
    "",
    frame.motorRpm ? withFreshness(frame.motorRpm, "Motor RPM") : "Motor RPM: No reading yet",
  ];

  if (frame.motorRpm) {
    frame.motorRpm.rpm.forEach((reading, motor) => {
      lines.push(`  ${motor + 1}: ${formatReading(reading)}`);
    });
    if (frame.motorRpm.rpm.length === 0) lines.push("  No motor readings.");
  }
  lines.push("", ...formatMotorStatus(frame.motorStatus, withFreshness));
  const renderedTelemetry = lines.join("\n");
  if (telemetry.textContent !== renderedTelemetry) telemetry.textContent = renderedTelemetry;
}

// Keep aging the last packet if the data channel stops delivering updates.
setInterval(renderTelemetry, 250);

function waitForIceGathering(connection) {
  return new Promise((resolve, reject) => {
    if (connection.iceGatheringState === "complete") {
      resolve();
      return;
    }
    const timeout = setTimeout(() => {
      connection.removeEventListener("icegatheringstatechange", completeWhenReady);
      reject(new Error("ICE gathering timed out"));
    }, 10000);

    function completeWhenReady() {
      if (connection.iceGatheringState === "complete") {
        clearTimeout(timeout);
        connection.removeEventListener("icegatheringstatechange", completeWhenReady);
        resolve();
      }
    }
    connection.addEventListener("icegatheringstatechange", completeWhenReady);
  });
}

connectButton.addEventListener("click", async () => {
  connectButton.disabled = true;
  latestTelemetry = null;
  connectionStatus.textContent = "Connecting…";
  telemetry.textContent = "No telemetry received.";

  let offerAccepted = false;
  try {
    const connection = new RTCPeerConnection();
    peer = connection;
    const channel = connection.createDataChannel("unreliable", {
      ordered: false,
      maxRetransmits: 0,
    });
    channel.binaryType = "arraybuffer";
    const inputStatus = document.getElementById("input-status");
    inputStatus.textContent = "";
    loadInputConfiguration()
      .then(({ sendRateHz, sources }) => startControlLink(channel, sources, sendRateHz))
      .catch((error) => {
        inputStatus.textContent = `Controls disabled. ${error.message}`;
      });
    channel.addEventListener("open", () => {
      if (peer === connection) connectionStatus.textContent = "Connected";
    });
    channel.addEventListener("close", () => {
      if (peer === connection) connectionStatus.textContent = "Telemetry channel closed";
    });
    channel.addEventListener("message", (event) => {
      if (peer === connection && event.data instanceof ArrayBuffer) {
        receiveTelemetry(event.data);
      }
    });
    connection.addEventListener("connectionstatechange", () => {
      if (peer === connection && ["failed", "disconnected"].includes(connection.connectionState)) {
        connectionStatus.textContent = `Connection ${connection.connectionState}`;
      } else if (peer === connection && channel.readyState === "open") {
        connectionStatus.textContent = "Connected";
      }
    });

    await connection.setLocalDescription(await connection.createOffer());
    await waitForIceGathering(connection);
    const response = await fetch("/offer", {
      method: "POST",
      headers: { "Content-Type": "application/sdp" },
      body: connection.localDescription.sdp,
      signal: AbortSignal.timeout(15000),
    });
    if (!response.ok) throw new Error(`Offer rejected (HTTP ${response.status})`);
    offerAccepted = true;
    await connection.setRemoteDescription({ type: "answer", sdp: await response.text() });
    disconnectButton.disabled = false;
  } catch (error) {
    const connection = peer;
    peer = null;
    connection?.close();
    connectionStatus.textContent = error.message;
    disconnectButton.disabled = !offerAccepted;
    connectButton.disabled = offerAccepted;
  }
});

disconnectButton.addEventListener("click", async () => {
  disconnectButton.disabled = true;
  const connection = peer;
  peer = null;
  connection?.close();
  latestTelemetry = null;
  telemetry.textContent = "No telemetry received.";
  try {
    const response = await fetch("/disconnect", {
      method: "POST",
      signal: AbortSignal.timeout(15000),
    });
    if (!response.ok) throw new Error(`Disconnect failed (HTTP ${response.status})`);
    connectionStatus.textContent = "Disconnected";
    connectButton.disabled = false;
  } catch (error) {
    connectionStatus.textContent = error.message;
    disconnectButton.disabled = false;
  }
});
