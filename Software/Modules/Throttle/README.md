![Kerbal Controller Mk1](../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KCMk1_Throttle_Module

**Module:** Throttle Module  
**Version:** 2.6  
**Date:** 2026-12-05  
**Author:** J. Rostoker — Jeb's Controller Works  
**License:** GNU General Public License v3.0 (GPL-3.0)  
**Hardware:** KC-01-1871/1872 Throttle Module, board V2.1  

---

## Overview

The Throttle Module provides motorized throttle control for Kerbal Space Program. A 10k motorized slide potentiometer provides physical position control and feedback. A capacitive touch sensor (AT42QT1010) detects pilot contact, stopping the motor immediately when the pilot grabs the slider. Four illuminated panel buttons (FULL, THRTL +, THRTL −, IDLE) are reported to the master; the module does not act on them itself. The master moves the lever (100%, 0%, or a 10% step) and ignores the buttons in ENGINE SAFE, in FINE and under an autopilot (Module UI Reference §12.2). The module must be explicitly enabled by the system controller before it becomes active.

This is a standalone sketch with tab-based organisation. It is not a KerbalButtonCore or library-based module.

---

## Module Identity

| Parameter | Value |
|---|---|
| I2C Address | `0x2C` |
| Module Type ID | `0x0D` |
| Capability Flags | `0x20` (THR_CAP_MOTORIZED, bit 5) |
| Identity | 8 bytes (I2C spec §6): type `0x0D`, version major, minor, caps `0x20`, patch, then the sketch version major, minor, patch. A standalone sketch has no library, so both carry the sketch version, 2.6.0 (`THR_FIRMWARE_*` in `Config.h`) |
| Data Packet Size | 7 bytes (3-byte header + 4-byte payload) |
| Buttons | 4 discrete (active high, hardware pull-downs) |
| Lamps | 5 panel-switch lamps on one enable, LED_ENA (2N3904 low-side switches Q1–Q5, on/off only) |
| Motor driver | L293DD H-bridge |
| Position sensor | 10k motorized slide potentiometer |
| Touch sensor | AT42QT1010-TSHR capacitive |

---

## Panel Layout

![Throttle Module Panel Layout](panel_layout.svg)

---

## Button Reference

| Button | Pin | Master's action (the module only reports the press) |
|---|---|---|
| THRTL_100 (FULL) | PB4 | Drive to 100% throttle |
| THRTL_UP (THRTL +) | PB3 | Step up 10% |
| THRTL_DOWN (THRTL −) | PC1 | Step down 10% |
| THRTL_00 (IDLE) | PC2 | Drive to 0% throttle |

### LED Reference

| Signal | Pin | State |
|---|---|---|
| LED_ENA | PC3 | HIGH when module enabled (and during a bulb test) |

There are no per-button LED outputs. LED_ENA drives Q1–Q5 (2N3904), one low-side switch per panel-switch terminal (U5, U7, U8, U10, U11), so all five lamps illuminate together when the module is enabled and extinguish together when disabled. They do not indicate individual button state.

---

## Motor Control

### H-Bridge (L293DD)

| Signal | Pin | Function |
|---|---|---|
| MTR_FWD | PA7 | Direction control — binary HIGH/LOW |
| MTR_REV | PA6 | Direction control — binary HIGH/LOW |
| SPEED | PC0 | PWM speed control — L293D ENABLE pin |

Only SPEED uses PWM. MTR_FWD and MTR_REV are binary direction signals. Only one should be HIGH at a time. The L293DD (U9) has both halves paralleled; SPEED has a 10 kΩ pull-down (R22, from board Rev E), so the driver stays disabled while the ATtiny is in reset or being programmed.

### Bang-Bang Position Controller

```
Outside slowdown zone (>50 ADC counts from target): full speed (PWM 200/255)
Within slowdown zone  (≤50 ADC counts from target): slow speed  (PWM 80/255)
Within arrival deadzone: stop
```

### Stall Limit

From 2.6.0 (`Preorder_Review.md` §5) the motor never drives against a stall for more than **500 ms** (`THR_STALL_MS`). If the lever does not get `THR_STALL_PROGRESS` (8) ADC counts closer to its target within 500 ms, `motorUpdate()` stops the motor and drops the target. That target is not driven again until the lever is moved by hand (more than 20 counts from where it stopped), the touch sensor changes, or a different target arrives, so a master that repeats the same command cannot pulse the motor against the stall. It covers what the touch limit below cannot see: a jammed fader, a lever short of its end-stop deadzone, a reversed motor, no 9 V motor supply, or a hand the touch sensor missed. A free fader crosses its whole travel well inside 500 ms, and at the slow speed (PWM 80) it still gains many counts in that time. With the stall limited to 0.5 s, the 1.1 A stall figure in the Power Budget is a short transient, not a sustained load.

### Arrival Deadzones

| Target | Deadzone | Reason |
|---|---|---|
| 0% (THRTL_00) | ±8 ADC counts | Must reach true zero |
| 100% (THRTL_100) | ±8 ADC counts | Must reach true maximum |
| Intermediate | ±20 ADC counts | Relaxed for natural feel |

---

## Touch Sensor Behavior

The AT42QT1010 capacitive sensor detects pilot contact with the slider:

| State | Touch detected | Behavior |
|---|---|---|
| Enabled | Yes | Motor stops immediately (also mid-seek), module follows wiper position |
| Enabled | No | Motor seeks commanded target normally |
| Enabled, lever hold on | Yes | Motor pushes back toward the master's target for at most `THR_PUSH_MAX_MS` (500 ms) per touch, then lets go; new targets are kept |
| Enabled, lever hold on | Released | Motor drives back to the master's latest target |
| Disabled | Yes | Motor resists — drives to 0% — for at most 500 ms per touch, then lets go |
| Disabled | No | Motor holds at 0% (drives back on release) |

The 500 ms limit is stall protection: a fader motor driven against a hand stalls, and the L293D and motor heat up. The stall limit (Motor Control above) applies as well, touched or not; a change of touch frees a target it dropped, so the lever still drives back on release.

---

## Precision Mode

Precision mode maps the full physical slider travel to ±10% of INT16_MAX centered on the throttle position at the moment precision mode was entered.

| Parameter | Normal Mode | Precision Mode |
|---|---|---|
| Full travel range | 0 to INT16_MAX | anchor ± 3276 |
| Physical center | Not significant | = anchor output value |
| Motor position on entry | Unchanged | Drives to physical 50% |
| Motor on exit | Unchanged | Drives to position for current output |

**Entry:** Controller sends `CMD_SET_PRECISION [0x01]`. Module records current output as anchor, motor drives slider to physical center.

**Exit:** Controller sends `CMD_SET_PRECISION [0x00]`. Current precision output becomes new throttle position, motor repositions to physical match.

---

## Throttle Value Scaling

All threshold comparisons happen in raw ADC space. Conversion to INT16 output happens once at packet build time.

```
Normal mode:
  output = map(wiperADC, 0, 1023, 0, INT16_MAX)

Precision mode:
  delta = wiperADC - 512  (centered on physical midpoint)
  outputDelta = map(delta, -512, 511, -3276, +3276)
  output = clamp(anchor + outputDelta, 0, INT16_MAX)
```

---

## I2C Protocol

### Data Packet (module → controller, 7 bytes)

```
Byte 0:   Status byte   (lifecycle bits 1:0, fault bit 2, data-changed bit 3)
Byte 1:   Module Type ID
Byte 2:   Transaction counter
Byte 3:   Status flags  (bit0=enabled, bit1=precision mode,
                          bit2=pilot touching slider, bit3=motor moving)
Byte 4:   Button events (bit0=THRTL_100 pressed, bit1=THRTL_UP pressed,
                          bit2=THRTL_DOWN pressed, bit3=THRTL_00 pressed)
Byte 5:   Value HIGH    (throttle value, big-endian uint16, 0 to INT16_MAX)
Byte 6:   Value LOW     (throttle value)
```

Bytes 0–2 are the universal 3-byte header (status, module type ID, transaction counter) added for I2C protocol v2.x conformance. Button events (byte 4) are rising-edge only — set in the packet that captures the press, cleared after read. The throttle value (bytes 5-6) reflects the current output regardless of how it was set.

INT asserts on any button press or throttle value change exceeding THR_WIPER_CHANGE_MIN (4 ADC counts).

### Commands (controller → module)

| Command | Byte | Payload | Notes |
|---|---|---|---|
| CMD_GET_IDENTITY | `0x01` | None | Standard 8-byte identity response: type `0x0D`, version 2.6.0 (major, minor, caps `0x20`, patch), then the sketch version 2.6.0 again (major, minor, patch); `THR_FIRMWARE_*` in `Config.h` |
| CMD_SET_LED_STATE | `0x02` | 8 bytes | Accepted, ignored |
| CMD_SET_BRIGHTNESS | `0x03` | 1 byte | Accepted, ignored |
| CMD_BULB_TEST | `0x04` | 1 byte (1=start, 0=stop) | All five lamps on until the stop; no timeout, not blocking |
| CMD_SLEEP | `0x05` | None | Same as CMD_DISABLE |
| CMD_WAKE | `0x06` | None | Same as CMD_ENABLE |
| CMD_RESET | `0x07` | None | Disable, clear all state |
| CMD_ACK_FAULT | `0x08` | None | Accepted, ignored |
| CMD_ENABLE | `0x09` | None | Enable module, LEDs on |
| CMD_DISABLE | `0x0A` | None | Motor to 0, hold, LEDs off |
| CMD_SET_THROTTLE | `0x0B` | 2 bytes (uint16 BE) | Drive motor to position |
| CMD_SET_PRECISION | `0x0C` | 1 byte (0=off, 1=on) | Toggle precision mode |
| CMD_SET_LEVER_HOLD | `0x0E` | 1 byte (0=off, 1=on) | The master owns the lever (an autopilot): hold it at the target against a hand, stall-limited. Cleared by CMD_DISABLE and CMD_RESET |

`CMD_SET_THROTTLE` is ignored if the module is disabled, or if the pilot is touching the slider and the lever hold is off. Under the hold, a target that arrives during a touch is kept and driven to on release.

---

## Power Requirements

| Rail | Source | Used For |
|---|---|---|
| +12V | Slot connector (12 V slot supply) | Input to the on-board 5 V converter (U3) and 9 V converter (U1), both MPM3610 |
| +5V VCC | On-board converter, from +12V | ATtiny816 logic, panel-input pull-downs, L293DD logic supply |
| +9V | MPM3610 DC-DC (U1), from +12V | L293D motor supply |

Both the +5V logic supply and the +9V motor supply are made on the board from the 12 V slot supply (Power Budget v1.3).

---

## Wiring

| Signal | ATtiny816 Pin | Function |
|---|---|---|
| MTR_FWD | PA7 (pin 8) | Motor forward direction |
| MTR_REV | PA6 (pin 7) | Motor reverse direction |
| SPEED | PC0 (pin 15) | Motor PWM speed |
| INT | PA5 (pin 6) | Interrupt output (active low) |
| TOUCH_IND | PA3 (pin 2) | Touch sensor output |
| WIPER | PA2 (pin 1) | Potentiometer analog input |
| THRTL_100 | PB4 (pin 10) | FULL button input (terminal U7) |
| THRTL_UP | PB3 (pin 11) | THRTL + button input (terminal U8) |
| THRTL_DOWN | PC1 (pin 16) | THRTL − button input (terminal U10) |
| THRTL_00 | PC2 (pin 17) | IDLE button input (terminal U11) |
| LED_ENA | PC3 (pin 18) | Shared lamp enable for all five panel switches (Q1–Q5) |
| THRTL_ENA | PB5 (pin 9) | Throttle-enable terminal U5, with pull-down; not read by the firmware |
| SCL | PB0 (pin 14) | I2C clock |
| SDA | PB1 (pin 13) | I2C data |

PA1 (pin 20), PA4 (pin 5) and PB2 (pin 12) are not connected. The ATtiny816 is U4.

---

## Tab Structure

```
KCMk1_Throttle_Module.ino  — setup(), loop(), top-level coordination
Config.h                   — pins, constants, thresholds
Motor.h / Motor.cpp        — L293D H-bridge position controller
Wiper.h / Wiper.cpp        — ADC reading, touch, scaling, precision mode
Buttons.h / Buttons.cpp    — button input, LED output
I2C.h / I2C.cpp            — protocol handler, state machine, INT management
```

---

## Installation

### Prerequisites

1. Arduino IDE with megaTinyCore installed
2. No additional libraries required

### Arduino IDE Settings

| Setting | Value |
|---|---|
| Board | ATtiny816 (megaTinyCore) |
| Clock | 10 MHz or higher |
| Programmer | SerialUPDI, 5 V (not jtag2updi: its 4.7 kΩ series resistor against the board's 10 kΩ UPDI pull-up leaves the UPDI low level too high) |

### Flash Procedure

1. Open `KCMk1_Throttle_Module.ino` in Arduino IDE
2. Confirm IDE settings
3. Connect the programmer to the module's UPDI header H1 (pin 1 UPDI, 2 GND, 3 +5V). Prefer programming the module in its slot with the controller on, and connect UPDI and GND only: H1-3 is the module's +5V rail itself, so the programmer's VCC would sit in parallel with the 5 V converter's output
4. Click Upload

On the bench, the programmer's 5 V on H1-3 can power the module, but it also back-feeds about 4.3 V to the 12 V node through the 5 V converter, which may start the 9 V motor converter (`Documents/Developer/Preorder_Review.md` 7.3.6). Program it in its slot where possible.

### Verify Operation

After flashing all lamps should be OFF (module starts disabled). Send `CMD_ENABLE` from the controller and confirm all five panel-switch lamps illuminate. Move the slider and confirm INT asserts and throttle value changes are reported.

---

## I2C Bus Position

| Address | Module |
|---|---|
| `0x20`–`0x25` | Standard button modules |
| `0x26` | EVA Module |
| `0x27` | Reserved |
| `0x28` | Joystick Rotation |
| `0x29` | Joystick Translation |
| `0x2A` | GPWS Input Panel |
| `0x2B` | Pre-Warp Time |
| `0x2C` | **Throttle Module** — this module |

---

## Revision History

| Version | Date | Notes |
|---|---|---|
| 1.0 | 2026-04-08 | Initial release |
| 2.0 | 2026-06-28 | Data packet is now 7 bytes (3-byte universal header + 4-byte payload) under I2C protocol v2.x |
| 2.1 | 2026-10-27 | The module no longer moves the lever on its own buttons (it used to drive to 100% / 0% and step ±51 ADC counts, even in ENGINE SAFE, in FINE and under an autopilot). The buttons are only reported; the master acts on them. `THR_STEP_ADC` removed |
| 2.2 | 2026-10-31 | **Lever hold** (`CMD_SET_LEVER_HOLD`, 0x0E): while an autopilot owns the throttle the module keeps the master's target against a hand for at most 500 ms per touch (`THR_PUSH_MAX_MS`), lets go, and drives back on release. The same limit now applies to DISABLED's resist at 0, which pushed without one. A touch now really stops the motor: before, `motorUpdate()` drove again straight after `motorStop()` while a seek was pending (`motorCancel()` added). **Bulb test** start / stop as the spec says: lamps on until the stop, no 2 s `delay()` in the I2C handler. |
| 2.3 | 2026-11-08 | A button press raises INT again: `i2cSyncINT` tested the buttons' INT-pending flag right after `buttonsGetEvents()` had cleared it, so a press with the lever still was never signalled (the master reads the throttle only on INT). INT now follows the collected, unread events, which also ends a repeated INT while the lever was held. Identity firmware 2.3 (was 2.0). |
| 2.4 | 2026-11-26 | The identity response is 5 bytes: the firmware patch is appended at byte 4 (I2C spec v2.22 §6), so the module reports its full sketch version, 2.4.0 (`THR_FIRMWARE_PATCH` added). Needs KerbalModuleCommon 1.9.0. |
| 2.6 | 2026-12-05 | **Stall limit** (`Preorder_Review.md` §5): the motor stops after 500 ms without 8 ADC counts of progress toward its target (`THR_STALL_MS`, `THR_STALL_PROGRESS`), and the stalled target waits for a hand, a touch change or a new target (`motorIsStalled()`, `motorClearStall()`). Covers a jammed or end-stopped fader, a reversed motor, a missing 9 V supply and a hand the touch sensor misses; the touch limit (`THR_PUSH_MAX_MS`) is unchanged. Identity 2.6.0. |
| 2.5 | 2026-11-26 | The identity response is 8 bytes (I2C spec v2.22 §6): the sketch version is appended at bytes 5–7. With no library the module reports its sketch version, 2.5.0, at both bytes 1/2/4 and 5–7 (`_sendIdentityPacket` in `I2C.cpp`). 2.4 was not released. Needs KerbalModuleCommon 1.9.0. |
