# Pre-order review 2: system power and interconnect

Scope: power tree, board-to-board connections, I2C, back-feeding and firmware pin maps, across
KC-01-1700, 1710, 1730, 1800, 1810, 1830, 1840, 1860, 1870, 1900 and 1910. Sources: the newest
IPC-D-356A netlist and BOM in each `Documents/Drawings/source/KC-01-xxxx` folder (1710: 2026-11-23,
all others 2026-11-28). The netlists were parsed with the NNAME and UTn aliases resolved. Scripts
and per-board net and component dumps are in `scratchpad/review2/tools` and `scratchpad/review2/nets`.

Datasheets: vendor sites (monolithicpower.com, analog.com, mouser, digikey) could not be reached
from this session. Values marked **(recalled)** come from memory. Values marked **(read)** come from
a file: the repo's `parts.json`, the EasyEDA library data inside the `.epro2`, the PJRC Wire source
or the arduino-pico Wire source (both read on GitHub).

No MUST-FIX item was found. Every power and ground pin matches across every connection.

---

## (a) Findings

### P-1 · SHOULD-FIX (firmware and docs, no board change) · The Annunciator's audio load is in no budget and can exceed the converter and LDO ratings

**Evidence**
- On KC-01-1912, the PAM8302A (U5) takes VDD from the 5V net (U5 pin 6).
- The DFPlayer socket P5 takes VCC from the 3V3 net (P5 pin 1), which is the AP2112K U1 output, itself fed from 5V.
- The Annunciator drives two 3 W 4 Ω speakers (KC-01-1060 README): SPKR1 on the PAM8302A and SPKR2 on the DFPlayer.

**Worst case on the Annunciator's one MPM3610**
- Panel: 520 mA (Power Budget).
- Teensy: about 120 mA.
- PAM8302A at full output into 4 Ω: about 0.5–0.6 A at 5 V (2.5 W at 5 V, recalled).
- DFPlayer amplifier at 3.3 V into 4 Ω: about 0.4–0.5 A peak through the LDO (recalled).
- Total: about 1.6 A against the 1.2 A rating (read, parts.json C5183856).
- The AP2112K would dissipate (5 − 3.3) V × 0.45 A ≈ 0.8 W in a SOT-23-5 package, so thermal shutdown is likely on loud speech.

**Where the documents fall short**
- Power_Budget §4 and Hardware_Reference §13.1 claim "~37 % peak headroom" per driver. They count only the panel, the Teensy and "3.3 V logic 80/120 mA".
- Review 1 §5 already has "cap the DFPlayer volume". It does not cover the PAM8302A tone level (trim R10) or the converter budget.

**Proposed fix**
- Bench-measure the Annunciator's 5 V current with the master-alarm tone and a GPWS clip playing together at full backlight.
- Set the R10 trim and a DFPlayer volume cap so the total stays under about 1.0 A, and the AP2112K under about 0.25 A average.
- Do not start a DFPlayer clip and a tone at full level together.
- Add audio rows for the Annunciator to Power_Budget, and correct the headroom sentence in Hardware_Reference §13.1.

**Confidence:** medium. The topology was read from the netlist; the amplifier currents are recalled.

### P-2 · SHOULD-FIX (firmware, or docs) · The RST line has no consumer: nothing reboots the 7" drivers

**Evidence**
- In hardware, Teensy pin 2 drives RST through R15 (47 Ω) to CN2-25, CN3-19 and CN4-19, then hub slot pin 14 and 1910 P1/P2–P4 pin 14, ending at 1910 H1-3 = Teensy pin 1. The hardware is correct.
- In firmware:
  - `KCM_I2C_RST_PIN` (pin 1, `KCMk1_SystemConfig.h:133`) is referenced nowhere except its own `#define`. No display sketch configures or reads pin 1.
  - The master's `boardDisplayReset()` (`board.cpp:304`) is defined but never called. `boot.cpp:73` only drives pin 2 high.
- The documents say otherwise: Hardware_Reference §3.2, §9.3 and §12.3, I2C_Protocol_Specification §3.1 and Master_Firmware_Design §727 all state that a 10 ms low pulse reboots the four drivers.
- Review 1 §5's "INPUT_PULLUP on RST (pin 1)" assumes the input is used.

