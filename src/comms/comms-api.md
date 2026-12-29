# comms C++ API reference

The `comms` package serves the topside browser and exchanges telemetry and
operator arm commands over a single WebRTC session.

## ROS bridge

@ref comms::WebRtcNode "WebRtcNode" collects the latest ROS samples and sends
Protobuf telemetry snapshots to topside. It decodes incoming control frames
and publishes operator arm commands when arm forwarding is enabled.

@ref comms::CommandWatchdog "CommandWatchdog" accepts increasing frame
sequence numbers and measures command freshness with a steady clock.
The node uses its expiry state to stop an active arm command.

## HTTP and WebRTC transport

- @ref HttpServer "HttpServer" serves the page and input configuration,
  answers WebRTC offers, and manages the peer and its data channels.
- @ref HttpServer::SendStatus "SendStatus" describes the local outcome of a
  send, including a telemetry packet skipped because data is already buffered.
- @ref HttpServerErrorCode "HttpServerErrorCode" lists listener, signaling,
  peer, and send failures.

## Integration guides

- <a href="../../../reference.html">ROS topics, parameters, and HTTP endpoints</a>
- <a href="../../../architecture.html">WebRTC session and command handling</a>
- <a href="../../../operations.html">Diagnose a topside connection</a>
- <a href="../../../tutorial.html">Send a synthetic pressure reading to topside</a>

<a href="../../../index.html">Back to the package guide</a>
