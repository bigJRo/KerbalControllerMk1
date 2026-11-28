# Pre-order review 2: documentation consistency

Scope: the released drawing PDFs and their sources (JSON config, README, BOM csv, IPC-D-356A netlist),
`Hardware_Reference.md` v2.18, `Hardware_Inventory.md`, `Power_Budget.md` v1.3, `I2C_Protocol_Specification.md`,
`Module_UI_Reference.md`, `Expansion_Module_Spec.md`, the manual KSC-MAN-0117 (r21, read with
`pandoc -t plain --wrap=none` and from `word/document.xml` for the field codes), the root README and
`Software/Modules/*/README.md`, plus the firmware comments that cite designators.

These are left out because they are already queued: Preorder_Review 3.1 (cables), 3.2.2 (joystick screws),
3.2.5 (Dual Encoder / KC-01-1850 in the manual), 3.2.6 (Button CN1 in Inventory §5.2 and Table 22-6),
3.2.7 (PEC11R count), 3.2.9 (fan / 7-segment screws), and the §5 firmware follow-ups. Where a finding
extends one of these to a location the queue does not list, it says so.

Each finding was checked against the netlist, BOM or file text named in it. The netlists were parsed with a
small IPC-D-356A reader (net / refdes / pin), and the BOMs were decoded from UTF-16.

---

## (a) Findings

### D-1: SHOULD-FIX. The Hardware Reference gives the ATtiny INT divider as "PA1 → R5 / R6" on every module; no released board has that

- **Where:** `Hardware_Reference.md` §8.2 (line 545): "drive PA1 push-pull through a passive divider — R5 (10kΩ) in series … R6 (20kΩ) …"; §13.1 (lines 1000–1003): "5V modules (ATtiny816, e.g. KC-01-1802 / KC-01-1842): … R5: 10kΩ … R6: 20kΩ"; §13.4 (line 1105): "5V modules add R5/R6 divider".
- **Correct (netlists, net INT_BUS on P1-13, and INT_MOD on the ATtiny):**

  | Board | Series 10 kΩ | 20 kΩ to GND | ATtiny pin |
  |---|---|---|---|
  | Button 1802 | R29 | R30 | PA1 |
  | Wide Button 1812 | R29 | R30 | PA1 |
  | Joystick 1832 | R9 | R10 | PA1 |
  | 7-Segment 1842 | R5 | R10 | **PC0** (pin 15) |
  | Dual Encoder 1862 | R6 | R7 | PA1 |
  | Throttle 1872 | R10 | R11 | **PA5** (pin 6) |

  On KC-01-1802, R5 is a 100 Ω LED-data resistor; on KC-01-1842, R6 is the encoder-A pull-up. The drawing labels already give the right pairs (JSON `sch_sheets` labels, e.g. "INT_BUS divider (R29, R30)").
- **Fix:** name the divider functionally (10 kΩ series and 20 kΩ to GND), or give the table above. Say that INT is PA1, except PC0 on the 7-Segment Module and PA5 on the Throttle Module.
- **Confidence:** high.

### D-2: SHOULD-FIX. The Button Module CN1 pin swap (3.2.6) is also in the Hardware Reference

- **Where:** `Hardware_Reference.md` §5.4, Button Module row (line 348): "B14, B15 on terminal CN1 (1 B15, 2 B14, 3–4 +5 V)".
- **Correct:** CN1-1 BUTTON14, CN1-2 BUTTON15, CN1-3 and CN1-4 +5V (`IPC-D-356A_KC-01-1802_…_2026-11-28.356a`).
- **Note:** 3.2.6 lists only Inventory §5.2 and manual Table 22-6. Add the Hardware Reference §5.4 to it.
- **Confidence:** high.

### D-3: SHOULD-FIX. Hardware Reference §13.1 forbids module I²C pull-ups that every V2.1 module has

- **Where:** `Hardware_Reference.md` §13.1, **I2C** (line 1018): "The module must not include its own I2C pull-up resistors — pull-ups are provided by the master side."
- **Correct:** every ATtiny module has 47 kΩ pull-ups on the PCA9306's 5 V side (Button, Wide Button and Joystick R1$CBB14 / R2$CBB14; 7-Segment, Dual Encoder R1 / R2; Throttle R5 / R6, all C25792 in the BOM csv). §8.1 of the same document (line 533) says so, and sizes them for 22 module positions.
- **Fix:** the rule should say no pull-ups on the 3.3 V bus side (SDA_BUS / SCL_BUS). A 5 V-side pull-up behind a level shifter is allowed, at 47 kΩ or more, because it loads SDA_BUS through the pass switch (Preorder 1.3).
- **Confidence:** high.