**Proposed fix:** choose one.
- Implement it. In each 7" sketch, set `pinMode(KCM_I2C_RST_PIN, INPUT_PULLUP)` and poll it; on a debounced low longer than about 5 ms, call `disconnectUSB(); executeReboot();`. Give the master a caller, such as a console command or boot recovery.
- Or change the documents to say RST is wired but unused, and that `I2C_REQ_MCU_RESET` is the reboot path.

**Confidence:** high (grep over `Software/`).

### P-3 · NOTE (follow-up half done) · The safe-line inputs are still plain INPUT

**Evidence**
- Review 1 §5 asked for pulls on "the master's INT and safe-line inputs".
- The INT lines now use INPUT_PULLDOWN (`boot.cpp:78`).
- Pins 31, 8, 35 and 34 are still `INPUT` (`boot.cpp:79-82`). With a 34-pin cable off, ABORT or STAGE floats, and `panel_safe.cpp` sends ABORT on any debounced rising edge.

**Proposed fix**
- Use `INPUT_PULLDOWN` on all four safe lines.
- The closed level stays above VIH: 100 kΩ in parallel with the hub's 20 kΩ R4 / 7" R9 gives 5 V × 16.7 / 26.7 ≈ 3.1 V.

**Confidence:** high.

### P-4 · DOC-ONLY · The I2C bus-side sink current is about 0.8 mA higher than item 1.3 says

**Evidence:** item 1.3 counts the Ctrl Module's 4.7 kΩ (R18) and the module 47 kΩ pull-ups only. It leaves out these internal pull-ups on SDA_BUS and SCL_BUS:
- **Teensy 4.1:** `Wire` sets the pads to `PKE|PUE|PUS(3)` (read, PJRC WireIMXRT.cpp), which is 22 kΩ on the i.MX RT (recalled). That applies to the master and all four 7" drivers (Wire2 pins 24/25): 5 × 0.15 mA = 0.75 mA.
- **XIAO RP2350:** `Wire1.begin(addr)` calls `gpio_pull_up` (read, arduino-pico Wire.cpp), about 50 kΩ (recalled): 0.07 mA.
- megaTinyCore does not enable pull-ups unless asked (recalled), and no module calls `usePullups()` (grep).

**Totals:**

| Case | Sink current |
|---|---|
| As planned (13 ATtiny modules, 5 displays) | 0.70 + 0.75 + 0.07 + 13 × 0.106 ≈ **2.9 mA** |
| Planned build with the 6 free slots filled (19 modules) | ≈ **3.5 mA** |
| Item 1.3's 22-module case | ≈ 3.5 mA (item 1.3 says 3.0) |

**Consequence:** low. Every device sinks this at well under 0.4 V, and VIL margins are about 1 V.

**Proposed fix**
- Correct the figures in item 1.3 and Hardware_Reference §8.1. Keep the bench VOL check.
- Optional, in firmware, after `begin()`: clear PUE on the 7" drivers' pins 24/25 and call `gpio_disable_pulls(6/7)` on the XIAO. This brings the planned case to about 2.1 mA. It also halves the passive rise current (see P-6), so only do it if the bench rise times are good.

**Confidence:** medium-high.

### P-5 · NOTE · The hub 7" drivers' 3V3 rail feeds slot pin 9 with no designed DC load (the same mechanism as item 1.8)

**Evidence**
- On 1910, the 3V3 net contains C2, C3, C12, P2/P3/P4 pin 9, P5-1 (DFPlayer), Q1 emitter, R5, R6 (10 kΩ to SDA/SCL_LOCAL) and R12 (10 kΩ to /RESET).
- Only the Annunciator gets a DFPlayer (KC-01-1020 item 5, qty 1). So the two hub drivers, Info Display 1 and the Resource Display, have no DC load on 3V3.
- They do take about 5 µA per module from the PCA9306 reference current, because the 200 kΩ VREF2 network feeds VREF1. In this build that is the Dual Encoder in Resource Display P4; with all slots filled it is up to 3 modules.

**Why it is bounded**
- In operation, R12 runs into Teensy pin 35, which the RA8876 driver holds as an output at 3.3 V (recalled). That holds 3V3 within about 15 µA × 10 kΩ = 0.15 V of the Teensy's own rail.
- With the Teensy in reset or the bootloader (during a USB upload), the Teensy pin clamps through R5, R6 and R12 bound it at about 3.6–3.7 V. The bus then rises at most to about 3.45 V.
- Not damaging.

