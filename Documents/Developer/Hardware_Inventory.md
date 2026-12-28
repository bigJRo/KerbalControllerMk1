# KCMk1 Hardware Inventory (working notes)

| | |
|---|---|
| **Document type** | Developer — working notes |
| **Version** | 1.2 |
| **Date** | 2026-12-28 |
| **Status** | Panel-by-panel review with the owner finished; the Hardware Reference was rebuilt from it (v2.0). Kept to the released drawings since |
| **Source** | The schematics, and for designators and values the released netlists and BOMs (`Documents/Drawings/source/`). Where an older document disagrees, it is noted under *Differences*. Where this document disagrees with the released netlists and BOMs, those files are correct |

| Version | Date | Description |
|---|---|---|
| 1.0 | 2026-11-26 | Working notes from the V2.0 schematics, confirmed panel by panel; V2.1 board changes; behaviour decisions and button maps (§8–§11). Unversioned until 1.1 |
| 1.1 | 2026-11-29 | Brought up to the released drawings after pre-order reviews 1 and 2 (`Preorder_Review.md` 3.2.6, 7.4.3). **§1:** released drawing revisions and the review changes on every board. **§5.1:** INT pin, divider, level-shifter, pull-up, UPDI, D2 and converter designators per ATtiny module. **§5.2:** Button Module CN1 is 1 B14, 2 B15, 3–4 +5 V (was swapped). **§5.4:** Throttle VREF2/EN pull-up R4 with C3 (was R23 / C2); no D2; converters; direction LEDs anti-parallel; SPEED pull-down R22. **§5.5:** Joystick has no D2. **§5.6:** 7-Segment pull-up R3 (was R19); C10 10 µF 0805. **§5.7:** 2" driver converter. **§5.8:** Dual Encoder pull-up R3 with C2 (was R1 / C1); H1 is the UPDI header; the Encoder board is not used in the controller. **§7.1, §7.3:** the Annunciator's and Information Display 2's own slots are not usable (no INT) |
| 1.2 | 2026-12-28 | Switch names as engraved on panel A2 (owner, 2026-12-28): MSTR OPER / RST (was RESET) and DISPL (was DISP). Note 9 keeps the names as recorded then. AUX CTRL B7 is HELMET, written out as on the label and the panel render (owner, 2026-12-28; was HELM). |

---

## 1. Boards confirmed

| Board | Schematic | PCB | Revision | Role |
|---|---|---|---|---|
| Ctrl Module | KC-01-1701 | KC-01-1702 | V2.1 | Master Teensy 4.1, power latch, INA228, EMC2101, I2C accelerators, USB hub (6 vertical USB-A ports), 4 power LEDs, 1×5 test port |
| Ctrl Module Extension | KC-01-1711 | KC-01-1712 | V2.0 | Passive: splits the 50-pin interboard cable to the B side, fan, expansion terminal |
| Panel Hub | KC-01-1731 | KC-01-1732 | V2.1 | Input-panel hub: 8 module slots + safe switch |
| 7" TFT Display Driver | KC-01-1911 | KC-01-1912 | V2.1 | One 7" display. On each display panel one driver also acts as the hub: 3 module slots + safe switch |
| Button Module | KC-01-1801 | KC-01-1802 | V2.1 | 12 RGB buttons + 4 panel inputs |
| Wide Button Module | KC-01-1811 | KC-01-1812 | V2.1 | 12 RGB buttons + 8 panel inputs |
| Throttle Module | KC-01-1871 | KC-01-1872 | V2.1 | Motorised fader, touch sensor, 5 illuminated panel inputs |
| Joystick Module | KC-01-1831 | KC-01-1832 | V2.1 | Stick (SaiDian JH-D400X-R4, 4-axis, three axes used) + stick button (terminal), 2 RGB buttons |
| 7-Segment Display Module | KC-01-1841 | KC-01-1842 | V2.1 | 4-digit display, encoder with push, 3 RGB buttons |
| 2" TFT Display Driver | KC-01-1901 | KC-01-1902 | V2.0 | XIAO RP2350, 2" 240×320 ST7789 IPS, microSD |
| Dual Encoder | KC-01-1861 | KC-01-1862 | V2.1 | Two encoders on the board |
| Encoder | KC-01-1851 | KC-01-1852 | V2.0 | Passive carrier for one PEC11R encoder with push. Expansion only: not used in the main controller (the V2.1 Dual Encoder has its encoders on the board) |

**Retired:** Display Hub (KC-01-1721 / 1722). Its job is done by the 7" TFT Display Driver.

**Released drawings.** The designators and values in this document are from the released netlists and BOMs: Ctrl Module Rev D, Ctrl Module Extension Rev A, Panel Hub Rev B, 7" TFT Display Driver Rev C, 2" TFT Display Driver Rev C, Button and Wide Button Modules Rev C, Joystick Module Rev E, 7-Segment Display Module Rev C, Dual Encoder Rev C, Throttle Module Rev E. The pre-order reviews (`Preorder_Review.md` §1, §7.1) changed these boards without changing their board version:

- **Every MPM3610** (each board's 5 V converter and the Throttle's 9 V converter, eleven in all): EN pulled up from the 12 V input through 100 kΩ (was tied to it), input capacitor 10 µF (was 4.7 µF), output 22 µF (was 10 µF).
- **Ctrl Module:** 12 V input on DC1, a 2-way 5.08 mm screw terminal (DB127S-5.08-2P): pin 1 +12 V (VIN), pin 2 GND, wired from the rear-panel jack; no reverse-polarity protection. Soft latch: load switch Q1 IRF4905S, latch transistor Q2 2N7002, hold resistor R12 150 kΩ with C9 10 µF. PTC F1 (100 mA hold) between the switched 12 V and the power-button lamp pin H1-2. Converter EN pull-up R2; the old R2–R26 are now R3–R27.
- **Panel Hub:** 10 kΩ bleeder R5 from V_3P3 to GND, since the AP2112K cannot sink leakage back from the modules. EN pull-up R3; the safe-line divider is R6 (10 kΩ series) and R4 (20 kΩ to GND).
- **7" and 2" TFT Display Drivers:** converter changes only (EN pull-up R3 on both).
- **ATtiny modules:** I2C pull-ups on the PCA9306's 5 V side 47 kΩ (were 4.7 kΩ). D2 (BAT54C) removed on the Joystick and Throttle Modules. 7-Segment C10 10 µF 0805. Throttle direction LEDs and SPEED pull-down (§5.4). Most were renumbered by the export; §5.1 has the current designators.

## 2. How the boards connect

```
Ctrl Module (KC-01-1701)
 ├─ CN3  34-pin ── A2 ── Panel Hub ............ INT_1–INT_8,  INT_SAFE
 ├─ CN4  34-pin ── A1 ── 7" Display Driver .... INT_9–INT_12, INT_SAFE2
 ├─ CN1  fan (PWM + tach)
 └─ CN2  50-pin ── Ctrl Module Extension (KC-01-1711)
                    ├─ CN4  34-pin ── B2 ── Panel Hub ........... B_INT_1–B_INT_8,  B_INT_SAFE
                    ├─ CN5  34-pin ── B1 ── 7" Display Driver ... B_INT_9–B_INT_12, B_INT_SAFE2
                    ├─ CN3  fan (PWM only)
                    └─ CN2  10-pin terminal ── expansion unit
```

The A and B sides are wired the same way: an 8-line connector for the input panel's Panel Hub, and a 4-line connector for the display panel's hub driver.

## 3. 34-pin panel connector

Both kinds of panel connector share one pinout. A display-driver connector carries only four of the eight interrupt lines.

| Pins | Signal |
|---|---|
| 1–8 | V_12 |
| 9–16, 20, 30–34 | GND |
| 17 / 18 | SDA_BUS / SCL_BUS |
| 19 | RST |
| 21–28 | INT_1 … INT_8 (display connector: 21–24 only; 25–28 not connected) |
| 29 | INT_SAFE |

**Line mapping:**

| Panel connector | Pins 21–24 | Pins 25–28 | Pin 29 |
|---|---|---|---|
| A2 (Ctrl CN3) | INT_1–4 | INT_5–8 | INT_SAFE |
| A1 (Ctrl CN4) | INT_9–12 | — | INT_SAFE2 |
| B2 (Ext CN4) | B_INT_1–4 | B_INT_5–8 | B_INT_SAFE |
| B1 (Ext CN5) | B_INT_9–12 | — | B_INT_SAFE2 |

**On a display driver** the four lines are used like this:
- **Pins 21–23:** its module slots P2, P3 and P4.
- **Pin 24:** the driver's own interrupt.

So on A1, INT_12 is the hub display, and INT_9–INT_11 are its slots.

## 4. Ctrl Module Extension (KC-01-1711 V2.0)

