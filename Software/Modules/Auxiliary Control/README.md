![Kerbal Controller Mk1](../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KCMk1_Auxiliary_Control

**Module:** Auxiliary Control (AUX CTRL)  
**Version:** 2.2  
**Date:** 2026-11-26  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1801/1802 Button Module, board V2.1  
**Library:** KerbalButtonCore v2.5.0 or later  

---

## Overview

The Auxiliary Control module (AUX CTRL) provides twelve mixed-function buttons for Kerbal Space Program: EVA kerbal controls, undocking, and vessel control-point selection. The functions are grouped by game context — most buttons act only during EVA, and UN DOCK and the two control-point buttons (PRI, ALT) work in all modes (Module UI Reference v6.0 §9.7).

This module replaces the former standalone 6-button EVA module (PCB KC-01-1852). It is now a standard 12-button KerbalButtonCore module built on the KC-01-1802 Button Module Base, identical in form to Action Control and UI Control.

This module uses all 12 NeoPixel RGB button positions (KBC indices 0–11). KBC indices 12–15 (terminals CN2 and CN1) are not wired on this panel.

As with Action Control and UI Control, all functions are resolved controller-side. The module only reports button events and renders the LED states the controller commands; it has no knowledge of game state, control points, or keystrokes.

---

## Module Identity

| Parameter | Value |
|---|---|
| I2C Address | `0x26` |
| Module Type ID | `0x07` (KMC_TYPE_AUX_CTRL) |
| Capability Flags | `0x00` (core states only) |
| Identity | 8 bytes (I2C spec §6): the KerbalButtonCore version, 2.5.1, at bytes 1/2/4 and this sketch's own version, 2.2.0, at bytes 5–7 (`SKETCH_VERSION_*` in the sketch, passed with `kbc.setSketchVersion()`) |
| Extended States | No |
| NeoPixel Buttons | 12 (KBC indices 0–11) |
| Not Installed | KBC indices 12–15 (no-connect) |
| PCB | KC-01-1802 Button Module, board V2.1 |
| Panel | B2 |

---

## Panel Layout

Physical panel orientation: 2 rows × 6 columns. Column 6 is leftmost, Column 1 is rightmost. Even KBC indices populate Row 1, odd KBC indices populate Row 2. Button numbering starts top-right (B0) and proceeds left across each row.

![Auxiliary Control Panel Layout](panel_layout.svg)

```
              Col 6        Col 5        Col 4        Col 3        Col 2        Col 1
            (left)                                                          (right)
          +-----------+-----------+-----------+-----------+-----------+-----------+
 Row 1    |    B10    |    B8     |    B6     |    B4     |    B2     |    B0     |
          | CTRL PT   | UN DOCK   | EVA Chute | Jump /    | Board     | EVA       |
          | PRI       | (GOLD)    | (AMBER)   | Let Go    | Craft     | Lights    |
          | (ROSE)    |           |           |(CHARTREUSE)| (GREEN)  | (MINT)    |
          +-----------+-----------+-----------+-----------+-----------+-----------+
 Row 2    |    B11    |    B9     |    B7     |    B5     |    B3     |    B1     |
          | CTRL PT   | Plant Flag| Helmet    | Grab      | EVA       | Jetpack   |
          | ALT       | (SEAFOAM) | Toggle    | (SEAFOAM) | Construct.| Enable    |
          | (PINK)    |           | (SKY)     |           | (TEAL)    | (LIME)    |
          +-----------+-----------+-----------+-----------+-----------+-----------+
```

Active state colors shown. All NeoPixel buttons illuminate dim white in the ENABLED state.

---

## Button Reference

### NeoPixel Buttons (KBC indices 0–11)

The function is resolved controller-side; the module reports button events only.

| KBC Index | Net | Function | Active Color | Active When | Controller Implementation |
|---|---|---|---|---|---|
| B0 | BUTTON00 | EVA Lights | MINT | isEVA | KEYBOARD_EMULATOR U |
| B1 | BUTTON01 | Jetpack Enable | LIME | isEVA | KEYBOARD_EMULATOR R |
| B2 | BUTTON02 | Board Craft | GREEN | isEVA | KEYBOARD_EMULATOR B |
| B3 | BUTTON03 | EVA Construction | TEAL | isEVA | KEYBOARD_EMULATOR I |
| B4 | BUTTON04 | Jump / Let Go | CHARTREUSE | isEVA | KEYBOARD_EMULATOR Space |
| B5 | BUTTON05 | Grab | SEAFOAM | isEVA | KEYBOARD_EMULATOR F |
| B6 | BUTTON06 | EVA Chute | AMBER | isEVA | KEYBOARD_EMULATOR P |
| B7 | BUTTON07 | Helmet Toggle | SKY | isEVA | KEYBOARD_EMULATOR O |
| B8 | BUTTON08 | UN DOCK | GOLD | all modes | Toggles base CAG 37; lit while KSP reports the group active |
| B9 | BUTTON09 | Plant Flag | SEAFOAM | isEVA | KEYBOARD_EMULATOR G (controller flashes briefly on press, returns to ENABLED) |
| B10 | BUTTON10 | Control point PRI | ROSE | all modes | Base CAG 35 (deactivates ALT, then activates PRI) |
| B11 | BUTTON11 | Control point ALT | PINK | all modes | Base CAG 36 (deactivates PRI, then activates ALT) |

KBC indices 12–15 (BUTTON12–15, terminals CN2 and CN1) are not wired on this panel.

#### Context Notes

- **EVA buttons (B0–B7, B9)** act only when the controller has `isEVA = true`. With no kerbal on EVA the master leaves these dark (OFF) and ignores presses (Module UI Reference §9.7).
- **UN DOCK (B8)** works in all modes. Each press toggles base CAG 37 (undock / decouple docking ports); the LED is lit while KSP reports the group active. The UN DOCK label artwork is made (`Documents/Labels`) but not yet fitted to the panel (Module UI Reference §15).
- **Control-Point buttons (B10/B11)** work in all modes (see Control Point Logic below).
- **UN DOCK, PRI and ALT** carry the control-group offset: CAG = base + (control group − 1) × 40 (Module UI Reference §4).
- **Plant Flag (B9)** is momentary — the controller flashes the button briefly on press, then returns it to ENABLED.

### Color Design Notes

- **EVA cluster (B0–B7, B9)** — each EVA action carries a distinct hue so the active kerbal action is identifiable at a glance: EVA Lights (MINT), Jetpack Enable (LIME), Board Craft (GREEN), EVA Construction (TEAL), Jump / Let Go (CHARTREUSE), Grab (SEAFOAM), EVA Chute (AMBER), Helmet Toggle (SKY), Plant Flag (SEAFOAM). Grab and Plant Flag share SEAFOAM as paired "interact with the world" actions.
- **UN DOCK (GOLD)** — the colour this position already had as Cruise Control, kept for UN DOCK.
- **Control Point (ROSE / PINK)** — the two control-point buttons share the warm rose/pink family. ROSE is PRI (B10), PINK is ALT (B11). See Control Point Logic.

### Control Point Logic

B10 (PRI) and B11 (ALT) select the vessel control point. They are two separate buttons, managed controller-side via base Custom Action Groups (CAGs) 35 and 36, adjusted by the active control-group offset (Module UI Reference §9.7):

| Control point | Button | Base CAG | Active Color |
|---|---|---|---|
| Primary (PRI) | B10 | 35 | ROSE |
| Alternate (ALT) | B11 | 36 | PINK |

- **Pressing one switches to that control point.** The controller deactivates the other's CAG first, then activates its own.
- **Its LED stays lit (ACTIVE)** to show which control point is active.
- **Pressing the one already active does nothing.**
- Each button has a single ACTIVE colour; the module uses no alternate colours.

---

## LED States

This module uses core LED states only. It has no alternate colours and no flash/extended states.

| State | NeoPixel Behavior |
|---|---|
| OFF | Unlit |
| ENABLED | Dim white backlight |
| ACTIVE | Full brightness, button color |

The module powers on dark (BOOT_READY → DISABLED). On `CMD_ENABLE` from the controller, all 12 NeoPixel buttons illuminate to the ENABLED (dim white) state. The controller then drives individual buttons to ACTIVE as game context dictates.

---

## Wiring

### NeoPixel Button Inputs

Switches SW1–SW12 (nets BUTTON00–BUTTON11) map to KBC indices 0–11 in order.

| Switch | Net | KBC Index | Function |
|---|---|---|---|
| SW1 | BUTTON00 | 0 | EVA Lights |
| SW2 | BUTTON01 | 1 | Jetpack Enable |
| SW3 | BUTTON02 | 2 | Board Craft |
| SW4 | BUTTON03 | 3 | EVA Construction |
| SW5 | BUTTON04 | 4 | Jump / Let Go |
| SW6 | BUTTON05 | 5 | Grab |
| SW7 | BUTTON06 | 6 | EVA Chute |
| SW8 | BUTTON07 | 7 | Helmet Toggle |
| SW9 | BUTTON08 | 8 | UN DOCK |
| SW10 | BUTTON09 | 9 | Plant Flag |
| SW11 | BUTTON10 | 10 | Control point PRI |
| SW12 | BUTTON11 | 11 | Control point ALT |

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

1. Open `KCMk1_Auxiliary_Control.ino` in Arduino IDE
2. Confirm IDE settings above
3. Connect the programmer to the module's UPDI header H1 (pin 1 UPDI, 2 GND, 3 V_PROG). With the module powered in its slot, connect UPDI and GND only, not the programmer's VCC; on the bench, the programmer's 5 V on H1-3 may power the module
4. Click Upload

### Verify Operation

After flashing, the module powers on dark (BOOT_READY → DISABLED). Once the controller sends `CMD_ENABLE`, all 12 NeoPixel buttons illuminate in a dim white ENABLED state. Use the `DiagnosticDump` example sketch from the KerbalButtonCore library for full verification.

---

## I2C Bus Position

This module occupies address `0x26`. The system controller expects `KMC_TYPE_AUX_CTRL` (0x07) at this address during startup enumeration.

| Address | Module |
|---|---|
| `0x20` | UI Control |
| `0x21` | Function Control |
| `0x22` | Action Control |
| `0x23` | Stability Control |
| `0x24` | Vehicle Control |
| `0x25` | Time Control |
| `0x26` | **Auxiliary Control** ← this module |
| `0x27`–`0x2E` | Reserved / future modules |

---

## Protocol Reference

Full I2C protocol specification: `I2C_Protocol_Specification.md` v2.10

Standard 7-byte button state packet (module → controller, INT-triggered): a 3-byte universal header followed by a 4-byte payload (button events HI/LO, change mask HI/LO).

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

Identity response (controller → module, `CMD_GET_IDENTITY`):
```
Module Type ID 0x07 · library major/minor · capability flags 0x00 · library patch
· sketch major/minor/patch
(8 bytes, I2C spec §6; the library is KerbalButtonCore 2.5.1, the sketch 2.2.0)
```

---

## Revision History

| Version | Date | Notes |
|---|---|---|
| 1.0 | 2026-06-28 | Initial release. Replaces the former standalone 6-button EVA module (KC-01-1852) with a standard 12-button KerbalButtonCore module on the KC-01-1802 Button Module Base. Adds Cruise Control (B8) and the control-point cluster (B10 CP Toggle PRI/ALT, B11 CP Docking Port). KerbalButtonCore v2.1.0, I2C protocol v2.6; core LED states only (no extended states). |
| 1.1 | 2026-06-28 | CP Toggle (B10) now renders the canonical CORAL Alternate colour via the new `KBC_LED_ACTIVE_ALT` state (KerbalButtonCore v2.2 / KerbalModuleCommon v1.6), using the sketch's `altColors` array — ROSE for Primary (`ACTIVE`), CORAL for Alternate (`ACTIVE_ALT`). No longer ROSE-only. |
| 2.0 | 2026-10-27 | B8 is UN DOCK (GOLD, base CAG 37 toggle, all modes), replacing Cruise Control. B10 is control point PRI (ROSE, base CAG 35) and B11 control point ALT (PINK, base CAG 36), two separate buttons replacing the CP Toggle PRI / ALT and CP Docking Port scheme (Module UI Reference v6.0 §9.7). The CORAL alternate colour, the `altColors` array and the use of `KBC_LED_ACTIVE_ALT` are removed. |
| 2.2 | 2026-11-26 | The identity reports this sketch's own version, 2.2.0, at bytes 5–7 next to the KerbalButtonCore version (I2C spec v2.22 §6), so a change to the sketch alone can be seen from the bus: `SKETCH_VERSION_*` constants added, passed to the library with `kbc.setSketchVersion()` in `setup()`. The sketch header had read 2.1.0 since the 2.0 change here; 2.2.0 is above both. Needs KerbalButtonCore 2.5.0 and KerbalModuleCommon 1.9.0. |