**Proposed fix:** none needed for this order. If 1910 is revised, add the same 10 kΩ 0402 bleeder (C25744) from 3V3 to GND as Panel Hub R5, for parity.

**Confidence:** medium.

### P-6 · NOTE · I2C bus loading and ribbon crosstalk: rely on the LTC4311 and bench-check

**Evidence: conductor length.** SDA_BUS runs about 5.1 m of ribbon conductor, from the Preorder §3.1 cable list:
- 50-pin: 0.2 m.
- 34-pin: 4 × 0.3 m.
- 16-pin: 2 × 0.1 + 7 × 0.2 + 7 × 0.3 m.

**Capacitance estimate (recalled per-metre values)**
- Ribbon at about 60–100 pF/m: 300–500 pF.
- 13 modules × about 15 pF, plus 5 displays and the Ctrl Module: about 300 pF more.
- Total: about 600–800 pF, against the 400 pF Fast-mode limit.

**Rise time**
- With the 4.7 kΩ alone, t_r ≈ 0.85 × 4.7 k × 700 p ≈ 2.8 µs.
- Item 1.3 (47 kΩ) cut the module pull-ups' contribution to the rising edge from about 14 mA to 1.4 mA.
- The passive pull-up current before the LTC4311 boost is now about 2.9 mA in all: 0.7 mA (4.7 kΩ) + 0.8 mA (internal pull-ups) + 1.4 mA (modules). That is roughly 4 V/µs initial slew.

**Evidence: conductor adjacency** (verified in the netlists)
- SDA and SCL are adjacent on every ribbon: 50-pin pins 27/28, 34-pin pins 17/18, 16-pin pins 11/12. Each has GND on its outer side.
- SCL is also adjacent to RST (34-pin 19) and to INT (16-pin 13).
- The 7" drivers drive INT with fast push-pull edges.

**Proposed fix**
- No board change.
- Bench-check at the far end (B2 P8 Rotation and B1 P4 Dual Encoder). With a scope, check the SDA/SCL rise time (≤ 300 ns), and look for SDA glitches on SCL falling edges and SCL glitches on INT edges.
- The 100 kHz fallback is already queued (review 1 §5).

**Confidence:** medium. The adjacency is verified; the capacitance is estimated.

### P-7 · NOTE · Inrush at soft-latch turn-on

**Evidence: turn-on speed.** Q1's gate is pulled down by C10 (1 µF) directly from the switch, with no series resistor. C10 shares charge with C8 (100 nF), so the gate goes to about 1.1 V almost at once. C10 carries about 11 µC, far more than the IRF4905's Qg of about 180 nC (recalled), so Q1 turns on in microseconds.

**Evidence: capacitance behind Q1**
- 22 MPM3610 input capacitors of 10 µF 25 V X7R 0805, found by counting the netlists:
  - Ctrl Module C1;
  - two hubs;
  - four 7" drivers;
  - the 2" driver;
  - 13 ATtiny modules, the Throttle with two.
- That is 220 µF nominal, about 100–130 µF at 12 V bias (recalled).
- The new 22 µF outputs sit behind each MPM3610's soft start, so they add only about 70 mA each during start-up. The exception is the Throttle's 9 V rail: 22 µF + 100 µF (C13) at 8.8 V, about 0.6 A for about 1.5 ms. That is within the 1.2 A rating and F1's 1.5 A.

**Consequences**
- VIN (C6, 100 µF, ahead of Q1) shares charge with the downstream capacitors. It dips briefly, to roughly 5–6 V, until the supply lead recovers it in tens of µs.
- The latch still holds: Q2's gate follows VCC through C9.
- Energy in Q1 is a few mJ. Ring-back at the module inputs is blocked by each SS34 D1, and damped by F1 (MF-MSMF150, 24 V max).

**Proposed fix**
- None for ordering.
- Bench check: scope V_12 at a far module input (the B2 hub) and at DC1 at turn-on. Confirm the overshoot stays under about 18 V, the latch holds on the first press, and the supply does not hiccup.

**Confidence:** medium.

### P-8 · NOTE · On the Throttle, the programmer's 5 V back-feed also reaches the 9 V converter