| Connector | What | Notes |
|---|---|---|
| CN1 | 50-pin interboard, to the Ctrl Module | Same pinout as Ctrl Module CN2 |
| CN4 | B2 panel connection (34-pin, 8 lines) | Silkscreen "B2 PANEL CONNECTION" |
| CN5 | B1 panel connection (34-pin, 4 lines) | Silkscreen "B1 PANEL CONNECTION" |
| CN3 | Fan, 4-pin | 1 FAN_PWM, 2 not connected, 3 V_12, 4 GND. No tach: only the Ctrl Module's fan reports RPM |
| CN2 | Expansion terminal, 10-pin (DB125-3.81) | 1–2 V_12, 3–4 GND, 5 EXT_INT_2, 6 EXT_INT_1, 7 RST, 8 SCL_EXT, 9 SDA_EXT, 10 not connected |

The board has no active components or protection; every signal passes straight through.

## 5. Module boards

### 5.1 Common to every ATtiny816 module

- **Slot connector P1 (16-pin):** pin 13 is INT, driven from the ATtiny through a 10 kΩ / 20 kΩ divider (table below); pin 14 (RST) and pin 16 are not connected. INT idles at two thirds of the ATtiny's VDD: about 3.1 V where D2 is fitted, 3.3 V on the Joystick and Throttle.
- **Power and I2C:** each board makes its own 5 V from the 12 V slot supply, behind an SS34 reverse diode D1 and a 1.5 A polyfuse F1. A PCA9306 I2C level shifter sits between the 3.3 V bus and the 5 V ATtiny: VREF2 and EN joined and pulled up to +5V through 200 kΩ, 100 pF on VREF2, and 47 kΩ pull-ups from SDA_MOD / SCL_MOD to +5V.
- **ATtiny supply:** on the Button, Wide Button, 7-Segment and Dual Encoder Modules the ATtiny's VDD comes from +5V through D2 (BAT54C), about 4.7 V, and H1-3 is V_PROG (the programmer's supply). The Joystick and Throttle Modules have no D2: the ATtiny runs from +5V, the same supply as the stick pots and the fader, and H1-3 is +5V. On a module powered in its slot connect only UPDI and GND.
- **No address pins.** The I2C address and role are set by the firmware flashed (UPDI header H1). For example, UI Control and Action Control are the same board (1801) with different firmware.
- **Panel inputs** (screw terminals) are active-high. Each terminal has a +5 V pin, and each input a 10 kΩ pull-down: a switch from +5 V to the input reads 1 when closed.

**Designators** (released netlists and BOMs). On the Button, Wide Button and Joystick Modules the level converter and the 5 V converter are reusable sub-sheets, so their parts carry `$CBB14` and `$CBB15` (the netlists call them UT1–UT12).

| Board | ATtiny816 | INT pin | INT divider 10 kΩ / 20 kΩ | PCA9306 | VREF2/EN 200 kΩ / 100 pF | I2C pull-ups 47 kΩ, SCL_MOD / SDA_MOD | UPDI pull-up 10 kΩ | D2 | 5 V MPM3610 / EN 100 kΩ / C in, out |
|---|---|---|---|---|---|---|---|---|---|
| Button (1802) | U15 | PA1 (pin 20) | R29 / R30 | U1$CBB14 | R3$CBB14 / C2$CBB14 | R1$CBB14 / R2$CBB14 | R31, to V_PROG | BAT54C | U1$CBB15 / R3$CBB15 / C1$CBB15, C2$CBB15 |
| Wide Button (1812) | U15 | PA1 (pin 20) | R29 / R30 | U1$CBB14 | R3$CBB14 / C2$CBB14 | R1$CBB14 / R2$CBB14 | R31, to V_PROG | BAT54C | U1$CBB15 / R3$CBB15 / C1$CBB15, C2$CBB15 |
| Joystick (1832) | U5 | PA1 (pin 20) | R9 / R10 | U1$CBB14 | R3$CBB14 / C2$CBB14 | R1$CBB14 / R2$CBB14 | R11, to +5V | none | U1$CBB15 / R3$CBB15 / C1$CBB15, C2$CBB15 |
| 7-Segment (1842) | U3 | **PC0** (pin 15) | R5 / R10 | U1 | R3 / C2 | R1 / R2 | R12, to V_PROG | BAT54C | U2 / R20 / C4, C3 |
| Dual Encoder (1862) | U3 | PA1 (pin 20) | R6 / R7 | U1 | R3 / C2 | R1 / R2 | R17, to V_PROG | BAT54C | U2 / R19 / C4, C3 |
| Throttle (1872) | U4 | **PA5** (pin 6) | R10 / R11 | U2 | R4 / C3 | R5 / R6 | R12, to +5V | none | U3 / R8 / C5, C6 (9 V: U1 / R2 / C1, C2) |

### 5.2 Button Module (KC-01-1801 V2.1)

V2.1 adds the 200 kΩ pull-up on the PCA9306 VREF2/EN node, R3$CBB14 with C2$CBB14 (Hardware Reference §15 item 10).

| Inputs | Where |
|---|---|
| B0–B11 | RGB buttons on the board (one NeoPixel chain) |
| B12, B13 | Terminal CN2 (4-pin): 1–2 +5 V, 3 B12, 4 B13 |
| B14, B15 | Terminal CN1 (4-pin): 1 B14, 2 B15, 3–4 +5 V |

### 5.3 Wide Button Module (KC-01-1811 V2.1)

V2.1 adds the 200 kΩ pull-up on the PCA9306 VREF2/EN node, R3$CBB14 with C2$CBB14 (Hardware Reference §15 item 10), and leaves U19 pin 7 (/QH) unconnected; V2.0 had it grounded with the unused inputs.

| Inputs | Where |
|---|---|
| B0–B11 | RGB buttons on the board |
| B12–B15 | Not connected |
| B16–B19 | Terminal U16 (6-pin): 1–2 +5 V, 3 B19, 4 B18, 5 B17, 6 B16 |
| B20–B23 | Terminal U17 (6-pin): 1 B23, 2 B22, 3 B21, 4 B20, 5–6 +5 V |

### 5.4 Throttle Module (KC-01-1871 V2.1)

V2.1 adds the 200 kΩ PCA9306 VREF2/EN pull-up (R4) with C3 (100 pF) on that node.

- **Fader:** motorised 10 kΩ slide pot VR1 (wiper to the ATtiny; fitted after delivery, not in the JLCPCB BOM), L293DD H-bridge U9 on its own 9 V supply (MPM3610 U1, set to 8.8 V by R1 / R3), AT42QT1010 touch sensor U6 on the fader track.
- **Direction LEDs (Rev E):** LED2 (KT-0805G, green) and LED1 (KT-0805R, red), anti-parallel across the motor through R20 and R21 (10 kΩ each, about 0.4 mA): green when MTR_A is higher (forward), red in reverse. Up to Rev D both faced the same way.
- **SPEED pull-down (Rev E):** R22, 10 kΩ from the L293DD enable (SPEED, U9 pins 1 / 11, ATtiny PC0) to GND, so the bridge stays off while the ATtiny is in reset or being programmed.
- **No D2 (Rev D):** the ATtiny runs from +5V, the same supply as the fader, so its full travel reads. The UPDI pull-up R12 and H1-3 are on +5V. Programmed unpowered, the programmer's 5 V also back-feeds the 12 V node, so the 9 V converter may start (bench check, Hardware Reference §15).
- **Panel inputs:** five 4-pin terminals, each pin 1 +5 V, pin 2 input, pin 3 +5 V (lamp), pin 4 lamp return:
  - U5: THRTL_ENA;
  - U7: THRTL_100 (FULL);
  - U8: THRTL_UP (THRTL +);
  - U10: THRTL_DOWN (THRTL −);
  - U11: THRTL_00 (IDLE).
- **Lamps:** all five share one enable (LED_ENA).
- **THRTL_ENA** is not used by the module firmware ("not wired in the final build").

### 5.5 Joystick Module (KC-01-1831 V2.1)

V2.1 adds the 200 kΩ PCA9306 VREF2/EN pull-up (R3$CBB14 with C2$CBB14) and R13 (10 kΩ) from BUTTON_JOY to GND; wire the stick button from U6 pin 6 (+5 V) to pin 2. BTN01 is on PC2 (pin 17), BTN02 on PB3 (pin 11). Rev E has no D2: the ATtiny runs from +5V, the same supply as the stick pots, so the axes read their full range; the UPDI pull-up R11 and H1-3 are on +5V.

- **On the board:** BTN01, BTN02 (RGB buttons).
- **Stick, on terminal U6 (6-pin):**

  | Pin | Signal |
  |---|---|
  | 6 | +5 V |
  | 5 | AXIS1 |
  | 4 | AXIS2 |
  | 3 | AXIS3 |
  | 2 | BUTTON_JOY |
  | 1 | GND |

### 5.6 7-Segment Display Module (KC-01-1841 V2.1)

V2.1 adds the 200 kΩ PCA9306 VREF2/EN pull-up (R3) with C2 (100 pF) on that node.

