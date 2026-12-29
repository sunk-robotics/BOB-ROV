How the bridge handles a session
================================

The bridge serves the UI and signaling so the browser can load its assets
and exchange SDP with the same host. The browser gathers ICE candidates
before posting its offer. The bridge waits for its own gathering to
complete before returning the answer. This keeps the exchange to a
single offer and answer. Data then travels over WebRTC.

The server keeps one peer connection. A dedicated worker replaces it
after an explicit disconnect, a failed peer, or certain negotiation
failures. The ``Disconnected`` state logs a warning and can recover
without immediate replacement. Missing topside assets produce a
diagnostic while the signaling routes remain available.

Telemetry samples arrive independently. The bridge retains the latest
sample from each subscription and periodically sends a snapshot.
The samples in one snapshot can have different measurement times.
After a publisher stops, its last sample remains in the snapshot and
the browser can report its increasing age. The bridge skips an
unreliable send if the channel already has buffered data to avoid
queuing another potentially stale snapshot.

The command watchdog uses a steady clock and accepts strictly increasing
sequence numbers. A connection resets the sequence baseline to zero.
Parsing failures and duplicate or older sequences leave the watchdog
unchanged. The watchdog measures time since the last accepted frame,
including frames without an arm payload. If an arm mode was active,
an accepted frame without an arm payload, a new connection, or the
first watchdog check after expiry publishes ``STOP``. The timer checks
every 50 ms, subject to executor scheduling.

Leader-arm joint targets and gamepad tool velocity share one output
topic and one mode field. The browser selects the input payload. The
bridge scales tool velocity and leaves joint validation and motion
limits to the arm node.

Vehicle commands are decoded as part of the control frame, but the
bridge has no thruster command output. The server prepares a send-only
H.264 track, but the ROS node has no camera subscription and the
shipped browser offer requests only a data channel.