**Evidence: path.** With D2 removed (item 1.10), H1-3 is on +5V, which is also U3's output (pin 9). The back-feed through U3 into its input reaches the +12V node. That node also feeds U1 (the 9 V MPM3610) at VIN (pin 16), and U1's EN pull-up R2 (100 kΩ) comes from the same node.

**Evidence: what that implies**
- The back-feed does stop at D1, which blocks it from the hub's V_IN. I confirmed this, and it also holds on the Joystick.
- Item 1.10 says the back-feed "only charges its input capacitor". On the Throttle it also powers U1's input and enable.
- Whether U1 starts at about 4.4 V depends on the MPM3610's VIN UVLO, which I could not read. If it does start, the L293D VCC2 sees about 4 V while the ATtiny pins float during UPDI.

**Proposed fix:** bench check once. Program an unpowered Throttle and watch the +9V rail (TP at C13) and the fader. If the fader moves, program it in a powered system with UPDI and GND only.

**Confidence:** the topology is high; the consequence is unverified.

### P-9 · DOC-ONLY · Hardware_Reference §8.1 and §8.4 have the EXT bus roles backwards

**Evidence**
- Hardware_Reference §8.1 says: "The expansion unit Teensy 4.1 operates as I2C master on this bus. The main controller Teensy 4.1 operates as I2C target."
- §8.4 says "Teensy 4.1 I2C target port".
- Expansion_Module_Spec D2 (v0.4 and later) and its §4 table say the reverse: the master is bus master on `Wire1` (pins 17/16), and the expansion is a target at 0x15.

**Proposed fix:** correct §8.1 and §8.4.

**Confidence:** high.

### P-10 · DOC-ONLY · The non-hub 7" drivers' slots P2–P4 are live but have no INT path

**Evidence**
- On 1910, P2/P3/P4 pin 13 = INT_1/2/3, which go only to CN1 pins 21–23.
- On the Annunciator (in Info Display 1 P2) and Info Display 2 (in Resource Display P2), CN1 is unplugged. Their six slots still carry 12 V, I2C, 3V3 and RST, but INT goes nowhere.
- A module plugged there is addressable but can never be learned.
- Hardware_Reference §4.2 and §4.4 list only the hub drivers' free slots.

**Proposed fix:** add to Hardware_Reference §4.2, §4.4 and §5.2: "slots P2–P4 of a driver that sits in another driver's slot are not usable (no INT)".

**Confidence:** high.

### P-11 · DOC-ONLY · Teensy VIN–VUSB pad, and direct PC connection

**Evidence**
- On all five Teensys, VIN is on the board's +5V: Ctrl Module H3-1, 1910 H2-1.
- Every hub port has VBUS not connected (USB1–USB6 pin 1, USBC2 A4B9 = N/C). So each Teensy's VUSB, and its USB VBUS sense, comes only through the VIN–VUSB pad.
- Cutting the pad, a common habit when powering from VIN, would leave VUSB unpowered. USB would likely stop working (recalled behaviour).
- The reverse also holds. An installed Teensy plugged straight into a PC ties the PC's VBUS to the board's 5 V rail, and with the controller off the PC would try to power that board's 5 V rail (a 7" panel alone is about 0.5 A).

**Proposed fix:** add an assembly note: "do not cut the VIN–VUSB pad; in the enclosure, program the Teensys through the hub only". Also qualify Hardware_Reference §7.3's "under any condition".

**Confidence:** medium.

### P-12 · DOC-ONLY · Power budget gaps: fans, Ctrl Module overhead, and the fully populated case

**Evidence**
- **Fans:** Power_Budget has no rows for the two 120 mm PWM fans. These are Antec Storm, 2000 RPM, on CN1 and the Extension's CN3, taking V_12 directly (KC-01-1000). They are about 0.2–0.3 A each at 100 % (recalled).
- **Ctrl Module overhead:** the budget takes 50 mA at 12 V. The board's 5 V load is about 150–250 mA: Teensy 4.1, 2 × CH334F, LEDs and the 3.3 V devices (recalled). That is about 70–120 mA at 12 V.
- **Fully populated case:**
  - The 22-position case that item 1.3 sizes for: 22 × 0.42 A (Button Module peak) + 2 hub drivers at 0.25 A + fans + the Ctrl Module.
  - Total ≈ 10.3 A, against the 10 A supply and the about-5 A barrel.

