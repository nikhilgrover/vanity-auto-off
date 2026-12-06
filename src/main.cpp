#include <cstdio>
#include "hardware/gpio.h"
#include "hardware/watchdog.h"
#include "pico/stdlib.h"

#include "auto_off_controller.hpp"
#include "bh1750_math.hpp"
#include "config.hpp"
#include "drivers/bh1750_pico.hpp"
#include "drivers/ld2410_pico.hpp"

namespace {

const char* stateName(vanity::ControllerState s) {
  switch (s) {
    case vanity::ControllerState::kArmedIdle:        return "ARMED_IDLE";
    case vanity::ControllerState::kVacancyTiming:    return "VACANCY_TIMING";
    case vanity::ControllerState::kCuttingPower:     return "CUTTING_POWER";
    case vanity::ControllerState::kCooldownDisarmed: return "COOLDOWN_DISARMED";
  }
  return "UNKNOWN";
}

} // namespace

int main() {
  stdio_init_all();

  // Initialize MOSFET control pin HIGH immediately so vanity touch switch works right on boot.
  // Polarity is identical for both High-Side (SUP53P06-20-E3 + 2N3904) and Low-Side (IRLB8721):
  //   HIGH = Pass-Through ON, LOW = 2.0s Power Cutoff.
  gpio_init(vanity::PinConfig::kMosfetCtrlPin);
  gpio_set_dir(vanity::PinConfig::kMosfetCtrlPin, GPIO_OUT);
  gpio_put(vanity::PinConfig::kMosfetCtrlPin, 1);

  // Optional manual test / force-off pushbutton (active LOW)
  gpio_init(vanity::PinConfig::kTestButtonPin);
  gpio_set_dir(vanity::PinConfig::kTestButtonPin, GPIO_IN);
  gpio_pull_up(vanity::PinConfig::kTestButtonPin);

  // Onboard LED status indicator
  gpio_init(vanity::PinConfig::kStatusLedPin);
  gpio_set_dir(vanity::PinConfig::kStatusLedPin, GPIO_OUT);
  gpio_put(vanity::PinConfig::kStatusLedPin, 0);

  vanity::ControlParams params;
  vanity::Bh1750PicoDriver bh1750;
  vanity::Ld2410PicoDriver ld2410;
  vanity::AmbientLightTracker lightTracker;
  vanity::AutoOffController controller(params);

  const bool bhOk = bh1750.begin();
  ld2410.begin();

  // Hardware watchdog (8 seconds) for unattended 24/7 household reliability
  watchdog_enable(8000, true);

  printf("\n[vanity-auto-off] Booted | BH1750=%s | MaxDist=%ucm | DarkLux<=%.1f\n",
         bhOk ? "OK" : "INIT_FAIL",
         params.maxVanityDistanceCm,
         params.darkLuxThreshold);

  uint32_t lastLuxSampleMs = 0;
  uint32_t lastTelemetryMs = 0;

  while (true) {
    watchdog_update();
    const uint32_t nowMs = to_ms_since_boot(get_absolute_time());

    // 1) Drain 256,000-baud HLK-LD2410C binary radar stream
    ld2410.poll(nowMs);

    // 2) Sample BH1750 ambient lux every 250ms (datasheet integration time = 120ms)
    if (nowMs - lastLuxSampleMs >= 250) {
      lastLuxSampleMs = nowMs;
      float lux = 0.0f;
      if (bh1750.readLux(lux)) {
        lightTracker.update(lux, nowMs, params);
      }
    }

    // 3) Advance deterministic Auto-Off FSM
    vanity::SensorSnapshot snap;
    snap.nowMs = nowMs;
    snap.personAtVanity = ld2410.isPersonAtVanity(nowMs, params);
    snap.roomDark = bh1750.isHealthy() ? lightTracker.isRoomDark(params) : false;
    snap.manualCutoffPressed = !gpio_get(vanity::PinConfig::kTestButtonPin);

    const vanity::ControllerOutput out = controller.step(snap);

    // 4) Drive MOSFET gate/base control pin
    gpio_put(vanity::PinConfig::kMosfetCtrlPin, out.mosfetEnabled ? 1 : 0);

    // Onboard LED: solid ON during power cut, fast blink during vacancy countdown, heartbeat otherwise
    if (out.state == vanity::ControllerState::kCuttingPower) {
      gpio_put(vanity::PinConfig::kStatusLedPin, 1);
    } else if (out.state == vanity::ControllerState::kVacancyTiming) {
      gpio_put(vanity::PinConfig::kStatusLedPin, ((nowMs / 250) % 2) == 0);
    } else {
      gpio_put(vanity::PinConfig::kStatusLedPin, (nowMs % 2000) < 60);
    }

    // 5) Print human-readable USB serial telemetry once per second
    if (nowMs - lastTelemetryMs >= 1000) {
      lastTelemetryMs = nowMs;
      const auto& rf = ld2410.lastFrame();
      printf("[t=%lus] state=%s mosfet=%s | lux=%.1f (base=%.1f dark=%d step=%d) | radar=%s present=%d dist=%ucm movE=%u statE=%u | vac=%lu/%lus | cuts=%lu\n",
             static_cast<unsigned long>(nowMs / 1000),
             stateName(out.state),
             out.mosfetEnabled ? "ON" : "CUT",
             lightTracker.currentLux(),
             lightTracker.baselineLux(),
             snap.roomDark ? 1 : 0,
             lightTracker.isStepDropLatched() ? 1 : 0,
             ld2410.isUartActive(nowMs, params) ? "UART" : "OUT_PIN",
             snap.personAtVanity ? 1 : 0,
             rf.detectionDistanceCm,
             rf.movingEnergy,
             rf.stationaryEnergy,
             static_cast<unsigned long>(out.vacancyElapsedMs / 1000),
             static_cast<unsigned long>(out.activeTimeoutMs / 1000),
             static_cast<unsigned long>(out.totalAutoOffCount));
    }

    sleep_ms(10);
  }
}
