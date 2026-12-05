![Kerbal Controller Mk1](../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KCMk1_Time_Control

**Module:** Time Control  
**Version:** 2.1  
**Date:** 2026-11-26  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1801/1802 Button Module, board V2.1  
**Library:** KerbalButtonCore v2.5.0 or later  

---

## Overview

The Time Control module provides time warp control, warp target selection, physics warp, game pause, and quicksave / quickload functions for Kerbal Space Program.

The panel uses a yellow family color theme reflecting the unusual and consequential nature of time manipulation. All five warp target buttons share YELLOW, warp rate controls use WARM WHITE, physics warp uses CHARTREUSE to distinguish it from standard warp, and game state actions use AMBER (pause/stop), LIME (save), and MINT (load).

This module uses 12 NeoPixel RGB button positions (KBC indices 0-11). Inputs B12 and B13 (terminal CN2) carry the SPC / PLN / RVR control-mode selector, which the master decodes. B14 and B15 are not connected. None of B12-B15 has an LED.

---

## Module Identity

| Parameter | Value |
|---|---|
| I2C Address | `0x25` |
| Module Type ID | `0x06` (KBC_TYPE_TIME_CONTROL) |
| Capability Flags | `0x00` (core states only) |
| Identity | 8 bytes (I2C spec §6): the KerbalButtonCore version, 2.5.1, at bytes 1/2/4 and this sketch's own version, 2.1.0, at bytes 5–7 (`SKETCH_VERSION_*` in the sketch, passed with `kbc.setSketchVersion()`) |
| Extended States | No |
| Populated Buttons | 12 (KBC indices 0-11) |
| Discrete LEDs | None |

---

## Panel Layout

Physical panel orientation: 2 rows x 6 columns. Column 6 is leftmost, Column 1 is rightmost. Button numbering starts top-right (B0) and proceeds left across each row.

![Time Control Panel Layout](panel_layout.svg)

Active state colors shown. All buttons illuminate dim white in the ENABLED state. The yellow color family reads as a coherent "time warp" panel at a glance.

---

## Button Reference

| KBC Index | Net | Function | Active Color | Color Family | Notes |
|---|---|---|---|---|---|
| B0 | BUTTON00 | ApA | YELLOW | Warp target | Warp to apoapsis |
| B1 | BUTTON01 | Stop | AMBER | Awareness | Stop time warp |
| B2 | BUTTON02 | PeA | YELLOW | Warp target | Warp to periapsis |
| B3 | BUTTON03 | PHYS | CHARTREUSE | Physics warp | Engage physics time warp |
| B4 | BUTTON04 | MNVR | YELLOW | Warp target | Warp to maneuver node |
| B5 | BUTTON05 | Fwd | WARM WHITE | Warp rate | Increase time warp |
| B6 | BUTTON06 | SOI | YELLOW | Warp target | Warp to SOI change |
| B7 | BUTTON07 | Back | WARM WHITE | Warp rate | Decrease time warp |
| B8 | BUTTON08 | Morn | YELLOW | Warp target | Warp to morning (sunrise) |
| B9 | BUTTON09 | Load | MINT | Restoration | Load quicksave |
| B10 | BUTTON10 | Pause | AMBER | Awareness | Pause game |
| B11 | BUTTON11 | Save | LIME | Positive | Quicksave |
| B12, B13 | Terminal CN2 | Control-mode selector | — | — | B12 = SPC, B13 = RVR, neither = PLN. No LED |
| B14, B15 | — | Not connected | — | — | — |

### Color Design Notes

- **Warp targets (YELLOW)** — ApA, PeA, MNVR, SOI, and Morn all share yellow. They are all "jump to a point in time" actions and the uniform color reinforces that.
- **Warp rate (WARM WHITE)** — Fwd and Back are rate controls, not destinations. Warm white is in the yellow family but clearly not a destination button.
- **PHYS (CHARTREUSE)** — physics warp is mechanically different from standard time warp. Chartreuse is warm and yellow-adjacent but distinct enough to stand out from the warp target bank.
- **Stop / Pause (AMBER)** — both interrupt the flow of time. Amber signals awareness — these require the pilot's attention.
- **Save (LIME)** — positive reinforcement. Saving is a good thing.
- **Load (MINT)** — restoration / recovery. Mint is fresh and cool, distinct from save's lime, and reads as "going back" rather than "going forward."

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

| Switch | Net | KBC Index | Function |
|---|---|---|---|
| SW1 | BUTTON00 | 0 | ApA |
| SW2 | BUTTON01 | 1 | Stop |
| SW3 | BUTTON02 | 2 | PeA |
| SW4 | BUTTON03 | 3 | PHYS |
| SW5 | BUTTON04 | 4 | MNVR |
| SW6 | BUTTON05 | 5 | Fwd |
| SW7 | BUTTON06 | 6 | SOI |
| SW8 | BUTTON07 | 7 | Back |
| SW9 | BUTTON08 | 8 | Morn |
| SW10 | BUTTON09 | 9 | Load |
| SW11 | BUTTON10 | 10 | Pause |
| SW12 | BUTTON11 | 11 | Save |
| CN2 (terminal) | BUTTON12, BUTTON13 | 12-13 | Control-mode selector (SPC / PLN / RVR) |
| CN1 (terminal) | BUTTON14, BUTTON15 | 14-15 | Not connected |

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

1. Open `KCMk1_Time_Control.ino` in Arduino IDE
2. Confirm IDE settings above
3. Connect the programmer to the module's UPDI header H1 (pin 1 UPDI, 2 GND, 3 V_PROG). With the module powered in its slot, connect UPDI and GND only, not the programmer's VCC; on the bench, the programmer's 5 V on H1-3 may power the module
4. Click Upload

### Verify Operation

After flashing, all 12 buttons should illuminate in dim white ENABLED state. Use the `DiagnosticDump` example sketch from the KerbalButtonCore library to verify all button inputs and LED outputs before installing in the controller chassis.

---

## I2C Bus Position

| Address | Module |
|---|---|
| `0x20` | UI Control |
| `0x21` | Function Control |
| `0x22` | Action Control |
| `0x23` | Stability Control |
| `0x24` | Vehicle Control |
| `0x25` | **Time Control** — this module |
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
Two buttons per byte, high nibble first, values 0x0-0x2
```

---

## Revision History

| Version | Date | Notes |
|---|---|---|
| 1.0 | 2026-04-07 | Initial release |
| 2.1 | 2026-11-26 | The identity reports this sketch's own version, 2.1.0, at bytes 5–7 next to the KerbalButtonCore version (I2C spec v2.22 §6), so a change to the sketch alone can be seen from the bus: `SKETCH_VERSION_*` constants added, passed to the library with `kbc.setSketchVersion()` in `setup()`. The README had stayed at 1.0 while the sketch header read 2.0.0 (the v2 protocol update); 2.1.0 follows the header. Needs KerbalButtonCore 2.5.0 and KerbalModuleCommon 1.9.0. |