- **Display:** 4-digit 7-segment (FJ4401AG, LED4), driven by a MAX7219 (U4) with bulk capacitor C10, 10 µF 0805 25 V (Rev C; was 0402 6.3 V).
- **Controls:** rotary encoder with push button; three buttons, each with an SK6812 LED.
- **Panel inputs:** none.

### 5.7 2" TFT Display Driver (KC-01-1901 V2.0)

- **Controller:** Seeed XIAO RP2350. The I2C bus and INT go to the XIAO directly at 3.3 V, with no divider or level shifter.
- **Display:** 2" 240×320 IPS (ST7789) on SPI, with backlight control.
- **Storage:** microSD card on the same SPI bus.
- **Slot connector P1:** pin 13 INT; pins 9 (3.3 V), 14 (RST) and 16 not connected. So the master's RST line cannot reboot it.
- **Power:** its own 12 V → 5 V → 3.3 V regulators: MPM3610 U1 (EN pull-up R3, 100 kΩ; C1 10 µF in, C2 22 µF out) and AP2112K U2.
- **No safe-switch terminal.**

### 5.8 Dual Encoder (KC-01-1861 V2.1) and Encoder (KC-01-1851 V2.0)

**Dual Encoder (V2.1):**
- **Encoders on the board:** SW1 (ENC1) and SW2 (ENC2), PEC11R-4220F-S0024, each with RC-filtered A / B (10 kΩ pull-ups, 10 nF) and the push active-high with a 10 kΩ pull-down. ATtiny816: ENC1 A / B / push on PC3 / PC2 / PC1, ENC2 on PA7 / PB5 / PB4.
- **No Encoder boards, no safe-switch terminal and no LEDs.** H1 is the 3-pin UPDI header (1 UPDI, 2 GND, 3 V_PROG), as on the other modules. V2.0 used two Encoder boards (KC-01-1851 / 1852) on 5-pin headers H1 / H2, and its safe-switch terminal U4 drove slot pin 16, which no hub connects.
- **PCA9306 VREF2/EN pull-up:** R3, 200 kΩ, with C2 (100 pF).

**Encoder board:** PEC11R-4220F-S0024 with RC-filtered A / B (10 kΩ pull-ups, 10 nF), and the push button active-high with a 10 kΩ pull-down; 5-pin header H1: 1 VCC, 2 A, 3 B, 4 push, 5 GND. Not used in the main controller: no 1850 boards are ordered for it. Used on the expansion only (KC-01-2702 header H4, VCC there 3.3 V).

## 6. Differences from older documents

| # | Topic | Older document says | Schematic shows |
|---|---|---|---|
| 1 | ST7789 status display | Hardware Reference §5.1: on the Ctrl Module | None; SPI pins unconnected |
| 2 | EXT_INT protection | 47 Ω on the EXT_INT_2 output; pull-up on EXT_INT_1 | 47 Ω and pull-up both on EXT_INT_1; nothing on EXT_INT_2, on either board |
| 3 | Display Hub | KC-01-1722 for A1 / B1 | Retired; the 7" display driver is the hub (confirmed) |
| 4 | Safe switch on the 16-pin module slot | Hardware Reference §12: INT_SAFE on the slot | Slot pin 16 not connected; the safe switch has its own screw terminal. The left-over "*Safe Switch Connection" notes are removed in V2.1 (beside Panel Hub slot P1 and display driver slot P2) |
| 5 | Safe switch terminal V_EN | — | Pins 2, 3, 5 tied to V_EN, the switched +5V node: the external arming switch connects it to +5V (pin 1). Panel Hub V2.0 left pin 1 unconnected; fixed in V2.1 |
| 6 | Fan headers | — | Numbered 1 PWM, 2 tach / NC, 3 12 V, 4 GND: the reverse of the usual PC fan numbering. The artwork is right for a standard fan plug (ramp over pins 2–4, PWM outside); only the numbering differs (Hardware Reference §6.6) |
| 7 | Throttle Module PCB number | Module UI Reference and the Hardware Reference change log: KC-01-1822 | KC-01-1872 (schematic 1871), as the Hardware Reference table says |
| 8 | Throttle panel inputs | Module UI Reference: four buttons | Five terminals; the fifth (THRTL_ENA) is not wired and unused by the firmware |
| 9 | Switch Group 1 order | Module UI Reference: B16 MSTR, B17 DISPL, B18 ENGINE, B19 THROTTLE, B20 SCE, B21 UPTLM, B22 LTG, B23 THRTL | B16 MSTR, B17 DISP, B18 SCE, B19 UPTLM, B20 LTG, B21 ENGINE, B22 THROTTLE, B23 THRTL (confirmed by the owner; §7.2) |
| 10 | 2" display safe switch | Hardware Reference §5.3: the 2.0" carrier "can carry a safe switch via screw terminal" | No terminal on KC-01-1901 V2.0 |
| 12 | Dual Encoder safe switch | Hardware Reference §12: INT_SAFE on the module connector for the Dual Encoder | V2.0: its terminal drove slot pin 16, which no hub connects. V2.1: no terminal |
| 13 | Staging | Module UI Reference: Stability B14 Stage, B15 Stage Enable | Stage button on the B2 Panel Hub safe line; Stability terminals unwired |
| 14 | Ctrl Mode Toggle | Module UI Reference open item 14: destination undecided; Time Control B12–B15 "not installed" | Time Control B12 / B13 |
| 11 | Ctrl Module ST7789 | — | The only ST7789 in the system is the 2" Sys Info Display on A2; the Hardware Reference's Ctrl Module entry probably refers to an earlier plan |

## 7. Panels

### 7.1 A1 — left display panel

| Item | Board | Connects to | Master sees it on |
|---|---|---|---|
| Information Display 1 (0x12) — **panel hub** | 7" TFT Display Driver (1911) | Its CN1 (34-pin) → Ctrl Module CN4 | INT_12 (its own line) |
| Annunciator (0x10) | 7" TFT Display Driver (1911) | Its P1 (16-pin) → Information Display 1's slot P2 | INT_9 |
| Power button | — | Ctrl Module H1 (power switch header, soft-latch circuit) | Nothing: the latch is analog and has no Teensy pin |

- **Free:** Information Display 1's slots P3 (INT_10) and P4 (INT_11).
- **Not usable:** the Annunciator's own slots P2–P4. Their INT pins go only to the Annunciator's CN1, which is not connected, so a module there is powered but can never be learned.
- **Safe switch:** Information Display 1's terminal is empty, so INT_SAFE2 is unused.
- **The Annunciator's own terminal** goes nowhere. A driver plugged in through its 16-pin P1 has no safe-switch path, because P1 pin 16 is not connected.
- **No power-off from the master.** The master cannot switch the controller off or see the power button.

### 7.2 A2 — left input panel (Panel Hub on Ctrl Module CN3)

| Slot | Line | Module | Board | Address |
|---|---|---|---|---|
| P1 | INT_1 | Action Control | Button (1801) | 0x22 |
| P2 | INT_2 | Sys Info Display | 2.0" IPS carrier (1901) | 0x14 |
| P3 | INT_3 | Throttle | Throttle (1871) | 0x2C |
| P4 | INT_4 | UI Control | Button (1801) | 0x20 |
| P5 | INT_5 | — empty — | | |
| P6 | INT_6 | GPWS | 7-Segment (1841) | 0x2A |
| P7 | INT_7 | Translation joystick | Joystick (1831) | 0x29 |
| P8 | INT_8 | Function Control | Wide Button (1811) | 0x21 |

| Panel item | Wired to | Master sees it on |
|---|---|---|
| Abort button | Panel Hub safe-switch terminal | INT_SAFE (Teensy 31), active-high |
| Switch Group 1 (8 switches) | Function Control terminals U16 / U17 → B16–B23 (below) | Function Control's packet |
| Throttle buttons FULL, THRTL +, THRTL −, IDLE | Throttle terminals U7, U8, U10, U11 | Throttle's packet |
| Translation stick | Joystick terminal U6 | Translation's packet |

**Unused:** slot P5; Action Control and UI Control terminals (B12–B15); Throttle THRTL_ENA (terminal U5).

**Switch Group 1** (Function Control, confirmed layout):

| Input | Terminal pin | Switch | Positions (off / on) | Type | Meaning |
|---|---|---|---|---|---|
| B16 | U16-6 | MSTR | OPER / RST | Momentary | Master reset |
| B17 | U16-5 | DISPL | OPER / CLR | Momentary | Display clear |
| B18 | U16-4 | SCE | NORM / AUX | Latching | Demo mode off / on |
| B19 | U16-3 | UPTLM | INHIB / XMIT | Latching | Debug telemetry |
| B20 | U17-4 | LTG | NORM / TEST | Momentary | Bulb test |
| B21 | U17-3 | A/P | INHIB / ENAB | Latching | Autopilot master arm (§8) |
| B22 | U17-2 | ENGINE | SAFE / ARM | Latching | Throttle interlock (§8). Renamed from THROTTLE INOP / ACT |
| B23 | U17-1 | THRTL | STD / FINE | Latching | Throttle precision |

