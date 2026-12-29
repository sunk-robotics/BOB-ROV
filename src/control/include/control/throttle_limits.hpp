#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace control
{
  /// Matches the validation in dshot_link_try_queue_throttle_limits.
  class ThrottleLimits
  {
   public:
    static constexpr int64_t kMaximumSoftCurrentMilliamps = 40'000;
    static constexpr int64_t kMinimumRiseTimeMilliseconds = 1'000;
    static constexpr int64_t kMaximumRiseTimeMilliseconds = 10'000;
    static constexpr int64_t kMaximumThrusterCap = 1'000;  // DShot steps in one direction
    using ThrusterCaps = std::array<uint16_t, 8>;

    static constexpr bool valid_current(int64_t current) noexcept
    {
      return current > 0 && current <= kMaximumSoftCurrentMilliamps;
    }

    static constexpr bool valid_rise_time(int64_t rise_time) noexcept
    {
      return rise_time >= kMinimumRiseTimeMilliseconds && rise_time <= kMaximumRiseTimeMilliseconds;
    }

    static constexpr bool valid_caps(std::span<const int64_t> caps) noexcept
    {
      return caps.size() == ThrusterCaps{}.size() && std::ranges::all_of(caps, [](int64_t cap) {
               return cap >= 0 && cap <= kMaximumThrusterCap;
             });
    }

    [[nodiscard]] static constexpr std::optional<ThrottleLimits>
    create(int64_t current, std::span<const int64_t> caps, int64_t rise_time) noexcept
    {
      if (!valid_current(current) || !valid_caps(caps) || !valid_rise_time(rise_time))
        return std::nullopt;

      ThrusterCaps thruster_caps{};
      std::ranges::copy(caps, thruster_caps.begin());
      return ThrottleLimits{
          static_cast<uint16_t>(current),
          thruster_caps,
          static_cast<uint16_t>(rise_time)
      };
    }

    [[nodiscard]] constexpr uint16_t soft_current_milliamps() const noexcept
    {
      return current_;
    }

    [[nodiscard]] constexpr ThrusterCaps thruster_caps() const noexcept
    {
      return caps_;
    }

    [[nodiscard]] constexpr uint16_t rise_time_milliseconds() const noexcept
    {
      return rise_time_;
    }

    constexpr bool operator==(const ThrottleLimits&) const noexcept = default;

   private:
    constexpr ThrottleLimits(uint16_t current, ThrusterCaps caps, uint16_t rise_time) noexcept
        : current_(current),
          caps_(caps),
          rise_time_(rise_time)
    {}

    uint16_t current_;
    ThrusterCaps caps_;
    uint16_t rise_time_;
  };
}  // namespace control
