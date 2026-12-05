![Kerbal Controller Mk1](../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KCMk1_Stability_Control

**Module:** Stability Control  
**Version:** 2.2  
**Date:** 2026-11-26  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1801/1802 Button Module, board V2.1  
**Library:** KerbalButtonCore v2.5.0 or later  

---

## Overview

The Stability Control module provides ten SAS mode buttons, a HOLD button, and a control-inversion modifier for Kerbal Space Program (Module UI Reference v6.0 §9.4).

This module uses all 12 NeoPixel RGB button positions (KBC indices 0–11). KBC indices 12–15 are not wired, and the master ignores them. KBC indices 12–13 were the SAS_ENA / RCS_ENA inputs, which moved to Switch Group 2 on the Vehicle Control module as of v2.0. KBC indices 14–15 were the Stage / Stage Enable inputs; they are gone, and STAGE is now a safe-line button with a hardware arming switch (Module UI Reference §7).

B10 was RCS until v2.0. RCS is no longer on this module: it is the RCS switch in Switch Group 2 on the Vehicle Control module. B10 is now HOLD.

---

## Module Identity

| Parameter | Value |
|---|---|
| I2C Address | `0x23` |
| Module Type ID | `0x04` (KBC_TYPE_STABILITY_CONTROL) |
| Capability Flags | `0x00` (core states only) |
| Identity | 8 bytes (I2C spec §6): the KerbalButtonCore version, 2.5.1, at bytes 1/2/4 and this sketch's own version, 2.2.0, at bytes 5–7 (`SKETCH_VERSION_*` in the sketch, passed with `kbc.setSketchVersion()`) |
| Extended States | No |
| NeoPixel Buttons | 12 (KBC indices 0–11) |
| Not Installed | KBC indices 12–15 (not wired; the master ignores them) |

---

## Panel Layout

Physical panel orientation: 2 rows x 6 columns. Column 6 is leftmost, Column 1 is rightmost. Button numbering starts top-right (B0) and proceeds left across each row.

![Stability Control Panel Layout](panel_layout.svg)

Active state colors shown. All NeoPixel buttons (B0–B11) illuminate dim white in the ENABLED state. Discrete positions B12–B15 are outside the NeoPixel grid, not wired, and not shown.

---

## Button Reference

### NeoPixel Buttons (KBC indices 0-11)

| KBC Index | Net | Function | Active Color | Notes |
|---|---|---|---|---|
| B0 | BUTTON00 | Target | GREEN | SAS mode — one active at a time |
| B1 | BUTTON01 | Anti-Target | GREEN | SAS mode |
| B2 | BUTTON02 | Radial In | GREEN | SAS mode |
| B3 | BUTTON03 | Radial Out | GREEN | SAS mode |
| B4 | BUTTON04 | Normal | GREEN | SAS mode |
| B5 | BUTTON05 | Anti-Normal | GREEN | SAS mode |
| B6 | BUTTON06 | Prograde | GREEN | SAS mode |
| B7 | BUTTON07 | Retrograde | GREEN | SAS mode |
| B8 | BUTTON08 | Stab Assist | GREEN | SAS mode |
| B9 | BUTTON09 | Maneuver | GREEN | SAS mode |
| B10 | BUTTON10 | HOLD | MAGENTA | HOLD on / off, resolved on the master (Module UI Reference §8.1) |
| B11 | BUTTON11 | Invert | AMBER | Control modifier |

### Discrete Positions (KBC indices 12-15)

| KBC Index | Net | Signal | LED | Notes |
|---|---|---|---|---|
| B12 | BUTTON12 | Not installed | N/A | (was SAS_ENA — moved to Switch Group 2) |
| B13 | BUTTON13 | Not installed | N/A | (was RCS_ENA — moved to Switch Group 2) |
| B14 | BUTTON14 | Not wired | N/A | (was Stage — removed; the master ignores this index) |
| B15 | BUTTON15 | Not wired | N/A | (was Stage Enable — removed; the master ignores this index) |

### Color Design Notes

- **SAS modes (GREEN)** — all 10 SAS modes share uniform green. Only one mode can be active at a time in KSP, so the single illuminated green button identifies the current mode without any color distinction between modes.
- **HOLD (MAGENTA)** — magenta is the usual avionics autopilot colour, and it stands out from the green SAS row.
- **Invert (AMBER)** — amber signals awareness; control inversion modifies whatever SAS mode is active and warrants a distinct visual.

---

## Wiring

### NeoPixel Button Inputs

| Switch | Net | KBC Index | Function |
|---|---|---|---|
| SW1 | BUTTON00 | 0 | Target |
| SW2 | BUTTON01 | 1 | Anti-Target |
| SW3 | BUTTON02 | 2 | Radial In |
| SW4 | BUTTON03 | 3 | Radial Out |
| SW5 | BUTTON04 | 4 | Normal |
| SW6 | BUTTON05 | 5 | Anti-Normal |
| SW7 | BUTTON06 | 6 | Prograde |
| SW8 | BUTTON07 | 7 | Retrograde |
| SW9 | BUTTON08 | 8 | Stab Assist |
| SW10 | BUTTON09 | 9 | Maneuver |
| SW11 | BUTTON10 | 10 | HOLD |
| SW12 | BUTTON11 | 11 | Invert |

### Discrete Positions

| Terminal | Net | KBC Index | Signal |
|---|---|---|---|
| CN2-3 | BUTTON12 | 12 | Not installed |
| CN2-4 | BUTTON13 | 13 | Not installed |
| CN1-1 | BUTTON14 | 14 | Not wired |
| CN1-2 | BUTTON15 | 15 | Not wired |

These terminal inputs have no LED.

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

1. Open `KCMk1_Stability_Control.ino` in Arduino IDE
2. Confirm IDE settings above
3. Connect the programmer to the module's UPDI header H1 (pin 1 UPDI, 2 GND, 3 V_PROG). With the module powered in its slot, connect UPDI and GND only, not the programmer's VCC; on the bench, the programmer's 5 V on H1-3 may power the module
4. Click Upload

### Verify Operation

After flashing, the module powers on dark (BOOT_READY → DISABLED). Once the controller sends `CMD_ENABLE`, NeoPixel buttons B0–B11 illuminate in dim white ENABLED state. Use the `DiagnosticDump` example sketch for full verification.

---

## I2C Bus Position

| Address | Module |
|---|---|
| `0x20` | UI Control |
| `0x21` | Function Control |
| `0x22` | Action Control |
| `0x23` | **Stability Control** — this module |
| `0x24` | Vehicle Control |
| `0x25` | Time Control |
| `0x26`–`0x2E` | Reserved / future modules |

---

## Protocol Reference

Full I2C protocol specification: `I2C_Protocol_Specification.md` v2.10

Button state packet (7 bytes): 3-byte universal header (status, type ID, transaction counter) followed by events HI/LO and change HI/LO. Bits of note in the events/change planes:
- Bit 10 — HOLD button
- Bits 12–15 — not wired; the master ignores them

LED nibble notes for `CMD_SET_LED_STATE`:
- B12-B15: any value accepted but ignored (not wired, no LED hardware)

---

## Revision History

| Version | Date | Notes |
|---|---|---|
| 1.0 | 2026-04-07 | Initial release |
| 2.0 | 2026-06-28 | Updated to KerbalButtonCore v2.0 (I2C protocol v2.6): RCS added at B10 (GREEN); SAS_ENA/RCS_ENA inputs at B12/B13 removed (moved to Switch Group 2); B14/B15 documented as the discrete staging input and staging-enable input + interlock LED. Packet gains the universal 3-byte header; module powers on dark until CMD_ENABLE. PCB designator corrected to KC-01-1802. |
| 2.1 | 2026-10-27 | B10 is HOLD (MAGENTA), replacing RCS; RCS is the Switch Group 2 RCS switch on the Vehicle Control module. The B14 Stage and B15 Stage Enable inputs (and the staging-interlock LED) are removed; STAGE is a safe-line button (Module UI Reference v6.0 §7). B12–B15 are not wired and the master ignores them. |
| 2.2 | 2026-11-26 | The identity reports this sketch's own version, 2.2.0, at bytes 5–7 next to the KerbalButtonCore version (I2C spec v2.22 §6), so a change to the sketch alone can be seen from the bus: `SKETCH_VERSION_*` constants added, passed to the library with `kbc.setSketchVersion()` in `setup()`. Needs KerbalButtonCore 2.5.0 and KerbalModuleCommon 1.9.0. |
