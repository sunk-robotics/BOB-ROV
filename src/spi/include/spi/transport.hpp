#pragma once

#include <cstdint>
#include <expected>
#include <span>
#include <system_error>

namespace spi
{
  /// Synchronous SPI configuration and transfer interface for devices and test transports.
  class Transport
  {
   public:
    virtual ~Transport() = default;

    /// Sets the default settings for transfers.
    /// @param mode_flags Linux SPI mode flags that fit in one byte.
    /// @param bits_per_word Number of bits per SPI word.
    /// @param speed_hertz Requested maximum SPI clock rate in hertz.
    /// @return Success or a configuration error.
    [[nodiscard]] virtual std::expected<void, std::error_code>
    configure(uint8_t mode_flags, uint8_t bits_per_word, uint32_t speed_hertz) noexcept = 0;

    /// Exchanges bytes in both directions in one transaction.
    /// @pre The receive and transmit spans have equal lengths.
    /// @param receive_buffer Caller-owned storage for the incoming bytes.
    /// @param transmit_buffer Caller-owned bytes to shift out during the same transaction.
    /// @return Success or a transfer error.
    [[nodiscard]] virtual std::expected<void, std::error_code> transfer(
        std::span<uint8_t> receive_buffer,
        std::span<const uint8_t> transmit_buffer
    ) noexcept = 0;
  };
}  // namespace spi
