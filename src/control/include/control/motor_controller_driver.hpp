#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <expected>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>

#include "control/throttle_limits.hpp"
#include "spi/transport.hpp"

enum class MotorControllerErrorCode : uint8_t
{
  invalid_throttle_value = 1,
  crc_failed = 2,
  empty_telemetry
};

class MotorControllerErrorCategory : public std::error_category
{
 public:
  [[nodiscard]] const char* name() const noexcept override
  {
    return "MotorController";
  }

  [[nodiscard]] std::string message(int ev) const noexcept override
  {
    switch (static_cast<MotorControllerErrorCode>(ev)) {
      case MotorControllerErrorCode::invalid_throttle_value:
        return "Provided throttle value exceeded range of [-1.0, 1.0]";
      case MotorControllerErrorCode::crc_failed:
        return "Returned crc value is incorrect";
      case MotorControllerErrorCode::empty_telemetry:
        return "Controller returned an all-zero telemetry frame";
      default:
        return "Unknown motor controller error!";
    }
  }
};

inline const MotorControllerErrorCategory& motor_controller_error_category()
{
  static MotorControllerErrorCategory instance;
  return instance;
}

inline std::error_code make_error_code(MotorControllerErrorCode e) noexcept
{
  return {static_cast<int>(e), motor_controller_error_category()};
}

namespace std
{
  template<>
  struct is_error_code_enum<MotorControllerErrorCode> : true_type {};
}  // namespace std

// Matches the firmware's spi_frame.h
struct MotorTelemetry
{
  static constexpr uint8_t kFaultLatched = 1u << 0;
  static constexpr uint8_t kZeroThrottleRequired = 1u << 1;
  static constexpr uint8_t kFrameDropped = 1u << 2;
  static constexpr uint8_t kCommandTimeout = 1u << 3;
  static constexpr uint8_t kWatchdogReset = 1u << 4;
  static constexpr uint8_t kLimitsAcknowledgement = 1u << 5;

  uint8_t status;
  uint8_t sequence;
  std::array<float, 8> rpm;  // NaN where there is no valid reading
  // Raw ADC codes: VREFINT, supply current, ESC 1, ESC 2
  std::array<uint16_t, 4> adc;

  [[nodiscard]] bool has(uint8_t flag) const noexcept
  {
    return (status & flag) != 0;
  }
};

/// Finite normalized throttle in [-1, 1], with zero commanding stop.
class Throttle
{
  public:
    Throttle() noexcept : value_(0.0F) {}

    [[nodiscard]] static std::optional<Throttle> from_value(float value) noexcept {
      // Written this way so that NaN is rejected too.
      if (!(value >= -1.0F && value <= 1.0F))
        return {};

      return Throttle(value);
    }

  [[nodiscard]] float value() const noexcept {
    return value_;
  }

  private:
    explicit Throttle(float throttle) noexcept : value_(throttle) {}

    float value_;
};

using MotorThrottles = std::array<Throttle, 8>;

/// Encodes host commands and decodes telemetry for the STM32 motor controller's SPI link.
class MotorControllerDriver
{
 public:
  MotorControllerDriver(const MotorControllerDriver&) = delete;
  MotorControllerDriver& operator=(const MotorControllerDriver&) = delete;

  /// Configures the transport for the STM32 SPI link.
  /// @pre bus is non-null and motor_pole_pairs is positive.
  /// @param bus Shared SPI transport for subsequent frame exchanges.
  /// @param speed SPI clock rate in hertz.
  /// @param motor_pole_pairs Motor pole pairs used for mechanical RPM conversion.
  /// @return The driver or the error reported by the SPI transport.
  [[nodiscard]] static std::expected<std::unique_ptr<MotorControllerDriver>, std::error_code>
  create(std::shared_ptr<spi::Transport> bus, uint32_t speed, uint8_t motor_pole_pairs) noexcept
  {
    auto result = bus->configure(kModeFlags, 8, speed);
    if (!result)
      return std::unexpected(result.error());

    return std::unique_ptr<MotorControllerDriver>(
        new MotorControllerDriver(std::move(bus), motor_pole_pairs)
    );
  }

