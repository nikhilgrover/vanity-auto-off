#pragma once
#include <cstddef>
#include <cstdint>

namespace vanity {

enum class RadarTargetState : uint8_t {
  kNone               = 0x00,
  kMoving             = 0x01,
  kStationary         = 0x02,
  kMovingAndStationary = 0x03,
};

struct RadarFrame {
  RadarTargetState targetState = RadarTargetState::kNone;
  uint16_t movingDistanceCm     = 0;
  uint8_t  movingEnergy         = 0;
  uint16_t stationaryDistanceCm = 0;
  uint8_t  stationaryEnergy     = 0;
  uint16_t detectionDistanceCm  = 0;
  bool     valid                = false;
};

/**
 * Zero-allocation streaming binary frame parser for the Hi-Link HLK-LD2410C radar.
 *
 * Datasheet Normal-Mode Report Frame (23 bytes total):
 *   Header (4B):       F4 F3 F2 F1
 *   Data Length (2B):  0D 00  (little-endian u16 = 13 bytes)
 *   Data Type (1B):    02     (Normal mode)
 *   Inner Head (1B):   AA
 *   Target State (1B): 00=None, 01=Moving, 02=Stationary, 03=Both
 *   Moving Dist (2B):  u16 LE (cm)
 *   Moving Energy(1B): 0..100
 *   Stat Dist (2B):    u16 LE (cm)
 *   Stat Energy (1B):  0..100
 *   Detect Dist (2B):  u16 LE (cm)
 *   Inner Tail (2B):   55 00
 *   Frame Tail (4B):   F8 F7 F6 F5
 */
class Ld2410Parser {
public:
  static constexpr size_t kMaxPayloadBytes = 64;

  // Feed one byte from UART1; returns true when a complete, validated frame is parsed.
  bool feedByte(uint8_t byte, RadarFrame& outFrame) {
    switch (state_) {
      case State::kSyncHeader:
        if (byte == kFrameHeader[idx_]) {
          idx_++;
          if (idx_ == 4) {
            state_ = State::kReadLenLo;
            idx_ = 0;
          }
        } else {
          idx_ = (byte == kFrameHeader[0]) ? 1 : 0;
        }
        return false;

      case State::kReadLenLo:
        payloadLen_ = byte;
        state_ = State::kReadLenHi;
        return false;

      case State::kReadLenHi:
        payloadLen_ |= static_cast<uint16_t>(byte) << 8;
        if (payloadLen_ < 13 || payloadLen_ > kMaxPayloadBytes) {
          reset();
          return false;
        }
        idx_ = 0;
        state_ = State::kReadPayload;
        return false;

      case State::kReadPayload:
        payload_[idx_++] = byte;
        if (idx_ == payloadLen_) {
          idx_ = 0;
          state_ = State::kSyncTail;
        }
        return false;

      case State::kSyncTail:
        if (byte == kFrameTail[idx_]) {
          idx_++;
          if (idx_ == 4) {
            bool ok = decodePayload(outFrame);
            reset();
            return ok;
          }
        } else {
          reset();
        }
        return false;
    }
    reset();
    return false;
  }

  void reset() {
    state_ = State::kSyncHeader;
    idx_ = 0;
    payloadLen_ = 0;
  }

  // Evaluate whether a parsed radar frame represents a person seated/standing at the vanity.
  static bool isPersonAtVanity(
    const RadarFrame& frame,
    uint16_t maxDistanceCm,
    uint8_t minStationaryEnergy,
    uint8_t minMovingEnergy
  ) {
    if (!frame.valid || frame.targetState == RadarTargetState::kNone) {
      return false;
    }

    const bool hasMoving =
      (frame.targetState == RadarTargetState::kMoving ||
       frame.targetState == RadarTargetState::kMovingAndStationary) &&
      frame.movingEnergy >= minMovingEnergy &&
      frame.movingDistanceCm > 0 &&
      frame.movingDistanceCm <= maxDistanceCm;

    const bool hasStationary =
      (frame.targetState == RadarTargetState::kStationary ||
       frame.targetState == RadarTargetState::kMovingAndStationary) &&
      frame.stationaryEnergy >= minStationaryEnergy &&
      frame.stationaryDistanceCm <= maxDistanceCm;

    // Stationary target with distance 0 can occur right in front of sensor; cross-check detectionDistanceCm
    const bool stationaryInRange =
      hasStationary &&
      (frame.stationaryDistanceCm > 0
         ? frame.stationaryDistanceCm <= maxDistanceCm
         : (frame.detectionDistanceCm > 0 && frame.detectionDistanceCm <= maxDistanceCm));

    return hasMoving || stationaryInRange;
  }

private:
  enum class State : uint8_t {
    kSyncHeader,
    kReadLenLo,
    kReadLenHi,
    kReadPayload,
    kSyncTail,
  };

  static constexpr uint8_t kFrameHeader[4] = {0xF4, 0xF3, 0xF2, 0xF1};
  static constexpr uint8_t kFrameTail[4]   = {0xF8, 0xF7, 0xF6, 0xF5};

  static uint16_t readU16Le(const uint8_t* p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
  }

  bool decodePayload(RadarFrame& out) const {
    // Support both Normal Mode (0x02) and Engineering Mode (0x01) — first 11 bytes match
    const uint8_t dataType = payload_[0];
    if ((dataType != 0x02 && dataType != 0x01) || payload_[1] != 0xAA) {
      return false;
    }
    // In normal mode (13 bytes), verify inner tail 0x55 0x00
    if (dataType == 0x02 && (payload_[11] != 0x55 || payload_[12] != 0x00)) {
      return false;
    }

    const uint8_t rawState = payload_[2];
    if (rawState > 0x03) {
      return false;
    }

    out.targetState          = static_cast<RadarTargetState>(rawState);
    out.movingDistanceCm     = readU16Le(&payload_[3]);
    out.movingEnergy         = payload_[5];
    out.stationaryDistanceCm = readU16Le(&payload_[6]);
    out.stationaryEnergy     = payload_[8];
    out.detectionDistanceCm  = readU16Le(&payload_[9]);
    out.valid                = true;
    return true;
  }

  State    state_ = State::kSyncHeader;
  size_t   idx_ = 0;
  uint16_t payloadLen_ = 0;
  uint8_t  payload_[kMaxPayloadBytes] = {};
};

} // namespace vanity