Each switch closes from a +5 V pin (U16-1/2, U17-5/6) to its input.

### 7.3 B1 — right display panel

| Item | Board | Connects to | Master sees it on |
|---|---|---|---|
| Resource Display (0x11) — **panel hub** | 7" TFT Display Driver (1911) | Its CN1 (34-pin) → Ctrl Module Extension CN5 | B_INT_12 (its own line) |
| Information Display 2 (0x13) | 7" TFT Display Driver (1911) | Its P1 → Resource Display slot P2 | B_INT_9 |
| Dual Encoder (0x2D) | Dual Encoder (1861 V2.1, encoders on board) | Its P1 → Resource Display slot P4 | B_INT_11 |

- **Free:** Resource Display slot P3 (B_INT_10).
- **Not usable:** Information Display 2's own slots P2–P4, for the same reason as the Annunciator's (§7.1).
- **Safe switches:** none wired, so B_INT_SAFE2 is unused.

### 7.4 B2 — right input panel (Panel Hub on Ctrl Module Extension CN4)

| Slot | Line | Module | Board | Address |
|---|---|---|---|---|
| P1 | B_INT_1 | — empty — | | |
| P2 | B_INT_2 | Pre-Warp Time | 7-Segment (1841) | 0x2B |
| P3 | B_INT_3 | Time Control | Button (1801) | 0x25 |
| P4 | B_INT_4 | Vehicle Control | Wide Button (1811) | 0x24 |
| P5 | B_INT_5 | — empty — | | |
| P6 | B_INT_6 | Stability Control | Button (1801) | 0x23 |
| P7 | B_INT_7 | AUX CTRL | Button (1801) | 0x26 |
| P8 | B_INT_8 | Rotation joystick | Joystick (1831) | 0x28 |

| Panel item | Wired to | Master sees it on |
|---|---|---|
| Stage button (momentary) + arming switch | Panel Hub safe-switch terminal, the arming switch in series (as Abort) | B_INT_SAFE (Teensy 35), active-high; a press only reaches the master while armed |
| Ctrl Mode selector SPC / PLN / RVR (3-position, PLN in the centre) | Time Control terminal CN2: B12 (pin 3), B13 (pin 4), +5 V (pins 1–2) | Time Control's packet: B12 = SPC, B13 = RVR, neither = PLN |
| Switch Group 2 (8 switches) | Vehicle Control terminals U16 / U17 → B16–B23 (below) | Vehicle Control's packet |
| Rotation stick | Joystick terminal U6 | Rotation's packet |

**Unused:**
- slots P1 and P5;
- Stability Control terminals (B12–B15), so the reference's Stage / Stage Enable on B14 / B15 are not wired;
- Time Control B14 / B15;
- AUX CTRL terminals.

**Switch Group 2** (Vehicle Control) — order confirmed by the owner (same as Module UI Reference v5.9):

| Input | Terminal pin | Switch | Off / on | Type | Reference action |
|---|---|---|---|---|---|
| B16 | U16-6 | CHUTE | SAFE / ARM | Latching | Arms the parachute buttons. SAFE does not reset them; a 2 s hold on the button does |
| B17 | U16-5 | GEAR | UP / DOWN | Latching | Gear up / down |
| B18 | U16-4 | BRAKE | REL / LOCK | Latching | Brakes off / on |
| B19 | U16-3 | EXT LT | OFF / ILLUM | Latching | Lights off / on |
| B20 | U17-4 | SAS | OFF / ENAB | Latching | SAS off / on |
| B21 | U17-3 | RCS | OFF / ENAB | Latching | RCS off / on |
| B22 | U17-2 | THC/RHC | NORM / PREC | Latching | Stick precision |
| B23 | U17-1 | AUDIO | MUTE / LIVE | Latching | Annunciator audio |

## 8. Behaviour decisions made during the review

These go into the firmware design once the panel review is finished.

### 8.1 ENGINE SAFE / ARM (Switch Group 1, B22)

- **SAFE:**
  - the master sends 0 % throttle to KSP and drives the lever to 0 %;
  - every throttle input is ignored: lever, throttle buttons, and autopilots;
  - the rover wheel throttle is held at 0 too (stick and autopilot); steering still works;
  - an autopilot that needs the throttle cannot engage, and one already engaged drops with the reason ENG SAFE;
  - if the pilot moves the lever while SAFE, it is driven back to 0 % on release.
- **ARM:**
  - the master drives the lever to 0 % and sends 0 % again;
  - once the lever is there, inputs are taken.
- **Annunciator:** ENG ARM shows the switch.
- **Hardware note:** the Throttle Module refuses lever commands while disabled or touched, so the module stays enabled in SAFE and the master re-sends the 0 % target until the lever reports it.

### 8.2 A/P INHIB / ENAB (Switch Group 1, B21)

- **INHIB:** no autopilot can engage; moving the switch to INHIB disconnects every engaged autopilot (reason A/P INHIB).
- **ENAB:** autopilots can be engaged from the consoles as before. (Called ARM until 2026-11-25; renamed so it does not repeat ENGINE SAFE / ARM beside it.)
- **Annunciator:** two lights, both in mode row 0.
  - **A/P ENAB** shows the switch: lit on ENAB, dark on INHIB. It replaces THRTL ENA, keeping the same mode-flag bit (bit 3), so only the tile label changes in the Annunciator firmware, along with its references and the user manual.
  - **AUTOPILOT** (unchanged) is lit while any autopilot or HOLD is engaged.

### 8.3 Autopilots and the physical lever

Whenever an autopilot owns the throttle, the master sends its value to KSP **and** drives the lever to the same position, so the lever always shows the throttle KSP is using. Today's `throttle_link` already does this (1 % deadband, at most one lever command per 200 ms); it carries over.

One gap, found in the module firmware: **in precision (FINE) mode the lever position does not equal the throttle.** The module maps the lever to a narrow band around the point where FINE was selected, but its lever command (`CMD_SET_THROTTLE`) positions the lever as if FINE were off. **Decided:** while an autopilot owns the throttle, the master takes the module out of precision mode, and restores it when the autopilot lets go.

### 8.4 Switch Group 2 and the matching buttons

**General rule for every switch:**
- A switch acts **when it is flipped**, never by itself.
- Entering a flight scene or changing vessel **does not enforce** any switch. If a switch disagrees with the vessel then, or at any time in flight, the Annunciator's **SWITCH ERR** lights until they agree again.

| Switch | Rule |
|---|---|
| **BRAKE** | Acts on its flip and on Vehicle Control's Brakes button (B0). LOCK: brakes on. REL: brakes off. The button applies the brakes while held (no longer a toggle). On release, the brakes come off only if the switch is REL; with the switch on LOCK they stay on |
| **GEAR**, **EXT LT** | Act on the flip. The buttons (B3, B1) still toggle |
| **SAS**, **RCS** | Act on the flip. SWITCH ERR is not raised for SAS while Invert (Stability B11, the F key) is held, nor while an autopilot or HOLD is engaged. RCS has no exception |
| **CHUTE**, **THC/RHC**, **AUDIO** | As the reference |

### 8.5 Ctrl Mode selector

- **Decoding:** B12 = SPC, neither = PLN (centre), B13 = RVR.
- **B12 and B13 both on** cannot happen on a healthy switch. It is reported as a **debug message**, not SWITCH ERR (the panel would show no visible discrepancy, and the light alone would not say what is wrong). While it lasts, the last good mode is kept.

### 8.6 Stage button

- A rising edge sends STAGE, only in a flight scene, with a 1 s lockout so a bounce or double press cannot fire two stages.
- The arming switch is wired in series, the same way as the Abort button, so a press only reaches the master while armed. The master cannot see the arming switch itself.

### 8.7 HOLD (Stability B10)

HOLD is a temporary hold of the current condition. It is *not* gated by A/P ENAB, and A/P INHIB does not drop it.

| Control mode | Holds | How |
|---|---|---|
| SPC | Attitude | KSP SAS, Stability Assist |
| PLN | Altitude + heading | Hold autopilot ALT + HDG at the current values; throttle untouched |
| RVR | Heading + speed | Hold autopilot RHDG + CRUISE at the current values. With ENGINE SAFE, heading only (wheel throttle held at 0) |

- **Released by:** a second press, the A/P disconnect (rotation stick button), a console's A/P OFF (in every mode), a console autopilot engaging, a control-mode change, or a vessel switch, including going EVA, or scene change. Stick input does not release it (§8.10).
- **LED:** ACTIVE while holding.
- **Annunciator:** AUTOPILOT lights while HOLD is on.

The candidates considered for B10 were: HOLD, controller pointing layer, kill rotation, navball reference, custom action group, SAS mode guard, KSP fine control, RCS hold, A/P DISC, Info Display shortcut.

**Kill rotation was dropped:** with Simpit reporting no angular velocity, it could only engage SAS Stability Assist, which is not useful enough. The AUX CTRL review (§10.1) then removed the docking-port control point altogether.