  /// Sends eight normalized throttle values in controller channel order.
  /// @return The previously prepared firmware telemetry or a transfer or frame error.
  std::expected<MotorTelemetry, std::error_code> send_throttle(
      const MotorThrottles& throttles
  ) noexcept
  {
    std::array<uint16_t, 8> words;
    for (uint8_t i = 0; i < 8; ++i) {
      words[i] = to_dshot_word(throttles[i].value());
    }
    return transfer(words, kCommandThrottle);
  }

  /// Sends one rearm request with all throttle words set to zero.
  /// @return The previously prepared firmware telemetry or a transfer or frame error.
  std::expected<MotorTelemetry, std::error_code> re_arm() noexcept
  {
    return transfer({}, kCommandRearm);
  }

  /// Sends a limits update. Its acknowledgement arrives in a subsequent exchange.
  /// @return The previously prepared firmware telemetry or a transfer or frame error.
  [[nodiscard]] std::expected<MotorTelemetry, std::error_code> send_limits(
      const control::ThrottleLimits& limits
  ) noexcept
  {
    Frame frame{};
    frame[0] = kCommandLimits;
    frame[1] = static_cast<uint8_t>(limits.soft_current_milliamps() >> 8);
    frame[2] = static_cast<uint8_t>(limits.soft_current_milliamps());
    const auto thruster_caps = limits.thruster_caps();
    pack_11bit(thruster_caps, std::span<uint8_t, 11>(frame.data() + 3, 11));
    frame[14] = static_cast<uint8_t>(limits.rise_time_milliseconds() >> 8);
    frame[15] = static_cast<uint8_t>(limits.rise_time_milliseconds());
    return transfer_frame(frame);
  }

 private:
  explicit MotorControllerDriver(std::shared_ptr<spi::Transport> bus, uint8_t motor_pole_pairs)
      : bus_(std::move(bus)),
        motor_pole_pairs_(motor_pole_pairs)
  {}

  // 21 data bytes and the CRC, in both directions
  static constexpr size_t kDataLength = 21;
  static constexpr size_t kFrameLength = kDataLength + 1;
  using Frame = std::array<uint8_t, kFrameLength>;

  // Big-endian uint32 in the last four data bytes of every command frame.
  static constexpr size_t kFrameCounterOffset = kDataLength - 4;

  static constexpr uint8_t kCommandThrottle = 0x5A;
  static constexpr uint8_t kCommandRearm = 0xA5;
  static constexpr uint8_t kCommandLimits = 0xC3;

  // DShot 3D mode: 0 is stop, 48-1047 is one direction, 1048-2047 the other.
  static uint16_t to_dshot_word(float throttle) noexcept
  {
    if (throttle == 0.0F)
      return 0;
    const uint16_t minimum = throttle > 0.0F ? 1'048 : 48;
    return minimum + static_cast<uint16_t>(std::lround(std::fabs(throttle) * 999.0F));
  }

  std::expected<MotorTelemetry, std::error_code> transfer(
      const std::array<uint16_t, 8>& words,
      uint8_t command_byte
  ) noexcept
  {
    // Command layout: byte 0 command, bytes 1-11 throttle, the rest zero until the frame counter
    Frame write_buf{};
    write_buf[0] = command_byte;
    pack_11bit(words, std::span<uint8_t, 11>(write_buf.data() + 1, 11));
    return transfer_frame(write_buf);
  }

