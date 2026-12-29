#pragma once

#include <cstdint>
#include <expected>
#include <span>
#include <system_error>

namespace i2c
{
  /// Byte-oriented I2C operations shared by hardware drivers and test transports.
  /// Callers own the buffers and keep them valid for the duration of the call.
  class Transport
  {
   public:
    virtual ~Transport() = default;

    /// Reads into the caller's buffer at the device's seven-bit address.
    [[nodiscard]] virtual std::expected<void, std::error_code>
    read(uint8_t address, std::span<uint8_t> receive_buffer) noexcept = 0;

    /// Sends the caller's bytes to the device's seven-bit address.
    [[nodiscard]] virtual std::expected<void, std::error_code>
    write(uint8_t address, std::span<const uint8_t> transmit_buffer) noexcept = 0;

    /// Writes then reads from the same address as a combined transaction.
    /// @param address Seven-bit device address without the read/write bit.
    /// @param transmit_buffer Bytes to send before the repeated start.
    /// @param receive_buffer Storage for the bytes read after the repeated start.
    /// @return Success or a transport error.
    [[nodiscard]] virtual std::expected<void, std::error_code> transfer(
        uint8_t address,
        std::span<const uint8_t> transmit_buffer,
        std::span<uint8_t> receive_buffer
    ) noexcept = 0;
  };
}  // namespace i2c
