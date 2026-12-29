#pragma once

#include <chrono>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <system_error>
#include <variant>

#include "control/motor_controller_driver.hpp"

namespace control
{
  /// Owns the throttle interlock and drives one SPI exchange per tick. Call from one thread at a
  /// time.
  class MotorController
  {
   public:
    using Clock = std::chrono::steady_clock;
    using ReadClock = Clock::time_point() noexcept;

    /// Creates a controller with an SPI transport and an injectable steady clock.
    /// @param bus Shared SPI transport owned by the driver after successful creation.
    /// @param speed SPI clock rate in hertz.
    /// @param motor_pole_pairs Positive pole-pair count used to decode mechanical RPM.
    /// @param command_timeout Maximum permissible age of a throttle command.
    /// @param limits Validated throttle limits to apply before accepting live commands.
    /// @param read_clock Monotonic clock function used for timeout and readiness checks.
    /// @return The controller, an invalid-argument error, or an SPI configuration error.
    [[nodiscard]] static std::expected<std::unique_ptr<MotorController>, std::error_code> create(
        std::shared_ptr<spi::Transport> bus,
        uint32_t speed,
        uint8_t motor_pole_pairs,
        std::chrono::milliseconds command_timeout,
        ThrottleLimits limits,
        ReadClock& read_clock = Clock::now
    );

    /// Accepts a command generated during the current ready period and within the timeout.
    /// @param throttle Eight validated throttle values in controller channel order.
    /// @param age_at_receipt Time elapsed between command generation and receipt.
    /// @param received_at Receipt time on the controller's steady clock.
    /// @return Whether the command replaced the previous demand.
    [[nodiscard]] bool set_desired_throttle(
        const MotorThrottles& throttle,
        std::chrono::nanoseconds age_at_receipt,
        Clock::time_point received_at
    ) noexcept;

    /// Queues one rearm attempt when limits are applied and no attempt is in progress.
    [[nodiscard]] bool request_rearm() noexcept;
    [[nodiscard]] bool requires_rearm() const noexcept;

    enum class LimitsStatus
    {
      pending,
      applied,
      rejected,
      unconfirmed
    };
    void set_limits(ThrottleLimits limits) noexcept;
    [[nodiscard]] LimitsStatus limits_status() const noexcept;

    /// Advances the interlock and exchanges one SPI frame.
    /// @return Telemetry shifted out during the exchange or an SPI or frame error.
    [[nodiscard]] std::expected<MotorTelemetry, std::error_code> exchange() noexcept;

   private:
    enum class State
    {
      waiting_for_neutral,
      ready,
      rearm_required,
      rearm_requested,
      sending_rearm,
      checking_rearm
    };

    struct DesiredThrottle
    {
      MotorThrottles values;
      Clock::time_point generated_at;
    };

    struct PreparingLimits {};

    struct LimitsFeedback
    {
      bool acknowledgement;
      bool watchdog_reset;

      [[nodiscard]] static LimitsFeedback from_telemetry(const MotorTelemetry& telemetry) noexcept;
      bool operator==(const LimitsFeedback&) const noexcept = default;
    };

    struct SendingLimits
    {
      LimitsFeedback previous_feedback;
    };

    struct AwaitingLimits
    {
      ThrottleLimits sent_limits;
      LimitsFeedback previous_feedback;
      bool check_rejection;
      Clock::time_point sent_at;
    };

    struct AppliedLimits
    {
      LimitsFeedback feedback;
    };

    struct RejectedLimits {};

    using LimitsExchange =
        std::variant<PreparingLimits, SendingLimits, AwaitingLimits, AppliedLimits, RejectedLimits>;

    [[nodiscard]] std::expected<MotorTelemetry, std::error_code> exchange_limits() noexcept;

    MotorController(
        std::unique_ptr<MotorControllerDriver> driver,
        std::chrono::milliseconds command_timeout,
        ThrottleLimits limits,
        ReadClock& read_clock
    ) noexcept;

    std::unique_ptr<MotorControllerDriver> driver_;
    const std::chrono::milliseconds command_timeout_;
    ReadClock& read_clock_;
    ThrottleLimits desired_limits_;
    LimitsExchange limits_exchange_{PreparingLimits{}};
    State state_ = State::waiting_for_neutral;
    Clock::time_point ready_since_{};
    std::optional<DesiredThrottle> desired_throttle_;
  };
}  // namespace control