**Proposed fix**
- Add a fan row and correct the overhead.
- State that full population is an I2C sizing case, not a supported power configuration.
- The ≤ 5 A firmware warning is already queued.

**Confidence:** medium.

### P-13 · DOC-ONLY · Stale designators and pins in the developer documents

**Evidence**

| Document | Says | Netlist and BOM |
|---|---|---|
| Hardware_Reference §8.2 | INT divider is "R5 (10kΩ) / R6 (20kΩ)" for every ATtiny module | 1800/1810: R29/R30<br>1830: R9/R10<br>1840: R5/R10<br>1860: R6/R7<br>1870: R10/R11 |
| Hardware_Reference §8.2 and §13.1 | INT is on PA1, "e.g. KC-01-1842" | Throttle: PA5 (U4 pin 6)<br>7-Segment: PC0 (U3 pin 15)<br>Firmware `THR_PIN_INT PIN_PA5` and `K7SC_PIN_INT PIN_PC0` agree with the netlists |
| Hardware_Inventory §5.4 | Throttle PCA9306 pull-up is "R23" | R4 (R23 is the THRTL_DOWN pull-down) |
| Hardware_Inventory §5.6 | 7-Segment PCA9306 pull-up is "R19" | R3 (R19 is the 19.1 kΩ FB resistor) |
| Hardware_Inventory §5.8 | Dual Encoder PCA9306 pull-up is "R1, 200 kΩ, with C1" | R3 / C2 (R1 is the 47 kΩ SCL pull-up) |
| Preorder_Review 1.9 and 1.10 | Throttle UPDI pull-up is "R7" | R12 (R7 is now U3's FB resistor) |
| Preorder_Review 1.10 | Joystick UPDI pull-up is "R11" | R11 ✓ |

**Proposed fix:** update the designators.

**Confidence:** high.

---

## (b) Checked and found correct

### Board-to-board connections
Compared pin by pin by script, straight pin-1-to-pin-1.
- **Ctrl Module CN2 ↔ Extension CN1:** all 50 net names identical. V_12 on 39–50, 16 GND, RST 25 / GND 26, SDA/SCL_BUS 27/28, SDA/SCL_EXT 23/24, FAN_PWM 1.
- **Ctrl Module CN3 and Extension CN4 ↔ Panel Hub CN1:**
  - V_12 / V_IN on 1–8, GND on 9–16, 20 and 30–34 (14 pins);
  - SDA, SCL and RST on 17, 18 and 19;
  - pins 21–28 map to the hub's INT_1–8, and pin 29 to INT_SAFE.
- **Ctrl Module CN4 and Extension CN5 ↔ 1910 CN1:** 21–23 go to the driver's P2–P4 INT, 24 to the driver's own INT_BUS, 25–28 are N/C at both ends, 29 is the safe line.
- **Hub P1–P8 and 1910 P2–P4 ↔ every module's P1** (1800, 1810, 1830, 1840, 1860, 1870, 1900, 1910 P1):
  - V_IN on 1–4, GND on 5–8, 10 and 15;
  - V_3P3 on 9: N/C on 1900 and on 1910 P1;
  - SDA/SCL on 11/12, INT on 13;
  - RST on 14: N/C on the ATtiny modules and 1900;
  - 16 is N/C everywhere.
- No power or ground pin mismatch anywhere.
- The 50-pin is a shrouded box header (LX XDFH 简牛, 3 A per contact, read from the EasyEDA library). The 34- and 16-pin are box headers (read, parts.json), so a ribbon cannot be inserted reversed.
- **Extension CN2 (expansion terminal):** 1–2 V_12, 3–4 GND, 5 EXT_INT_2, 6 EXT_INT_1, 7 RST, 8 SCL_EXT, 9 SDA_EXT, 10 N/C. This matches Hardware_Reference §10.4 and Hardware_Inventory §4.

### Master pin map
Ctrl Module H2/H3 netlist = Hardware_Reference §8.5 = `config.h`, for every line:
- INT_1–8: pins 9, 10, 25–30;
- INT_9–12: pins 4–7;
- B_INT_1–12: pins 23, 22, 21, 20, 15, 14, 41, 40, 39, 38, 37, 36;
- safe lines: 31, 8, 35, 34;
- RST: pin 2 through R15;
- SDA/SCL: 18/19; EXT: 17/16; EXT_INT_1: 33 (through R17, R16 pull-up); EXT_INT_2: 32 (direct);
- pins 0, 1, 3, 11, 12, 13 and 24 are N/C;
- the Teensy's 3.3 V pins are N/C.

### Display pin maps
- **1910 Teensy (H1/H2)** matches `KCMk1_SystemConfig.h` on every pin:
  - DB0–DB15, /CS 34, RS 33, /RESET 35, /WR 36, /RD 37, WAIT 32, INT 31, BL 9;
  - touch on 3/4/5/6;
  - DFPlayer on Serial2 7/8, BUSY on 11;
  - TONE 29, TONE_EN 30;
  - Wire2 on 24/25, INT_BUS on 0, RST on 1.
- **1900 XIAO** matches `KCMk1_SysInfo/AAA_Config.ino`:
  - D0 BL, D1 CS, D2 DC, D3 RST;
  - D4/D5 = GPIO6/7 = I2C1 (`Wire1`);
  - D6 INT, D7 SD_CS, D8–D10 SPI;
  - the XIAO's 3V3 pin is N/C;
  - the XIAO's 5V pin comes through D2 SS14 (anode on the board's 5V), so XIAO USB VBUS cannot feed the board.

