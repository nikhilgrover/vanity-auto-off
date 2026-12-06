#pragma once
#include <cstdint>
#include "hardware/gpio.h"
#include "hardware/uart.h"
#include "pico/stdlib.h"
#include "../config.hpp"
#include "../ld2410_parser.hpp"

namespace vanity {

/**
 * Hardware UART1 (256,000 bps, GP8/GP9) + digital OUT (GP14) fallback driver
 * for the Hi-Link HLK-LD2410C 24GHz mmWave presence radar.
 */
class Ld2410PicoDriver {
public:
  void begin() {
    uart_init(uart1, SensorConfig::kRadarBaud);
    gpio_set_function(PinConfig::kRadarUartTxPin, GPIO_FUNC_UART);
    gpio_set_function(PinConfig::kRadarUartRxPin, GPIO_FUNC_UART);
    uart_set_format(uart1, 8, 1, UART_PARITY_NONE);
    uart_set_fifo_enabled(uart1, true);

    gpio_init(PinConfig::kRadarOutPin);
    gpio_set_dir(PinConfig::kRadarOutPin, GPIO_IN);
    gpio_pull_down(PinConfig::kRadarOutPin);
  }

  // Drain all available bytes from UART1 hardware FIFO without blocking.
  void poll(uint32_t nowMs) {
    RadarFrame candidate;
    while (uart_is_readable(uart1)) {
      const uint8_t b = uart_getc(uart1);
      if (parser_.feedByte(b, candidate)) {
        lastFrame_ = candidate;
        lastFrameMs_ = nowMs;
        hasReceivedUart_ = true;
      }
    }
  }

  bool isPersonAtVanity(uint32_t nowMs, const ControlParams& params) const {
    // Prefer distance-gated UART radar telemetry when fresh
    if (hasReceivedUart_ && (nowMs - lastFrameMs_) <= params.uartStaleFallbackMs) {
      return Ld2410Parser::isPersonAtVanity(
        lastFrame_,
        params.maxVanityDistanceCm,
        params.minStationaryEnergy,
        params.minMovingEnergy
      );
    }
    // Automatic hardware fallback to GP14 digital OUT pin if UART is disconnected/stale
    return gpio_get(PinConfig::kRadarOutPin);
  }

  bool isUartActive(uint32_t nowMs, const ControlParams& params) const {
    return hasReceivedUart_ && (nowMs - lastFrameMs_) <= params.uartStaleFallbackMs;
  }

  const RadarFrame& lastFrame() const { return lastFrame_; }

private:
  Ld2410Parser parser_;
  RadarFrame   lastFrame_{};
  uint32_t     lastFrameMs_ = 0;
  bool         hasReceivedUart_ = false;
};

} // namespace vanity
