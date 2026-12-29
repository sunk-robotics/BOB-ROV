#pragma once

#include <chrono>
#include <cstdint>
#include <mutex>

namespace comms
{
  /// Tracks the freshness and sequence of control frames using a steady clock.
  /// Each operation synchronizes access to the watchdog state.
  class CommandWatchdog
  {
   public:
    /// @param timeout Maximum accepted-frame age before expiry, in milliseconds.
    explicit CommandWatchdog(std::chrono::milliseconds timeout) : timeout_(timeout) {}

    /// Clear the last acceptance and reset the sequence baseline to zero.
    void reset()
    {
      std::lock_guard lock(mutex_);
      last_sequence_ = 0;
      has_command_ = false;
    }

    /// @param sequence Sequence from a decoded frame for the current peer.
    /// @return True if the sequence exceeds the baseline or last accepted sequence.
    /// A rejected frame leaves the timer unchanged.
    [[nodiscard]] bool accept(std::uint64_t sequence)
    {
      std::lock_guard lock(mutex_);
      if (sequence <= last_sequence_)
        return false;
      last_sequence_ = sequence;
      last_accepted_at_ = std::chrono::steady_clock::now();
      has_command_ = true;
      return true;
    }

    /// @return True before the first acceptance or when the last accepted frame
    /// is strictly older than the timeout.
    [[nodiscard]] bool expired() const
    {
      std::lock_guard lock(mutex_);
      return !has_command_ || std::chrono::steady_clock::now() - last_accepted_at_ > timeout_;
    }

   private:
    const std::chrono::milliseconds timeout_;
    mutable std::mutex mutex_;
    std::uint64_t last_sequence_ = 0;
    std::chrono::steady_clock::time_point last_accepted_at_{};
    bool has_command_ = false;
  };
}  // namespace comms