### ATtiny816 pin maps
Netlist vs firmware, on the VQFN-20 pinout (UPDI on pin 19, SDA PB1 on 13, SCL PB0 on 14, VDD on 4):
- **Button / Wide (KBC):** NEO PA4, SR_DATA PA5, CLK_EN PA6, LOAD PA7, CLK PB5, INT PA1.
- **Joystick (KJC):** axes PA5/6/7, BTN_JOY PB5, BTN01 PC2, BTN02 PB3, NEO PC1, INT PA1.
- **7-Segment (K7SC):** LOAD PA5, DATA PA6, CLK PA7, ENC PB4/PB5, BTN_EN PB3, BTN01–03 PA1/PC2/PC1, NEO PC3, INT PC0.
- **Dual Encoder:** ENC1 PC3/PC2/PC1, ENC2 PA7/PB5/PB4, INT PA1.
- **Throttle:** WIPER PA2, TOUCH PA3, INT PA5, MTR_REV PA6, MTR_FWD PA7, THRTL_100 PB4, UP PB3, SPEED PC0, DOWN PC1, 00 PC2, LED_ENA PC3.

All of these match.

### I2C addresses
- The module firmware addresses (0x20–0x26, 0x28–0x2D), the display addresses (0x10–0x14), and INA228 0x40 (A0 = A1 = GND) and EMC2101 0x4C all agree with Hardware_Reference §8.3 and I2C_Protocol_Specification §5. There are no conflicts.
- The touch controller at 0x38 is on the local software I2C bus only.

### Power tree
**Ctrl Module and soft latch**
- DC1 (VIN, GND) → Q1 IRF4905S: gate pin 1, source pin 3 on VIN, drain tab on VCC.
- Q2 2N7002; R12 150 kΩ / C9 10 µF hold, which gives 2.7–5 s for VGS(th) of 2.5–1.0 V. The gate is held at most at about −12 V, within ±20 V.
- R4 15 mΩ shunt from VCC to V_12. INA228: IN+ and VBUS on VCC, IN− on V_12.
- The firmware's SHUNT_CAL 3750 and LSB of 10 A / 2^19 fit ADCRANGE = 0 (±163.84 mV, so 10.9 A full scale).
- F1 is between VCC and H1-2. The LEDs and TP1 are as Hardware_Reference §6.5 says.

**MPM3610 converters (all 11)**
- EN (pin 17) has its own 100 kΩ to IN on every converter: Ctrl Module R2, hub R3, Button/Wide/Joystick R3$CBB15, 7-Segment R20, Dual Encoder R19, Throttle R2 and R8, 2" R3, 7" R3.
- Each has 10 µF CL21B106KAYQNNE in and 22 µF CL21A226MAQNNNE out.
- FB is 100 kΩ / 19.1 kΩ, which gives 4.99 V. On the Throttle, U1 is 100 kΩ / 10 kΩ, which gives 8.8 V, with C13 (100 µF 16 V) on +9V.

