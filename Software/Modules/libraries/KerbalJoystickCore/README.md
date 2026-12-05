![Kerbal Controller Mk1](../../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KerbalJoystickCore

**Version:** 2.5.0  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1831/1832 Joystick Module, board V2.1  
**Target MCU:** ATtiny816 (megaTinyCore)  
**Protocol:** I2C_Protocol_Specification.md v2.22 (conformant)  

---

## Overview

KerbalJoystickCore is the Arduino library for Kerbal Controller Mk1 analog joystick modules. Each module runs on an ATtiny816 and acts as an I2C target device, reporting joystick axis data and button state to the system controller.

The library manages:

- 3 analog axes via ATtiny816 internal ADC (10-bit, 0-1023)
- Startup calibration — reads center position at boot
- Deadzone filtering — suppresses output within ±KJC_DEADZONE counts of center
- Change threshold filtering — suppresses output when movement < KJC_CHANGE_THRESHOLD counts
- Split-range INT16 scaling via Arduino map()
- Option E hybrid INT assertion strategy
- 2 NeoPixel RGB buttons (WS2811, tinyNeoPixel_Static) on PC1
- 1 joystick pushbutton (direct GPIO, no LED)
- I2C target communication, conformant with I2C Protocol v2.22 (universal
  3-byte header, transaction counter, lifecycle state machine)

This is **not** a KerbalButtonCore (KBC) module. It shares the same I2C wire protocol but uses a device-specific 12-byte data packet (3-byte header + 9-byte joystick payload).

---

## Hardware

**PCB:** KC-01-1831 (schematic) / KC-01-1832 (board)  
**MCU:** ATtiny816-MNR

### Pin Assignment

| ATtiny816 Pin | Net Name | Function |
|---|---|---|
| PA1 (pin 20) | INT | Interrupt output (active low) |
| PA5 (pin 6) | AXIS1 | Analog input — X axis |
| PA6 (pin 7) | AXIS2 | Analog input — Y axis |
| PA7 (pin 8) | AXIS3 | Analog input — Z rotation |
| PB0 (pin 14) | SCL | I2C clock |
| PB1 (pin 13) | SDA | I2C data |
| PB3 (pin 11) | BUTTON02 | NeoPixel button 2 |
| PB5 (pin 9) | BUTTON_JOY | Joystick pushbutton (active high, R13 10 kΩ pull-down) |
| PC1 (pin 16) | NEOPIX_CMD | NeoPixel data output |
| PC2 (pin 17) | BUTTON01 | NeoPixel button 1 |

### Extension Connector (U6)

The 6-pin screw terminal exposes AXIS1, AXIS2, AXIS3, BUTTON_JOY, +5 V and GND for the physical joystick connection. Wire the stick's push button between pin 6 (+5 V) and pin 2 (BUTTON_JOY); R13 (10 kΩ) holds the input low when it is open.

---

## I2C Protocol

**Address:** Set per sketch (0x28 = Rotation, 0x29 = Translation)  
**Speed:** 400 kHz recommended  
**Packet format:** Device-specific, 12 bytes (see Section 9.2 of protocol spec)  
**Identity:** 8 bytes (spec §6): type ID, library major, minor, capability flags, library patch, sketch major, minor, patch. The library version (bytes 1, 2, 4) is `KJC_FIRMWARE_MAJOR` / `_MINOR` / `_PATCH` in `KJC_Config.h`, 2.5.0 for this release, the same on both sticks. Bytes 5–7 are the module sketch's own version, which the sketch passes with `kjcSetSketchVersion(major, minor, patch)` before `kjcBegin()`, from its `SKETCH_VERSION_*` constants; a sketch that does not call it reports 0xFF there (unknown).

### Data Packet (module → controller, 12 bytes)

```
Byte 0:    Status byte   (lifecycle bits 1:0, fault bit 2, data-changed bit 3)
Byte 1:    Module Type ID
Byte 2:    Transaction counter (increments per INT assertion, wraps 255→0)
Byte 3:    Button events (rising edges; bit0=BTN_JOY, bit1=BTN01, bit2=BTN02)
Byte 4:    Change mask   (same bit layout)
Byte 5:    Button state  (persistent; same bit layout)
Byte 6-7:  AXIS1         (int16, big-endian, -32767 to +32767)
Byte 8-9:  AXIS2         (int16, big-endian, -32767 to +32767)
Byte 10-11:AXIS3         (int16, big-endian, -32767 to +32767)
```

The module powers on in BOOT_READY (INT asserted, held until the controller
reads the boot packet and sends CMD_DISABLE). Lifecycle: BOOT_READY →
DISABLED → ACTIVE ↔ SLEEPING, driven by CMD_ENABLE/DISABLE/SLEEP/WAKE.

### INT Assertion — Option E Hybrid Strategy

| Source | Behavior |
|---|---|
| Button change | Immediate INT, no throttling |
| Axis outside deadzone + above change threshold | INT asserted if quiet period elapsed |
| Joystick at rest (within deadzone) | No INT |
| Joystick held steady (below change threshold) | No INT |

---

## ADC Processing Pipeline

All threshold comparisons happen in raw ADC counts before map() is called:

```
1. Read raw ADC (10-bit, 0-1023)
2. Deadzone: if |raw - center| <= KJC_DEADZONE → output 0, suppress if already 0
3. Change threshold: if |raw - lastSentRaw| <= KJC_CHANGE_THRESHOLD → suppress
4. Split map to INT16:
     raw >= center: map(raw, center, 1023,  0,      32767)
     raw <  center: map(raw, 0,      center, -32767, 0    )   (never -32768: that is KJC_AXIS_SUPPRESS)
5. Store lastSentRaw and return scaled INT16
```

---

## Default Constants

| Constant | Default | Description |
|---|---|---|
| `KJC_DEADZONE` | 32 | Deadzone radius in ADC counts (~3.1%) |
| `KJC_CHANGE_THRESHOLD` | 8 | Minimum change in ADC counts to report (~0.8%) |
| `KJC_QUIET_PERIOD_MS` | 10 | Minimum ms between axis-driven INT assertions |
| `KJC_CALIBRATION_SAMPLES` | 16 | ADC samples averaged at startup |
| `KJC_POLL_INTERVAL_MS` | 5 | ADC and button poll rate |
| `KJC_ENABLED_BRIGHTNESS` | 32 | ENABLED state dim white brightness |

All `#ifndef`-guarded constants can be overridden by defining them before the include in the sketch.

---

## Quick Start

```cpp
#include <Wire.h>
#include <KerbalJoystickCore.h>

const RGBColor activeColors[KJC_NEO_COUNT] = {
    KJC_GREEN,   // BTN01
    KJC_AMBER,   // BTN02
};

#define SKETCH_VERSION_MAJOR 1   // this sketch's own version (identity bytes 5-7)
#define SKETCH_VERSION_MINOR 0
#define SKETCH_VERSION_PATCH 0

void setup() {
    kjcSetSketchVersion(SKETCH_VERSION_MAJOR, SKETCH_VERSION_MINOR, SKETCH_VERSION_PATCH);
    Wire.begin(0x28);
    kjcBegin(0x09, KJC_CAP_JOYSTICK, activeColors);
}

void loop() {
    kjcUpdate();
}
```

Do not touch the joystick during the first ~80ms after power-on. Calibration reads center position at startup.

---

## Module Registry

| Module | Type ID | I2C Address | BTN01 | BTN02 |
|---|---|---|---|---|
| Joystick Rotation | `0x09` | `0x28` | Reset Trim — GREEN | Trim Set — AMBER |
| Joystick Translation | `0x0A` | `0x29` | Cycle Camera — MAGENTA | Camera Reset — GREEN |

---

## IDE Settings

| Setting | Value |
|---|---|
| Board | ATtiny816 (megaTinyCore) |
| Clock | 10 MHz or higher |
| tinyNeoPixel Port | **Port C** — NeoPixel is on PC1 |
| Programmer | SerialUPDI, 5 V (not jtag2updi: its 4.7 kΩ series resistor against the board's 10 kΩ UPDI pull-up leaves the UPDI low level too high) |

The UPDI header is H1 (pin 1 UPDI, 2 GND, 3 +5V). With the module powered in its slot, connect UPDI and GND only: H1-3 is the module's +5V rail itself, so the programmer's VCC would sit in parallel with the 5 V converter's output. On the bench, the programmer's 5 V on H1-3 may power the module.

---

## File Structure

```
KerbalJoystickCore/
├── README.md
├── library.properties
├── src/
│   ├── KerbalJoystickCore.h/.ipp  — top-level include and update loop
│   ├── KJC_Config.h               — pins, constants, thresholds
│   ├── KJC_Colors.h               — RGB palette and helpers
│   ├── KJC_ADC.h/.ipp             — analog axis reading and processing
│   ├── KJC_Buttons.h/.ipp         — button input and NeoPixel LED control
│   └── KJC_I2C.h/.ipp             — I2C target and INT management
└── examples/
    ├── BasicJoystickModule/       — minimal sketch template
    └── DiagnosticDump/            — serial debug and hardware verification
```

Each example reports its own sketch version in the identity, as a module
sketch does: `SKETCH_VERSION_*` constants passed with `kjcSetSketchVersion()`
before `kjcBegin()`. Set them to your sketch's version when you copy one.

The `.ipp` files hold the implementation. `KerbalJoystickCore.h` includes them
at its end, so the library is compiled inside the sketch together with the
sketch's configuration `#define`s (for example `KJC_AXIS2_INVERT -1` in the
Translation sketch). Include `KerbalJoystickCore.h` from the main `.ino` only.

---

## Version history

| Version | Date | Notes |
|---|---|---|
| 2.5.0 | 2026-12-05 | RGB brightness cap: `buttonsRender()` writes every pixel through `kmcCapColor()`, so no channel exceeds `KMC_RGB_MAX_BRIGHTNESS` (96 of 255; hue kept, ENABLED unchanged); the bulb test shows white at the cap (`Preorder_Review.md` 7.3.1, §5). Needs KerbalModuleCommon 1.10.0. |
| 2.4.0 | 2026-11-26 | The identity response is 8 bytes (I2C spec v2.22 §6): the library patch is appended at byte 4, so a module reports the full library version, 2.4.0 (`KJC_FIRMWARE_PATCH` added; 2.3.1 had reported 2.3), and the module sketch's own version follows at bytes 5–7, set with the new `kjcSetSketchVersion()` (0xFF, unknown, until the sketch calls it). The examples (2.1.0) call it with their own `SKETCH_VERSION_*`. Needs KerbalModuleCommon 1.9.0. |
| 2.3.1 | 2026-11-25 | BUTTON01 is on PC2 (pin 17), as wired on the Joystick Module board; the library read PC0 (pin 15), which is not connected, so BTN01 never registered. Pin tables corrected; the stick terminal is U6. Identity firmware stays 2.3. |
| 2.3.0 | 2026-11-09 | Full negative deflection raises INT (GitHub #114). The low side of the split map ran to -32768, which is `INT16_MIN`, the `KJC_AXIS_SUPPRESS` sentinel, so a sample at the negative rail was treated as "no change": it raised no INT and reached the master only with the next packet something else triggered. The map now runs -32767 to +32767, symmetric, so the sentinel is never a real value. Identity firmware 2.3. |
| 2.2.0 | 2026-11-08 | Each button edge is reported once (`buttonsGetChangeMask` no longer re-arms the mask from the state latched at the previous read, which reported every edge twice). Sources renamed `.cpp` → `.ipp` and included from `KerbalJoystickCore.h`, so a sketch's `KJC_AXISn_INVERT` reaches the library (the Translation stick's AXIS2 was not inverted). Identity firmware 2.2 (was 2.0). |

---

## License

Licensed under the GNU General Public License v3.0 (GPL-3.0).  
See https://www.gnu.org/licenses/gpl-3.0.html

Code written by J. Rostoker for Jeb's Controller Works.
