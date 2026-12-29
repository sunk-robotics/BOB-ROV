#pragma once

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <source_location>
#include <utility>
#include <vector>

#include "i2c/transport.hpp"

namespace i2c::testing
{
  /// Replays a single-threaded test script. Unexpected or unconsumed operations fail the test.
  class ScriptedTransport final : public Transport
  {
   public:
    ScriptedTransport() = default;
    ScriptedTransport(const ScriptedTransport&) = delete;
    ScriptedTransport& operator=(const ScriptedTransport&) = delete;

    enum class Operation
    {
      read,
      write,
      transfer
    };

    /// The reply size is the expected receive length, including for a scripted failure.
    void expect(
        Operation operation,
        uint8_t address,
        std::vector<uint8_t> command,
        std::vector<uint8_t> reply,
        std::error_code error = {},
        std::source_location location = std::source_location::current()
    )
    {
      script_.push_back(
          {operation, address, std::move(command), std::move(reply), error, location}
      );
    }

    ~ScriptedTransport() override
    {
      if (!script_.empty())
        fail("Unconsumed operation");
    }

    [[nodiscard]] std::expected<void, std::error_code>
    read(uint8_t address, std::span<uint8_t> receive_buffer) noexcept override
    {
      return run(Operation::read, address, {}, receive_buffer);
    }

    [[nodiscard]] std::expected<void, std::error_code>
    write(uint8_t address, std::span<const uint8_t> transmit_buffer) noexcept override
    {
      return run(Operation::write, address, transmit_buffer, {});
    }

    [[nodiscard]] std::expected<void, std::error_code> transfer(
        uint8_t address,
        std::span<const uint8_t> transmit_buffer,
        std::span<uint8_t> receive_buffer
    ) noexcept override
    {
      return run(Operation::transfer, address, transmit_buffer, receive_buffer);
    }

   private:
    struct Expectation
    {
      Operation operation;
      uint8_t address;
      std::vector<uint8_t> command;
      std::vector<uint8_t> reply;
      std::error_code error;
      std::source_location location;
    };

    [[nodiscard]] std::expected<void, std::error_code> run(
        Operation operation,
        uint8_t address,
        std::span<const uint8_t> transmit_buffer,
        std::span<uint8_t> receive_buffer
    ) noexcept
    {
      if (script_.empty())
        fail("Unexpected operation");

      const auto& expectation = script_.front();
      if (expectation.operation != operation || expectation.address != address
          || expectation.reply.size() != receive_buffer.size()
          || !std::ranges::equal(expectation.command, transmit_buffer))
      {
        fail("Operation differs from the script");
      }

      const auto error = expectation.error;
      if (!error)
        std::ranges::copy(expectation.reply, receive_buffer.begin());
      script_.pop_front();
      if (error)
        return std::unexpected(error);
      return {};
    }

    [[noreturn]] void fail(const char* reason) const noexcept
    {
      std::fprintf(stderr, "I2C script failed: %s\n", reason);
      if (!script_.empty()) {
        const auto& location = script_.front().location;
        std::fprintf(stderr, "Next expectation: %s:%u\n", location.file_name(), location.line());
      }
      std::abort();
    }

    std::deque<Expectation> script_;
  };
}  // namespace i2c::testing
