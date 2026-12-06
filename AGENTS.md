# Vanity Auto-Off — Agent Context & Engineering Rules

## Overview
**Vanity Auto-Off** (`vanity-auto-off`) is a breadboard-based Raspberry Pi Pico (RP2040/RP2350) embedded C++17 project that automatically turns off a tabletop vanity's 5V USB-A LED lights at night without cutting any factory vanity wires.

Because the vanity's inline touch controller **defaults to OFF on power cycle**, the Pico passes 5V USB power through a logic-controlled MOSFET switch 99.9% of the time and executes a clean **2.0-second power-cut pulse** when hybrid sensing confirms the room is dark and nobody is at the vanity—leaving the touch switch powered and ready for normal daytime use.

## Architecture & Hardware Stack
- **Architecture:** Option 1 — Non-Destructive 5V USB Pass-Through (Auto-Off).
- **MCU:** Raspberry Pi Pico (RP2040) or Pico 2 (RP2350), programmed in **C++17 with the official Raspberry Pi Pico SDK**.
- **Power Switch (Recommended High-Side):** `SUP53P06-20-E3` (Vishay, active TO-220AB P-channel logic-level MOSFET, `-60V`, `-53A`, `Rds(on) <= 25 mΩ @ -4.5V`) driven by a `2N3904` NPN transistor so the Pico's `3.3V` GPIO applies a full `-5.0V` gate drive and never lifts `GND`.
  - *Alternative Low-Side:* `IRLB8721PbF` N-channel TO-220 MOSFET on `GND`. **Both topologies share identical GPIO polarity:** `GP15 HIGH = Pass-Through ON`, `GP15 LOW = Power Cut OFF`.
- **Hybrid Sensors:**
  - **BH1750 (GY-302)** I2C ambient lux sensor (`0x23`, command `0x10`, `lux = raw / 1.2`) — detects room darkness and sharp ceiling-light-off step drops.
  - **HLK-LD2410C** (2.54mm breadboard-friendly header) 24GHz mmWave radar (`5V` VCC, `3.3V` TTL UART @ `256,000` bps 8N1 + `OUT` digital backup) — detects stationary breathing presence with configurable distance gating (`<= 150 cm`) so someone in bed across the room does not keep the vanity awake.

## Datasheet-Verified Pinout (Raspberry Pi Pico / Pico 2)
> **Rule:** Never assume or change pinouts without verifying against official datasheets (`docs/WIRING.md`).

| Pico GPIO | Physical Pin | Peripheral / Signal | Connected To |
| :--- | :---: | :--- | :--- |
| `GP4` | Pin 6 | `I2C0 SDA` | BH1750 `SDA` |
| `GP5` | Pin 7 | `I2C0 SCL` | BH1750 `SCL` |
| `GP8` | Pin 11 | `UART1 TX` (3.3V) | HLK-LD2410C `RX` (3.3V TTL) |
| `GP9` | Pin 12 | `UART1 RX` (3.3V) | HLK-LD2410C `TX` (3.3V TTL) |
| `GP14` | Pin 19 | Digital Input | HLK-LD2410C `OUT` (3.3V HIGH = presence) |
| `GP15` | Pin 20 | Digital Output | MOSFET Control (`HIGH` = ON, `LOW` = 2s cutoff) |
| `GP16` | Pin 21 | Digital Input (`PULL_UP`) | Optional manual test / force-off button |
| `3V3(OUT)` | Pin 36 | Regulated 3.3V | BH1750 `VCC` |
| `VSYS` | Pin 39 | Main Power In | `+5V` Input Rail via `1N5819` Schottky diode |
| `GND` | Pins 3, 8, 13, 18, 23, 28, 33, 38 | Ground | Common Ground Rail |

## Repository Map
- `src/config.hpp` — Verified pin assignments & tunable thresholds (lux, distance cm, vacancy timeouts, cutoff duration).
- `src/ld2410_parser.hpp` — Pure C++17 streaming binary parser for HLK-LD2410 normal frames (`F4 F3 F2 F1 ... F8 F7 F6 F5`).
- `src/bh1750_math.hpp` — Lux conversion + rolling baseline step-drop detector (mitigates vanity self-illumination).
- `src/auto_off_controller.hpp` — Deterministic FSM (`ARMED_IDLE`, `VACANCY_TIMING`, `CUTTING_POWER`, `COOLDOWN_DISARMED`).
- `src/drivers/bh1750_pico.hpp` & `ld2410_pico.hpp` — Pico SDK `i2c0` and `uart1` hardware drivers.
- `src/main.cpp` — Non-blocking main loop, hardware watchdog (`8s`), USB serial telemetry, onboard LED status blink.
- `tests/test_suite.cpp` — Native host C++17 unit tests (compile & run on macOS/Linux without Pico hardware).
- `docs/BOM.md` & `docs/WIRING.md` — Datasheet-verified parts list and breadboard schematics.

## Key Commands
- Run native host unit tests (macOS/Linux):
  ```bash
  g++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/test_suite.cpp -o build-host/test_suite && ./build-host/test_suite
  ```
- Build Pico SDK firmware (requires `PICO_SDK_PATH` & `arm-none-eabi-gcc`):
  ```bash
  cmake -B build-pico -DPICO_BOARD=pico && cmake --build build-pico
  ```

## Hard Engineering Rules
1. **High-Current Path Isolation:** Route the 5V 1A–2A LED load strictly through breadboard power rails / 22AWG jumper wires and the MOSFET—never through the Pico's `3V3(OUT)` regulator.
2. **VSYS Protection Diode:** Keep the `1N5819` Schottky diode between the 5V rail and Pico `VSYS` (Pin 39) so plugging in micro-USB for serial debugging never back-feeds the vanity's USB port.
3. **HLK-LD2410C vs LD2410B:** Always specify **`HLK-LD2410C`** (2.54mm breadboard pitch); `LD2410B` uses tiny 1.27mm pins. Power it from `5V` (not `3.3V`), and remember its UART/OUT pins are `3.3V`-only.
4. **No Endless Power-Cut Loops:** After a 2-second cutoff pulse, the FSM MUST stay in `COOLDOWN_DISARMED` until a person returns to the vanity or a new bright→dark room cycle occurs.
5. **Test Pure Logic Before Flashing:** Always keep core parsers and the FSM hardware-agnostic so `tests/test_suite.cpp` stays fast and green on host macOS/Linux.
