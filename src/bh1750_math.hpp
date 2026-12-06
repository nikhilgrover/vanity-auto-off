#pragma once
#include <cstdint>
#include "config.hpp"

namespace vanity {

/**
 * Pure C++17 BH1750 illuminance conversion & ceiling-light step-drop tracker.
 *
 * Datasheet formula (Continuous H-Resolution mode 0x10):
 *   lux = raw_u16 / 1.2
 *
 * Step-drop edge detection solves self-illumination: even if the vanity's own LEDs keep
 * the BH1750 reading at ~45 lx after the bedroom overhead light turns off (e.g. 200 -> 45 lx),
 * the sharp drop is recognized as "room darkened".
 */
class AmbientLightTracker {
public:
  static float rawToLux(uint8_t highByte, uint8_t lowByte) {
    const uint16_t raw = (static_cast<uint16_t>(highByte) << 8) | lowByte;
    return static_cast<float>(raw) / 1.2f;
  }

  void update(float lux, uint32_t nowMs, const ControlParams& params) {
    currentLux_ = lux;

    if (!initialized_) {
      baselineLux_ = lux;
      initialized_ = true;
    }

    // Detect sharp downward edge relative to slow-moving ambient baseline
    const float delta = baselineLux_ - lux;
    if (baselineLux_ > 1.0f &&
        delta >= params.stepDropMinDeltaLux &&
        (delta / baselineLux_) >= params.stepDropMinRatio) {
      roomRecentlyDarkened_ = true;
      darkenedAtMs_ = nowMs;
      // Snap baseline down immediately so we don't re-trigger on subsequent samples
      baselineLux_ = lux;
    } else {
      // Exponential moving average tracks slow daylight / lamp changes cleanly
      // Rise faster than fall so turning ceiling light ON immediately resets baseline
      const float alpha = (lux > baselineLux_) ? 0.25f : 0.04f;
      baselineLux_ = baselineLux_ * (1.0f - alpha) + lux * alpha;
    }

    // Clear step-drop latch if room clearly became bright again or hold window expired
    if (roomRecentlyDarkened_) {
      if (lux >= params.brightResetLuxThreshold && (nowMs - darkenedAtMs_) > 3000) {
        roomRecentlyDarkened_ = false;
      } else if ((nowMs - darkenedAtMs_) >= params.stepDropHoldMs) {
        roomRecentlyDarkened_ = false;
      }
    }
  }

  bool isRoomDark(const ControlParams& params) const {
    return currentLux_ <= params.darkLuxThreshold || roomRecentlyDarkened_;
  }

  bool isStepDropLatched() const { return roomRecentlyDarkened_; }
  float currentLux() const { return currentLux_; }
  float baselineLux() const { return baselineLux_; }

  void clearStepDrop() { roomRecentlyDarkened_ = false; }

private:
  bool     initialized_ = false;
  float    currentLux_ = 0.0f;
  float    baselineLux_ = 0.0f;
  bool     roomRecentlyDarkened_ = false;
  uint32_t darkenedAtMs_ = 0;
};

} // namespace vanity
