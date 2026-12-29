"use strict";

// Samples the input sources at a fixed rate and sends one ControlFrame per tick.
function startControlLink(channel, sources, sendRateHz) {
  const { ControlFrame } = protobuf.roots.default.comms.wire;
  let sequence = 0;
  let armWasSent = false;

  const timer = setInterval(() => {
    // Closing the peer connection locally fires no channel "close" event, so check here.
    if (channel.readyState === "closing" || channel.readyState === "closed") {
      clearInterval(timer);
      return;
    }
    // Sending nothing is deliberate: the ROV's watchdog then stops the vehicle.
    if (channel.readyState !== "open" || document.hidden || !document.hasFocus()) return;
    if (channel.bufferedAmount > 0) return; // never queue old commands

    let vehicle = null;
    let arm = null;
    // Later sources take priority, so list the custom arm controller after the gamepad.
    for (const source of sources) {
      const reading = source.read();
      vehicle = reading?.vehicle ?? vehicle;
      arm = reading?.arm ?? arm;
    }
    if (!vehicle && !arm && !armWasSent) return;

    sequence += 1;
    channel.send(ControlFrame.encode(ControlFrame.create({ sequence, vehicle, arm })).finish());
    armWasSent = arm !== null;
  }, 1000 / sendRateHz);
}