### 8.8 Demo mode (Switch Group 1 SCE: NORM = off, AUX = on)

**Purpose:** showing the controller off, and bench testing.

**Allowed:** any time the switch is set.

**Nothing reaches KSP.** While in demo, the master sends no Simpit message of any kind, and nothing depends on a Simpit connection: every "is KSP connected / in a flight scene" check is bypassed. Engaged autopilots and HOLD are dropped on entry.

**Panels respond locally:**
- **Buttons:** every one sits in its default backlit state, and shows its ACTIVE colour while pressed. There is no self-running light pattern in any state.
- **Switches** show their positions; for example, CHUTE ARM enables the parachute buttons' local response.
- **7-segment modules and joysticks** respond locally (the 7-segments are module-managed anyway).
- **Modules** are ENABLEd for the duration, whatever the flight scene.

**Displays:** all four carriers get the demo flag and animate demo data. *Every display follows the master's flag and nothing else:* it enters and leaves demo only when the flag changes. In demo each display keeps servicing its own Simpit link, so the link stays up, but it takes only the lifecycle from it (scene change, flight status, dock / undock) and drops the telemetry. Leaving demo is a fresh start on whatever KSP has then: the flight scene is entered again with a full refresh, or the standby screen is shown. The Resource Display saves the vessel's bar layout on entering demo and recalls it after (demo's own bars are never saved over it); the Annunciator resets its alarm audio, GPWS and display state, and applies a dock / undock seen during demo. (Annunciator v3.10.0, Info Display v1.18.0, Resource Display v3.15.0; §11 #10–#12.)

**Annunciator:** DEMO lit.

**Leaving demo:**
- Modules return to the lifecycle for the current scene.
- LEDs return to KSP's state.
- Switches flipped during demo are not acted on; the usual rule applies, so a switch that now disagrees with the vessel lights SWITCH ERR.

### 8.9 Debug mode (Switch Group 1 UPTLM: INHIB = off, XMIT = on)

**Where:** serial ports only.
- **The master** writes to its USB serial (`Serial`; KSP's link is `SerialUSB1`).
- **The debug flag** also switches on every display's own serial debug.
- **The Sys Info Display shows no debug;** what it shows is a separate discussion (§9).

**Annunciator:** DEBUG lit.

**What the master reports:**

| # | Category | Reported |
|---|---|---|
| 1 | Modules | Found / missing, type mismatch, re-probe results |
| 2 | INT learning | The line learned for each module; differences from the stored / default map |
| 3 | Module health | Fault bits, missed packets (transaction-counter gaps) |
| 4 | Switches | The detail behind each SWITCH ERR; switch faults such as both mode-selector inputs on |
| 5 | KSP link | Connect / disconnect, scene and vessel changes |
| 6 | Autopilots | Engage / disengage with the reason; HOLD |
| 7 | INT traffic | Each INT received and the packet that followed (decoded) |
| 8 | Master state | Every change of a state / config variable (control mode, control group, precision, audio, demo, A/P ENAB, ENGINE ARM, trim, …) |
| 9 | Timing | Loop time (average / worst per second) |
| 10–17 | Additions | Below |

**Additions (confirmed):**
- **10 — Commands to KSP:** every Simpit message sent, decoded. Axis and throttle messages are logged on change rather than every frame.
- **11 — KSP inbound health:** messages per channel, and time since the last one on each.
- **12 — I2C errors:** NACKs, short reads, bus timeouts, bus recovery.
- **13 — Display carriers:** commands sent (on change); console command / ack traffic.
- **14 — Ownership:** throttle and attitude owner changes, lever override, ENGINE SAFE / ARM, lever sync after ARM.
- **15 — Board:** boot banner (firmware version, reset cause including watchdog), supply voltage / current, temperature, fan.
- **16 — Lifecycle:** every ENABLE / DISABLE / RESET sent to a module.
- **17 — Keyboard events** sent.

**Format and limits (proposed):**
- One line per event: timestamp, category tag, message, so a log can be filtered.
- Errors are always printed; the rest only while XMIT.
- Rate-limited, with a "*n* suppressed" line, so a flood cannot stall the loop.
- **Serial command set (confirmed)** for bench work: `status`, `modules`, `intmap`, `simpit` (exact list in the design).
- **Stick positions** are logged while in demo or debug.

**Input test screen (built; design in §8.11).** A hidden diagnostics screen on Information Display 1, opened by a gesture, showing what the master reads:
- both sticks' axes and buttons;
- the throttle lever;
- every module's buttons and switches;
- the mode selector and safe lines;
- module presence, lifecycle, FAULT flag and INT lines;
- what the Annunciator, both Information Displays and the Resource Display report in their status packets.

The master pushes it frames while the screen is open (Info Display v1.18.0, master v0.9.0, I2C spec §15.3; §11 #14).

### 8.10 Autopilot authority (replaces the pilot-override rule)

**Stick input no longer disconnects autopilots.** An autopilot (and HOLD) stays engaged until it is disconnected deliberately, by:
- the A/P disconnect on the rotation stick button (SPC / PLN);
- A/P INHIB (Switch Group 1);
- the consoles' A/P OFF;
- HOLD's own button;
- ENGINE SAFE, for anything that needs the throttle;
- a vessel switch, including going EVA, or a scene change (master 0.10.1);
- the autopilot's own disengage conditions (no node, SOI change, and so on).

**While engaged:**
- **Sticks:** ignored completely (every axis and the translation stick), whatever the autopilot holds. Only the A/P disconnect gives control back. Stick buttons keep working.
- **Throttle:** the autopilot always sets it. Lever movement, the lever buttons and touch are ignored, and KSP keeps the autopilot's value. The motor pushes back against a hand for at most about 0.5 s (stall protection), then returns the lever to the autopilot's position as soon as it is released (decided).

**What changes elsewhere:**
- The "any pilot input disconnects every autopilot" rule in `Hold_Mode_Autopilot.md`, `Mission_Autopilot.md` and today's `throttle_link` / `rotation_link` is retired. The STICK / LEVER disconnect reasons go unused.
- The Throttle Module firmware refused lever commands while touched (`CMD_SET_THROTTLE` checks `wiperIsTouched()`), so holding the lever against the pilot needed a module firmware change: `CMD_SET_LEVER_HOLD` (Throttle v2.2).
- A motorised fader driven against a hand stalls its motor (L293D, 9 V). The hold needs a stall limit, for example: drive back to position whenever the hand lets go, and push against the hand for at most a short time.

### 8.11 Input test screen (Information Display 1)

- **Where:** a hidden screen on Information Display 1.
- **Opened and closed by:** a two-finger diagonal pull down from the top-right corner.
- **Available:** any time.
- **Shows:** what the master reads (§8.9): sticks, lever, every module's buttons and switches, the mode selector, the safe lines, module presence, lifecycle and INT lines, and the four 7" displays' status.
- **Data:** the master pushes it frames while the screen is open.

**Design (as built: Info Display v1.18.0, master v0.9.0):**
- **The screen** is a full-panel overlay, sidebar included, drawn over whatever the panel shows; the screen underneath is kept and repainted on closing (or the standby splash, out of a flight scene).
- **The gesture:** both fingers start in the top-right corner zone (320 × 220 px), then their midpoint moves at least 140 px left **and** at least 140 px down within 1.5 s. The same pull closes the screen. It works in flight, on standby and in demo. The gesture has its own handling ahead of the single-finger filter, and a touch it has taken never reaches the tap handling, even as the fingers lift one at a time. Info Display 2 ignores it.
- **While open,** taps do nothing, and the display reports **screen 18** in byte 2 of its status packet.
- **The frames:** while the master reads screen 18 it writes three frames to Information Display 1, all sync 0xAB (I2C spec §15.3; exact layout in `KCMk1_Master/input_test.h`): page 0, the inputs, 40 bytes every 100 ms; page 1, the INT lines, the display modules' values and every module's lifecycle, 24 bytes every 500 ms; page 2, the four 7" displays' status, 24 bytes every 500 ms. The master keeps each display's last good status packet for page 2. The display takes them in demo too. If no page 0 arrives for 1.5 s the title shows **NO DATA**, otherwise **LIVE**.
- **What it shows:**
  - a row per module (the 13 in the master's order): name, address, INT line, state, and its inputs as lit boxes (lit = bit set);
  - the state is the lifecycle the module reports: **ACTIVE** (green), **SLEEPING** (sky), **DISABLED** (amber) or **BOOT RDY** (magenta), or **MISSING** (red) when it is not present; "..." until page 1 arrives. If the module's last packet had the FAULT bit (status byte bit 2) the state cell is red;
  - the inputs: on the button modules, every bit of the state word exactly as the module sent it (packet bytes 3 onward, I2C spec §9.1), not the master's processed levels; the stick buttons and axis percentages on the joysticks; recent presses, module state and display value on GPWS and Pre-Warp; recent presses, TOUCH, FINE and NOT ACTIVE on the throttle; recent presses, control group and the ENC2 count on the Dual Encoder;
  - both sticks, TRANSLATION on the left and ROTATION on the right, each as a position dot, a twist bar, the three axis values (X: Y: Z:) and the stick / BTN01 / BTN02 buttons;
  - the lever as a bar with its percentage (blue while touched);
  - the mode selector (SPC / PLN / RVR), the ABORT and STAGE safe lines, and the control group on one line;
  - **DISPLAYS**, a row each for the Annunciator, Info Display 1, Info Display 2 and the Resource Display: **NO ANSWER** (red) if it is not answering, otherwise LINK or NO LINK and FLIGHT or STBY, then:
    - Annunciator: **ALARM** (red) while the master alarm is on, and "C&W *n*", the number of lit tiles;
    - Info Displays: DEMO, and the screen on view (a short name; INPUT for this screen);
    - Resource Display: DEMO, **CAUTION** (yellow) or **ALARM** (red), and the number of bars.
- **"Recent presses"** are rising edges in a module packet the master read in the last 300 ms. The ENC2 count is added up by the master since boot.
- **A render** of the screen: `Documents/User/assets/InfoDisp1_INPUT.png`, from `Software/Displays/tools/render_screen.py`, scenario `INPUT` (unit 1).

### 8.12 Sys Info Display (0x14, A2 P2)

**Screens:**

| Screen | When | Content |
|---|---|---|
| **Splash** | At power-on, for 2 to 5 s | Controller name and firmware version, or an image from the microSD card |
| **Boot** | From the end of the splash **until KSP connects or demo mode is switched on** | The newest boot line, the counts of OK, warning and error lines so far, and the newest problem. The master sends a line per step as it happens: each module found and enabled (or missing), each display released, connections established, the watchdog, waiting for KSP, any fault. If a step stalls, it stays the newest line, so the stalled step is visible |
| **Controller status** | Normal operation | 12 V voltage, current and power; board temperature; fan speed; the KSP link state of **each** microcontroller with its own link (master, Annunciator, Information Displays 1 and 2, Resource Display) |
| **SWITCH ERR** | While SWITCH ERR is lit | Takes the whole screen and names each switch in error and the state the vessel reports, five per page. It goes away when every error clears |

**Boot hold and stalls (as built, master 0.10):**
- **The master does not block.** `setup()` finishes, and the panels, displays and switches work as usual. Only the Sys Info Display stays on the boot screen, with a "Waiting for KSP" line (elapsed time, retry count), until the master's Simpit link connects or SCE is set to AUX (demo).
- **Every boot step has a timeout.** A step that times out is shown in red with what it was waiting on, and boot carries on (missing module, display not answering, sensor missing).
- **Waiting for KSP has no timeout,** but after 60 s a hint line is added (KSP running? Simpit COM port? USB cable?).
- **A master that hangs cannot report itself,** so the Sys Info Display has its own timeout. If it hears nothing from the master for 5 s, it shows a red **MASTER SILENT *n* S** block on either screen (boot or status), with the time since the last message.

**Graphics:** icons (power, thermometer, fan, link, modules) built into the firmware; the microSD card only holds an optional power-on splash. Layout and readability on the ER-TFTM020-2: `Sys_Info_Display_Design.md`.

**How it is built:**
- **The master** sends boot lines *from the start of `setup()`* and mirrors every line to Serial. It keeps the lines sent before the Sys Info Display answered and replays them when it does, so a display that starts late still shows the boot from the top. Every I2C call during setup has a timeout, so a stuck bus becomes a visible message rather than a hang.
- **The watchdog** starts only after `setup()`, so it does not reset a stalled boot out of view.
- **Each display** already reports its own Simpit link state (bit 0 of its status flags), which the master reads.
- **The I2C protocol for 0x14** is in I2C Protocol Specification §15.4: boot line, boot done, status frame, switch-error list, backlight.
- **Note:** the Sys Info Display's RST pin is not connected (§5.7), so the master cannot hard-reset it.

## 9. Future discussion points

| # | Topic | Status |
|---|---|---|
| 1 | Demo and debug modes | Settled (§8.8, §8.9) |
| 2 | Stability Control B10 | Settled: HOLD (§8.7) |
| 3 | Function Control B4 | Settled: FLAPS (§10.5) |
| 4 | AUX CTRL B8 | Settled: UN DOCK (§10.1) |
| 5 | Rotation stick button | Settled: by control mode (§10.8) |
| 6 | Sys Info Display | Settled (§8.12); protocol defined with the firmware design |
| 7 | Input test screen: detailed design | Settled (§8.11), as built in Info Display v1.18.0 and master v0.9.0 |
| 8 | Sys Info Display icons / logos | Settled: built in (`Sys_Info_Display_Design.md` D1) |

## 10. Button module review

The Module UI Reference and the module firmware agree with each other, but not with the built panels: for example, both put Cruise Control on AUX CTRL B8, which the panel does not have. Each button module is reviewed against the physical panel labels, one at a time:

| # | Module | Status |
|---|---|---|
| 1 | AUX CTRL (0x26) | Done (§10.1) |
| 2 | Stability Control (0x23) | Done (§10.2) |
| 3 | Vehicle Control (0x24) | Done (§10.3) |
| 4 | Time Control (0x25) | Done (§10.4) |
| 5 | Function Control (0x21) | Done (§10.5) |
| 6 | Action Control (0x22) | Done (§10.6) |
| 7 | UI Control (0x20) | Done (§10.7) |
| 8 | Joystick, 7-segment and Dual Encoder buttons | Done (§10.8) |

**Numbering:** Bn is the module firmware's button index, the same as the schematic net BUTTONnn. It matches the silkscreen: SW12–SW15 on the Button Module, B16–B23 on the Wide Button Module.

**Layout:** confirmed against the panels, viewed from the front.

```
Button Module (1801), 2 × 6            Wide Button Module (1811), 6 × 2
      C6   C5   C4   C3   C2   C1             C1    C2
 R1   B10  B8   B6   B4   B2   B0        R1   B1    B0
 R2   B11  B9   B7   B5   B3   B1        R2   B3    B2
                                         R3   B5    B4
                                         R4   B7    B6
                                         R5   B9    B8
                                         R6   B11   B10
```

Labels: **[GROUP]** is a group label printed on the panel, not on the button; CAPITALS are the exact button label; (…) is the owner's description of the function.

### 10.1 AUX CTRL (0x26) — confirmed

| Input | Label | Function | Active when | Action |
|---|---|---|---|---|
| B0 | [EVA] EVA LIGHTS | EVA lights | EVA | Key U |
| B1 | [EVA] JET PACK | Jetpack | EVA | Key R |
| B2 | [EVA] BOARD | Board craft | EVA | Key B |
| B3 | [EVA] CONST | EVA construction | EVA | Key I |
| B4 | [EVA] JUMP / LET GO | Jump / let go | EVA | Key Space |
| B5 | [EVA] GRAB | Grab | EVA | Key F |
| B6 | [EVA] EVA CHUTE | EVA parachute | EVA | Key P |
| B7 | [EVA] HELMET | Helmet toggle | EVA | Key O |
| B8 | **UN DOCK** (new label) | Undock / decouple docking ports | Always | CAG 37 (the freed docking-port group) |
| B9 | [EVA] FLAG | Plant flag | EVA | Key G |
| B10 | [CTRL PT] PRI | Primary control point | Always | CAG 35 |
| B11 | [CTRL PT] ALT | Alternate control point | Always | CAG 36 |

**Changes from the reference / firmware:**
- B8 Cruise Control is removed; B8 becomes UN DOCK.
- B10 is no longer a PRI / ALT toggle; it is PRI only.
- B11 is ALT (was Docking Port, CAG 37). CAG 37 moves to UN DOCK on B8.

**Behaviour:**
- **EVA group (B0–B7, B9):** dark outside EVA, and presses ignored.
- **PRI / ALT:** pressing one switches to that control point. It deactivates the other's CAG first, then activates its own, and its LED stays lit to show which is active. Pressing the one already active does nothing.

### 10.2 Stability Control (0x23) — confirmed

| Input | Label | Action |
|---|---|---|
| B0 | [SAS] TARGET | SAS mode Target |
| B1 | [SAS] ANTI-TARGET | SAS mode Anti-Target |
| B2 | [SAS] RADIAL IN | SAS mode Radial In |
| B3 | [SAS] RADIAL OUT | SAS mode Radial Out |
| B4 | [SAS] NORMAL | SAS mode Normal |
| B5 | [SAS] ANTI-NORMAL | SAS mode Anti-Normal |
| B6 | [SAS] PROGRADE | SAS mode Prograde |
| B7 | [SAS] RETROGRADE | SAS mode Retrograde |
| B8 | [SAS] STABILITY ASSIST | SAS mode Stability Assist |
| B9 | [SAS] MANEUVER | SAS mode Maneuver |
| B10 | HOLD | HOLD (§8.7) |
| B11 | INVERT | Holds F while held |
| B12–B15 | — | Not connected |

**Changes from the reference:** B10 is HOLD (was RCS). B14 / B15 Stage / Stage Enable are gone: staging is the B2 stage button (§8.6).

**SAS buttons (B0–B9):**
- **SAS switch OFF:** all ten are dark, and presses have no effect.
- **SAS switch ENAB:** the mode KSP reports is lit, and the other modes are backlit. A mode the vessel cannot use is dark and its press is ignored.
- **Mode availability comes from Simpit.** `SAS_MODE_INFO` carries the current mode (255 = SAS off) and a bitmask of the available modes (`SASModeAvailability`, bit = `1 << AutopilotMode`). The library notes that KSP ignores a mode it does not allow. *To verify on the bench* that the bitmask tracks pilot / probe level as expected.
- **Button order vs KSP's mode numbers:**

  | Button | AutopilotMode |
  |---|---|
  | B0 | Target = 7 |
  | B1 | Anti-Target = 8 |
  | B2 | Radial In = 5 |
  | B3 | Radial Out = 6 |
  | B4 | Normal = 3 |
  | B5 | Anti-Normal = 4 |
  | B6 | Prograde = 1 |
  | B7 | Retrograde = 2 |
  | B8 | Stability Assist = 0 |
  | B9 | Maneuver = 9 |

### 10.3 Vehicle Control (0x24) — confirmed

| Input | Label | Action |
|---|---|---|
| B0 | BRAKES | Brakes while held; the BRAKE switch dominates (§8.4) |
| B1 | LIGHTS | Lights toggle |
| B2 | ANTENNA | CAG 13 |
| B3 | LANDING GEAR | Gear toggle |
| B4 | FUEL CELL | CAG 14 |
| B5 | SOLAR ARRAY | CAG 15 |
| B6 | CARGO DOOR | CAG 16 |
| B7 | RADIATOR | CAG 17 |
| B8 | HEAT SHIELD | State machine: deploy CAG 19, then release CAG 20 |
| B9 | LADDER | CAG 18 |
| B10 | [PARACHUTE] MAIN | State machine: deploy CAG 21, then cut CAG 22; needs CHUTE ARM |
| B11 | [PARACHUTE] DROGUE | State machine: deploy CAG 23, then cut CAG 24; needs CHUTE ARM |
| B12–B15 | — | Not connected |
| B16–B23 | Switch Group 2 | §7.4, §8.4 |

Matches the reference; the only change is BRAKES (hold, §8.4).

**LEDs:**
- **CAG buttons, LIGHTS, LANDING GEAR:** lit while KSP reports the group (or lights / gear) active, backlit otherwise.
- **[PARACHUTE] MAIN / DROGUE:** dark, and presses ignored, while CHUTE is SAFE.

**State machines — decided:** the state comes from KSP's report of the two action groups, not from memory in the master.

| Deploy CAG | Cut / release CAG | State | LED | Press does |
|---|---|---|---|---|
| inactive | inactive | READY | Backlit | Activate the deploy CAG |
| active | inactive | DEPLOYED | Green (ACTIVE) | Activate the cut / release CAG |
| either | active | CUT / RELEASED | Red (CUT) | Nothing |

- **Activate, not toggle:** presses send *activate* (`CAGACTIVATE`), never a toggle. A press can never undo a deploy or switch a group off.
- **No reset needed:**
  - On a vessel switch or a new flight, the buttons show that vessel's groups as KSP reports them.
  - CHUTE SAFE → ARM no longer resets anything; a cut chute stays red.
- **Limit (accepted):** a group being active means it was fired, not that the part is deployed. For example, a chute waiting for safe conditions, or one destroyed, still shows DEPLOYED.
- **Reset:** holding the button for 2 s deactivates both of its groups, returning it to READY (e.g. after a repack). For the chutes this needs CHUTE ARM.
- **Acts on release:** these three buttons act when released, not when pressed. A release before 2 s is a press, as in the table; a 2 s hold is a reset and fires nothing else.

### 10.4 Time Control (0x25) — confirmed

| Input | Label | Action |
|---|---|---|
| B0 | [WARP TO] ApA | Warp to apoapsis, less the Pre-Warp lead |
| B1 | [TIME WARP] STOP | Cancel warp (including a warp-to), back to 1× |
| B2 | [WARP TO] PeA | Warp to periapsis, less the lead |
| B3 | [TIME WARP] PHYS | Held as a modifier: PHYS + > / < steps physics warp 1× – 4× |
| B4 | [WARP TO] MNVR | Warp to the **burn start** of the next node (Simpit `TIMEWARP_TO_NEXT_BURN`, KSP's burn-time estimate), less the lead |
| B5 | [TIME WARP] > | Warp faster |
| B6 | [WARP TO] SOI | Warp to the next SOI change, less the lead |
| B7 | [TIME WARP] < | Warp slower |
| B8 | [WARP TO] MORN | Warp to the next morning, less the lead |
| B9 | LOAD | Quick load: F9 held for as long as LOAD is held (KSP needs F9 held) |
| B10 | PAUSE | Pause menu (Esc) |
| B11 | SAVE | Quick save (F5) |
| B12 | Mode selector SPC | §8.5 |
| B13 | Mode selector RVR | §8.5 |
| B14–B15 | — | Not connected |

Matches the reference.

**WARP TO LEDs:** a button is dark, and its press ignored, when its event does not exist. What Simpit reports (to be checked on the bench):

| Button | Available when | From |
|---|---|---|
| ApA | Orbit closed (eccentricity < 1), not landed | `ORBIT`, `APSIDESTIME`, `FLIGHT_STATUS` |
| PeA | Not landed | `APSIDESTIME`, `FLIGHT_STATUS` |
| MNVR | A node exists (Δv of the next node > 0) | `MANEUVER` |
| SOI | In flight and outside the atmosphere. Simpit gives no time to the next SOI change, and an encounter can come from an elliptical orbit (e.g. a Mun transfer), so the button cannot know whether one is ahead; KSP ignores the press when there is none | `FLIGHT_STATUS`, `ATMO_CONDITIONS` |
| MORN | Landed or splashed | `FLIGHT_STATUS` |

### 10.5 Function Control (0x21) — confirmed

| Input | Label | Function | Base CAG |
|---|---|---|---|
| B0 | FAIRING JETT | Jettison fairing | 26 |
| B1 | LES | Launch escape system | 25 |
| B2 | LOCK SURFACES | Lock control surfaces | 34 |
| B3 | AIR INTAKE | Air intakes | 33 |
| B4 | RW DISABLE → **FLAPS** | Flaps (replaces reaction wheel disable; label artwork made, to be fitted) | 39 |
| B5 | AIR BRAKE | Air brakes | 38 |
| B6 | [SCIENCE] COLLECT | Science collect | 28 |
| B7 | [ENGINE] ALT | Alternate engine mode | 27 |
| B8 | [SCIENCE] GROUP 1 | Science group 1 | 30 |
| B9 | [ENGINE] GROUP 1 | Engine group 1 | 29 |
| B10 | [SCIENCE] GROUP 2 | Science group 2 | 32 |
| B11 | [ENGINE] GROUP 2 | Engine group 2 | 31 |
| B12–B15 | — | Not connected | |
| B16–B23 | Switch Group 1 | §7.2 | |

- **Changes from the reference:** every left / right pair is swapped (e.g. the reference had LES on B0 and Fairing on B1).
- **CAG numbers stay with the function**, so vessels' action-group setups are unchanged.
- **Module firmware:** its colour table follows the button index, so it needs the same swap.

### 10.6 Action Control (0x22) — confirmed

| Input | Label | Group | | Input | Label | Group |
|---|---|---|---|---|---|---|
| B0 | AG 6 | CAG 6 | | B1 | AG 12 | CAG 12 |
| B2 | AG 5 | CAG 5 | | B3 | AG 11 | CAG 11 |
| B4 | AG 4 | CAG 4 | | B5 | AG 10 | CAG 10 |
| B6 | AG 3 | CAG 3 | | B7 | AG 9 | CAG 9 |
| B8 | AG 2 | CAG 2 | | B9 | AG 8 | CAG 8 |
| B10 | AG 1 | CAG 1 | | B11 | AG 7 | CAG 7 |

- B12–B15: not connected.
- Matches the reference, except that **AG 1–12 are not offset by the control group**: these buttons always send CAG 1–12 (§10.8).

### 10.7 UI Control (0x20) — confirmed

| Input | Label | Function | Action |
|---|---|---|---|
| B0 | SCREEN SHOT | Screenshot without the UI | Macro: F2, F1, F2 |
| B1 | DEBUG | KSP debug console | Alt+F12 |
| B2 | UI | Toggle UI | F2 |
| B3 | NAV BALL | Toggle the navball | Numpad `.` |
| B4 | [MAP] RESET | Map view reset | `'` |
| B5 | CYCLE NAV | Cycle navball mode | Simpit navball mode message |
| B6 | [MAP] > | Map focus forward | Tab |
| B7 | [SHIP] > | Next vessel | `]` |
| B8 | [MAP] < | Map focus back | Shift+Tab |
| B9 | [SHIP] < | Previous vessel | `[` |
| B10 | [MAP] ENA | Map view on / off | M |
| B11 | IVA | IVA view | C |
| B12–B15 | — | Not connected | |

- **Matches the reference.**
- **LEDs:** backlit; ACTIVE for 150 ms on a press. KSP reports none of these states (map view, UI hidden, navball mode).

### 10.8 Joystick, 7-segment and Dual Encoder controls — confirmed

**Rotation joystick (0x28):**

| Control | Function |
|---|---|
| BTN01 | Clear trim: clears the master's trim set by BTN02 (*not* KSP's Alt+X) |
| BTN02 | Set trim: captures the current stick deflection as a trim offset, added to the stick from then on |
| Stick button | By control mode: **SPC and PLN** — A/P disconnect (every autopilot and HOLD); **RVR** — brakes while held (same rule as the BRAKES button: with BRAKE on LOCK the brakes stay on); **EVA** — Left Shift (run) while held. Airbrake stays on Function Control B5 only |

- **Annunciator TRIM** lights while a trim offset is set.
- **The trim clears on a control-mode change** (SPC / PLN / RVR).

**Translation joystick (0x29):**

| Control | Function |
|---|---|
| BTN01 | Cycle camera mode (auto / free / orbital / chase) |
| BTN02 | Camera reset |
| Stick button | Held: the stick moves the camera instead of translating |

**GPWS (0x2A)** — module-managed; the master relays its state and threshold to the Annunciator:

| Control | Function |
|---|---|
| Display + encoder | Altitude threshold 0–9999 m |
| Encoder button | Reset threshold to 200 m (also while OFF; turning is ignored while OFF) |
| BTN01 | OFF → full GPWS (green) → callouts only (amber) |
| BTN02 | Proximity callouts on / off (amber: altitude callouts, minimums, RETARD and the threshold tone, no warnings) |
| BTN03 | Rendezvous radar on / off (amber: target distance callouts and the threshold tone) |

**Pre-Warp (0x2B)** — module-managed; the master reads the minutes:

| Control | Function |
|---|---|
| Display + encoder | Lead time 0–9999 minutes |
| Encoder button | Reset to 0 |
| BTN01 | Preset 5 min |
| BTN02 | Preset 1 hour |
| BTN03 | Preset **1 Kerbin day = 6 h = 360 min** (module firmware 1440 before v2.1) |

**Dual Encoder (0x2D):**

| Control | Function |
|---|---|
| ENC1 | Control group 1–6, wraps |
| ENC1 button | Reset the control group to 1 |
| ENC2 | Next / previous external camera (`-` / `=`, Hullcam VDS) |
| ENC2 button | Camera reset (Backspace, Hullcam VDS) |

**Control group offset:** every CAG button is offset by the control group (`CAG = base + (group − 1) × 40`), **except Action Control's AG 1–12**, which always send CAG 1–12. The offset therefore applies to:
- Vehicle Control, including the heat-shield and parachute state machines;
- Function Control;
- AUX CTRL UN DOCK, PRI and ALT;

## 11. Changes needed outside the master firmware

Collected from this review; each is a separate piece of work.

| # | Where | Change |
|---|---|---|
| 1 | Annunciator firmware | Tile label THRTL ENA → A/P ARM (§8.2). **Done** (v3.9, 2026-10-31) |
| 2 | Annunciator firmware | **Touch the DOCK tile to toggle it.** Docking is detected from Simpit's vessel-change events (dock / undock), which are missed, for example after switching vessel, so the pilot needs a way to correct the light. A later real dock / undock event overrides the touch setting. **Done** (v3.10.0, 2026-10-31): flight scene only |
| 3 | Pre-Warp module firmware | BTN03 preset 1440 → 360 min (1 Kerbin day). **Done** (v2.1, 2026-10-31) |
| 4 | Function Control module firmware | Colour table swapped to the confirmed layout (§10.5); FLAPS SEAFOAM. **Done** (v2.1, 2026-10-27) |
| 5 | AUX CTRL module firmware | B8 cleared (no Cruise); B10 PRI, B11 ALT colours (§10.1): UN DOCK GOLD, PRI ROSE, ALT PINK, no alternate colour. **Done** (v2.1, 2026-10-27) |
| 6 | Stability Control module firmware | B10 HOLD colour (was RCS): MAGENTA. **Done** (v2.1, 2026-10-27) |
| 7 | Module UI Reference | Rewritten from this inventory: Switch Groups 1 / 2, every button map, mode selector, staging, safe switches, PCB numbers |
| 8 | Hardware Reference | Rewritten from this inventory (§6 lists the differences) |
| 9 | Annunciator reference and user manual | A/P ARM tile, DOCK touch. **Done** (Caution & Warning Reference for v3.10.0, 2026-10-31; A/P ARM done earlier with v3.9) |
| 13 | Panel labels | Function B4 RW DISABLE → FLAPS; AUX B8 new label UN DOCK. Artwork made (`Documents/Labels`), to be fitted |
| 14 | Info Display 1 firmware + I2C spec | Input test screen, its two-finger gesture and its frame (§8.11). **Done** (InfoDisp v1.18.0, master v0.9.0, I2C spec v2.20, 2026-10-31): three frames, sync 0xAB (inputs, modules, displays), while the display reports screen 18 |
| 15 | Throttle Module firmware | Hold the lever at the autopilot's position against the pilot, with a stall limit (§8.10). **Done** (v2.2, 2026-10-31): new `CMD_SET_LEVER_HOLD` (0x0E), at most 0.5 s per touch, back to the target on release; the same limit now applies to DISABLED's resist at 0 |
| 16 | ~~Annunciator, Info Display, Resource Display firmware~~ | ~~Report their own Simpit link state~~: not needed, every display already reports it (status flags bit 0) |
| 17 | Sys Info Display firmware | **Built:** `Software/Displays/KCMk1_SysInfo` v1.0.0 (now v1.1.0, item 22) — boot, status and SWITCH ERR screens, icons built in, optional splash on the card (§8.12, `Sys_Info_Display_Design.md`) |
| 18 | Autopilot design docs | Retire the pilot-input disconnect rule (§8.10) |
| 19 | Button, joystick and throttle module firmware | `CMD_BULB_TEST` per the I2C spec: start / stop, no timeout, not blocking (was a fixed 2 s `delay()` inside the I2C handler, found while building stage 3 of the master). **Done** (KerbalButtonCore 2.3, KerbalJoystickCore 2.1, Throttle 2.2, 2026-10-31) |
| 10 | Info Display firmware | Demo follows the master's flag only: stop clearing it on a scene change (§8.8). **Done** (v1.18.0, 2026-10-31) |
| 11 | Resource Display firmware | Demo follows the master's flag; same entry / exit rule as the other displays (§8.8). **Done** (v3.15.0, 2026-10-31): Simpit serviced in demo, and the vessel's bar layout is kept across demo |
| 12 | Annunciator firmware | Check its demo handling against the same rule (§8.8). **Done** (v3.10.0, 2026-10-31): Simpit serviced in demo; audio, GPWS and display state reset on leaving it |
| 20 | Throttle Module firmware | Stop acting on its own buttons: it drove the lever to 100 % / 0 % and stepped it ±5 %, even in ENGINE SAFE, in FINE and under an autopilot. The master owns the lever (§10, Module UI Reference §12.2). Found for Module UI Reference v6.0. **Done** (v2.1, 2026-10-27) |
| 21 | Info Display firmware + I2C spec | AIRBRK follows the control group: the master sends the group in byte 8 of the summary frame (now 9 bytes) and the display offsets `AIRBRAKE_CAG` like the button. **Done** (InfoDisp v1.17, master v0.8.1, I2C spec v2.18, 2026-10-27) |
| 22 | Module libraries and sketches, Sys Info Display firmware + I2C spec | Every firmware version on the bus three-place, X.Y.Z. **Done** (I2C spec v2.22, 2026-11-26): the module identity is 8 bytes, the library patch at byte 4 and the module sketch's own version at bytes 5–7, so a change to a sketch alone shows on the bus; the modules report KerbalButtonCore 2.5.0, KerbalJoystickCore 2.4.0, Kerbal7SegmentCore 2.1.0 (it reported 1.0), each with its sketch's version (every library module sketch bumped a minor), and Throttle 2.5.0 and Dual Encoder 2.4.0 in both places (KerbalModuleCommon 1.9.0). Master v0.10.5 reads it and shows both versions, `2.1.0 / lib 2.5.0` (the 5- and 4-byte forms accepted: sketch version shown -, a missing patch X.Y) and sends its own patch in Sys Info STATUS byte 27; Sys Info v1.1.0 answers a 5-byte status read |