**Module and driver inputs**
- Every module and display driver: V_IN → D1 SS34 (anode on V_IN, so it blocks reverse current) → F1 MF-MSMF150 (1.5 A hold, 24 V) → MPM3610 IN.
- The Panel Hub and Ctrl Module have no diode or fuse, as Hardware_Reference §6.1 says.

**Current per path (planned peaks)**
- A2 CN3: about 2.8 A, over 8 conductors (0.35 A each).
- Extension, over 12 conductors of the 50-pin: about 2.5 A (0.2 A each).
- Throttle slot: worst about 1.15 A, over 4 conductors.
- Even with every slot filled (A2 hub 3.4 A, B side 5.3 A) each conductor stays at or under about 0.45 A. That is under the ~1 A IDC/ribbon contact and the 3 A header rating.
- The Panel Hub draws little on its own 5 V.
- Planned 5 V peaks against the 1.2 A MPM3610 rating:
  - Button 0.88 A;
  - Wide 0.89 A;
  - 7" panel and Teensy 0.64 A, apart from the Annunciator (P-1);
  - Throttle 9 V within the L293DD's 2 × 0.6 A with its channels paralleled.

**Panel Hub 3.3 V and safe line**
- AP2112K U2 runs from +5V, with C5 1 µF + C4 100 nF on the output, and R5 10 kΩ bleeder on V_3P3 (0.33 mA) as item 1.8 asks.
- U4 terminal: pin 1 +5V, pins 2/3/5 V_EN, pin 4 GND, pin 6 → R6 10 kΩ → INT_SAFE with R4 20 kΩ to GND. The 7" driver's U3 is the same, with R7 and R9.

**Items 1.4–1.6, 1.10 and 1.11**
- Verified in the netlists and BOMs: Q1 C2620, Q2 C8545, R12 C22807, DC1 C2997519, F1 C269108.
- D2 is gone on the Joystick and Throttle. H1-3, the UPDI pull-up (Joystick R11, Throttle R12) and the ATtiny VDD are on +5V.

### Back-feeding
- No 5 V reaches a Teensy or XIAO pin:
  - ATtiny INT through 10 k/20 k: about 3.1–3.3 V. The Joystick and Throttle at full 5 V VDD give 3.33 V, or 3.12 V with the master's 100 k pull-down.
  - Safe lines: 3.33 V maximum.
  - DFPlayer at 3.3 V.
  - Fan tach pulled to 3.3 V, into the EMC2101.
  - All Teensy and XIAO 3.3 V pins are N/C.
- USB VBUS is N/C on USBC1 (A4B9), USB1–USB6 (pin 1) and USBC2, so no Teensy back-feeds the PC through the hub.
- PCA9306 behaviour:
  - With the module unpowered, EN = VREF2 = 0 and the device is isolated.
  - With the hub's 3.3 V absent, VREF2 is clamped at about Vth and the bus side stays near 0 V.
- Programming an installed module with the system off:
  - The only path toward the unpowered master is INT, about 0.4 mA through 6.7 kΩ Thevenin into the Teensy pin clamp, once module firmware runs.
  - SDA/SCL are blocked by the PCA9306.
  - V_3P3 receives about 5 µA (0.05 V on the 10 kΩ bleeder).
  - D1 blocks V_IN.
- The 16-pin connector carries no +5V, so the programmer's supply cannot reach the hub's 5 V.

### I2C hardware
- **Ctrl Module:** R18/R19 4.7 kΩ to V_3P3; LTC4311 U6 on SDA/SCL_BUS (VCC V_3P3, EN through R22 10 kΩ); U7 the same on EXT (R20/R21, R23).
- **Every ATtiny module:** PCA9306 pinout (1 GND, 2 VREF1 = slot V_3P3, 3 SCL1, 4 SDA1, 5 SDA2, 6 SCL2, 7–8 VREF2 = EN), 200 kΩ to +5V, 100 pF, 47 kΩ on SDA_MOD and SCL_MOD to +5V.
- **7" drivers and XIAO:** direct to the bus at 3.3 V. FT5316 pull-ups R5/R6 are on the local bus only.

### INT and safe-line map
- 1910 CN1 21–23 → P2–P4 and 24 → own INT, consistent with Hardware_Reference §11.4 and Hardware_Inventory §3.
- The firmware's INPUT_PULLDOWN on the INT lines still reads a driven high at about 3.1 V.
