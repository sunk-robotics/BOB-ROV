ROS interface reference
=======================

Topics and rearm service
------------------------

Names in the table assume the hardware launch and root namespace.

.. list-table::
   :header-rows: 1
   :widths: 29 33 38

   * - Interface
     - Type
     - Purpose
   * - ``/motor/throttle``
     - ``interfaces/msg/MotorThrottle``
     - Eight values in controller channel order. Each value is in ``[-1, 1]``
       with zero commanding stop. Stamp the message at generation using the
       same ROS clock as the receiver.
   * - ``/motor/RPM``
     - ``interfaces/msg/MotorRpm``
     - Mechanical RPM for eight channels, stamped when read by the ROS node.
       ``NaN`` marks an unavailable reading.
   * - ``/motor/status``
     - ``interfaces/msg/MotorStatus``
     - Firmware fault and zero-throttle flags, host rearm and limits state,
       event counters, calibrated current and voltage, and raw ADC codes.
   * - ``/motor_controller_node/rearm``
     - ``std_srvs/srv/Trigger``
     - Requests a single rearm attempt after the firmware has acknowledged
       the requested limits. The service reports whether the request was
       queued. Check status and logs for the result of the attempt.

The throttle subscription has a queue depth of one. RPM and status use queue
depth ten and publish on successful SPI exchanges, including exchanges that
do not carry live throttle. ``limits_status`` is ``0`` pending, ``1`` applied,
``2`` rejected, or ``3`` unconfirmed. The host increments the dropped-frame and
timeout counters when it sees the corresponding firmware event bits. The
current host also increments ``watchdog_reset_count`` on every received
telemetry frame carrying that flag. Because the firmware holds the flag for
the entire boot after a watchdog reset, that count can grow during one boot.

Parameters
----------

.. list-table::
   :header-rows: 1
   :widths: 30 23 47

   * - Parameter
     - Node default
     - Valid values and purpose
   * - ``motor_pole_pairs``
     - ``7``
     - Integer 1–255. Converts electrical speed to mechanical RPM.
   * - ``spi_bus``, ``cs``
     - ``0``, ``0``
     - Bus 0 supports chip selects 0–1. Bus 1 supports 0–2. Each pair maps to
       ``/dev/spidev<bus>.<cs>``.
   * - ``spi_speed``
     - ``1000000``
     - Integer 100,000–1,000,000 Hz. The hardware YAML uses 100,000 Hz.
   * - ``send_rate_hz``
     - ``100``
     - Integer 25–500 Hz. Schedules the periodic SPI exchange.
   * - ``command_timeout_ms``
     - ``500``
     - Positive integer milliseconds. Maximum age of a ROS throttle command.
   * - ``soft_current_limit_milliamps``
     - ``40000``
     - Integer 1–40,000 mA. Firmware soft supply-current limit. Requires a
       firmware build with power protection enabled to affect limiting.
   * - ``thruster_cap``
     - Eight values of ``1000``
     - Eight integers 0–1,000 in channel order. These are DShot magnitude
       steps per direction. Zero disables throttle for that channel.
   * - ``full_scale_rise_time_ms``
     - ``1000``
     - Integer 1,000–10,000 ms. Firmware full-scale throttle rise time.
   * - ``throttle_topic``, ``rpm_topic``, ``status_topic``
     - ``motor/throttle``, ``motor/RPM``, ``motor/status``
     - Relative input and output names unless configured with a leading slash.
   * - ``internal_reference_volts``
     - ``1.21``
     - VREFINT voltage used to estimate the STM32 ADC supply voltage.
   * - ``supply_current_zero_volts``, ``esc_1_current_zero_volts``,
       ``esc_2_current_zero_volts``
     - ``0.0`` each
     - ADC pin voltage at zero current for the respective channel.
   * - ``supply_current_volts_per_amp``, ``esc_1_current_volts_per_amp``,
       ``esc_2_current_volts_per_amp``
     - ``0.0`` each
     - ADC pin sensitivity. Zero marks the channel uncalibrated.

The three throttle-limit parameters support live changes. A successful ROS
parameter update accepts the configuration on the host. The controller sends
neutral while the new settings are pending and waits for firmware feedback
before accepting fresh throttle. The remaining settings are used at node
startup.

The ADC conversion estimates the analog supply voltage with
``VDDA = internal_reference_volts × 4095 / raw_reference_code``. It then uses
``pin_voltage = VDDA × ADC_code / 4095`` and
``current = (pin_voltage − zero_volts) / volts_per_amp``. A zero VREFINT code
means the voltage and current outputs are unavailable. An uncalibrated
current channel also publishes ``NaN``. ``controller_supply_volts`` estimates
the ADC supply rail. The firmware uses a separate current conversion for
motor protection.
