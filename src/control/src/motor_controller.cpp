#include "control/motor_controller.hpp"

#include <utility>

namespace control
{
  std::expected<std::unique_ptr<MotorController>, std::error_code> MotorController::create(
      std::shared_ptr<spi::Transport> bus,
      uint32_t speed,
      uint8_t motor_pole_pairs,
      std::chrono::milliseconds command_timeout,
      ThrottleLimits limits,
      ReadClock& read_clock
  )
  {
    if (!bus || motor_pole_pairs == 0 || command_timeout <= std::chrono::milliseconds::zero())
      return std::unexpected(std::make_error_code(std::errc::invalid_argument));

    auto driver = MotorControllerDriver::create(std::move(bus), speed, motor_pole_pairs);
    if (!driver)
      return std::unexpected(driver.error());

    return std::unique_ptr<MotorController>(
        new MotorController(std::move(*driver), command_timeout, limits, read_clock)
    );
  }

  MotorController::MotorController(
      std::unique_ptr<MotorControllerDriver> driver,
      std::chrono::milliseconds command_timeout,
      ThrottleLimits limits,
      ReadClock& read_clock
  ) noexcept
      : driver_(std::move(driver)),
        command_timeout_(command_timeout),
        read_clock_(read_clock),
        desired_limits_(limits)
  {}

  bool MotorController::set_desired_throttle(
      const MotorThrottles& throttle,
      std::chrono::nanoseconds age_at_receipt,
      Clock::time_point received_at
  ) noexcept
  {
    const auto now = read_clock_();
    if (state_ != State::ready || received_at > now
        || age_at_receipt < std::chrono::nanoseconds::zero()
        || age_at_receipt >= received_at - ready_since_)
    {
      return false;
    }

    const auto generated_at = received_at - std::chrono::ceil<Clock::duration>(age_at_receipt);
    if (std::chrono::duration_cast<std::chrono::milliseconds>(now - generated_at)
        >= command_timeout_)
      return false;

    desired_throttle_ = DesiredThrottle{throttle, generated_at};
    return true;
  }

  bool MotorController::request_rearm() noexcept
  {
    if (!std::holds_alternative<AppliedLimits>(limits_exchange_) || state_ == State::rearm_requested
        || state_ == State::sending_rearm || state_ == State::checking_rearm)
    {
      return false;
    }

    desired_throttle_.reset();
    state_ = State::rearm_requested;
    return true;
  }

  bool MotorController::requires_rearm() const noexcept
  {
    return state_ == State::rearm_required;
  }

  void MotorController::set_limits(ThrottleLimits limits) noexcept
  {
    if (limits == desired_limits_)
      return;

    desired_limits_ = limits;
    desired_throttle_.reset();
    if (state_ == State::ready)
      state_ = State::waiting_for_neutral;
    else if (state_ != State::waiting_for_neutral)
      state_ = State::rearm_required;

    if (!std::holds_alternative<AwaitingLimits>(limits_exchange_))
      limits_exchange_ = PreparingLimits{};
  }

  MotorController::LimitsStatus MotorController::limits_status() const noexcept
  {
    using namespace std::chrono_literals;
    if (std::holds_alternative<AppliedLimits>(limits_exchange_))
      return LimitsStatus::applied;
    if (std::holds_alternative<RejectedLimits>(limits_exchange_))
      return LimitsStatus::rejected;
    if (const auto* awaiting = std::get_if<AwaitingLimits>(&limits_exchange_);
        awaiting && read_clock_() - awaiting->sent_at >= 100ms)
      return LimitsStatus::unconfirmed;
    return LimitsStatus::pending;
  }

  MotorController::LimitsFeedback MotorController::LimitsFeedback::from_telemetry(
      const MotorTelemetry& telemetry
  ) noexcept
  {
    return {
        telemetry.has(MotorTelemetry::kLimitsAcknowledgement),
        telemetry.has(MotorTelemetry::kWatchdogReset)
    };
  }

