![Kerbal Controller Mk1](../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KCMk1_UI_Control

**Module:** UI Control  
**Version:** 2.1  
**Date:** 2026-11-26  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1801/1802 Button Module, board V2.1  
**Library:** KerbalButtonCore v2.5.0 or later  

---

## Overview

The UI Control module provides cinematic, navigation, and interface control functions for Kerbal Space Program. It is the first module on the KBC I2C bus and communicates with the system controller as an I2C target device.

This module uses 12 of the 16 available button positions. KBC indices 12-15 (terminal inputs on CN2 and CN1, no LED) are not wired on this panel.

---

## Module Identity

| Parameter | Value |
|---|---|
| I2C Address | `0x20` |
| Module Type ID | `0x01` (KBC_TYPE_UI_CONTROL) |
| Capability Flags | `0x00` (core states only) |
| Identity | 8 bytes (I2C spec §6): the KerbalButtonCore version, 2.5.1, at bytes 1/2/4 and this sketch's own version, 2.1.0, at bytes 5–7 (`SKETCH_VERSION_*` in the sketch, passed with `kbc.setSketchVersion()`) |
| Extended States | No |
| Populated Buttons | 12 (KBC indices 0-11) |
| Discrete LEDs | None |

---

## Panel Layout

Physical panel orientation: 2 rows × 6 columns. Column 6 is leftmost, Column 1 is rightmost. Button numbering starts top-right (B0) and proceeds left across each row.

![UI Control Panel Layout](panel_layout.svg)

Active state colors shown. All buttons illuminate dim white in the ENABLED state.

---

## Button Reference

| KBC Index | Net | Function | Active Color | Color Family |
|---|---|---|---|---|
| B0 | BUTTON00 | Screenshot | GREEN | General UI |
| B1 | BUTTON01 | Debug | RED | Caution |
| B2 | BUTTON02 | UI Toggle | GREEN | General UI |
| B3 | BUTTON03 | Nav Ball Toggle | AMBER | Awareness |
| B4 | BUTTON04 | Map Reset | SKY | Map family |
| B5 | BUTTON05 | Navball Reference Cycle | GREEN | General UI |
| B6 | BUTTON06 | Map Forward | SKY | Map family |
| B7 | BUTTON07 | Ship Forward | TEAL | Ship family |
| B8 | BUTTON08 | Map Back | SKY | Map family |
| B9 | BUTTON09 | Ship Back | TEAL | Ship family |
| B10 | BUTTON10 | Map Enable | SKY | Map family |
| B11 | BUTTON11 | IVA | CORAL | Mode shift |
| B12–B15 | — | Not installed | — | — |

### Color Design Notes

- **Map family (SKY)** — four map control buttons share a unified sky blue, reading as a navigation group at a glance
- **Ship family (TEAL)** — vessel cycling buttons in teal, related to but distinct from the map family
- **Nav Ball (AMBER)** — amber indicates awareness; toggling the nav ball is a significant display change worth noticing
- **IVA (CORAL)** — coral distinguishes a full perspective mode shift from general UI toggles
- **Debug (RED)** — red signals caution; debug menu access is not a normal flight operation

---

## LED States

This module uses core LED states only. No extended states (WARNING, ALERT, ARMED, PARTIAL_DEPLOY) are implemented.

| State | Behavior | Trigger |
|---|---|---|
| OFF | Unlit | Controller sends `0x0` for this button |
| ENABLED | Dim white backlight | Controller sends `0x1` — button ready |
| ACTIVE | Full brightness, button color | Controller sends `0x2` — function engaged |

---

## Wiring

Button inputs are connected sequentially to the shift register chain:

| Switch | Net | KBC Index | Function |
|---|---|---|---|
| SW1 | BUTTON00 | 0 | Screenshot |
| SW2 | BUTTON01 | 1 | Debug |
| SW3 | BUTTON02 | 2 | UI Toggle |
| SW4 | BUTTON03 | 3 | Nav Ball Toggle |
| SW5 | BUTTON04 | 4 | Map Reset |
| SW6 | BUTTON05 | 5 | Cycle Nav |
| SW7 | BUTTON06 | 6 | Map Forward |
| SW8 | BUTTON07 | 7 | Ship Forward |
| SW9 | BUTTON08 | 8 | Map Back |
| SW10 | BUTTON09 | 9 | Ship Back |
| SW11 | BUTTON10 | 10 | Map Enable |
| SW12 | BUTTON11 | 11 | IVA |
| CN2, CN1 (terminals) | BUTTON12–15 | 12–15 | Not connected |

---

## Installation

### Prerequisites

1. Arduino IDE with megaTinyCore installed
2. KerbalButtonCore library installed (`Sketch → Include Library → Add .ZIP Library`)
3. ShiftIn library installed (InfectedBytes/ArduinoShiftIn)
4. tinyNeoPixel_Static included with megaTinyCore — no separate install needed

### Arduino IDE Settings

| Setting | Value |
|---|---|
| Board | ATtiny816 (megaTinyCore) |
| Clock | 10 MHz internal or higher |
| tinyNeoPixel Port | **Port A** — critical for NeoPixel timing |
| Programmer | SerialUPDI, 5 V (not jtag2updi: its 4.7 kΩ series resistor against the board's 10 kΩ UPDI pull-up leaves the UPDI low level too high) |

### Flash Procedure

1. Open `KCMk1_UI_Control.ino` in Arduino IDE
2. Confirm IDE settings above
3. Connect the programmer to the module's UPDI header H1 (pin 1 UPDI, 2 GND, 3 V_PROG). With the module powered in its slot, connect UPDI and GND only, not the programmer's VCC; on the bench, the programmer's 5 V on H1-3 may power the module
4. Click Upload

### Verify Operation

After flashing, all 12 buttons should illuminate in a dim white ENABLED state within one second of power-on. Use the `DiagnosticDump` example sketch from the KerbalButtonCore library to verify button inputs and LED outputs before installing in the controller chassis.

---

## I2C Bus Position

This module occupies address `0x20`, the first position in the KBC address range. The system controller expects `KBC_TYPE_UI_CONTROL` (0x01) at this address during startup enumeration. If the wrong module type is detected, the controller will flag a configuration error.

Full bus address map:

| Address | Module |
|---|---|
| `0x20` | **UI Control** ← this module |
| `0x21` | Function Control |
| `0x22` | Action Control |
| `0x23` | Stability Control |
| `0x24` | Vehicle Control |
| `0x25` | Time Control |
| `0x26`–`0x2E` | Reserved / future modules |

---

## Protocol Reference

Full I2C protocol specification: `KBC_Protocol_Spec.md` v1.2

Button state packet (module → controller, INT-triggered):
```
Byte 0-1: Current state bitmask  (bit N = KBC index N, 1=pressed)
Byte 2-3: Change mask            (bit N = changed since last read)
```

LED state command (controller → module):
```
CMD_SET_LED_STATE (0x02) + 8 bytes nibble-packed
Two buttons per byte, high nibble first, values 0x0-0x6
```

---

## Revision History

| Version | Date | Notes |
|---|---|---|
| 1.0 | 2026-04-07 | Initial release |
| 2.1 | 2026-11-26 | The identity reports this sketch's own version, 2.1.0, at bytes 5–7 next to the KerbalButtonCore version (I2C spec v2.22 §6), so a change to the sketch alone can be seen from the bus: `SKETCH_VERSION_*` constants added, passed to the library with `kbc.setSketchVersion()` in `setup()`. The README had stayed at 1.0 while the sketch header read 2.0.0 (the v2 protocol update); 2.1.0 follows the header. Needs KerbalButtonCore 2.5.0 and KerbalModuleCommon 1.9.0. |
