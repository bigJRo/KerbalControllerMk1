![Kerbal Controller Mk1](../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KCMk1_Action_Control

**Module:** Action Control  
**Version:** 2.1  
**Date:** 2026-11-26  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1801/1802 Button Module, board V2.1  
**Library:** KerbalButtonCore v2.5.0 or later  

---

## Overview

The Action Control module provides twelve custom action group toggles (AG1–AG12) for Kerbal Space Program. All twelve positions are uniform GREEN action-group buttons.

This module uses all 12 NeoPixel RGB button positions (KBC indices 0–11). KBC indices 12–15 (terminals CN1 / CN2) are not wired on this panel. (As of v2.0 the former CP PRI / CP ALT control-point buttons at B10/B11 are action groups — the control-point functions moved to the AUX CTRL module — and the CTRL_MODE inputs moved to the SPC / PLN / RVR control-mode selector, wired to Time Control B12 / B13.)

---

## Module Identity

| Parameter | Value |
|---|---|
| I2C Address | `0x22` |
| Module Type ID | `0x03` (KBC_TYPE_ACTION_CONTROL) |
| Capability Flags | `0x00` (core states only) |
| Identity | 8 bytes (I2C spec §6): the KerbalButtonCore version, 2.5.1, at bytes 1/2/4 and this sketch's own version, 2.1.0, at bytes 5–7 (`SKETCH_VERSION_*` in the sketch, passed with `kbc.setSketchVersion()`) |
| Extended States | No |
| NeoPixel Buttons | 12 (KBC indices 0–11) |
| Not Installed | KBC indices 12–15 (no-connect) |

---

## Panel Layout

Physical panel orientation: 2 rows × 6 columns. Column 6 is leftmost, Column 1 is rightmost. Button numbering starts top-right (B0) and proceeds left across each row.

![Action Control Panel Layout](panel_layout.svg)

Active state colors shown. All NeoPixel buttons illuminate dim white in the ENABLED state.

---

## Button Reference

### NeoPixel Buttons (KBC indices 0–11)

The AG number is resolved controller-side; the module reports button events only.

| KBC Index | Net | Function | Active Color | Notes |
|---|---|---|---|---|
| B0 | BUTTON00 | AG 6 | GREEN | Action group — user defined |
| B1 | BUTTON01 | AG 12 | GREEN | Action group — user defined |
| B2 | BUTTON02 | AG 5 | GREEN | Action group — user defined |
| B3 | BUTTON03 | AG 11 | GREEN | Action group — user defined |
| B4 | BUTTON04 | AG 4 | GREEN | Action group — user defined |
| B5 | BUTTON05 | AG 10 | GREEN | Action group — user defined |
| B6 | BUTTON06 | AG 3 | GREEN | Action group — user defined |
| B7 | BUTTON07 | AG 9 | GREEN | Action group — user defined |
| B8 | BUTTON08 | AG 2 | GREEN | Action group — user defined |
| B9 | BUTTON09 | AG 8 | GREEN | Action group — user defined |
| B10 | BUTTON10 | AG 1 | GREEN | Action group — user defined (was CP PRI) |
| B11 | BUTTON11 | AG 7 | GREEN | Action group — user defined (was CP ALT) |

KBC indices 12–15 (BUTTON12–15, terminals CN2 and CN1) are not wired on this panel.

### Color Design Notes

- **Action Groups (GREEN)** — all twelve action groups share uniform green. They are user-configurable per vessel in KSP so no functional color distinction is meaningful between them. A single illuminated green button instantly identifies the active group.

---

## LED States

This module uses core LED states only for NeoPixel buttons. Discrete inputs have no LED state.

| State | NeoPixel Behavior | Discrete Behavior |
|---|---|---|
| OFF | Unlit | N/A |
| ENABLED | Dim white backlight | N/A |
| ACTIVE | Full brightness, button color | N/A |

---

## Wiring

### NeoPixel Button Inputs

| Switch | Net | KBC Index | Function |
|---|---|---|---|
| SW1 | BUTTON00 | 0 | AG 6 |
| SW2 | BUTTON01 | 1 | AG 12 |
| SW3 | BUTTON02 | 2 | AG 5 |
| SW4 | BUTTON03 | 3 | AG 11 |
| SW5 | BUTTON04 | 4 | AG 4 |
| SW6 | BUTTON05 | 5 | AG 10 |
| SW7 | BUTTON06 | 6 | AG 3 |
| SW8 | BUTTON07 | 7 | AG 9 |
| SW9 | BUTTON08 | 8 | AG 2 |
| SW10 | BUTTON09 | 9 | AG 8 |
| SW11 | BUTTON10 | 10 | AG 1 |
| SW12 | BUTTON11 | 11 | AG 7 |

KBC indices 12–15 (BUTTON12–15, terminals CN2 and CN1) are not wired on this panel.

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

1. Open `KCMk1_Action_Control.ino` in Arduino IDE
2. Confirm IDE settings above
3. Connect the programmer to the module's UPDI header H1 (pin 1 UPDI, 2 GND, 3 V_PROG). With the module powered in its slot, connect UPDI and GND only, not the programmer's VCC; on the bench, the programmer's 5 V on H1-3 may power the module
4. Click Upload

### Verify Operation

After flashing, the module powers on dark (BOOT_READY → DISABLED). Once the controller sends `CMD_ENABLE`, all 12 NeoPixel buttons illuminate in a dim white ENABLED state. Use the `DiagnosticDump` example sketch from the KerbalButtonCore library for full verification.

---

## I2C Bus Position

This module occupies address `0x22`. The system controller expects `KBC_TYPE_ACTION_CONTROL` (0x03) at this address during startup enumeration.

| Address | Module |
|---|---|
| `0x20` | UI Control |
| `0x21` | Function Control |
| `0x22` | **Action Control** ← this module |
| `0x23` | Stability Control |
| `0x24` | Vehicle Control |
| `0x25` | Time Control |
| `0x26`–`0x2E` | Reserved / future modules |

---

## Protocol Reference

Full I2C protocol specification: `I2C_Protocol_Specification.md` v2.10

Button state packet (module → controller, INT-triggered, 7 bytes):
```
Byte 0:   Status byte   (lifecycle bits 1:0, fault bit 2, data-changed bit 3)
Byte 1:   Module Type ID
Byte 2:   Transaction counter
Byte 3:   Button events HI  (bit N = button N, current state)
Byte 4:   Button events LO  (bit N = button 8+N)
Byte 5:   Change mask  HI   (bit N = button N changed since last read)
Byte 6:   Change mask  LO
```

LED state command (controller → module):
```
CMD_SET_LED_STATE (0x02) + 8 bytes nibble-packed
Values for the B12–B15 nibbles are accepted but ignored (no LED hardware)
```

---

## Revision History

| Version | Date | Notes |
|---|---|---|
| 1.0 | 2026-04-07 | Initial release |
| 2.0 | 2026-06-28 | Updated to KerbalButtonCore v2.0 (I2C protocol v2.6): B10/B11 are now AG1/AG7 action groups (GREEN), former CP PRI/ALT moved to AUX CTRL; CTRL_MODE discrete inputs removed (moved to direct-wired Ctrl Mode Toggle); B12–B15 now no-connect. Packet gains the universal 3-byte header; module powers on dark until CMD_ENABLE. PCB designator corrected to KC-01-1802. |
| 2.1 | 2026-11-26 | The identity reports this sketch's own version, 2.1.0, at bytes 5–7 next to the KerbalButtonCore version (I2C spec v2.22 §6), so a change to the sketch alone can be seen from the bus: `SKETCH_VERSION_*` constants added, passed to the library with `kbc.setSketchVersion()` in `setup()`. Needs KerbalButtonCore 2.5.0 and KerbalModuleCommon 1.9.0. |