  std::expected<MotorTelemetry, std::error_code> transfer_frame(Frame& write_buf) noexcept
  {
    // Stamped here so that no command can be sent without it. A failed transfer uses up its number.
    ++frame_counter_;
    for (size_t byte_index = 0; byte_index < sizeof(frame_counter_); ++byte_index) {
      write_buf[kFrameCounterOffset + byte_index] =
          static_cast<uint8_t>(frame_counter_ >> (8 * (sizeof(frame_counter_) - 1 - byte_index)));
    }
    write_buf[kDataLength] = crc8(std::span<const uint8_t, kDataLength>(write_buf.data(), kDataLength));

    std::array<uint8_t, kFrameLength> read_buf{};
    auto result = bus_->transfer(read_buf, write_buf);
    if (!result)
      return std::unexpected(result.error());

    // An unresponsive slave can return zeros without an SPI error. Those bytes also pass CRC.
    if (read_buf == decltype(read_buf){})
      return std::unexpected(MotorControllerErrorCode::empty_telemetry);

    if (crc8(std::span<const uint8_t, kDataLength>(read_buf.data(), kDataLength))
        != read_buf[kDataLength])
      return std::unexpected(MotorControllerErrorCode::crc_failed);

    // Telemetry layout: status, valid mask, sequence, 12 bytes eRPM, 6 bytes ADC
    MotorTelemetry telemetry{};
    telemetry.status = read_buf[0];
    const uint8_t valid_mask = read_buf[1];
    telemetry.sequence = read_buf[2];

    std::array<uint16_t, 8> erpm_words;
    unpack_12bit(std::span<const uint8_t, 12>(read_buf.data() + 3, 12), erpm_words);
    for (uint8_t i = 0; i < 8; ++i) {
      telemetry.rpm[i] = (valid_mask & (1u << i)) ? to_rpm(erpm_words[i])
                                                  : std::numeric_limits<float>::quiet_NaN();
    }

    const uint8_t* adc = read_buf.data() + 15;
    for (uint8_t pair = 0; pair < 2; ++pair, adc += 3) {
      telemetry.adc[2 * pair] = (adc[0] << 4) | (adc[1] >> 4);
      telemetry.adc[2 * pair + 1] = ((adc[1] & 0x0F) << 8) | adc[2];
    }

    return telemetry;
  }

  // The word is eeem mmmm mmmm: the electrical period in microseconds is m << e.
  [[nodiscard]] float to_rpm(uint16_t word) const noexcept
  {
    static constexpr uint16_t kStopped = 0x0FFF;
    const uint32_t period_us = static_cast<uint32_t>(word & 0x01FF) << (word >> 9);
    if (word == kStopped)
      return 0.0F;
    if (period_us == 0)
      return std::numeric_limits<float>::quiet_NaN();
    return 60.0e6F / static_cast<float>(period_us) / static_cast<float>(motor_pole_pairs_);
  }

  static uint8_t crc8(std::span<const uint8_t, kDataLength> data) noexcept
  {
    uint8_t crc = kCrcInitVal;
    for (const uint8_t byte : data) {
      crc ^= byte;
      for (uint8_t bit_idx = 0; bit_idx < 8; ++bit_idx) {
        if (crc & 0x80)
          crc = (crc << 1) ^ kCrcPolynomial;
        else
          crc <<= 1;
      }
    }
    return crc;
  }

  static void pack_11bit(std::span<const uint16_t, 8> in, std::span<uint8_t, 11> out) noexcept
  {
    out[0] = in[0] >> 3;
    out[1] = (in[0] << 5) | (in[1] >> 6);
    out[2] = (in[1] << 2) | (in[2] >> 9);
    out[3] = in[2] >> 1;
    out[4] = (in[2] << 7) | (in[3] >> 4);
    out[5] = (in[3] << 4) | (in[4] >> 7);
    out[6] = (in[4] << 1) | (in[5] >> 10);
    out[7] = in[5] >> 2;
    out[8] = (in[5] << 6) | (in[6] >> 5);
    out[9] = (in[6] << 3) | (in[7] >> 8);
    out[10] = in[7];
  }

  static void unpack_12bit(std::span<const uint8_t, 12> in, std::span<uint16_t, 8> out) noexcept
  {
    for (uint8_t pair = 0; pair < 4; ++pair) {
      const uint8_t first = 3 * pair;
      out[2 * pair] = (static_cast<uint16_t>(in[first]) << 4) | (in[first + 1] >> 4);
      out[2 * pair + 1] = (static_cast<uint16_t>(in[first + 1] & 0x0F) << 8) | in[first + 2];
    }
  }

  // SPI mode 0, active-low chip select, MSB first.
  static constexpr uint8_t kModeFlags = 0;

  static constexpr uint8_t kCrcInitVal = 0x0;
  static constexpr uint8_t kCrcPolynomial = 0x83;

  std::shared_ptr<spi::Transport> bus_;
  uint8_t motor_pole_pairs_;
  uint32_t frame_counter_ = 0;  // The first frame sent is number 1
};
