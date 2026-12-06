#pragma once
#include <cstdint>

namespace vanity {

// ============================================================================
// Datasheet-Verified Raspberry Pi Pico / Pico 2 Pin Assignments
// See docs/WIRING.md for physical pin numbers and electrical ratings.
// ============================================================================
struct PinConfig {
  static constexpr uint8_t kI2cSdaPin       = 4;   // Physical Pin 6  (I2C0 SDA -> BH1750 SDA)
  static constexpr uint8_t kI2cSclPin       = 5;   // Physical Pin 7  (I2C0 SCL -> BH1750 SCL)
  static constexpr uint8_t kRadarUartTxPin  = 8;   // Physical Pin 11 (UART1 TX -> HLK-LD2410C RX)
  static constexpr uint8_t kRadarUartRxPin  = 9;   // Physical Pin 12 (UART1 RX -> HLK-LD2410C TX)
  static constexpr uint8_t kRadarOutPin     = 14;  // Physical Pin 19 (HLK-LD2410C OUT backup)
  static constexpr uint8_t kMosfetCtrlPin   = 15;  // Physical Pin 20 (HIGH = ON, LOW = 2s cutoff)
  static constexpr uint8_t kTestButtonPin   = 16;  // Physical Pin 21 (Active-LOW manual test)
  static constexpr uint8_t kStatusLedPin    = 25;  // Onboard LED (non-W Pico)
};

// ============================================================================
// Sensor Hardware Constants (Verified Against Official Datasheets)
// ============================================================================
struct SensorConfig {
  static constexpr uint8_t  kBh1750Addr         = 0x23;     // ADDR pin = GND/floating (0x5C if VCC)
  static constexpr uint8_t  kBh1750CmdContHRes  = 0x10;     // Continuous H-Resolution (1 lx, 120ms)
  static constexpr uint32_t kI2cBaudHz          = 100000;   // 100 kHz standard mode
  static constexpr uint32_t kRadarBaud          = 256000;   // HLK-LD2410C default 256,000 bps 8N1
};

// ============================================================================
// Tunable Auto-Off Behavior Thresholds
// ============================================================================
struct ControlParams {
  // Presence gating: ignore targets farther than this from the vanity (e.g. bed across room)
  uint16_t maxVanityDistanceCm = 150;
  uint8_t  minStationaryEnergy = 15;       // 0..100 energy threshold for seated stillness
  uint8_t  minMovingEnergy     = 15;       // 0..100 energy threshold for movement
  uint32_t uartStaleFallbackMs = 3000;     // Fall back to GP14 OUT pin if UART silent > 3s

  // Darkness & ceiling-light step-drop detection (mitigates vanity LED self-illumination)
  float    darkLuxThreshold          = 25.0f;  // Below this = definitively dark room
  float    brightResetLuxThreshold   = 60.0f;  // Above this = room bright again (clears step-drop)
  float    stepDropMinRatio          = 0.45f;  // >= 45% sudden drop triggers roomRecentlyDarkened
  float    stepDropMinDeltaLux       = 25.0f;  // Minimum absolute drop in lux
  uint32_t stepDropHoldMs            = 30UL * 60UL * 1000UL; // Remember dark event for 30 min

  // Auto-off vacancy timers
  uint32_t darkVacancyTimeoutMs      = 2UL * 60UL * 1000UL;  // 2 min vacant in dark room -> off
  bool     enableDaytimeFailsafe     = true;
  uint32_t dayVacancyTimeoutMs       = 20UL * 60UL * 1000UL; // 20 min vacant even in daylight -> off

  // MOSFET power-cut pulse & cooldown
  uint32_t powerCutPulseMs           = 2000;   // Hold MOSFET LOW for 2.0s so vanity defaults OFF
  uint32_t postCutCooldownMs         = 10000;  // Minimum guard time after power restoration
};

} // namespace vanity
