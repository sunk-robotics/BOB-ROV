Throttle interlock and recovery
===============================

Host responsibilities
---------------------

``MotorControllerNode`` reads ROS parameters, validates incoming throttle
stamps and values, and calls ``control::MotorController::exchange()`` once per
send period. The controller owns the last accepted demand, the limits
exchange, and the rearm state. It uses a steady clock for command age after
receipt. ``MotorControllerDriver`` packs and checks one SPI transfer through
``spi::Transport``. The ROS test injects a fake transport and a clock without
opening a Linux SPI device.

The host rejects missing, invalid, future, and non-increasing accepted ROS
timestamps. It also rejects commands that predate the current ready period or
have reached the configured command timeout. An expired demand is replaced by
neutral on the next SPI exchange. A command arriving before readiness is
discarded. The publisher must send a new one after readiness is established.

Startup and live limits
-----------------------

#. The STM32 starts fault-latched. The ROS node sends a neutral frame to learn
   the current status and limits acknowledgement bit.
#. The host sends one limits update and resumes neutral frames. The STM32
   queues the update and applies it in its TIM6 scheduler before toggling the
   acknowledgement bit. SPI sends the status prepared before the current
   transaction, so the host checks subsequent replies.
#. The host keeps throttle at zero while the update is pending. A reported
   rejection changes the status to ``LIMITS_REJECTED``. An update still
   awaiting acknowledgement after 100 ms is ``LIMITS_UNCONFIRMED`` and can
   still become applied if the acknowledgement arrives later.
#. A live change discards the old demand. The host finishes the outstanding
   exchange before submitting a newer set of limits, then waits for neutral
   confirmation before returning to ready if no rearm is required.

A transfer error also discards the last demand. The host repeats limits
confirmation before it permits another nonzero command. A changed watchdog or
limits acknowledgement bit can indicate that the firmware no longer has the
host's settings, so the host repeats the exchange. A controller fault or
controller command timeout requires explicit rearm.

Rearm and the two timeouts
--------------------------

Resolve the cause of a latched fault before requesting rearm. A successful
service response means the ROS node queued the request. The host sends a
neutral throttle frame before the one-shot rearm command because the firmware
only attempts the first rearm in a consecutive run of rearm commands. After
rearm, the firmware waits for all eight throttle words to be zero. The node
continues sending neutral and accepts new demand once the firmware reports
that the gate is clear.

The host's ``command_timeout_ms`` defaults to 500 ms and measures the age of
the upstream ROS demand. The STM32's 100 ms timeout measures time since rearm
or the last throttle frame it accepted. Neutral throttle frames can renew the
firmware timeout. A functioning SPI link can therefore hold the motors at
neutral indefinitely when the ROS publisher stops. Loss of accepted SPI
throttle frames after rearm causes a firmware trip and a later rearm is
required.

Firmware build variants
-----------------------

``Core/Inc/config.h`` defaults ``POWER_PROTECTION_ENABLED`` to ``0``. In this
variant, the firmware still applies motor caps and ramping, monitors SPI
command freshness, uses the watchdog, and manages rearm. A trip stops DShot
output. The variant cannot cut ESC power, and its ADC telemetry fields are
zero.

With ``POWER_PROTECTION_ENABLED=1`` on the corresponding hardware, the firmware
uses its ADC current readings for soft limiting and an independent hard trip.
It also configures the hardware overcurrent break inputs and controls the ESC
power latch. Rearm requires inactive overcurrent inputs, both DShot engines
parked, and a usable supply-current reading below the soft limit. The ROS
limits acknowledgement confirms adoption of the settings, independent of
which firmware build variant is running.