### D-4: SHOULD-FIX. Hardware Inventory designators predate the review-1 renumbering, and the docs still say the Inventory "wins"

- **Where and wrong text:**
  - `Hardware_Inventory.md` §5.4 (line 118), Throttle: "200 kΩ PCA9306 VREF2/EN pull-up (R23) with C2 (100 pF)". **Correct:** R4 (200 kΩ, C25764) and C3 (100 pF, C1546) (`BOM_KC-01-1872_…_2026-11-28.csv`; the KC-01-1870 README map gives R18 → R23 → R4 and C2 → C3). R23 is now a 10 kΩ resistor and C2 a 22 µF output capacitor.
  - §5.6 (line 148), 7-Segment: "pull-up (R19) with C2". **Correct:** R3 (200 kΩ). R19 is now the 19.1 kΩ MPM3610 feedback resistor (`BOM_KC-01-1842`; KC-01-1840 README Rev C: "R19 → R3").
  - §5.8 (line 168), Dual Encoder: "R1, 200 kΩ, with C1 (100 pF)". **Correct:** R3 (200 kΩ) with C2 (100 pF). R1 is now the 47 kΩ SCL_MOD pull-up and C1 the V_3P3 decoupling capacitor (`BOM_KC-01-1862`; KC-01-1860 README Rev C).
  - The Inventory also says nothing of the review-1 board changes: 47 kΩ I²C pull-ups, D2 removed on the Joystick and Throttle, EN pull-ups, 10 / 22 µF capacitors, the Panel Hub bleeder, Control Module DC1 / F1 / Q1 / Q2. The Hardware Reference v2.16–2.18 has all of them.
- **Contradiction:** `Hardware_Reference.md` §1 (line 74) says "Where this document and the inventory disagree, the inventory wins." §14 (line 1122) says the Inventory "Wins over this document where they disagree". The root `README.md` (line 17) says the Inventory "supersedes the Hardware Reference where they differ". With the Inventory now behind the Hardware Reference, that rule picks the stale value (for example, R19 = 200 kΩ).
- **Fix:** update the three designators and either bring the Inventory up to V2.1 Rev C–E or drop the precedence statements.
- **Confidence:** high.

### D-5: SHOULD-FIX. Layer notes copied from another board in four released PWB drawings

These notes come from the `layers[].notes` in each JSON and are printed on the released PDFs (checked with `pdftotext`):

