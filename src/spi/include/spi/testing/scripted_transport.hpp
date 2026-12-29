#pragma once

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <source_location>
#include <utility>
#include <variant>
#include <vector>

#include "spi/transport.hpp"

namespace spi::testing
{
  /// Replays a single-threaded test script. Unexpected or unconsumed operations fail the test.
  class ScriptedTransport final : public Transport
  {
   public:
    ScriptedTransport() = default;
    ScriptedTransport(const ScriptedTransport&) = delete;
    ScriptedTransport& operator=(const ScriptedTransport&) = delete;

    void expect_configuration(
        uint8_t mode_flags,
        uint8_t bits_per_word,
        uint32_t speed_hertz,
        std::error_code error = {},
        std::source_location location = std::source_location::current()
    )
    {
      script_.push_back({
          Configuration{mode_flags, bits_per_word, speed_hertz},
          error,
          location
      });
    }

    /// The reply size is the expected receive length, including for a scripted failure.
    void expect_transfer(
        std::vector<uint8_t> command,
        std::vector<uint8_t> reply,
        std::error_code error = {},
        std::source_location location = std::source_location::current()
    )
    {
      script_.push_back({
          Transfer{std::move(command), std::move(reply)},
          error,
          location
      });
    }

    ~ScriptedTransport() override
    {
      if (!script_.empty())
        fail("Unconsumed operation");
    }

    [[nodiscard]] std::expected<void, std::error_code>
    configure(uint8_t mode_flags, uint8_t bits_per_word, uint32_t speed_hertz) noexcept override
    {
      if (script_.empty())
        fail("Unexpected configuration");
      const auto* configuration = std::get_if<Configuration>(&script_.front().operation);
      if (!configuration || configuration->mode_flags != mode_flags
          || configuration->bits_per_word != bits_per_word
          || configuration->speed_hertz != speed_hertz)
      {
        fail("Configuration differs from the script");
      }
      return finish_operation();
    }

    [[nodiscard]] std::expected<void, std::error_code> transfer(
        std::span<uint8_t> receive_buffer,
        std::span<const uint8_t> transmit_buffer
    ) noexcept override
    {
      if (script_.empty())
        fail("Unexpected transfer");
      const auto* transfer = std::get_if<Transfer>(&script_.front().operation);
      if (!transfer || transfer->reply.size() != receive_buffer.size()
          || !std::ranges::equal(transfer->command, transmit_buffer))
      {
        fail("Transfer differs from the script");
      }
      if (!script_.front().error)
        std::ranges::copy(transfer->reply, receive_buffer.begin());
      return finish_operation();
    }

   private:
    struct Configuration
    {
      uint8_t mode_flags;
      uint8_t bits_per_word;
      uint32_t speed_hertz;
    };

    struct Transfer
    {
      std::vector<uint8_t> command;
      std::vector<uint8_t> reply;
    };

    struct Expectation
    {
      std::variant<Configuration, Transfer> operation;
      std::error_code error;
      std::source_location location;
    };

    [[nodiscard]] std::expected<void, std::error_code> finish_operation() noexcept
    {
      const auto error = script_.front().error;
      script_.pop_front();
      if (error)
        return std::unexpected(error);
      return {};
    }

    [[noreturn]] void fail(const char* reason) const noexcept
    {
      std::fprintf(stderr, "SPI script failed: %s\n", reason);
      if (!script_.empty()) {
        const auto& location = script_.front().location;
        std::fprintf(stderr, "Next expectation: %s:%u\n", location.file_name(), location.line());
      }
      std::abort();
    }

    std::deque<Expectation> script_;
  };
}  // namespace spi::testing
