# 💡 Vanity Light Auto-Off (Raspberry Pi Pico C++17)

A non-destructive, breadboard-based embedded C++17 controller that automatically switches off a 5V USB-A tabletop vanity light at night—without cutting a single wire on the vanity.

Uses **hybrid sensing** (**`BH1750`** I2C ambient lux + **`HLK-LD2410C`** 24GHz mmWave radar with UART distance gating) so lights **never turn off while someone is sitting still**, and cleanly power-cycles the USB-A rail for 2 seconds once the room is dark and the vanity is vacant.

---

## ✨ How It Works

1. **Zero-Destruction USB Pass-Through:** Because the vanity's inline touch controller defaults to **OFF** on power loss, the Pico leaves `+5V` connected via a high-side `SUP53P06-20-E3` P-channel MOSFET (`GP15 = HIGH`) 99.9% of the time—the factory touch switch works normally.
2. **Stationary Presence with Distance Gating (`HLK-LD2410C`):** Parses the 256,000-baud binary radar stream on `UART1` (`F4 F3 F2 F1 ... F8 F7 F6 F5`) to detect subtle breathing/micro-movements within **`150 cm`** of the vanity (ignoring people walking across the room or sleeping in bed!). Automatically falls back to the hardware `OUT` pin (`GP14`) if UART frames drop.
3. **Self-Illumination-Safe Darkness Detection (`BH1750`):** Combines an absolute dark lux threshold (`<= 25 lx`) with a rolling baseline **ceiling-light step-drop detector** (`>= 45%` sudden lux drop) so the vanity's own LEDs can't fool the sensor.
4. **One-Shot Cutoff & Cooldown:** Once dark + vacant for **2 minutes** (or vacant for **20 minutes** daytime failsafe), `GP15` pulses `LOW` for **2.0 seconds** to shut off the lights, immediately restores `HIGH` so the touch button stays live, and disarms until someone returns to the vanity—preventing endless power-cycling all night.

---

## 📁 Project Structure

```
vanity-auto-off/
├── AGENTS.md                   # Cross-agent project context & verified pinout rules
├── CMakeLists.txt              # Dual-mode CMake (Pico SDK firmware OR native host tests)
├── docs/
│   ├── BOM.md                  # Datasheet-verified parts list & component rationale
│   └── WIRING.md               # Verified Raspberry Pi Pico pinout & ASCII schematics
├── src/
│   ├── config.hpp              # Pin map & tunable lux/distance/timeout constants
│   ├── ld2410_parser.hpp       # Pure C++17 HLK-LD2410C binary frame parser
│   ├── bh1750_math.hpp         # Lux conversion & rolling ceiling-light step-drop detector
│   ├── auto_off_controller.hpp # Deterministic Auto-Off Finite State Machine
│   ├── drivers/
│   │   ├── bh1750_pico.hpp     # RP2040/RP2350 I2C0 driver
│   │   └── ld2410_pico.hpp     # RP2040/RP2350 UART1 + GP14 fallback driver
│   └── main.cpp                # Bare-metal Pico entry point + USB serial telemetry + watchdog
└── tests/
    └── test_suite.cpp          # Native host C++17 unit tests (run on macOS/Linux today!)
```

---

## 🧪 Run Host Unit Tests Right Now (No Hardware Required!)

Test the binary `HLK-LD2410C` frame parser, `BH1750` step-drop detector, and full Auto-Off FSM directly on your Mac:

```bash
mkdir -p build-host
g++ -std=c++17 -Wall -Wextra -Werror -Isrc tests/test_suite.cpp -o build-host/test_suite
./build-host/test_suite
```

---

## ⚡ Build & Flash to Raspberry Pi Pico (When Parts Arrive)

1. Wire up the breadboard following [`docs/WIRING.md`](docs/WIRING.md) and [`docs/BOM.md`](docs/BOM.md).
2. Install the Raspberry Pi Pico SDK (`PICO_SDK_PATH`) and `arm-none-eabi-gcc`:
   ```bash
   cmake -B build-pico -DPICO_BOARD=pico
   cmake --build build-pico
   ```
   *(For Pico 2 / RP2350, pass `-DPICO_BOARD=pico2`.)*
3. Hold `BOOTSEL` while plugging the Pico into your Mac and drag `build-pico/vanity_auto_off.uf2` onto the `RPI-RP2` drive.
4. Open USB serial (`115200` baud) to watch live lux, radar distance/energy, and FSM state telemetry!
