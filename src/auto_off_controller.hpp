#pragma once
#include <cstdint>
#include "config.hpp"

namespace vanity {

enum class ControllerState : uint8_t {
  kArmedIdle = 0,       // Pass-through ON; person present or waiting for dark/vacancy
  kVacancyTiming,       // Pass-through ON; vanity vacant, counting down to auto-off
  kCuttingPower,        // Pass-through OFF (GP15 LOW) for 2.0s to reset vanity lights OFF
  kCooldownDisarmed,    // Pass-through ON; already shut off — wait for person to return to re-arm
};

struct SensorSnapshot {
  uint32_t nowMs = 0;
  bool     personAtVanity = false;
  bool     roomDark = false;
  bool     manualCutoffPressed = false;
};

struct ControllerOutput {
  bool            mosfetEnabled = true; // true -> GP15 HIGH (Pass-Through ON), false -> GP15 LOW (CUT)
  ControllerState state = ControllerState::kArmedIdle;
  uint32_t        vacancyElapsedMs = 0;
  uint32_t        activeTimeoutMs = 0;
  uint32_t        totalAutoOffCount = 0;
};

/**
 * Deterministic Finite State Machine for Option 1 Non-Destructive USB Pass-Through Auto-Off.
 *
 * Guarantees:
 *  - Factory touch switch stays live (GP15 HIGH) at all times except during a 2.0s cutoff pulse.
 *  - Never cuts power while a person is detected at the vanity (stationary or moving).
 *  - Fires only ONCE per occupancy/dark cycle (disarms until a person returns, preventing
 *    repeated power-cycling throughout the night).
 */
class AutoOffController {
public:
  explicit AutoOffController(const ControlParams& params = ControlParams{})
      : params_(params) {}

  ControllerOutput step(const SensorSnapshot& in) {
    // Rising-edge detection on optional manual test button
    const bool manualEdge = in.manualCutoffPressed && !lastManualPressed_;
    lastManualPressed_ = in.manualCutoffPressed;

    if (manualEdge && state_ != ControllerState::kCuttingPower) {
      enterCutPower(in.nowMs);
    }

    switch (state_) {
      case ControllerState::kArmedIdle:
        if (!in.personAtVanity && (in.roomDark || params_.enableDaytimeFailsafe)) {
          state_ = ControllerState::kVacancyTiming;
          vacancyStartMs_ = in.nowMs;
        }
        break;

      case ControllerState::kVacancyTiming: {
        if (in.personAtVanity) {
          state_ = ControllerState::kArmedIdle;
          vacancyStartMs_ = 0;
          break;
        }
        if (!in.roomDark && !params_.enableDaytimeFailsafe) {
          state_ = ControllerState::kArmedIdle;
          vacancyStartMs_ = 0;
          break;
        }

        const uint32_t elapsed = in.nowMs - vacancyStartMs_;
        const uint32_t target = in.roomDark
                                    ? params_.darkVacancyTimeoutMs
                                    : params_.dayVacancyTimeoutMs;
        if (elapsed >= target) {
          enterCutPower(in.nowMs);
        }
        break;
      }

      case ControllerState::kCuttingPower:
        if ((in.nowMs - cutStartMs_) >= params_.powerCutPulseMs) {
          state_ = ControllerState::kCooldownDisarmed;
          cutEndMs_ = in.nowMs;
          autoOffCount_++;
        }
        break;

      case ControllerState::kCooldownDisarmed:
        // Stay disarmed after shutting off lights so we never loop all night.
        // Re-arm once cooldown passes AND a person returns to the vanity.
        if ((in.nowMs - cutEndMs_) >= params_.postCutCooldownMs && in.personAtVanity) {
          state_ = ControllerState::kArmedIdle;
        }
        break;
    }

    ControllerOutput out;
    out.state = state_;
    out.mosfetEnabled = (state_ != ControllerState::kCuttingPower);
    out.totalAutoOffCount = autoOffCount_;
    if (state_ == ControllerState::kVacancyTiming) {
      out.vacancyElapsedMs = in.nowMs - vacancyStartMs_;
      out.activeTimeoutMs = in.roomDark
                                ? params_.darkVacancyTimeoutMs
                                : params_.dayVacancyTimeoutMs;
    }
    return out;
  }

  ControllerState state() const { return state_; }
  const ControlParams& params() const { return params_; }

private:
  void enterCutPower(uint32_t nowMs) {
    state_ = ControllerState::kCuttingPower;
    cutStartMs_ = nowMs;
  }

  ControlParams   params_;
  ControllerState state_ = ControllerState::kArmedIdle;
  uint32_t        vacancyStartMs_ = 0;
  uint32_t        cutStartMs_ = 0;
  uint32_t        cutEndMs_ = 0;
  uint32_t        autoOffCount_ = 0;
  bool            lastManualPressed_ = false;
};

} // namespace vanity
