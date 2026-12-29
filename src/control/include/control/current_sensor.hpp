#pragma once

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace control
{
  /// The ADC's full-scale voltage, recovered from its reading of the internal reference.
  class AdcReference
  {
   public:
    static constexpr uint16_t kFullScaleCode = 4'095;

    [[nodiscard]] static std::optional<AdcReference> from_internal_reference(
        uint16_t internal_reference_code, float internal_reference_volts
    ) noexcept
    {
      if (internal_reference_code == 0 || internal_reference_code > kFullScaleCode
          || !(internal_reference_volts > 0.0F))
        return std::nullopt;
      return AdcReference{
          internal_reference_volts * static_cast<float>(kFullScaleCode)
          / static_cast<float>(internal_reference_code)
      };
    }

    [[nodiscard]] float supply_volts() const noexcept
    {
      return supply_volts_;
    }

    [[nodiscard]] float pin_volts(uint16_t code) const noexcept
    {
      return supply_volts_ * static_cast<float>(code) / static_cast<float>(kFullScaleCode);
    }

   private:
    explicit AdcReference(float supply_volts) noexcept : supply_volts_(supply_volts) {}

    float supply_volts_;
  };

  /// A sensor whose voltage at the ADC pin is linear in current.
  class LinearCurrentSensor
  {
   public:
    /// Empty when uncalibrated, which is written as zero volts per amp.
    [[nodiscard]] static std::optional<LinearCurrentSensor> create(
        float zero_current_volts, float volts_per_amp
    ) noexcept
    {
      if (!std::isfinite(zero_current_volts) || !std::isfinite(volts_per_amp)
          || volts_per_amp == 0.0F)
        return std::nullopt;
      return LinearCurrentSensor{zero_current_volts, volts_per_amp};
    }

    [[nodiscard]] float amps(float pin_volts) const noexcept
    {
      return (pin_volts - zero_current_volts_) / volts_per_amp_;
    }

   private:
    LinearCurrentSensor(float zero_current_volts, float volts_per_amp) noexcept
        : zero_current_volts_(zero_current_volts),
          volts_per_amp_(volts_per_amp)
    {}

    float zero_current_volts_;
    float volts_per_amp_;
  };

  [[nodiscard]] inline float current_or_nan(
      const std::optional<LinearCurrentSensor>& sensor,
      const std::optional<AdcReference>& reference,
      uint16_t code
  ) noexcept
  {
    if (!sensor || !reference)
      return std::numeric_limits<float>::quiet_NaN();
    return sensor->amps(reference->pin_volts(code));
  }
}  // namespace control
