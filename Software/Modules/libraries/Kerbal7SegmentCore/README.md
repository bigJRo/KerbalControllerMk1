![Kerbal Controller Mk1](../../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# Kerbal7SegmentCore

**Version:** 2.2.0  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1841/1842 7-Segment Display Module, board V2.1  
**Target MCU:** ATtiny816 (megaTinyCore, 20 MHz internal)  

---

## Overview

Kerbal7SegmentCore is the Arduino library for Kerbal Controller Mk1 7-segment display modules (KC-01-1841). Each module runs on an ATtiny816, acts as an I2C target device, and provides:

- 4-digit 7-segment display via MAX7219 (software SPI, bit-banged)
- Rotary encoder with click-count-based acceleration (sketch-implemented)
- Three SK6812MINI-EA NeoPixel buttons
- Encoder pushbutton (BTN_EN)
- I2C target communication (I2C_Protocol_Specification.md v2.22)
- INT pin assertion for event-driven controller polling

**Design philosophy:** The library is a hardware interface layer only. All application logic — lifecycle, LED state, button behaviour, value tracking — belongs in the sketch. The library reports what the hardware did via `inputState` and `cmdState`. The sketch decides what it means and what to do about it.

**Dependency:** KerbalModuleCommon v1.8.0 (colour palette, command constants, type IDs)

---

## Hardware

**PCB:** KC-01-1841 (schematic) / KC-01-1842 (board)  
**MCU:** ATtiny816-MNR  
**Display IC:** MAX7219CWG+T  
**Display:** FJ4401AG 4-digit 7-segment (common cathode)  
**LEDs:** SK6812MINI-EA (NEO_GRB 3-byte mode — white channel not connected on this board)  
**Encoder:** PEC11R-4220F-S0024 (SW1) with hardware RC debounce (C7/C8 10nF)

### Pin Assignment (verified against the KC-01-1842 V2.1 netlist; ATtiny816 is U3)

| ATtiny816 | Net | Signal | Notes |
|---|---|---|---|
| PA1 (pin 20) | BUTTON01 | BTN01 input (SW2) | Active HIGH, pull-down R16 |
| PA5 (pin 6) | LOAD_DATA | MAX7219 LOAD | Active high latch |
| PA6 (pin 7) | DATA_IN | MAX7219 DATA | Bits shifted MSB first |
| PA7 (pin 8) | CLK | MAX7219 CLK | |
| PB0 (pin 14) | SCL | I2C clock | |
| PB1 (pin 13) | SDA | I2C data | |
| PB3 (pin 11) | BUTTON_EN | Encoder pushbutton | Active HIGH, pull-down R11 |
| PB4 (pin 10) | ENC_A | Encoder channel A | Pull-up R6, series R8, debounce C7 |
| PB5 (pin 9) | ENC_B | Encoder channel B | Pull-up R7, series R9, debounce C8 |
| PC0 (pin 15) | INT_MOD | Interrupt output | Active LOW |
| PC1 (pin 16) | BUTTON03 | BTN03 input (SW4) | Active HIGH, pull-down R18 |
| PC2 (pin 17) | BUTTON02 | BTN02 input (SW3) | Active HIGH, pull-down R17 |
| PC3 (pin 18) | NEOPIX_CMD | SK6812 data chain | LED1→LED2→LED3 (LED4 is the 7-segment display) |

### NeoPixel Note

The SK6812MINI-EA on this board responds to **NEO_GRB 3-byte** framing only. The white channel is not connected. All colour values are passed as `(r, g, b)` directly.

---

## Dependencies

- **KerbalModuleCommon v1.8.0** — colour palette, `KMC_CMD_*` constants, `KMC_TYPE_*` IDs
- **tinyNeoPixel** — bundled with megaTinyCore, no separate install needed
- **Wire** — bundled with megaTinyCore

`Wire.begin()` is called internally by `k7scBegin()` — do **not** call it in the sketch.

---

## Installation

1. Install **KerbalModuleCommon v1.8.0** from zip (Sketch → Include Library → Add .ZIP)
2. Install **Kerbal7SegmentCore v2.0.0** from zip
3. Arduino IDE settings:
   - Board: `ATtiny816` (megaTinyCore)
   - Clock: `20 MHz internal`
   - Programmer: SerialUPDI, 5 V (not jtag2updi: its 4.7 kΩ series resistor against the board's 10 kΩ UPDI pull-up leaves the UPDI low level too high)
   - UPDI header H1 (pin 1 UPDI, 2 GND, 3 V_PROG): with the module powered in its slot, connect UPDI and GND only, not the programmer's VCC; on the bench, the programmer's 5 V on H1-3 may power the module

---

## Quick Start

```cpp
#include <KerbalModuleCommon.h>
#include <Kerbal7SegmentCore.h>

#define I2C_ADDRESS    0x2A
#define DEFAULT_VALUE  200

#define SKETCH_VERSION_MAJOR 1   // this sketch's own version (identity bytes 5-7)
#define SKETCH_VERSION_MINOR 0
#define SKETCH_VERSION_PATCH 0

static int16_t _value = DEFAULT_VALUE;

void setup() {
    k7scSetSketchVersion(SKETCH_VERSION_MAJOR, SKETCH_VERSION_MINOR, SKETCH_VERSION_PATCH);
    k7scBegin(I2C_ADDRESS, KMC_TYPE_GPWS_INPUT, KMC_CAP_DISPLAY);
    buttonsClearAll();
    displayShutdown();
}

void loop() {
    k7scUpdate();

    // Drain input when not active
    if (cmdState.lifecycle != K7SC_ACTIVE) {
        inputState.buttonPressed  = 0;
        inputState.buttonReleased = 0;
        inputState.buttonChanged  = 0;
        inputState.encoderDelta   = 0;
        inputState.encoderChanged = false;
        encoderClearDelta();
        return;
    }

    // Handle encoder
    if (inputState.encoderChanged) {
        int32_t next = (int32_t)_value + inputState.encoderDelta;
        if (next < K7SC_VALUE_MIN) next = K7SC_VALUE_MIN;
        if (next > K7SC_VALUE_MAX) next = K7SC_VALUE_MAX;
        _value = (int16_t)next;
        displaySetValue(_value);

        uint8_t payload[2] = {
            (uint8_t)(_value >> 8),
            (uint8_t)(_value & 0xFF)
        };
        k7scQueuePacket(payload, 2);
    }

    // Clear consumed input
    inputState.buttonPressed  = 0;
    inputState.buttonReleased = 0;
    inputState.buttonChanged  = 0;
    inputState.encoderDelta   = 0;
    inputState.encoderChanged = false;
}
```

---

## State Structs

Two structs form the complete interface between the library and the sketch.

### K7SCCommandState — commands from master controller

Set by the library when I2C commands arrive. Sketch reads and acts.

```cpp
struct K7SCCommandState {
    K7SCLifecycle lifecycle;   // persistent — ACTIVE/SLEEPING/DISABLED/BOOT_READY
    bool isBulbTest;           // persistent — CMD_BULB_TEST 0x01/0x00
    bool isReset;              // one-shot   — CMD_RESET received
    bool hasNewValue;          // one-shot   — CMD_SET_VALUE received
    int16_t newValue;          // value from CMD_SET_VALUE (signed)
    bool hasLEDState;          // one-shot   — CMD_SET_LED_STATE received
    uint8_t ledState;          // raw byte from CMD_SET_LED_STATE
};
```

**Persistent fields** stay set until the master changes them. The sketch should not clear them.  
**One-shot fields** are auto-cleared by the library after one loop iteration.

### K7SCInputState — local hardware input

Accumulated between sketch reads. Sketch clears fields after consuming them.

```cpp
struct K7SCInputState {
    uint8_t buttonPressed;   // rising edge bitmask — bit0=BTN01 … bit3=BTN_EN
    uint8_t buttonReleased;  // falling edge bitmask
    uint8_t buttonChanged;   // any edge (pressed | released)
    int16_t encoderDelta;    // net clicks since last clear (+CW, -CCW)
    bool    encoderChanged;  // true if any encoder movement since last clear
};
```

---

## API Reference

### Top-level

```cpp
void k7scSetSketchVersion(uint8_t major, uint8_t minor, uint8_t patch);   // before k7scBegin()
void k7scBegin(uint8_t i2cAddress, uint8_t typeId, uint8_t capFlags);
void k7scUpdate();   // call every loop — polls hardware, clears one-shot flags
```

### Packet transmission

```cpp
// Sketch assembles payload, library prepends 3-byte header and asserts INT.
// Last-write-wins if called multiple times before master reads.
void k7scQueuePacket(const uint8_t* payload, uint8_t length);
```

### Display

```cpp
void     displaySetValue(uint16_t value);        // 0–9999, no leading zeros
uint16_t displayGetValue();
void     displaySetIntensity(uint8_t intensity); // 0–15
void     displayTest();                          // all segments on
void     displayTestEnd();
void     displayBlank();
void     displayRestore();
void     displayShutdown();                      // low power
void     displayWake();
```

### Encoder

```cpp
void encoderPoll();          // called by k7scUpdate()
void encoderClearDelta();    // discard accumulated ISR clicks + clear inputState
```

### Buttons / NeoPixels

```cpp
void buttonSetPixel(uint8_t index, uint8_t r, uint8_t g, uint8_t b);
void buttonsShow();
void buttonsClearAll();
```

---

## Lifecycle

```
Power on → BOOT_READY (library asserts INT) → master reads → DISABLE
DISABLED  : all dark, defaults, input suppressed
ACTIVE    : sketch running, pilot can interact
SLEEPING  : state frozen, input suppressed, no visual change
```

The sketch detects transitions by comparing `cmdState.lifecycle` to its previous value each loop.

---

## Packet Protocol

### Universal header (bytes 0–2, built by library)

| Byte | Content |
|---|---|
| 0 | Status: bits 1:0 = lifecycle, bit 2 = fault, bit 3 = data_changed |
| 1 | Module Type ID |
| 2 | Transaction counter (uint8, wraps 255→0) |

### Payload (bytes 3+, assembled by sketch)

Content and length are module-specific. The library treats the payload as opaque bytes.

### Identity packet (8 bytes, on GET_IDENTITY)

| Byte | Content |
|---|---|
| 0 | Module Type ID |
| 1 | Library version major |
| 2 | Library version minor |
| 3 | Capability flags |
| 4 | Library version patch |
| 5 | Sketch version major |
| 6 | Sketch version minor |
| 7 | Sketch version patch |

Bytes 1, 2 and 4 are the library's version (`K7SC_FIRMWARE_MAJOR` / `_MINOR` / `_PATCH` in `K7SC_Config.h`): 2.2.0 for this release, on both the GPWS Input Panel and Pre-Warp Time (I2C spec v2.22 §6). Bytes 5–7 are the module sketch's own version, which the sketch passes with `k7scSetSketchVersion()` before `k7scBegin()`, from its `SKETCH_VERSION_*` constants; until then they read 0xFF (unknown).

---

## Encoder Acceleration

Step size is based on consecutive clicks in the same direction. Direction reversal resets the count — the first click of a new direction always steps by 1.

| Consecutive clicks | Step |
|---|---|
| 1–14 | 1 |
| 15–29 | 10 |
| 30–49 | 100 |
| 50+ | 1000 |

The click count also resets if no encoder event arrives within `K7SC_ENC_ACCEL_TIMEOUT_MS` (default 500ms). This ensures a pause mid-scroll always returns to slow mode on the next click, regardless of direction.

---

## Tunable Constants

All `#ifndef`-guarded in `K7SC_Config.h`:

| Constant | Default | Description |
|---|---|---|
| `K7SC_ENC_MEDIUM_COUNT` | 15 | Clicks before step→10 |
| `K7SC_ENC_FAST_COUNT` | 30 | Clicks before step→100 |
| `K7SC_ENC_TURBO_COUNT` | 50 | Clicks before step→1000 |
| `K7SC_STEP_SLOW` | 1 | Step at slow speed |
| `K7SC_STEP_MEDIUM` | 10 | Step at medium speed |
| `K7SC_STEP_FAST` | 100 | Step at fast speed |
| `K7SC_STEP_TURBO` | 1000 | Step at turbo speed |
| `K7SC_ENC_ACCEL_TIMEOUT_MS` | 500 | Inactivity window after which click count resets (ms). Set to 0 to disable |
| `K7SC_MAX_INTENSITY` | 8 | MAX7219 startup intensity (0–15) |
| `K7SC_POLL_INTERVAL_MS` | 5 | Button and encoder poll rate (ms) |

---

## Changelog

### v2.2.0 (2026-12-05)
- RGB brightness cap: `buttonSetPixel()` writes every pixel through `kmcCapColor()` (KerbalModuleCommon 1.10.0), so no channel exceeds `KMC_RGB_MAX_BRIGHTNESS` (96 of 255), with the hue kept. It covers every colour a sketch sets, the bulb test's `KMC_WHITE` included; `KMC_BACKLIT` and the ENABLED level are under the cap (`Preorder_Review.md` 7.3.1, §5)

### v2.1.0 (2026-11-26)
- The identity packet is 8 bytes (I2C spec v2.22 §6): the library patch is appended at byte 4, and the module sketch's own version follows at bytes 5–7
- `k7scSetSketchVersion()` added: the sketch passes its version for bytes 5–7 (0xFF, unknown, until it is called). The examples `BasicDisplayModule` and `DiagnosticDump` (2.1.0) call it with their own `SKETCH_VERSION_*` constants
- The identity reports the library's real version, 2.1.0. Until now `K7SC_FIRMWARE_MAJOR` / `_MINOR` were still 1.0, so a 2.0.0 module reported 1.0
- `K7SC_FIRMWARE_PATCH` added; `K7SC_IDENTITY_SIZE` is `KMC_IDENTITY_SIZE` (needs KerbalModuleCommon 1.9.0)

### v2.0.0 (2026-04-28)

**Breaking changes — complete API redesign:**

- `ButtonConfig`, `BTN_MODE_CYCLE`, `BTN_MODE_TOGGLE`, `BTN_MODE_FLASH` removed — button state machines now belong in the sketch
- `k7scBegin()` no longer takes `btnConfigs` or `initialValue` — sketch manages these
- `encoderSetValue()`, `buttonsGetStateByte()`, `buttonsGetEncoderPress()` removed
- `k7scGetPendingEvents()`, `k7scI2CIsSleeping()`, `k7scSetINTEnabled()`, `k7scSuppressINT()` removed
- `k7scQueuePacket()` replaces library-managed packet building — sketch assembles payload

**New:**
- `K7SCCommandState` struct — all master commands visible to sketch via `cmdState`
- `K7SCInputState` struct — all hardware events visible to sketch via `inputState`
- `encoderClearDelta()` — atomically discard ISR-accumulated clicks
- `buttonSetPixel()` / `buttonsShow()` — direct NeoPixel control

**Architecture:**
- Library is now a pure hardware interface — no lifecycle management, no LED state machine, no INT gating
- Encoder reports raw signed delta; sketch implements acceleration
- Buttons report edges only; sketch implements all state logic
- INT assertion is entirely sketch-controlled via `k7scQueuePacket()`

### v1.1.0 (2026-04-27)
- Hardware corrections, interrupt-driven encoder, click-count acceleration, time-based debounce

---

## License

GNU General Public License v3.0 — https://www.gnu.org/licenses/gpl-3.0.html  
Code by J. Rostoker, Jeb's Controller Works.
