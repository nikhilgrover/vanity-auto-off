# Breadboard Wiring Diagram & Datasheet-Verified Pinouts

> **Safety Rule:** Route the vanity's `+5V` / `GND` load current directly across the breadboard power rails and MOSFET using solid 22AWG jumper wires—**never** through the Raspberry Pi Pico's `3V3(OUT)` pin.

---

## 1. Raspberry Pi Pico (RP2040 / Pico 2) Verified Pinout Table

Verified against the official Raspberry Pi Pico datasheet:

| Pico Label | Physical Pin | Direction | Connected To | Notes |
| :--- | :---: | :---: | :--- | :--- |
| `GP4` | **Pin 6** | Bidirectional | `BH1750 SDA` | Hardware `I2C0 SDA` (internal pull-up enabled + GY-302 onboard pull-ups) |
| `GP5` | **Pin 7** | Output | `BH1750 SCL` | Hardware `I2C0 SCL` |
| `GP8` | **Pin 11** | Output | `HLK-LD2410C RX` | Hardware `UART1 TX` (`256000` bps, `3.3V` TTL — safe direct!) |
| `GP9` | **Pin 12** | Input | `HLK-LD2410C TX` | Hardware `UART1 RX` (`256000` bps, `3.3V` TTL — safe direct!) |
| `GP14` | **Pin 19** | Input | `HLK-LD2410C OUT` | Hardware presence fallback (`3.3V` HIGH = present, `0V` = vacant) |
| `GP15` | **Pin 20** | Output | MOSFET Control Stage | `HIGH` = USB Pass-Through ON, `LOW` = 2.0s Auto-Off Pulse |
| `GP16` | **Pin 21** | Input (`PULL_UP`) | Tactile Button → `GND` | Optional manual force-off test button (active LOW) |
| `3V3(OUT)` | **Pin 36** | Power Out (`3.3V`) | `BH1750 VCC` | Only powers low-current `BH1750` (~0.12 mA) |
| `VSYS` | **Pin 39** | Power In (`1.8–5.5V`) | `1N5819` Cathode (stripe) | Anode of `1N5819` connects to `+5V_IN` rail (prevents back-feed when USB debugging) |
| `GND` | **Pins 3, 8, 13, 18, 23, 28, 33, 38** | Ground | Common `GND` Rail | Tie at least 2 ground pins cleanly to the breadboard `GND` rail |

---

## 2. Sensor Pinouts (Verified)

### HLK-LD2410C (2.54mm 5-Pin Header — Confirm Silkscreen on Your Board)
| Pin | Label | Connect To | Electrical Spec |
| :-: | :--- | :--- | :--- |
| 1 | `TX` | Pico `GP9` (Pin 12, `UART1 RX`) | `3.3V` TTL (**NOT 5V tolerant**) |
| 2 | `RX` | Pico `GP8` (Pin 11, `UART1 TX`) | `3.3V` TTL (**NOT 5V tolerant**) |
| 3 | `OUT` | Pico `GP14` (Pin 19) | `3.3V` HIGH = occupied, `0V` = vacant |
| 4 | `GND` | Breadboard `GND` rail | Common ground |
| 5 | `5V` | Breadboard `+5V_IN` rail | `5V` (~79mA avg, >200mA surge) |

### BH1750 (GY-302 Breakout)
| Pin | Connect To | Notes |
| :--- | :--- | :--- |
| `VCC` | Pico `3V3(OUT)` (Pin 36) | `3.3V` logic & power |
| `GND` | Breadboard `GND` rail | Common ground |
| `SCL` | Pico `GP5` (Pin 7, `I2C0 SCL`) | 100 kHz I2C |
| `SDA` | Pico `GP4` (Pin 6, `I2C0 SDA`) | 100 kHz I2C |
| `ADDR` | `GND` (or leave floating) | Sets I2C address to `0x23` (`VCC` = `0x5C`) |

> **Optical Placement Tip:** Mount the `BH1750` facing **upward toward the ceiling light** (or tucked slightly behind the mirror rim / shaded with a tiny black cardstock hood) so the vanity's own LEDs do not flood it. Firmware also tracks step-drops as a second line of defense.

---

## 3. Recommended High-Side `+5V` Switch Schematic (`SUP53P06-20-E3` + `2N3904`)

Looking at the **front (printed face)** of the TO-220AB `SUP53P06-20-E3` with pins pointing down:
- **Pin 1 (Left):** Gate (`G`)
- **Pin 2 (Middle / Tab):** Drain (`D`)
- **Pin 3 (Right):** Source (`S`)

```
Vanity USB-A Male                                              USB-A Female (to Vanity Light)
  +5V_IN ──┬──────────────────────────────────────┬───────[S] SUP53P06-20-E3 (P-FET) [D]───> +5V_OUT
           │                                      │                    [G]
           │    1N5819 (stripe -> VSYS)         10kΩ                    │
           ├───▶|───> Pico VSYS (Pin 39)          └─────────────────────┤
           │                                                            │
           ├───> 100–470µF Cap (+) ──┐                                 [C]
           │                         │                                2N3904 (NPN)
           └───> HLK-LD2410C 5V      │        Pico GP15 ──[ 1kΩ ]──[B]  │
                                     │         (Pin 20)                [E]
  GND ─────┴─────────────────────────┴──────────────────────────────────┴──────────────────> GND_OUT
            (Common GND Rail: USB-A Male GND, USB-A Female GND, Pico GND, LD2410C GND, BH1750 GND)
```

### How It Works
- **`GP15 = HIGH (3.3V)` (Normal Pass-Through):** `2N3904` turns ON → pulls `SUP53P06-20-E3` Gate to `0V` → $V_{GS} = -5.0\text{V}$ → MOSFET fully saturated (`≤ 25 mΩ`, ~0.05V drop @ 2A) → vanity light receives clean `+5V` and touch switch works normally.
- **`GP15 = LOW (0V)` (2.0s Auto-Off Pulse):** `2N3904` turns OFF → `10 kΩ` pull-up brings Gate to `+5V` → $V_{GS} = 0\text{V}$ → `+5V_OUT` cleanly disconnected → after 2.0 seconds, `GP15` returns `HIGH` and the vanity controller powers back up in its **OFF** state.

---

## 4. Alternative Low-Side `GND` Switch (`IRLB8721PbF`)

Use this simpler 1-transistor option **only** if the vanity light has no secondary ground path through a metal frame. **Same firmware, zero code changes!**

Looking at the front of `IRLB8721PbF` (TO-220): **Pin 1 = Gate, Pin 2 = Drain, Pin 3 = Source**.

```
USB-A Male +5V_IN ──────────────────────────────────────────────────> USB-A Female +5V_OUT
                                                                      USB-A Female GND_LOAD
                                                                               │
                                                                              [D]
Pico GP15 (Pin 20) ──[ 220Ω ]──┬──────────────────────────────────────────[G] IRLB8721
                               │                                              [S]
                              10kΩ                                             │
                               │                                               │
USB-A Male GND ────────────────┴───────────────────────────────────────────────┴── Common GND Rail
```
