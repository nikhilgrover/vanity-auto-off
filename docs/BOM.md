# Bill of Materials (BOM) — Vanity Light Auto-Off

All parts are **breadboard-friendly (2.54mm / TO-220 / through-hole)** and verified against official component datasheets for a **5V / 1A–2A USB-A vanity LED load**.

## Core Electronics

| Qty | Component | Exact Part / Spec | Why This Exact Part | Est. Cost |
| :-: | :--- | :--- | :--- | :---: |
| 1 | **Microcontroller** | **Raspberry Pi Pico** (`RP2040`) or **Pico 2** (`RP2350`) **with pre-soldered headers** | Dual-core, hardware I2C0 + UART1, Pico SDK C++17, ~$5–$7 at Micro Center | $5–$7 |
| 1 | **24GHz mmWave Radar** | **Hi-Link `HLK-LD2410C`** *(specifically the **C** variant!)* | Standard **2.54mm breadboard pin pitch** (`LD2410B` uses tiny 1.27mm pins!). 5V VCC, 3.3V TTL UART (`256000` bps) + `OUT` pin, detects stationary breathing | $5–$8 |
| 1 | **Ambient Lux Sensor** | **`BH1750` (GY-302 breakout)** with header pins | Digital 16-bit I2C lux sensor (`0x23`, 1 lx res), runs cleanly at 3.3V | $3–$5 |
| 1 | **USB-A Male Breakout** | **USB-A Male to 4-pin DIP breakout** (2.54mm, `VBUS / D- / D+ / GND`) | Plugs into the vanity's built-in 5V USB-A port (zero wire cutting!) | $2–$4 |
| 1 | **USB-A Female Breakout** | **USB-A Female to 4-pin DIP breakout** (2.54mm, `VBUS / D- / D+ / GND`) | Vanity LED cable plugs right in here | $2–$4 |

## Power Switch Stage (Choose Recommended High-Side OR Minimal Low-Side)

### Recommended: High-Side `+5V` Switch (Zero Ground Lift, Full `-5V` Gate Drive)
| Qty | Component | Exact Part / Spec | Datasheet Verification | Est. Cost |
| :-: | :--- | :--- | :--- | :---: |
| 1 | **P-Channel Logic MOSFET** | **`SUP53P06-20-E3`** (Vishay, TO-220AB — **Active**) | `-60V`, `-53A`, $R_{DS(on)} \le 25\text{ m}\Omega$ @ $V_{GS}=-4.5\text{V}$ (~0.10W @ 2A, no heatsink needed). *Replaces obsolete `NDP6020P`; do NOT use `FQP27P06` (needs 10V gate!)* | $2.00 |
| 1 | **NPN Gate Driver Transistor** | **`2N3904`** or **`2N2222A`** (TO-92) | Driven by Pico `3.3V` GPIO; pulls `NDP6020P` gate cleanly to `0V` for full `-5.0V` $V_{GS}$ | $0.15 |
| 2 | **Resistors** | `10 kΩ` (1/4W) × 1, `1 kΩ` (1/4W) × 1 | `10 kΩ` Gate-to-Source pull-up on `NDP6020P`; `1 kΩ` base resistor on `2N3904` | $0.10 |

### Alternative: Minimal Low-Side `GND` Switch (1 Transistor — Only If Load Ground Is Isolated)
| Qty | Component | Exact Part / Spec | Datasheet Verification | Est. Cost |
| :-: | :--- | :--- | :--- | :---: |
| 1 | **N-Channel Logic MOSFET** | **`IRLB8721PbF`** (Infineon, TO-220) | `30V`, `62A`, $V_{GS(th)} \le 2.35\text{V}$, $R_{DS(on)} \le 16\text{ m}\Omega$ @ $4.5\text{V}$, usable at `3.3V` for 1–2A loads | $1.50 |
| 2 | **Resistors** | `220 Ω` (1/4W) × 1, `10 kΩ` (1/4W) × 1 | `220 Ω` series gate resistor + `10 kΩ` gate pull-down to `GND` | $0.10 |

## Protection, Prototyping & Extras

| Qty | Component | Exact Part / Spec | Purpose | Est. Cost |
| :-: | :--- | :--- | :--- | :---: |
| 1 | **Schottky Diode** | **`1N5819`** (1A, 40V, DO-41) | Official Pico datasheet Section 4.5 `VSYS` isolation diode (lets you plug in micro-USB for serial debugging safely while connected to the vanity 5V rail!) | $0.20 |
| 1 | **Bulk Capacitor** | **`100 µF` – `470 µF` (16V electrolytic)** | Placed across the `+5V` / `GND` input rails near the `HLK-LD2410C` & MOSFET to absorb inrush current when re-enabling the vanity LEDs | $0.20 |
| 1 | **Tactile Pushbutton** | Standard 6mm 2-pin/4-pin momentary switch | Optional manual test / force-off trigger (`GP16`) | $0.15 |
| 1 | **Breadboard & Wires** | Half-size (400-tie) breadboard + solid 22AWG jumper wires | Use thicker 22AWG jumpers (not flimsy ribbon dupont wires) for the 5V high-current LED path | $6–$8 |
| 1 | **Short USB-A Extension** *(optional)* | 1ft USB-A Male-to-Female extension | Handy if the vanity's USB-A port is recessed | $4 |

**Total Estimated Cost:** ~$28–$38 (many parts are available locally at Micro Center or Digi-Key/Amazon).
