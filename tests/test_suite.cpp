#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>

#include "auto_off_controller.hpp"
#include "bh1750_math.hpp"
#include "config.hpp"
#include "ld2410_parser.hpp"

using namespace vanity;

static void testLd2410BinaryProtocol() {
  Ld2410Parser parser;
  RadarFrame frame;

  // Authentic datasheet example frame (23 bytes):
  // Header: F4 F3 F2 F1 | Len: 0D 00 | Type: 02 | Inner: AA
  // Target: 02 (Stationary) | MovDist: 4B 00 (75cm) | MovE: 4F (79)
  // StatDist: 50 00 (80cm)  | StatE: 64 (100)       | DetDist: 50 00 (80cm)
  // InnerTail: 55 00 | Footer: F8 F7 F6 F5
  const uint8_t garbagePrefix[] = {0x00, 0xFF, 0xF4, 0x12, 0xF4, 0xF3};
  const uint8_t validFrame[] = {
    0xF4, 0xF3, 0xF2, 0xF1,
    0x0D, 0x00,
    0x02, 0xAA,
    0x02,
    0x4B, 0x00,
    0x4F,
    0x50, 0x00,
    0x64,
    0x50, 0x00,
    0x55, 0x00,
    0xF8, 0xF7, 0xF6, 0xF5
  };

  for (uint8_t b : garbagePrefix) {
    assert(!parser.feedByte(b, frame));
  }

  bool parsed = false;
  for (uint8_t b : validFrame) {
    if (parser.feedByte(b, frame)) parsed = true;
  }

  assert(parsed);
  assert(frame.valid);
  assert(frame.targetState == RadarTargetState::kStationary);
  assert(frame.movingDistanceCm == 75);
  assert(frame.movingEnergy == 79);
  assert(frame.stationaryDistanceCm == 80);
  assert(frame.stationaryEnergy == 100);
  assert(frame.detectionDistanceCm == 80);

  // Person sitting 80cm from vanity -> PRESENT (max 150cm)
  assert(Ld2410Parser::isPersonAtVanity(frame, 150, 15, 15));

  // Person sleeping in bed 280cm away -> NOT at vanity
  RadarFrame farTarget = frame;
  farTarget.stationaryDistanceCm = 280;
  farTarget.detectionDistanceCm = 280;
  assert(!Ld2410Parser::isPersonAtVanity(farTarget, 150, 15, 15));

  // Corrupt footer should be rejected
  uint8_t badFrame[sizeof(validFrame)];
  for (size_t i = 0; i < sizeof(validFrame); i++) badFrame[i] = validFrame[i];
  badFrame[sizeof(validFrame) - 1] = 0x00;
  bool badParsed = false;
  for (uint8_t b : badFrame) {
    if (parser.feedByte(b, frame)) badParsed = true;
  }
  assert(!badParsed);

  std::printf("[PASS] testLd2410BinaryProtocol\n");
}

static void testBh1750ConversionAndStepDrop() {
  // Datasheet formula: raw / 1.2 (raw = 120 -> 100.0 lx)
  const float lux100 = AmbientLightTracker::rawToLux(0x00, 0x78);
  assert(std::fabs(lux100 - 100.0f) < 0.01f);

  ControlParams params;
  AmbientLightTracker tracker;

  // Room ceiling light is ON (~180 lx)
  for (uint32_t t = 0; t < 5000; t += 250) {
    tracker.update(180.0f, t, params);
  }
  assert(!tracker.isRoomDark(params));
  assert(!tracker.isStepDropLatched());

  // Ceiling light turns OFF, but vanity self-illumination keeps BH1750 at 50 lx (> 25 lx threshold!)
  // Step-drop detector MUST catch the 72% drop (180 -> 50 lx) as room darkened!
  tracker.update(50.0f, 5250, params);
  assert(tracker.isStepDropLatched());
  assert(tracker.isRoomDark(params));

  // Turning ceiling light back ON (170 lx) after >3s resets step-drop latch
  tracker.update(170.0f, 9500, params);
  assert(!tracker.isStepDropLatched());
  assert(!tracker.isRoomDark(params));

  std::printf("[PASS] testBh1750ConversionAndStepDrop\n");
}

static void testAutoOffStateMachine() {
  ControlParams params;
  params.darkVacancyTimeoutMs = 120000; // 2 min
  params.dayVacancyTimeoutMs  = 1200000; // 20 min
  params.powerCutPulseMs      = 2000;
  params.postCutCooldownMs    = 10000;

  AutoOffController ctrl(params);

  // 1) Room dark, person sitting still at vanity -> stays ARMED_IDLE, MOSFET stays ON
  auto out = ctrl.step({1000, true, true, false});
  assert(out.mosfetEnabled);
  assert(out.state == ControllerState::kArmedIdle);

  // 2) Person walks away in dark room -> starts vacancy timer
  out = ctrl.step({2000, false, true, false});
  assert(out.mosfetEnabled);
  assert(out.state == ControllerState::kVacancyTiming);

  // 3) Person returns at 1m50s -> cancels timer cleanly without cutting power
  out = ctrl.step({112000, true, true, false});
  assert(out.mosfetEnabled);
  assert(out.state == ControllerState::kArmedIdle);
  assert(out.totalAutoOffCount == 0);

  // 4) Person leaves again in dark room and stays gone for 2 full minutes -> triggers 2s cutoff
  out = ctrl.step({120000, false, true, false});
  assert(out.state == ControllerState::kVacancyTiming);

  out = ctrl.step({239999, false, true, false});
  assert(out.mosfetEnabled); // Still 1ms short

  out = ctrl.step({240000, false, true, false});
  assert(!out.mosfetEnabled); // MOSFET pulled LOW!
  assert(out.state == ControllerState::kCuttingPower);

  // 5) After 2000ms cutoff pulse, MOSFET restores HIGH (vanity stays OFF, touch switch live!)
  //    and controller enters COOLDOWN_DISARMED so it never loops all night!
  out = ctrl.step({242000, false, true, false});
  assert(out.mosfetEnabled);
  assert(out.state == ControllerState::kCooldownDisarmed);
  assert(out.totalAutoOffCount == 1);

  // 6) Hours later, still dark & vacant -> MUST stay disarmed (no repeated cycling)
  out = ctrl.step({10000000, false, true, false});
  assert(out.mosfetEnabled);
  assert(out.state == ControllerState::kCooldownDisarmed);
  assert(out.totalAutoOffCount == 1);

  // 7) Next morning, person sits down at vanity -> re-arms cleanly!
  out = ctrl.step({10001000, true, false, false});
  assert(out.mosfetEnabled);
  assert(out.state == ControllerState::kArmedIdle);

  // 8) Manual test button triggers immediate 2s power cut regardless of occupancy
  out = ctrl.step({10002000, true, false, true});
  assert(!out.mosfetEnabled);
  assert(out.state == ControllerState::kCuttingPower);

  out = ctrl.step({10004000, true, false, false});
  assert(out.mosfetEnabled);
  assert(out.totalAutoOffCount == 2);

  std::printf("[PASS] testAutoOffStateMachine\n");
}

int main() {
  testLd2410BinaryProtocol();
  testBh1750ConversionAndStepDrop();
  testAutoOffStateMachine();
  std::printf("\nAll vanity-auto-off host tests passed!\n");
  return 0;
}
