#pragma once
#include <cstdint>
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"
#include "../bh1750_math.hpp"
#include "../config.hpp"

namespace vanity {

class Bh1750PicoDriver {
public:
  bool begin() {
    i2c_init(i2c0, SensorConfig::kI2cBaudHz);
    gpio_set_function(PinConfig::kI2cSdaPin, GPIO_FUNC_I2C);
    gpio_set_function(PinConfig::kI2cSclPin, GPIO_FUNC_I2C);
    gpio_pull_up(PinConfig::kI2cSdaPin);
    gpio_pull_up(PinConfig::kI2cSclPin);

    // Power On (0x01) followed by Continuous High-Resolution Mode (0x10)
    const uint8_t powerOn = 0x01;
    const uint8_t contHRes = SensorConfig::kBh1750CmdContHRes;
    int r1 = i2c_write_timeout_us(i2c0, SensorConfig::kBh1750Addr, &powerOn, 1, false, 10000);
    sleep_ms(10);
    int r2 = i2c_write_timeout_us(i2c0, SensorConfig::kBh1750Addr, &contHRes, 1, false, 10000);
    healthy_ = (r1 == 1 && r2 == 1);
    return healthy_;
  }

  bool readLux(float& outLux) {
    uint8_t buf[2] = {0, 0};
    int n = i2c_read_timeout_us(i2c0, SensorConfig::kBh1750Addr, buf, 2, false, 10000);
    if (n != 2) {
      healthy_ = false;
      return false;
    }
    healthy_ = true;
    outLux = AmbientLightTracker::rawToLux(buf[0], buf[1]);
    return true;
  }

  bool isHealthy() const { return healthy_; }

private:
  bool healthy_ = false;
};

} // namespace vanity
