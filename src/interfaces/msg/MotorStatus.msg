# Controller interlock state and power telemetry.
uint8 LIMITS_PENDING=0
uint8 LIMITS_APPLIED=1
uint8 LIMITS_REJECTED=2
uint8 LIMITS_UNCONFIRMED=3

# ROS time when the host read the controller telemetry over SPI.
builtin_interfaces/Time stamp

bool fault_latched
bool zero_throttle_required
bool rearm_required
uint8 limits_status

# Telemetry reports counted since the ROS node started.
uint32 dropped_frame_count
uint32 command_timeout_count
# Counts frames carrying the watchdog-reset flag, which persists for the boot after a reset.
uint32 watchdog_reset_count

# NaN where the reading is unavailable or the sensor is not calibrated.
float32 controller_supply_volts
float32 supply_current_amps
float32[2] esc_current_amps

# Raw 12-bit ADC counts in order VREFINT, supply current, ESC 1 current, ESC 2 current.
uint16[4] adc_raw
