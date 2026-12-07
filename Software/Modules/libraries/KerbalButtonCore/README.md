![Kerbal Controller Mk1](../../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KerbalButtonCore

**Version:** 2.6.0  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1801/1802 (Button) and KC-01-1811/1812 (Wide Button), board V2.1  
**Target MCU:** ATtiny816 (megaTinyCore)  
**Protocol:** I2C_Protocol_Specification.md v2.22 (conformant)  

---

## Overview

KerbalButtonCore is the Arduino library for Kerbal Controller Mk1 button input modules. Each module runs on an ATtiny816 and acts as an I2C target device, reporting button press/release events to a system controller and receiving LED state commands in return.

The library manages:

- 16 button inputs via two daisy-chained 74HC165 shift registers (Nexperia 74HC165PW; the board designs before 2026-12-05 named the TI SN74HC165PWR)
  (or 24 inputs via three registers — see *24-input switch-group modules*)
- 12 RGB NeoPixel buttons (WS2811, tinyNeoPixel_Static)
- 4 terminal switch inputs on KBC indices 12–15 (Button Module CN1 / CN2), no LED
- I2C target communication, fully conformant with system I2C Protocol v2.22
  (universal 3-byte header, transaction counter, lifecycle state machine)
- Dual-buffer button state latching with guaranteed edge detection
- Per-button LED state machine with core and extended states
- Non-blocking flash timing for WARNING and ALERT states
- Full lifecycle: BOOT_READY → DISABLED → ACTIVE ↔ SLEEPING

Full protocol specification: [`I2C_Protocol_Specification.md`](../../../../Documents/Developer/I2C_Protocol_Specification.md)

---

## Hardware

All modules share the common PCB design KC-01-1801/1802 and KC-01-1811/1812 based on the ATtiny816-MNR (U15 on both boards). The twelve PB26 RGB buttons are SW1–SW12 (nets BUTTON00–BUTTON11), each lit by its own WS2811 (U3–U14). The shift registers are SN74HC165 U16 (BUTTON00–07, nearest the MCU) and U17 (BUTTON08–15) on the Button Module, and U18 (BUTTON00–07), U19 (BUTTON08–11; inputs E–H grounded) and U20 (BUTTON16–23) on the Wide Button Module.

### Pin Assignment

| ATtiny816 Pin | Net Name     | Function                          |
|---------------|--------------|-----------------------------------|
| PA1 (pin 20)  | INT          | Interrupt output (active low)     |
| PA4 (pin 5)   | NEOPIX_CMD   | NeoPixel data output              |
| PA5 (pin 6)   | DATA_IN      | Shift register serial data        |
| PA6 (pin 7)   | CLK_EN       | Shift register clock enable       |
| PA7 (pin 8)   | SHIFT_LD     | Shift register parallel load      |
| PB0 (pin 14)  | SCL          | I2C clock                         |
| PB1 (pin 13)  | SDA          | I2C data                          |
| PB5 (pin 9)   | CLK_IN       | Shift register clock              |

No-connect pins: PA2 (1), PA3 (2), PB4 (10), PB3 (11), PB2 (12), PC0 (15), PC1 (16), PC2 (17), PC3 (18).

### Button Index Convention

| KBC Index | Net         | Hardware Type  |
|-----------|-------------|----------------|
| 0 – 11    | BUTTON00–11 | NeoPixel RGB (SW1–SW12) |
| 12 – 15   | BUTTON12–15 | Switch input, no LED (Button Module terminals CN2: BUTTON12–13, CN1: BUTTON14–15; not on the Wide Button Module) |
| 16 – 23   | BUTTON16–23 | Switch input, no LED (Wide Button Module terminals U16: BUTTON16–19, U17: BUTTON20–23; 24-input modules only) |

---

## Dependencies

Install via Arduino Library Manager or manually:

- **ShiftIn** — InfectedBytes/ArduinoShiftIn  
  `https://github.com/InfectedBytes/ArduinoShiftIn`
- **tinyNeoPixel_Static** — included with megaTinyCore  
  `https://github.com/SpenceKonde/megaTinyCore`

---

## Installation

1. Download or clone this repository
2. Place the `KerbalButtonCore` folder in your Arduino `libraries` directory
3. Install dependencies listed above
4. In Arduino IDE: Tools → Board → megaTinyCore → ATtiny816
5. Tools → tinyNeoPixel Port → **Port A** (required for PIN_PA4)
6. Tools → Clock → 10 MHz or higher (required for NeoPixel timing)

---

## Quick Start

```cpp
#include <Wire.h>
#include <KerbalButtonCore.h>

// Define the ACTIVE color for each of the 16 buttons
const RGBColor activeColors[KBC_BUTTON_COUNT] = {
    KBC_SKY,    // B0  — Map Enable
    KBC_RED,    // B1  — Debug
    KBC_SKY,    // B2  — Map Forward
    KBC_AMBER,  // B3  — Nav Ball
    KBC_SKY,    // B4  — Map Reset
    KBC_GREEN,  // B5  — Cycle Nav
    KBC_SKY,    // B6  — Map Back
    KBC_TEAL,   // B7  — Ship Forward
    KBC_SKY,    // B8  — Map Back
    KBC_TEAL,   // B9  — Ship Back
    KBC_SKY,    // B10 — Map Enable
    KBC_CORAL,  // B11 — IVA
    KBC_GREEN,  // B12 — terminal input, no LED (not used on UI module)
    KBC_GREEN,  // B13 — terminal input, no LED (not used on UI module)
    KBC_GREEN,  // B14 — terminal input, no LED (not used on UI module)
    KBC_GREEN,  // B15 — terminal input, no LED (not used on UI module)
};

// Instantiate — Type ID and capability flags defined in KBC_Protocol.h
KerbalButtonCore kbc(KBC_TYPE_UI_CONTROL, 0, activeColors);

// This sketch's own version, reported in the identity next to the library's
#define SKETCH_VERSION_MAJOR 1
#define SKETCH_VERSION_MINOR 0
#define SKETCH_VERSION_PATCH 0

void setup() {
    kbc.setSketchVersion(SKETCH_VERSION_MAJOR, SKETCH_VERSION_MINOR, SKETCH_VERSION_PATCH);
    Wire.begin(0x20);   // Set this module's I2C address
    kbc.begin();        // Initialise all subsystems
}

void loop() {
    kbc.update();       // Poll buttons, service LEDs, sync INT — all here
}
```

That's the complete sketch. All I2C communication, button debouncing, LED updates, and INT management happen inside `update()`.

---

## I2C Protocol Summary

**Address range:** 0x20 – 0x2E (set per sketch)  
**Speed:** 400 kHz recommended  

### Commands (controller → module)

| Command              | Byte   | Payload         |
|----------------------|--------|-----------------|
| CMD_GET_IDENTITY     | `0x01` | none            |
| CMD_SET_LED_STATE    | `0x02` | 8 bytes         |
| CMD_SET_BRIGHTNESS   | `0x03` | 1 byte (0–255)  |
| CMD_BULB_TEST        | `0x04` | 0/1 byte (1 or none = start, 0 = stop; no timeout, not blocking, since 2.3.0) |
| CMD_SLEEP            | `0x05` | none            |
| CMD_WAKE             | `0x06` | none            |
| CMD_RESET            | `0x07` | none            |
| CMD_ACK_FAULT        | `0x08` | none            |
| CMD_ENABLE           | `0x09` | none            |
| CMD_DISABLE          | `0x0A` | none            |

### Button State Response (module → controller)

Every data packet leads with the universal 3-byte header, followed by the
button-event payload. 16-input modules send a 7-byte packet; 24-input
switch-group modules send a 9-byte packet.

```
Byte 0:   Status   — lifecycle (bits 1:0), fault (bit 2), data-changed (bit 3)
Byte 1:   Module Type ID
Byte 2:   Transaction counter (increments per INT assertion, wraps 255→0)
Byte 3:   Events   bits 0-7    (bit N = input N pressed)
Byte 4:   Events   bits 8-15
[Byte 5:  Events   bits 16-23] (24-input modules only)
Byte 5/6: Change   bits 0-7    (bit N = input N changed since last read)
Byte 6/7: Change   bits 8-15
[Byte 8:  Change   bits 16-23] (24-input modules only)
```

AND the events plane with the change plane to find which inputs changed and
what they changed to.

### LED State Payload (8 bytes, nibble-packed)

Two buttons per byte, high nibble first. Nibble values:

| Value | State          | Behavior                     |
|-------|----------------|------------------------------|
| `0x0` | OFF            | Unlit                        |
| `0x1` | ENABLED        | Dim white backlight          |
| `0x2` | ACTIVE         | Module color, at the RGB cap  |
| `0x3` | WARNING        | Flashing amber, 500ms        |
| `0x4` | ALERT          | Flashing red, 150ms          |
| `0x5` | ARMED          | Static cyan                  |
| `0x6` | PARTIAL_DEPLOY | Static amber                 |
| `0x7` | CUT            | Static red (state-machine terminal) |
| `0x8` | ACTIVE_ALT     | Second per-button active color (alt-color array) |

### Identity Response (8 bytes)

```
Byte 0: Module Type ID
Byte 1: Library version major
Byte 2: Library version minor
Byte 3: Capability flags
Byte 4: Library version patch
Byte 5: Sketch version major
Byte 6: Sketch version minor
Byte 7: Sketch version patch
```

Bytes 1, 2 and 4 are the library's own version (`KBC_FIRMWARE_MAJOR` / `_MINOR` / `_PATCH` in `KBC_Config.h`), the same on every button module: 2.6.0 for this release. Bytes 5–7 are the module sketch's own version, which the sketch passes with `kbc.setSketchVersion(major, minor, patch)` in `setup()`, from its `SKETCH_VERSION_*` constants. A sketch that does not call it reports 0xFF 0xFF 0xFF there (`KMC_SKETCH_VERSION_UNKNOWN`), which a reader shows as unknown.

---

## LED States

### Core States (all modules)

| State   | NeoPixel                        |
|---------|---------------------------------|
| OFF     | Off                             |
| ENABLED | Dim white (scaled by brightness)|
| ACTIVE  | Per-button color, at the RGB cap|

**RGB cap (2.6.0).** Every pixel, the bulb test's white included, goes through `kmcCapColor()` (KerbalModuleCommon 1.10.0): no channel above `KMC_RGB_MAX_BRIGHTNESS`, 96 of 255, with the hue kept; the ENABLED backlight (32) is under the cap and unchanged. A module's bulb test draws about 253 mA for its 12 buttons (672 mA at full white), which keeps the whole controller's sustained peak under about 5 A (`Preorder_Review.md` 7.3.1, §5; arithmetic in KerbalModuleCommon).

### Extended States (capability-flagged modules)

| State          | Color | Behavior              |
|----------------|-------|-----------------------|
| WARNING        | Amber | 500ms on / 500ms off  |
| ALERT          | Red   | 150ms on / 150ms off  |
| ARMED          | Cyan  | Static full bright    |
| PARTIAL_DEPLOY | Amber | Static full bright    |
| CUT            | Red   | Static full bright    |

`CUT` (nibble `0x7`, added v2.1) is the static-red terminal state for deploy → cut/release state machines (e.g. Vehicle Control Heat Shield, Main/Drogue Chute): the button's `ACTIVE` color is the deploy color (GREEN), and `CUT` renders the irreversible terminal in static red.

`ACTIVE_ALT` (nibble `0x8`, added v2.2) renders a **second per-button active color** from an optional alt-color array. Supply it as the 4th constructor argument:

```cpp
KerbalButtonCore kbc(MODULE_TYPE_ID, 0, activeColors, altColors);
```

`ACTIVE` uses `activeColors[i]`; `ACTIVE_ALT` uses `altColors[i]` (falling back to `activeColors[i]` if no alt array was supplied). This drives two-colour buttons that are not a red terminal — No module uses it today (Auxiliary Control's CP Toggle did, before PRI and ALT became separate buttons). It is a core rendering feature and does not require `KBC_CAP_EXTENDED_STATES`.

#### Choosing between `CUT` and `ACTIVE_ALT`

Both give a button a second solid colour beyond `ACTIVE`. Pick by intent:

| Use… | When the second state is… | Colour source | Needs alt array? | Needs extended-states cap? |
|------|---------------------------|---------------|------------------|----------------------------|
| **`CUT`** | an **irreversible terminal** — cut, release, jettison | Fixed `KMC_RED` (enforces the palette's RED = irreversible rule) | No | Yes (it's an extended state) |
| **`ACTIVE_ALT`** | an **arbitrary alternate** of equal status (e.g. mode A / mode B) | Per-button `altColors[i]` (any colour) | Yes | No (core state) |

Rule of thumb: if the second colour is red *because the action is irreversible*, use `CUT` — it is self-documenting and needs zero per-button config. If the two states are simply two options and neither is a red "irreversible" terminal, use `ACTIVE_ALT` with an `altColors` entry. Do not use `ACTIVE_ALT` with red to imitate `CUT`, and do not use `CUT` for a non-terminal toggle.

To enable extended states, pass `KBC_CAP_EXTENDED_STATES` as the capability flags argument to the constructor.

---

## Color Palette

All named colors are defined in `KBC_Colors.h`.

| Constant          | RGB            | Primary Use                    |
|-------------------|----------------|--------------------------------|
| `KBC_GREEN`       | 34, 197, 94    | Default active / nominal       |
| `KBC_RED`         | 239, 68, 68    | Irreversible actions           |
| `KBC_AMBER`       | 245, 158, 11   | Awareness / caution            |
| `KBC_YELLOW`      | 234, 179, 8    | Lights / warp targets          |
| `KBC_GOLD`        | 255, 200, 0    | Solar array / power            |
| `KBC_ORANGE`      | 249, 115, 22   | Engine / thermal               |
| `KBC_CHARTREUSE`  | 163, 230, 53   | Engine Grp 2 / physics warp    |
| `KBC_LIME`        | 132, 204, 22   | Ladder / save                  |
| `KBC_MINT`        | 150, 255, 200  | Load / restore                 |
| `KBC_BLUE`        | 59, 130, 246   | Science Grp 2                  |
| `KBC_SKY`         | 14, 165, 233   | Map family                     |
| `KBC_TEAL`        | 20, 184, 166   | Ship / atmosphere              |
| `KBC_CYAN`        | 6, 182, 212    | Air brake / ARMED state        |
| `KBC_PURPLE`      | 139, 92, 246   | Science collect                |
| `KBC_INDIGO`      | 99, 102, 241   | Science Grp 1                  |
| `KBC_VIOLET`      | 180, 106, 255  | Cargo door                     |
| `KBC_CORAL`       | 255, 100, 54   | IVA                            |
| `KBC_ROSE`        | 255, 80, 120   | Control points                 |
| `KBC_PINK`        | 236, 72, 153   | Antenna / comms                |
| `KBC_MAGENTA`     | 255, 0, 255    | HOLD (Stability Control B10)   |
| `KBC_WHITE_COOL`  | 255, 255, 255  | ENABLED backlight              |
| `KBC_WHITE_WARM`  | 255, 200, 150  | Warp rate                      |
| `KBC_WHITE_SOFT`  | 180, 184, 204  | Low-light environments         |
| `KBC_OFF`         | 0, 0, 0        | Unlit                          |

Custom colors: `KBC_COLOR(r, g, b)` macro or direct `RGBColor` struct.

---

## Module Type ID Registry

| ID     | Module              |
|--------|---------------------|
| `0x01` | UI Control          |
| `0x02` | Function Control    |
| `0x03` | Action Control      |
| `0x04` | Stability Control   |
| `0x05` | Vehicle Control     |
| `0x06` | Time Control        |
| `0xFF` | Unknown             |

---

## Overriding Defaults

Any `KBC_Config.h` constant guarded by `#ifndef` can be overridden per sketch by defining it before the include:

```cpp
#define KBC_ENABLED_BRIGHTNESS  64    // brighter ENABLED backlight
#define KBC_WARNING_ON_MS       300   // faster warning flash
#define KBC_WARNING_OFF_MS      300
#include <KerbalButtonCore.h>
```

The board pins and the NeoPixel colour order are guarded too (2.5.1), so a sketch for other
hardware, such as the KC-01-9101 dev board, sets them the same way:

```cpp
#define KBC_PIN_INT          PIN_PA4    // PA1 on the module boards
#define KBC_PIN_NEO          PIN_PB4    // PA4
#define KBC_NEO_COLOR_ORDER  NEO_GRB    // NEO_RGB (WS2811)
#include <KerbalButtonCore.h>
```

Guarded: `KBC_PIN_INT`, `KBC_PIN_SR_LOAD`, `KBC_PIN_SR_CLK_EN`, `KBC_PIN_SR_CLK`,
`KBC_PIN_SR_DATA`, `KBC_PIN_NEO`, `KBC_NEO_COLOR_ORDER`, `KBC_INPUT_COUNT`,
`KBC_SHIFTREG_COUNT`, `KBC_ENABLED_BRIGHTNESS` and the four flash timings. The I2C pins (hardware),
the NeoPixel count, the polling and debounce timing and the version are fixed.

---

## 24-input switch-group modules

The two switch-group modules — Function Control (0x21) and Vehicle Control
(0x24) — read 24 inputs from three daisy-chained 74HC165 registers
(U18, U19, U20 on KC-01-1812). KBC indices 0–11 are the NeoPixel buttons, 12–15 are
unused (U19 inputs E–H are grounded), and 16–23 are the panel-mounted Switch Group
inputs on terminals U16 / U17 (discrete, no LED). Select the 24-input variant in the sketch by defining
both constants before the include:

```cpp
#define KBC_INPUT_COUNT     24
#define KBC_SHIFTREG_COUNT  3
#include <KerbalButtonCore.h>
```

This widens the input data path and the response packet to a 6-byte payload
(9-byte total packet — three event bytes + three change bytes). The LED path
is unchanged: `activeColors[KBC_BUTTON_COUNT]` is still 16 positions, since
indices 16–23 have no LED hardware. The third register, U20, carries BUTTON16–23
on inputs A–H in the same order as U18 (KC-01-1812 netlist), so its bits map the
same way (see `KBC_SR_BUTTON_MAP` in `KBC_ShiftReg.ipp`).

The library is compiled inside the sketch (see *File Structure*), which is
what lets these `#define`s reach it. Before 2.4 the library sources were
`.cpp` files, which the Arduino IDE compiles on their own without the
sketch's `#define`s: a 24-input module then ran a 16-input library.

---

## Advanced Usage

For module sketches that need extended state behavior, the subsystems are accessible directly:

```cpp
// Set a single button to ARMED state and render immediately
kbc.ledControl().setButtonState(3, KBC_LED_ARMED);
kbc.ledControl().render();

// Read current debounced state of button 5
bool pressed = kbc.shiftReg().getButtonState(5);

// Report a hardware fault to the controller
kbc.reportFault();
```

---

## File Structure

```
KerbalButtonCore/
├── README.md
├── library.properties
├── src/
│   ├── KerbalButtonCore.h      — top-level include (sketches use this only)
│   ├── KerbalButtonCore.ipp
│   ├── KBC_Config.h            — pin definitions and timing constants
│   ├── KBC_Protocol.h          — I2C protocol constants and packet structs
│   ├── KBC_Colors.h            — RGB color palette and helpers
│   ├── KBC_ShiftReg.h/.ipp     — 74HC165 shift register abstraction
│   ├── KBC_LEDControl.h/.ipp   — LED state machine
│   └── KBC_I2C.h/.ipp          — I2C target command handler
└── examples/
    ├── BasicModule/            — minimal core-states-only module sketch
    ├── ExtendedModule/         — module with WARNING/ALERT/ARMED states
    └── DiagnosticDump/         — serial debug output of button and LED state
```

Each example reports its own sketch version in the identity, as a module
sketch does: `SKETCH_VERSION_*` constants passed with `kbc.setSketchVersion()`
at the start of `setup()`. Set them to your sketch's version when you copy one.

The `.ipp` files hold the implementation. `KerbalButtonCore.h` includes them
at its end, so the library is compiled inside the sketch together with the
sketch's configuration `#define`s. Include `KerbalButtonCore.h` from the main
`.ino` only; a second `.cpp` that includes it would define everything twice.

---

## Version history

| Version | Date | Notes |
|---|---|---|
| 2.6.0 | 2026-12-05 | RGB brightness cap: every pixel is written through `kmcCapColor()`, so no channel exceeds `KMC_RGB_MAX_BRIGHTNESS` (96 of 255; hue kept, ENABLED unchanged); the bulb test shows white at the cap (`Preorder_Review.md` 7.3.1, §5). Needs KerbalModuleCommon 1.10.0. |
| 2.5.1 | 2026-11-27 | The board pins (`KBC_PIN_INT`, the four `KBC_PIN_SR_*`, `KBC_PIN_NEO`) and `KBC_NEO_COLOR_ORDER` gain `#ifndef` guards, so a sketch overrides them by defining them before the include, as the header always said. Before, `KBC_Config.h` replaced a sketch's value with the module-board value; the dev-board target had to include `KBC_Config.h` first and `#undef` them. No change for the module sketches, which define none of them. Modules report library 2.5.1. |
| 2.5.0 | 2026-11-26 | The identity response is 8 bytes (I2C spec v2.22 §6): the library patch is appended at byte 4, so a module reports the full library version, 2.5.0 (`KBC_FIRMWARE_PATCH` added), and the module sketch's own version follows at bytes 5–7. `KerbalButtonCore::setSketchVersion()` sets it (0xFF, unknown, until the sketch calls it). The examples (2.1.0) call it with their own `SKETCH_VERSION_*`. Needs KerbalModuleCommon 1.9.0. |
| 2.4.0 | 2026-11-08 | Sources renamed `.cpp` → `.ipp` and included from `KerbalButtonCore.h`, so the sketch's `KBC_INPUT_COUNT` / `KBC_SHIFTREG_COUNT` reach the library. Before, Function and Vehicle Control (24 inputs) ran a 16-input library with a class layout that did not match the sketch. Identity firmware 2.4 (was 2.2). |

---

## License

Licensed under the GNU General Public License v3.0 (GPL-3.0).  
See https://www.gnu.org/licenses/gpl-3.0.html

Code written by J. Rostoker for Jeb's Controller Works.
