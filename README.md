![Kerbal Controller Mk1](Documents/Graphics/Social/README_Banner_1280x320.png)

# KerbalControllerMk1

Code base for the **Kerbal Controller Mk1** — a modular hardware flight controller
for *Kerbal Space Program*, built around Teensy microcontrollers that talk to KSP
via the [KerbalSimpit](https://github.com/Simpit-team/KerbalSimpitRevamped) plugin.
The system is a set of I2C-networked panels and input modules coordinated by a
central master controller.

## Repository layout

| Path | Contents |
|------|----------|
| [`Software/KCMk1_Master/`](Software/KCMk1_Master/README.md) | Master controller firmware (Teensy 4.1 on the Ctrl Module) ([design](Documents/Developer/Master_Firmware_Design.md)). It replaced `Controller_Main`, deleted at the cutover |
| `Software/Displays/` | Display-panel firmware and shared display libraries (see below) |
| `Software/Modules/` | Input-module firmware (buttons, switches, joysticks, encoders, 7-segment, etc.) |
| `Software/Libraries/`, `Software/Common/` | Shared cross-project code |
| `Documents/Developer/` | [Hardware inventory](Documents/Developer/Hardware_Inventory.md) (from the schematics; where it or the Hardware Reference differs from the released netlists and BOMs, the netlists and BOMs decide), [master firmware design](Documents/Developer/Master_Firmware_Design.md), hardware reference, I2C protocol spec, power budget, module/UI reference, ascent-autopilot interface, expansion-module spec, [display test plan](Documents/Developer/Display_Test_Plan.md), [pre-order design review and change queue](Documents/Developer/Preorder_Review.md) |
| `Documents/Graphics/`, `Documents/Labels/` | Logos, splash and display art, social preview and banner ([graphics](Documents/Graphics/Social/README.md)); printed panel, rear-panel and internal labels ([labels](Documents/Labels/README.md)) |
| `Documents/User/` | The [Technical Information Manual](Documents/User/Technical_Information_Manual.docx) (KSC-MAN-0117, Word; chapter 4 covers the Annunciator, Information and Resource Displays), the [quick-start guide](Documents/User/Quick_Start_Guide.md) and the panel operating guide. The earlier separate display references are in [`Documents/User/Archive/`](Documents/User/Archive/README.md) |

### Display panels (`Software/Displays/`)

The display subsystem targets **hardware rev 2**: Teensy 4.1 driving a 7″
1024×600 LT7683 (RA8876-compatible) TFT over a 16-bit 8080 parallel bus, with
FT5316 capacitive touch. (The LT7683 is the physical display controller; it is
register-compatible with the RA8876, whose driver library the firmware uses.)
(Porting status and hardware details are in
[`Software/Displays/PORTING_7inch_TFT.md`](Software/Displays/PORTING_7inch_TFT.md)
and [`Documents/Developer/Hardware_Reference.md`](Documents/Developer/Hardware_Reference.md).)

| Sketch / library | Role |
|------------------|------|
| `KCMk1_Annunciator/` | Caution & Warning annunciator panel (I2C 0x10) |
| `KCMk1_InfoDisp/` | Flight information displays — Information Display 1 (I2C 0x12) and Information Display 2 (I2C 0x13), one sketch for both — 15 flight screens plus 5 autopilot consoles |
| `KCMk1_ResourceDisp/` | Resource display (I2C 0x11) — up to 16 resource tape meters (9 by default) + EVA mode |
| `KCMk1_SysInfo/` | Sys Info Display (I2C 0x14) — the 2″ portrait status screen on Panel A2 (XIAO RP2350, not a 7″ panel) |
| `libraries/KerbalDisplayCommon/` | Shared UI toolkit — drawing, fonts, formatting, threshold colouring |
| `libraries/KCM_Display`, `KCM_Touch`, `KCMk1_SystemConfig` | Display driver wrapper, touch driver, shared pin map + thresholds |
| `libraries/KerbalDisplayAudio/` | Master-alarm audio (PAM8302A amp + speaker) + DFPlayer audio |
| [`SD_Cards/`](Software/Displays/SD_Cards/README.md) | The ready-to-copy microSD cards: one image, the same for every display (built from `assets/`), and the Annunciator DFPlayer's GPWS voice card |

Each panel sketch has its own README with per-panel wiring, dependencies, and
screen documentation.

## License

Licensed under the GNU General Public License v3.0 (GPL-3.0).
Written by J. Rostoker for Jeb's Controller Works.
