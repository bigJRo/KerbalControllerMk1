![Kerbal Controller Mk1](../../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KerbalModuleCommon

**Version:** 1.10.0  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  

---

## Overview

KerbalModuleCommon is the shared foundation library for all Kerbal Controller Mk1 modules. It is the single source of truth for:

- `RGBColor` struct and the `KMC_*` colour palette
- I2C command byte definitions (`KMC_CMD_*`)
- Module Type ID registry (`KMC_TYPE_*`)
- Capability flags (`KMC_CAP_*`)
- Packet header status constants (`KMC_STATUS_*`)
- LED state nibble values (`KMC_LED_*`)
- LED payload nibble pack/unpack helpers

All module libraries (Kerbal7SegmentCore, KerbalButtonCore, KerbalJoystickCore) and standalone module sketches depend on this library.

---

## Installation

Sketch → Include Library → Add .ZIP → select `KerbalModuleCommon_v1.1.0.zip`

Supported architectures: `megaavr`, `renesas_uno`, and `*`. Header-only — no platform-specific code.

---

## Colour Type

```cpp
struct RGBColor { uint8_t r, g, b; };
```

All hardware on this system uses NEO_GRB 3-byte pixels. Colours are stored as `RGBColor` and passed directly to `setPixelColor(i, r, g, b)` — the NeoPixel library handles wire-order reordering internally.

### RGB brightness cap (1.10.0)

`KMC_RGB_MAX_BRIGHTNESS` (96 of 255) is the most any NeoPixel channel is driven. `kmcCapColor(c)` scales a colour whose brightest channel is over the cap down so that channel sits at the cap, keeping its hue, and passes dimmer colours (the ENABLED backlight, `KMC_BACKLIT`) unchanged. KerbalButtonCore, KerbalJoystickCore and Kerbal7SegmentCore apply it where they write each pixel, bulb test included, so the palette below is what is asked for and the cap is what is shown.

Why 96 (`Preorder_Review.md` 7.3.1, §5; owner decision 2026-12-04: keep the peak under about 5 A, the class of the 5.5 × 2.1 mm barrel input). From Power Budget v1.4, at 56 mA per pixel at full white and 5 V through each module's MPM3610 at 88 % (1 mA at 5 V = 0.473 mA at 12 V):

| | Pixels | 5 V (mA) | 12 V input (mA) |
|---|---|---|---|
| Full white, all pixels (7 button modules × 12, GPWS and Pre-Warp × 3, two joysticks × 2) | 94 | 5,264 | 2,492 |
| Capped, white at 96 / 255 (the bulb test) | 94 | 1,982 | 938 |
| Saving | | | 1,554 |

The A+B peak in Power Budget v1.4 is 7,077 mA; capped it is 5,523 mA, which still counts the Throttle's fader motor at stall (1,100 mA). The stall is limited to 0.5 s (Throttle 2.6.0), so the sustained worst case counts the motor running (550 mA): 4,973 mA, or about 4,990 mA with the DFPlayer at its volume cap (KerbalDisplayAudio 1.4.0). A Button Module's bulb test drops from 882 to 463 mA at 5 V.

---

## System Colour Palette

All colours hardware-validated on SK6812MINI-EA (KC-01-1841 v2.0, NEO_GRB mode).

### Utility

| Constant | RGB | Meaning |
|---|---|---|
| `KMC_OFF` | 0, 0, 0 | Fully unlit |
| `KMC_DISCRETE_ON` | 1, 1, 1 | Discrete indicator on — not for NeoPixel positions |
| `KMC_WHITE` | 255, 255, 255 | Full white — bulb test / diagnostics only. Reads green-tinged on SK6812MINI-EA. Shown at the cap, 96, 96, 96 (1.10.0) |

### Semantic — fixed meaning across all modules

| Constant | RGB | Meaning |
|---|---|---|
| `KMC_BACKLIT` | 15, 8, 2 | ENABLED backlight — button powered and available |
| `KMC_GREEN` | 0, 255, 0 | Active / go / nominal |
| `KMC_RED` | 255, 0, 0 | Irreversible action — cut, release, jettison |
| `KMC_AMBER` | 255, 80, 0 | Caution / WARNING flash state |

### Whites

| Constant | RGB | Character |
|---|---|---|
| `KMC_WHITE_COOL` | 255, 180, 255 | Bright cool white |
| `KMC_WHITE_NEUTRAL` | 255, 160, 180 | Neutral daylight |
| `KMC_WHITE_WARM` | 255, 140, 100 | Warm incandescent |
| `KMC_WHITE_SOFT` | 120, 70, 20 | Dim warm amber — night vision safe |

### Extended palette

| Constant | RGB | Suggested use |
|---|---|---|
| `KMC_ORANGE` | 255, 60, 0 | Engine Alt Mode, Radiator |
| `KMC_YELLOW` | 234, 179, 8 | Warp targets, Lights |
| `KMC_GOLD` | 255, 160, 0 | Solar Array, power generation |
| `KMC_CHARTREUSE` | 163, 230, 53 | Physics warp |
| `KMC_LIME` | 132, 204, 22 | Terrain, Quicksave |
| `KMC_MINT` | 100, 255, 160 | RCS, Quickload |
| `KMC_BLUE` | 0, 0, 255 | Science data |
| `KMC_SKY` | 14, 165, 233 | Navigation, map |
| `KMC_TEAL` | 20, 184, 166 | Ship navigation, atmosphere |
| `KMC_CYAN` | 6, 182, 212 | Atmosphere, ARMED state |
| `KMC_PURPLE` | 120, 0, 220 | Science discovery |
| `KMC_INDIGO` | 60, 0, 200 | Science group |
| `KMC_VIOLET` | 160, 0, 255 | Mechanical access, Cargo Door |
| `KMC_CORAL` | 255, 100, 54 | Mode shift, IVA |
| `KMC_ROSE` | 255, 80, 120 | Vessel configuration, Control Points |
| `KMC_PINK` | 236, 72, 153 | Communications, Antenna |
| `KMC_MAGENTA` | 255, 0, 255 | Debug / development |

---

## I2C Commands

| Constant | Value | Payload | Description |
|---|---|---|---|
| `KMC_CMD_GET_IDENTITY` | 0x01 | — | Query module identity (8-byte response, see *Identity Response*) |
| `KMC_CMD_SET_LED_STATE` | 0x02 | 1 byte | Module-specific LED state byte |
| `KMC_CMD_SET_BRIGHTNESS` | 0x03 | 1 byte | Display intensity — top nibble → MAX7219 (0–15) |
| `KMC_CMD_BULB_TEST` | 0x04 | 1 byte | 0x01 = start, 0x00 = stop |
| `KMC_CMD_SLEEP` | 0x05 | — | Freeze state, suppress INT |
| `KMC_CMD_WAKE` | 0x06 | — | Resume from sleep |
| `KMC_CMD_RESET` | 0x07 | — | Reset to module defaults, stay ACTIVE |
| `KMC_CMD_ACK_FAULT` | 0x08 | — | Acknowledge and clear fault flag |
| `KMC_CMD_ENABLE` | 0x09 | — | Enter ACTIVE lifecycle state |
| `KMC_CMD_DISABLE` | 0x0A | — | Enter DISABLED lifecycle state |
| `KMC_CMD_SET_THROTTLE` | 0x0B | 2 bytes BE uint16 | Throttle: set target position |
| `KMC_CMD_SET_PRECISION` | 0x0C | 1 byte (0/1) | Throttle: precision mode off/on |
| `KMC_CMD_SET_VALUE` | 0x0D | 2 bytes BE int16 | Set display/encoder value |
| `KMC_CMD_SET_LEVER_HOLD` | 0x0E | 1 byte (0/1) | Throttle: the master owns the lever — hold it at the target against a hand, stall-limited (1.8.0) |

---

## Identity Response

The reply to `KMC_CMD_GET_IDENTITY` (I2C spec §6, v2.22), `KMC_IDENTITY_SIZE` = 8 bytes:

| Byte | Constant | Content |
|---|---|---|
| 0 | `KMC_IDENT_TYPE` | Module Type ID (`KMC_TYPE_*`) |
| 1 | `KMC_IDENT_FW_MAJOR` | Library version major |
| 2 | `KMC_IDENT_FW_MINOR` | Library version minor |
| 3 | `KMC_IDENT_CAPS` | Capability flags (`KMC_CAP_*`) |
| 4 | `KMC_IDENT_FW_PATCH` | Library version patch |
| 5 | `KMC_IDENT_SKETCH_MAJOR` | Sketch version major |
| 6 | `KMC_IDENT_SKETCH_MINOR` | Sketch version minor |
| 7 | `KMC_IDENT_SKETCH_PATCH` | Sketch version patch |

A library-based module reports its library's X.Y.Z at bytes 1, 2 and 4 and the module sketch's own X.Y.Z at bytes 5–7; the sketch passes its version to the library from its `SKETCH_VERSION_*` constants (`kbc.setSketchVersion()`, `kjcSetSketchVersion()`, `k7scSetSketchVersion()`). A standalone sketch with no library (Throttle, Dual Encoder) reports its sketch version in both places.

Each addition was appended, so the capability flags stay at byte 3 and a reader of a shorter form still works. A reader asks for 8 bytes and also accepts:

- 5 bytes (`KMC_IDENTITY_SIZE_V2`): no sketch version; it is unknown.
- 4 bytes (`KMC_IDENTITY_SIZE_V1`, before v2.22): no patch and no sketch version.

A missing patch byte, or one that reads 0xFF (`KMC_FW_PATCH_UNKNOWN`, the idle bus after a shorter reply), is unknown: show that version as X.Y. The sketch version is unknown when byte 5 is missing or reads 0xFF (`KMC_SKETCH_VERSION_UNKNOWN`, also what a library sends until the sketch sets it): show it as "-".

---

## Packet Header — Status Byte (byte 0)

| Bits | Field | Values |
|---|---|---|
| 1:0 | Lifecycle | 0x00=ACTIVE, 0x01=SLEEPING, 0x02=DISABLED, 0x03=BOOT_READY |
| 2 | Fault | 1 = hardware fault present |
| 3 | Data changed | 1 = state changed since last read |

Constants: `KMC_STATUS_ACTIVE`, `KMC_STATUS_SLEEPING`, `KMC_STATUS_DISABLED`, `KMC_STATUS_BOOT_READY`, `KMC_STATUS_FAULT`, `KMC_STATUS_DATA_CHANGED`, `KMC_STATUS_LIFECYCLE_MASK`

---

## Module Type ID Registry

| Constant | Value | Module | I2C Address |
|---|---|---|---|
| `KMC_TYPE_UI_CONTROL` | 0x01 | UI Control | 0x20 |
| `KMC_TYPE_FUNCTION_CONTROL` | 0x02 | Function Control | 0x21 |
| `KMC_TYPE_ACTION_CONTROL` | 0x03 | Action Control | 0x22 |
| `KMC_TYPE_STABILITY_CONTROL` | 0x04 | Stability Control | 0x23 |
| `KMC_TYPE_VEHICLE_CONTROL` | 0x05 | Vehicle Control | 0x24 |
| `KMC_TYPE_TIME_CONTROL` | 0x06 | Time Control | 0x25 |
| `KMC_TYPE_AUX_CTRL` | 0x07 | Auxiliary Control | 0x26 |
| `KMC_TYPE_JOYSTICK_ROTATION` | 0x09 | Joystick Rotation | 0x28 |
| `KMC_TYPE_JOYSTICK_TRANS` | 0x0A | Joystick Translation | 0x29 |
| `KMC_TYPE_GPWS_INPUT` | 0x0B | GPWS Input Panel | 0x2A |
| `KMC_TYPE_PRE_WARP_TIME` | 0x0C | Pre-Warp Time | 0x2B |
| `KMC_TYPE_THROTTLE` | 0x0D | Throttle Module | 0x2C |
| `KMC_TYPE_DUAL_ENCODER` | 0x0E | Dual Encoder | 0x2D |
| _0x0F_ | _retired_ | _was Switch Panel — superseded by Switch Groups 1/2_ | _0x2E_ |
| _0x10_ | _retired_ | _was Indicator Module — no longer a physical design_ | _—_ |

---

## Capability Flags

| Constant | Bit | Description |
|---|---|---|
| `KMC_CAP_EXTENDED_STATES` | 0 | Supports WARNING/ALERT/ARMED/PARTIAL_DEPLOY states |
| `KMC_CAP_FAULT` | 1 | Active fault — clear with CMD_ACK_FAULT |
| `KMC_CAP_ENCODERS` | 2 | Encoder delta in response packet |
| `KMC_CAP_JOYSTICK` | 3 | Analog joystick axes in response packet |
| `KMC_CAP_DISPLAY` | 4 | 7-segment display and encoder present |
| `KMC_CAP_MOTORIZED` | 5 | Motorized position control |

---

## LED State Nibble Values

Used with `KMC_CMD_SET_LED_STATE` and `kmcLedPackGet()` / `kmcLedPackSet()` helpers.

| Constant | Value | Description |
|---|---|---|
| `KMC_LED_OFF` | 0x0 | Unlit |
| `KMC_LED_ENABLED` | 0x1 | ENABLED backlight (KMC_BACKLIT) |
| `KMC_LED_ACTIVE` | 0x2 | Full brightness, per-button colour |
| `KMC_LED_WARNING` | 0x3 | Flashing amber |
| `KMC_LED_ALERT` | 0x4 | Flashing red |
| `KMC_LED_ARMED` | 0x5 | Static cyan |
| `KMC_LED_PARTIAL_DEPLOY` | 0x6 | Static amber |
| `KMC_LED_CUT` | 0x7 | Static red — state-machine terminal (parachute cut / heat-shield release) |
| `KMC_LED_ACTIVE_ALT` | 0x8 | Second per-button active colour (e.g. CP Toggle Alternate = CORAL); uses the sketch's optional alt-colour array |

---

## Changelog

### v1.10.0 (2026-12-05)
- `KMC_RGB_MAX_BRIGHTNESS` (96) and `kmcCapColor()`: the RGB brightness cap every module library applies where it writes a pixel, so the bulb-test worst case keeps the controller's sustained peak under about 5 A (`Preorder_Review.md` 7.3.1, §5; arithmetic above)

### v1.9.0 (2026-11-26)
- `KMC_IDENTITY_SIZE` 4 → 8 (I2C spec v2.22 §6): the identity response appends the library patch at byte 4, so every module reports X.Y.Z, and the module sketch's own X.Y.Z at bytes 5–7, so a change to a sketch alone can be seen from the bus
- `KMC_IDENTITY_SIZE_V2` (5, no sketch version) and `KMC_IDENTITY_SIZE_V1` (4, the old form), `KMC_IDENT_*` byte offsets, `KMC_FW_PATCH_UNKNOWN` and `KMC_SKETCH_VERSION_UNKNOWN` (0xFF) added

### v1.8.0 (2026-10-31)
- `KMC_CMD_SET_LEVER_HOLD` (0x0E) added — Throttle Module lever hold (I2C spec §9.4)
- `scaleColor(RGBColor, brightness)` restored. v1.1.0 removed it, but KerbalButtonCore and KerbalJoystickCore still call it (`KBC_scaleColor`, `kjcScaleColor`), so neither library compiled against this header

### v1.1.0 (2026-04-27)
- `GRBWColor`, `toGRBW()`, `KMC_WHITE_ONLY()`, `scaleColor()` removed — all hardware uses NEO_GRB 3-byte
- `KMC_BACKLIT {15, 8, 2}` added — system-wide ENABLED backlight colour
- `KMC_WHITE {255, 255, 255}` added — bulb test / diagnostics only
- `KMC_STATUS_*` packet header constants added
- Entire colour palette hardware-validated on SK6812MINI-EA (KC-01-1841 v2.0)

---

## License

GNU General Public License v3.0 — https://www.gnu.org/licenses/gpl-3.0.html  
Code by J. Rostoker, Jeb's Controller Works.