| Drawing | Wrong text | Correct (BOM / netlist / the drawing's own place notes) |
|---|---|---|
| KC-01-1812 Rev C (Wide Button) layer 4 | "the terminals CN1 / CN2" | Terminals U16 / U17. The board has no CN1 or CN2 |
| KC-01-1832 Rev E (Joystick) layer 1 | "Switch side: only the twelve PB26 switches mount here." | Two switches, SW1 and SW2 |
| KC-01-1832 Rev E (Joystick) layer 4 | "the terminals CN1 / CN2" | Stick terminal U6 |
| KC-01-1842 Rev C (7-Segment) layer 1 | "only the twelve PB26 switches mount here." | Top side carries SW1 (encoder), SW2–SW4 (Kailh Choc) and LED4 (display), as the place note 1 says |
| KC-01-1842 Rev C (7-Segment) layer 4 | "the terminals CN1 / CN2" | No terminals on this board |
| KC-01-1872 Rev D (Throttle) layer 1 | "Top Layer … Encoders, signals, GND pour"; note 2 "Encoder side: only the two encoders SW1, SW2 mount here." | The Throttle has no encoders. The top side carries VR1 only (place note 1; `drill_use` "VR1 mounting lugs") |

The text is in `KC-01-1810.json`, `KC-01-1830.json`, `KC-01-1840.json` and `KC-01-1870.json` (`layers[0].notes`, `layers[3].notes`, and for the Throttle `layers[0].net` / `stackup[0].use`). The Throttle text has been there since Rev B (git `-S'Encoder side'`). JLCPCB builds from the Gerbers, BOM and CPL, so these notes do not change the boards, but they are on released fabrication drawings. **Confidence:** high.

### D-6: NOTE. Joystick schematic drawing points the 5 V converter block to the wrong sheet

- **Where:** `KC-01-1830.json`, sheet 1 label "I²C level converter and 5 V converter blocks (sheet 3)" and `bom_notes[3]` "… (schematic sheet 3)". Printed on KC-01-1831 Rev E sheet 1 and KC-01-1833 Rev E.
- **Correct:** the 5 V converter block (U1$CBB15) is on KC-01-1831 **sheet 2** (`sch_sheets[1]`; `pdftotext` shows it on page 2). Only the level converter is on sheet 3. On the Button and Wide Button Modules both blocks are on sheet 3, so the shared text holds there.
- **Confidence:** high.

### D-7: SHOULD-FIX. The source READMEs' "Board V2.1" sections still use pre-renumbering designators

Each README's own Rev C / D / E section gives the old → new map, but the "Board V2.1" paragraph above it was not updated:

- `source/KC-01-1870/README.md`, Board V2.1:
  - "pulled up to +5V through R23 (200 kΩ), with C2 (100 pF)". **Correct:** R4, C3.
  - "U12 (MPM3610, R21 / R22 set 8.8 V)". **Correct:** U1, R1 / R3 (netlist: R1 from +9V and R3 to GND on U1-1).
  - "each through its own 10 kΩ resistor (R16, R15)". **Correct:** R21 (LED1) and R20 (LED2) (netlist LED1-1 to R21, LED2-2 to R20). R15 is now the touch-track resistor.
  - The released revision block of KC-01-1871 to 1874 also keeps Rev C as "Motor LED resistors R15, R16 10 kΩ". That is correct history, but under Rev D numbering R15 / R16 are other parts. A "(Rev C numbers)" tag would help.
- `source/KC-01-1840/README.md`, Board V2.1: "pulled up to +5V through R19 (200 kΩ)". **Correct:** R3.
- `source/KC-01-1860/README.md`, Board V2.1: "pulled up to +5V through R1 (200 kΩ), with C1 (100 pF)". **Correct:** R3, C2.
- `source/KC-01-1800/README.md` and `KC-01-1810/1830` READMEs, Board V2.1: "R3$CBB15 (200 kΩ) … C2$CBB15". **Now:** R3$CBB14 / C2$CBB14 (R3$CBB15 is now the 100 kΩ EN pull-up). This is the same kind of stale text, and here the two parts swap meaning.
- **Confidence:** high.

### D-8: SHOULD-FIX. The Back Panel and Acrylic Box drawings still name the Adafruit 4259 USB-C insert

- **Where:** released **KC-01-1014 Rev A** (Back Panel), note 3: "5 × Ø22.70 for the panel-mount inserts (12 V power jack Adafruit 5607, 2 × USB-C Adafruit 4259, …)". The source is `source/KC-01-1010/KC-01-1010.json` line 1429. The same text is in `source/KC-01-1010/README.md` (lines 63–64, insert table).
- **Correct:** Adafruit **4218** (Preorder 3.2.1; KC-01-1000 Rev B item 13; manual Tables 19-1, 21-1 and 23-1). 3.2.1 is marked Done but lists only KC-01-1000 and the manual. The hole size is unchanged (Ø22.7 fits the 4218), so only the part named in the note is wrong.
- **Confidence:** high.

### D-9: SHOULD-FIX. Manual Table 20-1 still orders USB-C panel cables that the 4218 replaces, and uses CCA part numbers that have no drawings

- **Where:** manual §20, Table 20-1 (Produced Items BOM):
  - Row "USB-C panel cable | — | 2 | Custom Cable Assembly. Rear host and expansion USB-C to Control Module USBC1 and USBC2". With the 4218 (socket on the panel, plug inside, its own lead), Table 23-1 now says "USB-C, the 4218's own lead" and Table 21-1 says "the plug goes to Control Module USBC1 / USBC2". **Fix:** delete the row, or mark it "No separate cable: the 4218's own lead", as the power-input row already does.
  - Rows "CCA — Control Module Extension | KC-01-1710" and "CCA — Panel Hub | KC-01-1730". No KC-01-1710 or KC-01-1730 drawing exists: the source READMEs say "There is no KC-01-1710 / 1730 assembly drawing". Table 19-1 and KC-01-1000 item 20 identify these CCAs as **KC-01-1712** and **KC-01-1732**. **Fix:** use 1712 / 1732.
- **Confidence:** high.

### D-10: SHOULD-FIX. The programming instructions do not carry the Preorder 1.9 / 1.10 rules

- Fourteen module READMEs list "Programmer | jtag2updi or SerialUPDI":
  - `Software/Modules/{Action Control:125, Auxiliary Control:175, Dual Encoder:134, Function Control:148, Rotation:151, Stability Control:129, Throttle:248, Time Control:126, Translation:151, UI Control:123, Vehicle Control:152}/README.md`
  - `libraries/KerbalJoystickCore/README.md:172`
  - `libraries/Kerbal7SegmentCore/README.md:78` ("`serialUPDI` or `jtag2updi`")
  - `0_Test Set/Construction Tests/README.md:120`

  Preorder 1.9 (closed) says: "Use SerialUPDI." A jtag2updi with 4.7 kΩ series gives about 1.6 V low, above the input-low limit. Manual Table 11-1 already says "SerialUPDI programmer, 5 V (jtag2updi is marginal …)".
- **Manual §11.3 Loading Firmware, Panel modules, steps 1–2:** "With the controller off, connect the UPDI programmer to the module's UPDI header (H1). Turn the controller on, so the module is powered in its slot." On the Joystick and Throttle Modules, H1-3 is now +5V itself (netlist: H1-3 on +5V, no V_PROG net, no D2). A 5 V SerialUPDI adapter with its VCC wired therefore sits in parallel with the module's MPM3610 output. Preorder 1.10 says: "on a powered module connect only UPDI and GND" (also in the KC-01-1830 / 1870 README Rev E / D sections). Neither the manual nor any module README says this. The module READMEs' "Flash Procedure" (e.g. `Throttle/README.md` "Connect UPDI programmer to the module's UPDI header") does not say it either.
- **Fix:** SerialUPDI only. For a module powered in its slot, connect UPDI and GND only, at least on the Joystick and Throttle. Simplest is to state it for all modules.
- **Confidence:** high (netlists and Preorder text).

### D-11: SHOULD-FIX. The Throttle firmware README pin map and LED description do not match the board or `Config.h`

- **Where:** `Software/Modules/Throttle/README.md`: Button Reference, LED Reference, H-Bridge and Wiring tables (lines ~45–70 and ~200–215). Also "LEDs | 4 discrete (2N3904 NPN switched)", "Hardware: KC-01-1871/1872 Throttle Module v2.0".
- **Wrong:**

  | Signal | README | Netlist and `Config.h` |
  |---|---|---|
  | MTR_FWD | PB4 | PA7 (pin 8) |
  | MTR_REV | PB5 | PA6 (pin 7) |
  | SPEED | PB3 | PC0 (pin 15) |
  | THRTL_100 | PA6 | PB4 (pin 10) |
  | THRTL_UP | PB2 | PB3 (pin 11) |
  | THRTL_DOWN | PC1 | PC1 (agrees) |
  | THRTL_00 | PC3 | PC2 (pin 17) |

  The four per-button LED pins (PA7, PC0, PC2, PA1) do not exist. The board has one lamp enable, LED_ENA on PC3 (pin 18), driving Q1–Q5 for all five terminals (`IPC-D-356A_KC-01-1872`, U4; `Software/Modules/Throttle/Config.h` lines 111–151; Hardware Reference §5.4 "All five lamps share one enable (LED_ENA)").
- **Confidence:** high.

### D-12: SHOULD-FIX. Button-module firmware READMEs describe hardware that is not on the V2.1 boards

- `libraries/KerbalButtonCore/README.md`:
  - Pin table (lines 44–52) and features (line 21) say "4 discrete LED outputs (2N3904 NPN switched)", with LED13–LED16 on PB3 / PC0 / PC1 / PC2 for KBC indices 12–15.
  - Button-index table (line 61): "12–15 BUTTON13–16 Discrete LED".
  - **On KC-01-1802 / 1812:** U15 pins 11, 15, 16 and 17 are N/C. B12–B15 are terminal inputs with no LED (Hardware Reference §5.4). The nets are BUTTON00–BUTTON11 for the RGB buttons and BUTTON12–15 for the terminals. `KBC_Config.h` line 223 says "Discrete LEDs — removed".
  - §"24-input switch-group modules" (lines 336 and 350–351): "three daisy-chained 74HC165 registers (U14, U15, U16)". **On KC-01-1812** they are U18, U19 and U20; U14 is a WS2811 and U16 a terminal block (BOM). The "hardware assumption to confirm against the schematic" can now be closed: U20 A–H carry BUTTON16–23, the same order as U18 (netlist).
- `Function Control/README.md` line 110 and `Vehicle Control/README.md`: "shift chain (U14/U15/U16)". The Wiring tables give a "PCB Connector" of P2 / P3 / P4 for BUTTON01–12 and "DB127S #1 / #2". **On the board:** the buttons are SW1–SW12 on board (nets BUTTON00–11), there is no P2–P4, and the terminals are U16 / U17. The same P2 / BUTTON01 table is in `Action Control:92`, `Auxiliary Control:142`, `Stability Control:89`, `Time Control:93` and `UI Control:91`.
- `Vehicle Control/KCMk1_Vehicle_Control.ino` lines 20, 93, 126 and 196: "third shift register (U16)". **On KC-01-1812:** U20.
- **Confidence:** high.

### D-13: NOTE. Kerbal7SegmentCore README designators do not match KC-01-1842

- **Where:** `libraries/Kerbal7SegmentCore/README.md`, lines 35–53 ("verified against KC-01-1841 schematic v2.0").
- **Wrong → correct (netlist):**
  - "C1/C2 10nF" → C7 / C8.
  - BTN01 pull-down R9 → R16.
  - BUTTON_EN pull-down R6 → R11 (as `K7SC_Config.h` line 112 says).
  - ENC_A "Pull-up R4, debounce C1" → pull-up R6, series R8, C7.
  - ENC_B "Pull-up R2, debounce C2" → pull-up R7, series R9, C8.
  - BTN03 R11 → R18.
  - BTN02 R10 → R17.
  - "LED2→LED3→LED4" → LED1 → LED2 → LED3 (LED4 is the 7-segment display).

  The pin numbers in the table are right.
- **Confidence:** high.

### D-14: NOTE. Display-library comments cite designators the 7" driver does not have

- `Software/Displays/libraries/KCM_Touch/src/KCM_Touch.h` line 17: "The board provides 10k pull-ups (R3/R4)". **On KC-01-1912 Rev C:** SDA_LOCAL / SCL_LOCAL are pulled up by R5 / R6. R3 is the new MPM3610 EN pull-up (netlist).
- `Software/Displays/libraries/KerbalDisplayAudio/src/KCM_DFPlayer.h` line 8: "The DFPlayer Mini (U8)". **On the board:** the DFPlayer plugs into P5 / P6, and there is no U8 (BOM).
- **Confidence:** high.

### D-15: NOTE. Module READMEs give old board versions

- **Where:** the "**Hardware:**" line of every `Software/Modules/*/README.md`:
  - "KC-01-1802 Button Module Base v1.1" (Action, AUX, Stability, Time, UI)
  - "KC-01-1812 … v1.1" (Function, Vehicle)
  - "… v2.0" (Rotation, Translation, GPWS, Pre-Warp, Throttle, Dual Encoder, KerbalJoystickCore, Kerbal7SegmentCore)
- **Released boards:** all V2.1 (drawing JSON `board_version`; Hardware Reference §5.4).
- **Confidence:** high.

### D-16: SHOULD-FIX. The Power Budget leaves out the fans and under-counts the 7" drivers

- **Fans:** `Power_Budget.md` has no fan row and never mentions fans (grep "fan": no match). The two 120 mm PWM fans (KC-01-1000 item 7, 0-761345-57007-7, ×2) run straight from V_12 (Hardware Reference §6.3 "V_12 … the fans (direct)"; CN1-3 and CN3-3 on V_12 in the netlists). "Control circuit overhead 50 mA" (line 136) names only the master, the soft latch and miscellaneous. **Fix:** add a fan row from the fan's rated current.
- **7" drivers:** the A1 / B1 rows (lines 34–35, 56–57) count 480 / 520 mA at 5 V per display, the panel only. §4 (line 132) says each driver's 5 V load is about 660 typical / 760 peak mA (panel, Teensy 4.1 and the 3.3 V logic), and Hardware Reference §13.1 agrees. With four drivers that is about 0.7 A at 5 V, or about 0.3 A at 12 V, left out of the totals and the §3 headroom.
- **Not updated after review 1:**
  - v1.3 is dated 2026-11-09.
  - The A1 note "Power button draw negligible" (line 36) has not been revisited, although Preorder 1.11 says the lamp draws "tens of mA" on VCC through F1.
  - The Panel Hub bleeders (2 × 0.33 mA) are negligible.
  - The `UI Ctrl` row (line 42) says "+ Ctrl Mode toggle". The mode selector is on Time Control CN2, Panel B2 (Hardware Reference §4.5).
- **Confidence:** high for the omissions. I do not have a value for the fan current.

### D-17: SHOULD-FIX. The manual's front matter and List of Tables were not updated through r17–r21

- **Cover and front matter** (`manual.txt` lines 1–100): "Revision A, November 9, 2026". Effectivity: "applies to the Kerbal Controller Mk1, **V2.0 hardware**". The revision history ends at A (November 9, 2026). The List of Effective Pages shows every chapter at A, November 9, 2026. Yet r17–r21 (git, 2026-11-26 to 28) changed Tables 11-1, 17-1, 19-1, 20-1, 21-1, 22-1, 23-1, 24-1 and Figure 17-1. The boards being ordered are V2.1, except the 2" driver and the Extension, which are V2.0.
- **List of Tables** (field result, `word/document.xml`):
  - It still lists "Table 21-1: Major Purchased Components (V2.0)" and "Table 21-2: Original Build Purchased Items (To Be Reconciled)", which no longer exist. The body caption is "Table 21-1: Purchased Parts", and there is no Table 21-2.
  - It lists "Configuration Baseline" where the Table 24-1 caption is "Firmware Baseline".
  - The fields need updating. The Figure list matches the body (58 entries).
- **Table 27-1:** "Hardware Reference (2.15)". **Current:** 2.18.
- **Confidence:** high.

### D-18: NOTE. Hardware Reference cross-references to other documents' versions are stale

- §14 (lines 1125–1129):
  - I2C Protocol Specification "v2.21". **Current:** 2.23 (2026-11-27). §13.2 of the same document already cites v2.22.
  - Module UI Reference "v6.3". **Current:** 6.7.
  - Expansion Module Specification "v0.9 (draft)". **Current:** 0.10.
- §4.1 (line 167): Module UI Reference "(v6.3)".
- §8.4 (line 597) and §2.2: Expansion spec "v0.9".
- §15 item 4 (line 1145): "`Expansion_Module_Spec.md` v0.3 expects a 47 Ω source resistor on EXT_INT_2 at the Ctrl Module". The current spec (§3.1 pin 8) already accepts "no source resistor on the V2.0 Ctrl Module", so the open item argues against a superseded draft. The spec also still says "V2.0 Ctrl Module"; the board is V2.1.
- §8.4 (lines 615–668) and §10.2 (line 802) still name an "Expansion Routing Board". The spec retired it in v0.6 for the Expansion Main Board KC-01-2702, and §10.4 (line 843) already uses the new name.
- §13.1 (line 1018): module addresses "0x20–0x2E". The I2C spec §2 says "0x20 – 0x2D (0x2E retired)", and §8.3 of the same document marks 0x2E unused.
- **Confidence:** high.

### D-19: SHOULD-FIX. The Hardware Reference and the Expansion spec describe the rear USB-C as a female-to-female feedthrough, not the 4218

- **Where:**
  - `Hardware_Reference.md` §10.3 (lines 825–834): "A USB-C panel mount bulkhead connector (female-to-female feedthrough) …" and "Connector | USB-C panel mount, female bulkhead feedthrough".
  - §10.4 (line 844): "Main USB-C | USB-C panel mount → USBC2 | USB 2.0 rated cable assembly".
  - `Expansion_Module_Spec.md` line 95: "A USB-C bulkhead feedthrough carries …".
- **Correct:** on the main enclosure the parts are Adafruit 4218, USB-C round panel-mount extension: socket on the panel, plug inside on its own lead to USBC1 / USBC2. No separate internal cable is needed (KC-01-1000 Rev B item 13; manual Tables 21-1 and 23-1). Neither document mentions the 4218.
- **Confidence:** high.

### D-20: NOTE. Developer wiring-diagram sources still show the V2.0 Dual Encoder (extends 3.2.5)

- **Where:**
  - `Documents/Developer/assets/gen_wiring_diagram.py` lines 271–276 and `gen_wiring_figures.py` lines 207–213. They draw the Dual Encoder with "safe terminal: no path" and two "KC-01-1850" encoder items on H1 / H2.
  - The generated `KCMk1_Wiring_Diagram.svg` and `KCMk1_Wiring_SideB.svg` contain it. The SVG is the sheet Hardware Reference §3.6 cites, and SideB is manual Figure 23-3.
- **Correct:** V2.1 has both encoders on the board, no safe-switch terminal, and H1 is the UPDI header (KC-01-1860 README; `IPC-D-356A_KC-01-1862`). 3.2.5 lists only the manual, but the fix has to be made in these generators so that both the Developer SVG and Figure 23-3 change.
- **Confidence:** high.

### D-21: NOTE. Stale designators in the change queue itself

- **Where:** `Preorder_Review.md`:
  - 1.1 "Boards" column: "1870 U2 and U12". **Now:** U3 and U1. The status column has the new R8 / R2.
  - 1.9: "all ATtiny modules (R31, R11, R12, R17, R7)". **Throttle now:** R12.
  - 1.10: "the UPDI pull-up (Joystick R11, Throttle R7)". **Throttle now:** R12 (netlist UPDI on R12; R7 is now a 100 kΩ resistor).
  - 1.2 / 1.2a list the Rev-C-and-earlier capacitor numbers in the description, for example "Throttle C3 and C15", "7in driver C4". The status columns give the new numbers.
- **Confidence:** high.

### D-22: NOTE. The expansion main board KC-01-2702 still has the converter circuit that review 1 fixed

- **Where:** `source/KC-01-2700` (Rev -, draft):
  - U2 and U3 MPM3610 pin 17 (EN) are tied straight to the 12 V input (netlist: U2-17 / U3-17 on the F1-2 net with U2-16).
  - The input capacitors C4 / C6 are 4.7 µF (C98195), and the outputs C5 / C7 are 10 µF.
- `Expansion_Module_Spec.md` §5.1 / D3 says the main board copies "the display circuit of the KC-01-1911 V2.1". That driver (Rev C) now has the 100 kΩ EN pull-up and 10 / 22 µF.
- The expansion is not part of this order. Queue 1.1 / 1.2 / 1.2a for KC-01-2702 before it is ordered.
- **Confidence:** high.

### D-23: NOTE. Smaller inconsistencies

- **Hold-to-off time.** Figure 17-1 source (`Documents/Developer/assets/gen_block_diagrams.py` line 159, `KCMk1_Block_Power.svg`) says "hold 3–4 s OFF". The Hardware Reference §6.2 says about 3.6 s (2.7–5 s). Manual Table 17-1 says "about 4 s (3.6 s typical)".
- **Encoder header pin 1.** Hardware Reference §5.5 gives "1 +5 V". On the only remaining user, the expansion main board, H4-1 is 3V3 (`IPC-D-356A_KC-01-2702`; the Encoder board net is VCC).
- **DISP / DISPL.** Manual Table 21-1, momentary toggle row: "MSTR, DISPL, LTG". The label is DISP (Hardware Reference §4.6; Inventory §6 #9).
- **New bench checks.** Review 1 added these bench checks:
  - power-off hold time (1.5)
  - SDA_BUS low level under 0.4 V with all modules (1.3)
  - 4218 data in both plug orientations (3.2.1)
  - meter check of the input polarity (1.6)

  They are not in Hardware Reference §15 or manual Table 25-1. Only the 4218 check appears, in a Table 21-1 note.
- **Netlist units.** `source/KC-01-1710/README.md` says the netlist is in inch units "unlike the other boards". The Control Module Rev D netlist is also `UNITS CUST 0`.

---

## (b) Checked and found consistent

**Drawing numbers and revisions.**
- Manual Table 19-1 Rev column against the released PDF file names, for every KC-01 row: 1000 B; 1010–1014 A; 1020 C / 1021 B; 1030 C / 1031 B; 1040 B / 1041 B; 1050 C / 1051 B; 1060 / 1061 A; 1070 A / 1071 D; 1080 B; 1700–1704 D; 1711–1714 A; 1731–1734 B; 1800–1804 C; 1810–1814 C; 1830–1834 E; 1840–1844 C; 1860–1864 C; 1870–1874 D; 1900–1904 C; 1910–1914 C. All match.
- The JSON `rev` / `doc_rev` values match the file names. Every released package's `doc_status` is RELEASED.
- The KC-01-1000 Rev B parts list matches the manual Table 19-1 top-level rows: item 13 = 4218, item 12 = 5607, item 20 = KC-01-1712 assembled, quantities 62 / 54 / 20 / 16 / 8. Its note item numbers (12, 14, 21, 25, 28) match too.

**Board revision entries.** Hardware Reference §2.16–2.18 match the source READMEs and the BOMs:
- Control Module: DC1 C2997519; Q1 IRF4905STRLPBF C2620; Q2 2N7002 C8545; R12 150 kΩ C22807; C9 10 µF; R2 100 kΩ; C1 10 µF; C2 22 µF; F1 SMD1206B010TF C269108.
- Panel Hub: R3 EN pull-up, R5 bleeder, R6 divider.
- Throttle: U3 5 V and U1 9 V converters; EN pull-ups R8 / R2; VR1 not in the EasyEDA BOM and listed through `bom_extra`.
- Joystick and Throttle: no D2 in the BOM, H1-3 on +5V.
- 7-Segment: C10 is 10 µF 0805 C3039694.
- 47 kΩ C25792 on every ATtiny module.

**Old-part search.** No IRF9540NS, AO3400A, DC-042Z, 300 kΩ, 4.7 µF converter input, BAT54C (Joystick / Throttle) or 4259 remains in the Hardware Reference, the manual or the Inventory. 4.7 kΩ appears only where it is correct: the master-side LTC4311 pull-ups R18–R21, EXT_INT_1 pull-up R16 and LED2 resistor R9.

**`parts.json`.** Every LCSC number in the 15 BOM csv files has an entry, and each description matches the BOM value and footprint.

**Control Module designators** in Hardware Reference §5.1, §6.2, §6.5 and §8.4 against the netlist:
- R15 RST series; R16 EXT_INT_1 pull-up; R17 EXT_INT_1 series.
- LED1 / R8 V_12, LED2 / R9 +5V, LED3 / R10 V_3P3, LED4 / R11 VIN.
- R12 / C9 latch.
- F1 between VCC and H1-2.
- DC1-1 VIN, DC1-2 GND.
- TP1 order.
- CN1 and Extension CN3 fan pin-outs.
- 15 mΩ shunt R4.
- USB1–USB6 on hub 1 ports 1–3 and hub 2 ports 1–3; USBC2 on DP4 / DM4, hub 2 pins 6 / 5.

**Connector pin-outs** against the netlists, all pin for pin:
- 50-pin: Ctrl CN2 = Extension CN1 = Hardware Reference §9.2 = manual Table 22-2. GND count 16, V_12 pins 39–50.
- 34-pin: Ctrl CN3 / CN4, Extension CN4 / CN5, Panel Hub CN1 and 7" driver CN1 = §11.2 / §11.4 = manual Table 22-4. Display connectors have 25–28 N/C; the driver's pin 24 is its own INT_BUS.
- 16-pin: Panel Hub P1, 7" P2, and module P1 on every board = §12.2 = manual Table 22-5. Pin 16 N/C; the 2" driver has pins 9 and 14 N/C.
- Extension CN2 = §10.4 = Table 22-3.
- Expansion CN1 = §10.4.
- Panel Hub U4 and 7" U3 safe-switch terminals = §5.2 table and the drawing place notes.
- Wide Button U16 / U17; Time Control (Button) CN2; Joystick U6; Throttle U5 / U7 / U8 / U10 / U11 = §4.6, §5.4, Table 22-6 (apart from the queued CN1 and Dual Encoder rows), and the drawing place notes.
- Encoder H1 = §5.5 order.

**Firmware pin maps** against the netlists:
- `Throttle/Config.h`, `K7SC_Config.h` (7-Segment), and the KerbalJoystickCore / Rotation / Translation README pin tables.
- Dual Encoder README and Inventory §5.8 ENC pins: PC3 / PC2 / PC1 and PA7 / PB5 / PB4.
- 7" driver Teensy pins on H1 against manual Table 14-2, including AUDIO_BUSY on pin 11 and Wire2 on 24 / 25.

**Manual cross-references** (Sections 4.3–4.5, 7.4, 10.3, 11.4, 22.2; Tables 3-13, 11-3, 25-1 row 11) all point at the right items. The manual's master pin table 14-1 agrees with Hardware Reference §8.5.

**Manual Table 21-1 quantities** add up from Table 19-1 for the M3 × 5 (44), M3 × 8 (92) and M3 × 14 (24) screws, the 14 mm (50) and 11 mm (20) standoffs, PB26 B (64) and E (24), FLP12 latching (15) and momentary (3), the 6-32 nuts (15) and #6 washers (69).

**Hardware Reference against the Inventory:** slot maps, INT lines, switch-group wiring, panel items and board versions agree, apart from D-4.

**Panel drawing notes:** KC-01-1020, 1030, 1040 and 1050 slot lists and their Hardware Reference section cross-references (§4.2, §4.5) agree with the Hardware Reference.