  std::expected<MotorTelemetry, std::error_code> MotorController::exchange_limits() noexcept
  {
    if (const auto* sending = std::get_if<SendingLimits>(&limits_exchange_)) {
      const auto telemetry = driver_->send_limits(desired_limits_);
      const auto previous_feedback =
          telemetry ? LimitsFeedback::from_telemetry(*telemetry) : sending->previous_feedback;
      // A failed exchange can still have delivered the outgoing frame.
      limits_exchange_ =
          AwaitingLimits{desired_limits_, previous_feedback, telemetry.has_value(), read_clock_()};
      return telemetry;
    }

    const auto telemetry = driver_->send_throttle({});
    auto* awaiting = std::get_if<AwaitingLimits>(&limits_exchange_);
    if (!telemetry) {
      if (awaiting)
        awaiting->check_rejection = false;
      return telemetry;
    }

    if (telemetry->has(MotorTelemetry::kFaultLatched)
        || telemetry->has(MotorTelemetry::kCommandTimeout))
      state_ = State::rearm_required;

    const auto feedback = LimitsFeedback::from_telemetry(*telemetry);
    if (std::holds_alternative<PreparingLimits>(limits_exchange_)) {
      limits_exchange_ = SendingLimits{feedback};
    } else if (awaiting) {
      if (feedback.watchdog_reset != awaiting->previous_feedback.watchdog_reset) {
        // The new boot discarded the previous limits and acknowledgement.
        limits_exchange_ = SendingLimits{feedback};
      } else if (feedback.acknowledgement != awaiting->previous_feedback.acknowledgement) {
        if (awaiting->sent_limits == desired_limits_)
          limits_exchange_ = AppliedLimits{feedback};
        else
          limits_exchange_ = SendingLimits{feedback};
      } else if (awaiting->check_rejection && telemetry->has(MotorTelemetry::kFrameDropped)) {
        if (awaiting->sent_limits == desired_limits_)
          limits_exchange_ = RejectedLimits{};
        else
          limits_exchange_ = SendingLimits{feedback};
      } else {
        awaiting->check_rejection = false;
      }
    }
    return telemetry;
  }

  std::expected<MotorTelemetry, std::error_code> MotorController::exchange() noexcept
  {
    if (!std::holds_alternative<AppliedLimits>(limits_exchange_))
      return exchange_limits();

    if (state_ == State::sending_rearm) {
      const auto telemetry = driver_->re_arm();
      // SPI shifts out the previous status while receiving the rearm command.
      state_ = telemetry ? State::checking_rearm : State::rearm_required;
      return telemetry;
    }

    if (desired_throttle_
        && std::chrono::duration_cast<std::chrono::milliseconds>(
               read_clock_() - desired_throttle_->generated_at
           ) >= command_timeout_)
    {
      desired_throttle_.reset();
    }

    const auto telemetry = driver_->send_throttle(
        state_ == State::ready && desired_throttle_ ? desired_throttle_->values : MotorThrottles{}
    );
    if (!telemetry) {
      desired_throttle_.reset();
      limits_exchange_ = PreparingLimits{};
      state_ = (state_ == State::ready || state_ == State::waiting_for_neutral)
                 ? State::waiting_for_neutral
                 : State::rearm_required;
      return telemetry;
    }

    const bool controller_fault = telemetry->has(MotorTelemetry::kFaultLatched)
                               || telemetry->has(MotorTelemetry::kCommandTimeout);
    if (LimitsFeedback::from_telemetry(*telemetry)
            != std::get<AppliedLimits>(limits_exchange_).feedback
        || (state_ == State::ready && controller_fault))
    {
      // Reapply volatile limits before rearm if the controller may have restarted.
      limits_exchange_ = PreparingLimits{};
      desired_throttle_.reset();
      state_ = state_ == State::ready && !controller_fault ? State::waiting_for_neutral
                                                           : State::rearm_required;
      return telemetry;
    }

    if (state_ == State::rearm_requested) {
      // Firmware ignores consecutive rearm frames. Send neutral before each attempt.
      state_ = State::sending_rearm;
    } else if (controller_fault) {
      desired_throttle_.reset();
      state_ = State::rearm_required;
    } else if (state_ == State::checking_rearm) {
      // This reply reports the rearm result. A later reply must confirm the neutral frame.
      state_ = telemetry->has(MotorTelemetry::kFrameDropped) ? State::rearm_required
                                                             : State::waiting_for_neutral;
    } else if (state_ != State::rearm_required) {
      if (telemetry->has(MotorTelemetry::kZeroThrottleRequired)) {
        desired_throttle_.reset();
        state_ = State::waiting_for_neutral;
      } else if (
          state_ == State::waiting_for_neutral && !telemetry->has(MotorTelemetry::kFrameDropped)
      )
      {
        state_ = State::ready;
        ready_since_ = read_clock_();
      }
    }
    return telemetry;
  }
}  // namespace control
