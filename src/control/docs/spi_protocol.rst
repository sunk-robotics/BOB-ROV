STM32 SPI protocol
==================

The Pi is the SPI master. The STM32 uses SPI2 in slave mode. The link uses
mode 0, active-low chip select, eight-bit transfers, and most-significant bit
first. Both directions use 21 payload bytes followed by one CRC-8 byte, with
polynomial ``0x83`` and initial value ``0x00``. The STM32 uses the peripheral
CRC and the ROS driver computes it in software. During a transaction the STM32
shifts out telemetry prepared earlier, so a command's result appears in a
later reply.

These layouts describe the current companion firmware checkout. The
definitions are in ``Core/Inc/spi_frame.h``, and the host encoder and decoder
are in ``control/motor_controller_driver.hpp``.

Host to firmware
----------------

Byte offsets are zero-based. Unused bytes in the command payload are zero.
Multi-byte integers and packed words are transmitted most-significant bits
first. Every command uses bytes 17–20 for a big-endian host frame counter,
which starts at one and advances on every attempted exchange. The firmware
does not use the counter for command acceptance or replay protection.

.. list-table::
   :header-rows: 1
   :widths: 22 15 63

   * - Command
     - Byte 0
     - Command payload
   * - Throttle
     - ``0x5A``
     - Bytes 1–11 are eight 11-bit DShot words in controller channel order.
       An all-zero throttle frame uses the same command byte.
   * - Rearm
     - ``0xA5``
     - Bytes 1–11 contain eight zero throttle words. The firmware only
       attempts the first of consecutive rearm frames.
   * - Throttle limits
     - ``0xC3``
     - Bytes 1–2 are the big-endian soft current limit in mA. Bytes 3–13
       contain eight 11-bit channel caps. Bytes 14–15 are the big-endian
       full-scale rise time in ms.

The host maps zero throttle to DShot word 0, negative throttle to 48–1047,
and positive throttle to 1048–2047. The sign selects the DShot direction
range. Physical thrust direction depends on the vehicle and ESC setup.

Firmware to host
----------------

.. list-table::
   :header-rows: 1
   :widths: 16 30 54

   * - Bytes
     - Field
     - Decoding
   * - 0
     - Status flags
     - Bit 0 fault latched, bit 1 zero throttle required, bit 2 frame
       dropped, bit 3 command timeout, bit 4 watchdog-reset boot, bit 5
       throttle-limits acknowledgement.
   * - 1
     - Motor validity mask
     - Bit zero corresponds to controller channel zero. A clear bit
       produces ``NaN`` in the corresponding ROS RPM field.
   * - 2
     - Telemetry sequence
     - An eight-bit counter that advances when firmware queues a new
       telemetry payload. The ROS driver decodes it and the node does not
       publish it.
   * - 3–14
     - Electrical periods
     - Eight packed 12-bit DShot telemetry words. For a valid running motor,
       the period in microseconds is the lower nine bits shifted left by the
       upper three. The host computes mechanical RPM as
       ``60,000,000 / (period_microseconds × motor_pole_pairs)``. The valid
       stopped marker ``0xFFF`` maps to zero RPM.
   * - 15–20
     - ADC readings
     - Four packed 12-bit codes in order VREFINT, supply current, ESC 1
       current, and ESC 2 current. The ROS node publishes them as ``adc_raw``.
   * - 21
     - CRC-8
     - Covers payload bytes 0–20.

The firmware marks malformed and missing DShot replies invalid. The ROS
driver also treats a decoded zero electrical period as unavailable. For the
whole telemetry frame, it rejects a failed transfer, incorrect CRC, or an
all-zero reply. The last check catches an unresponsive slave even if the
all-zero data passes the CRC calculation.
