![Kerbal Controller Mk1](../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KCMk1_Joystick_Rotation

**Module:** Joystick Rotation  
**Version:** 2.1  
**Date:** 2026-11-26  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1831/1832 Joystick Module, board V2.1  
**Library:** KerbalJoystickCore v2.4.0 or later  

---

## Overview

The Joystick Rotation module provides three-axis rotational input for Kerbal Space Program vessel control. Axis data is calibrated at startup, filtered through a deadzone and change threshold, and delivered to the system controller as signed INT16 values via I2C. Two NeoPixel RGB buttons provide trim reset and trim set functions. The joystick pushbutton is the A/P disconnect in SPC and PLN, the brakes while held in RVR, and Left Shift (run) while held on EVA (the actual action is sequenced controller-side; the module only reports the button).

This module is **not** a KerbalButtonCore (KBC) module. It uses the KerbalJoystickCore library and communicates via the Kerbal Controller Mk1 I2C protocol using a device-specific 12-byte data packet.

---

## Module Identity

| Parameter | Value |
|---|---|
| I2C Address | `0x28` |
| Module Type ID | `0x09` |
| Capability Flags | `0x08` (KJC_CAP_JOYSTICK) |
| Identity | 8 bytes (I2C spec §6): the KerbalJoystickCore version, 2.4.0, at bytes 1/2/4 and this sketch's own version, 2.1.0, at bytes 5–7 (`SKETCH_VERSION_*` in the sketch, passed with `kjcSetSketchVersion()`) |
| Data Packet Size | 12 bytes |
| NeoPixel Buttons | 2 (BTN01, BTN02) |
| GPIO Buttons | 1 (BTN_JOY — no LED) |
| Analog Axes | 3 (AXIS1, AXIS2, AXIS3) |

---

## Panel Layout

![Joystick Rotation Panel Layout](panel_layout.svg)

---

## Button and Axis Reference

### NeoPixel Buttons

| Button | Pin | Function | Active Color | Notes |
|---|---|---|---|---|
| BTN01 | PC2 | Reset Trim | GREEN | Resets all trim to zero |
| BTN02 | PB3 | Trim Set | AMBER | Adds the current stick deflection to the trim; each press adds to the trim already set |

### Joystick Button

| Button | Pin | Function | LED | Notes |
|---|---|---|---|---|
| BTN_JOY | PB5 | A/P disconnect (SPC / PLN) / Brakes while held (RVR) / Run hold, Left Shift (EVA) | None | Active high, hardware pull-down. Action sequenced controller-side by control mode. |

### Analog Axes

| Axis | Pin | ADC Channel | Function | Output Range |
|---|---|---|---|---|
| AXIS1 | PA5 | AIN5 | X axis | -32767 to +32767 |
| AXIS2 | PA6 | AIN6 | Y axis | -32767 to +32767 |
| AXIS3 | PA7 | AIN7 | Z rotation | -32767 to +32767 |

All axis values are signed INT16, centered at zero. Center position is calibrated at startup. Do not touch the joystick during the first ~80ms after power-on.

---

## I2C Protocol

### Data Packet (12 bytes, module → controller)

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

### INT Assertion Strategy

| Source | Behavior |
|---|---|
| Button change | Immediate INT, no throttling |
| Axis outside deadzone, above change threshold | INT if quiet period elapsed |
| Joystick at rest (within deadzone) | No INT |
| Joystick held steady (below change threshold) | No INT |

Default thresholds (all in raw ADC counts):

| Parameter | Default | Notes |
|---|---|---|
| Deadzone | ±32 counts | ~3.1% of full range |
| Change threshold | ±8 counts | ~0.8% of full range |
| Quiet period | 10 ms | Max 100 axis reads/second |

---

## Wiring

### On-Module Connections

| Signal | ATtiny816 Pin | Net |
|---|---|---|
| AXIS1 | PA5 (pin 6) | Joystick X via extension connector |
| AXIS2 | PA6 (pin 7) | Joystick Y via extension connector |
| AXIS3 | PA7 (pin 8) | Joystick Z-rotation via extension connector |
| BTN_JOY | PB5 (pin 9) | Joystick pushbutton via extension connector |
| BTN01 | PC2 (pin 17) | NeoPixel button 1 |
| BTN02 | PB3 (pin 11) | NeoPixel button 2 |
| NEOPIX_CMD | PC1 (pin 16) | NeoPixel data output |
| INT | PA1 (pin 20) | Interrupt output (active low) |
| SCL | PB0 (pin 14) | I2C clock |
| SDA | PB1 (pin 13) | I2C data |

### Extension Connector (U6)

The 6-pin screw terminal (DB127S-5.08-6P) carries the physical joystick signals:

| Pin | Signal |
|---|---|
| 1 | GND |
| 2 | BTN_JOY |
| 3 | AXIS3 |
| 4 | AXIS2 |
| 5 | AXIS1 |
| 6 | VCC |

---

## Installation

### Prerequisites

1. Arduino IDE with megaTinyCore installed
2. KerbalJoystickCore library installed (`Sketch → Include Library → Add .ZIP Library`)
3. tinyNeoPixel_Static included with megaTinyCore — no separate install needed

### Arduino IDE Settings

| Setting | Value |
|---|---|
| Board | ATtiny816 (megaTinyCore) |
| Clock | 10 MHz or higher |
| tinyNeoPixel Port | **Port C** — NeoPixel is on PC1 |
| Programmer | SerialUPDI, 5 V (not jtag2updi: its 4.7 kΩ series resistor against the board's 10 kΩ UPDI pull-up leaves the UPDI low level too high) |

### Flash Procedure

1. Open `KCMk1_Joystick_Rotation.ino` in Arduino IDE
2. Confirm IDE settings — especially **Port C** for NeoPixel
3. Connect the programmer to the module's UPDI header H1 (pin 1 UPDI, 2 GND, 3 +5V). With the module powered in its slot, connect UPDI and GND only: H1-3 is the module's +5V rail itself, so the programmer's VCC would sit in parallel with the 5 V converter's output. On the bench, the programmer's 5 V on H1-3 may power the module
4. Click Upload
5. Do not touch the joystick at power-on — calibration runs in the first ~80ms

### Verify Operation

After flashing, BTN01 and BTN02 should illuminate dim white (ENABLED state). Move the joystick and confirm INT asserts and axis data changes. Use the `DiagnosticDump` example from the KerbalJoystickCore library to verify all axes and buttons via serial output.

---

## I2C Bus Position

| Address | Module |
|---|---|
| `0x20` | UI Control |
| `0x21` | Function Control |
| `0x22` | Action Control |
| `0x23` | Stability Control |
| `0x24` | Vehicle Control |
| `0x25` | Time Control |
| `0x26` | EVA Module |
| `0x27` | Reserved |
| `0x28` | **Joystick Rotation** — this module |
| `0x29` | Joystick Translation |

---

## Revision History

| Version | Date | Notes |
|---|---|---|
| 1.0 | 2026-04-08 | Initial release |
| 2.1 | 2026-11-26 | The identity reports this sketch's own version, 2.1.0, at bytes 5–7 next to the KerbalJoystickCore version (I2C spec v2.22 §6), so a change to the sketch alone can be seen from the bus: `SKETCH_VERSION_*` constants added, passed to the library with `kjcSetSketchVersion()` in `setup()`. The README had stayed at 1.0 while the sketch header read 2.0.0 (the v2 protocol update); 2.1.0 follows the header. Needs KerbalJoystickCore 2.4.0 and KerbalModuleCommon 1.9.0. |
