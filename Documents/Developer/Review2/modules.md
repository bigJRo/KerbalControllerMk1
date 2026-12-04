# Pre-order review 2: ATtiny816 I²C modules (board level)

Boards: KC-01-1800 Button (Rev C), 1810 Wide Button (Rev C), 1830 Joystick (Rev E), 1840 7-Segment (Rev C),
1860 Dual Encoder (Rev C), 1870 Throttle (Rev D). Sources: the 2026-11-28 exports in
`Documents/Drawings/source/KC-01-18x0/` (IPC-D-356A netlists with the `UTn` sub-sheet aliases resolved, BOM,
pick-and-place, Gerbers, schematic PDFs, `.epro2` projects), the module firmware in `Software/Modules/`,
and the developer docs. Items already in `Preorder_Review.md` are not raised again.

Working files (scripts, per-board net dumps): `review2/mod/`
(`18x0.nets` = net → pin lists; `scripts/net.py`, `tracks.py`, `rawpour2.py`; plane and pour checks use review 1's `plane2.py` / `rawpour.py`).

Datasheet values marked **(read)** come from web search results quoting the datasheet in this session.
Values marked **(recalled)** are from memory. The vendor PDF hosts were blocked from this session: monolithicpower.com, digikey, lcsc, mouser and adafruit's CDN.

---

## (a) Findings

### M-1 Throttle (1870): motor-direction LEDs LED1 and LED2 are wired in the same direction, not anti-parallel
- **Severity:** SHOULD-FIX before ordering. Cheap fix; the indicator is wrong, not damaging.
- **Evidence:**
  - Netlist `IPC-D-356A_KC-01-1872_..._2026-11-28.356a`:
    - LED1 (KT-0603R, red): pad 1 on `$2N8878`, which goes through R21 to MTR_B. Pad 2 is on MTR_A.
    - LED2 (LTST-C190KGKT, green): pad 1 on MTR_B. Pad 2 on `$2N8879`, which goes through R20 to MTR_A.
    - Both LEDs therefore have pad 1 on the MTR_B side.
  - Both parts use the same footprint, LED0603-RD (uuid 00c6f6d8…). In that footprint pad 1 is the cathode: the silkscreen triangle points to pad 1, the outline is chamfered on that side, and the pin-1 dot is at pad 1 (from the `.epro2`).
  - Result: both LEDs light when MTR_A > MTR_B (forward). Neither lights in reverse.
  - In reverse, both LEDs see the full motor voltage in reverse, about 6 V (8.8 V less the L293D drops, typical figures recalled). Their 5 V reverse-voltage rating is recalled. The 10 kΩ resistors limit the current, so this is out of rating rather than destructive.
- **Cause:**
  - The project-local symbol `LED_R.1` used for LED1 has pin 1 = A and pin 2 = C. The KT-0603R's own LCSC symbol in the same project has 1 = K and 2 = A.
  - `LED_G.1` (LED2) has 1 = C, which matches its part.
  - The schematic (`SCH_KC-01-1871`, page 6) therefore draws them anti-parallel, but the copper is not.
- **Pre-existing:** Rev C had the same pad nets (`git show 92ed902`, 2026-11-25 netlist, then LED1 / R16), so the Rev D changes did not cause this.
- **Fix:**
  1. Correct `LED_R.1` to pin 1 = C (cathode) and pin 2 = A.
  2. Update the PCB from the schematic and rotate LED1 180° in place, so the existing traces still land on the right pads. Resulting LED1 nets: pad 1 on MTR_A, pad 2 on `$2N8878`.
  3. Re-run DRC and the netlist compare.
  4. In the JLCPCB placement preview, check that LED1's cathode mark is on the MTR_A side and LED2's on the MTR_B side.
- **Docs to correct:** the PLACE drawing note says "LED1 (red) and LED2 (green) are anti-parallel across the motor; fit them to the silkscreen polarity marks" (`KC-01-1870.json`, line 409). The README "Board V2.1" bullet says the same.
- **Cross-check for the other reviewer:** among the projects checked, only the Throttle places `LED_R.1` / `LED_G.1`. The symbols exist unplaced in the libraries of 1700, 1710, 1730, 1800, 1810, 1830, 1840, 1850, 1910 and 2700.
- **Confidence:** high.

### M-2 Throttle (1870): the L293DD enable and inputs have no pull-down, so the bridge is undefined while the ATtiny is in reset or being programmed
- **Severity:** NOTE (optional board change).
- **Evidence (netlist):**
  - SPEED (U9 pins 1 and 11, EN1 / EN2), MTR_FWD (U9 pins 2 and 12) and MTR_REV (U9 pins 9 and 19) go only to ATtiny PC0, PA7 and PA6. There is no resistor to GND.
  - ATtiny pins are tri-stated through reset, the start-up time, and the whole of a UPDI upload. README Rev D allows programming a powered module ("connect only UPDI and GND"), so +9V is up during that time.
- **Datasheet (read, ST L293D / L293DD):**
  - The enable low-level current is −30 µA typical, −100 µA maximum, at 1.5 V.
  - The input low-level current is −10 µA.
  - Both currents flow out of the pin, so open pins drift high.
  - If all inputs float high, both outputs are high and the motor is braked (the likely case). If the inputs settle differently, the motor is driven.
- **Fix (optional):** 10 kΩ 0402 (C25744) from SPEED to GND. With 100 µA out of the enable pin, the pin sits at 1.0 V or less, below the 1.5 V low threshold. The bridge is then off whenever the ATtiny is not driving it.
- **Confidence:** medium. The datasheet current direction is from a search excerpt; the netlist fact is certain.

### M-3 Throttle (1870): with only a programmer connected, the +12 V node is back-fed and both MPM3610s can start, so the 9 V rail does not stay off
- **Severity:** NOTE (bench check).
- **Evidence:**
  - With D2 removed (1.10), H1-3 is +5V, which is U3's OUT pin 9.
  - Inside the module, current can flow from OUT through the integrated inductor and the high-side MOSFET body diode to IN. This is standard synchronous-buck behaviour (recalled).
  - That puts about 4.3–4.5 V on +12V: U3 IN, U1 IN pin 16, and both EN pull-ups R8 / R2 (100 kΩ from +12V). D1 blocks only toward the slot.
  - MPM3610 VIN UVLO rising threshold is 3.65 / 3.9 / 4.15 V (min / typ / max), with 650 mV hysteresis (read).
  - So U1, the 9 V converter, is likely enabled at about 4.3 V input. It runs at maximum duty, and +9V follows at about 4 V. The programmer then charges C2 22 µF + C13 100 µF and supplies the L293D's Vs.
  - README Rev D and `Preorder_Review` 1.10 say "the motor rail (9 V) stays off". That statement is probably not true.
  - Same mechanism on the Joystick (1830). There it is harmless: it is the only converter and has no motor.
- **Fix:**
  1. Bench check: on an unpowered Throttle with only the SerialUPDI adapter (VCC, UPDI, GND), measure +12V and +9V.
  2. If +9V comes up, program the Throttle only when it is powered from its slot (UPDI and GND only), and say so in the README.
  3. M-2's pull-down would keep the bridge off either way.
- **Confidence:** medium. The UVLO figures were read; the back-feed path is recalled.

### M-4 Stale designators and statements in the module docs after the Rev C–E renumbering
- **Severity:** DOC-ONLY.
- **Evidence (each checked against the current BOM and netlist):**
  - `Hardware_Inventory.md`:
    - §5.4 Throttle: "VREF2/EN pull-up (R23) with C2 (100 pF)". Now R4 and C3.
    - §5.6 7-Segment: "R19 with C2". Now R3 (200 kΩ) and C2; R19 is now the 19.1 kΩ feedback resistor.
    - §5.8 Dual Encoder: "R1, 200 kΩ, with C1 (100 pF)". Now R3 and C2; R1 is now the 47 kΩ SCL pull-up.
  - `KC-01-1870/README.md`, "Board V2.1":
    - "R23 (200 kΩ) … C2": now R4 and C3.
    - "U12 (MPM3610, R21 / R22 set 8.8 V)": now U1, R1 / R3.
    - "LED1 … LED2 … R16, R15": now R21 / R20. "anti-parallel" is wrong (M-1).
    - "VR1 is in the EasyEDA BOM": no longer true; Rev D removed it.
  - `KC-01-1840/README.md` "Board V2.1": R19 should read R3.
  - `KC-01-1860/README.md` "Board V2.1": "R1 (200 kΩ), with C1" should read R3 and C2.
  - `KC-01-1800`, `1810` and `1830` READMEs, "Board V2.1": `R3$CBB15` / `C2$CBB15` should read `$CBB14`. The Rev C / E sections do explain the renames.
- **Fix:** update the text. No board impact.
- **Confidence:** high.

### M-5 Hardware Reference §5.4: Button Module CN1 pin order is swapped (also wrong in a document that `Preorder_Review` 3.2.6 does not list)
- **Severity:** DOC-ONLY.
- **Evidence:**
  - Netlist 1802: CN1-1 is BUTTON14 (square pad), CN1-2 is BUTTON15, CN1-3/4 are +5V.
  - `Hardware_Reference.md` §5.4 Button row says "B14, B15 on terminal CN1 (1 B15, 2 B14, 3–4 +5 V)".
  - 3.2.6 lists only Hardware_Inventory §5.2 and manual Table 22-6.
  - CN2 (1–2 +5V, 3 B12, 4 B13) and the Wide Button U16 / U17 rows are correct.
- **Fix:** add Hardware_Reference §5.4 to 3.2.6, with CN1 as "1 B14, 2 B15, 3–4 +5 V".
- **Confidence:** high.

### M-6 Module firmware READMEs still offer jtag2updi
- **Severity:** DOC-ONLY.
- **Evidence:**
  - "Programmer | jtag2updi or SerialUPDI" appears in 14 files under `Software/Modules`: the Action, UI, Time, Stability, Auxiliary, Function, Vehicle Control, Rotation, Translation, Throttle and Dual Encoder READMEs; the KerbalJoystickCore and Kerbal7SegmentCore READMEs; and `0_Test Set/Construction Tests/README.md`.
  - `Preorder_Review` 1.9 keeps the 10 kΩ UPDI pull-up (Button / Wide R31, Joystick R11, 7-Seg R12, Dual R17, Throttle R12) on condition of SerialUPDI. jtag2updi's 4.7 kΩ series resistor gives about 1.6 V low, above the input-low limit.
- **Fix:** list SerialUPDI only, with a pointer to 1.9.
- **Confidence:** high.

### M-7 Hardware Reference §8.2 / §13.1: the ATtiny module INT and pull-up text does not match the boards
- **Severity:** DOC-ONLY.
- **Evidence:**
  - §8.2 and §13.1 say the INT output is PA1 through "R5 (10 kΩ) … R6 (20 kΩ)", citing KC-01-1802 / 1842. The boards have:

    | Board | INT pin | Series / to GND |
    |---|---|---|
    | Button / Wide | PA1 | R29 / R30 |
    | Joystick | PA1 | R9 / R10 |
    | 7-Segment | **PC0** | R5 / R10 |
    | Dual Encoder | PA1 | R6 / R7 |
    | Throttle | **PA5** | R10 / R11 |

    The firmware agrees with each board.
  - On the boards that keep the BAT54C (Button, Wide, 7-Segment, Dual Encoder), VDD is about 4.7 V. Their idle INT_BUS is therefore about 3.1 V, not the 3.33 V in the §8.2 table.
  - §13.1 says "The module must not include its own I2C pull-up resistors". Every module has the 47 kΩ pull-ups on the PCA9306 5 V side (1.3), as §8.1 already says.
- **Fix:** make the text generic (the INT pin and divider per board, as in the table above) and reword the pull-up rule to "no pull-ups on the 3.3 V bus side".
- **Confidence:** high.

### M-8 Module_UI_Reference still describes the V2.0 Dual Encoder
- **Severity:** DOC-ONLY.
- **Evidence:**
  - Line 306: "Dual Encoder (1861) + 2 × Encoder (1851)".
  - Line 309: "The Dual Encoder's own safe-switch terminal cannot reach the master".
  - Line 950: "+ 2 × Encoder 1851 / 1852".
  - Line 964: "The Dual Encoder's safe-switch terminal goes to slot pin 16…".
  - The V2.1 netlist has both PEC11Rs on the board (SW1, SW2) and no terminal; P1-16 is N/C.
- **Fix:** match Hardware_Reference §5.4. This is the same theme as 3.2.5, which covers only the manual.
- **Confidence:** high.

### M-9 Joystick PWB drawing note copied from the Button Module
- **Severity:** DOC-ONLY.
- **Evidence:** `KC-01-1830.json` line 287, top-layer note: "Switch side: only the twelve PB26 switches mount here." The Joystick has two (SW1, SW2; pick-and-place top side = SW1, SW2 only).
- **Fix:** "the two PB26 switches".
- **Confidence:** high.

---

## (b) Checked and found correct

### Common to all six (netlist-level)
- **ATtiny816-MNR (VQFN-20) pins:** 3 and 21 (EP) are GND, 4 is VDD, 13 PB1 SDA_MOD, 14 PB0 SCL_MOD, 19 PA0 UPDI only. ATtiny decoupling is 1 µF + 100 nF within about 3–5 mm.
- **PCA9306 (DCT):** 1 GND, 2 VREF1 = V_3P3 (100 nF), 3/4 SCL/SDA_BUS to P1-12/11, 5/6 SDA/SCL_MOD. 7 and 8 joined, with 200 kΩ to +5V and 100 pF. I²C pull-ups are 47 kΩ (C25792) to +5V on the module side: Button / Wide / Joystick R1/R2$CBB14, 7-Segment R1/R2, Dual Encoder R1/R2, Throttle R5/R6.
- **Slot P1:** pins 1–4 V_IN, 5–8, 10 and 15 GND, 9 V_3P3, 11/12 bus, 13 INT_BUS, 14 and 16 N/C.
- **INT divider:** 10 kΩ / 20 kΩ on every board.
- **UPDI header H1:** 1 UPDI, 2 GND, 3 V_PROG (+5V on Joystick / Throttle), with a 10 kΩ UPDI pull-up.
- **Input path:** V_IN → D1 SS34 → F1 MF-MSMF150/24X → MPM3610 IN.
  - D1: symbol pin 1 = K; V_IN is on pin 2 (anode).
  - MPM3610 EN (17): 100 kΩ from IN on every converter (Button / Wide / Joystick R3$CBB15, 7-Segment R20, Dual Encoder R19, Throttle R8 and R2).
  - Capacitors: input 10 µF C3039694, output 22 µF C45783.
  - FB divider: 100 kΩ / 19.1 kΩ gives 4.99 V (0.8 V reference, recalled). The Throttle's 9 V converter uses 100 kΩ / 10 kΩ for 8.8 V.
  - MPM3610 pins 2 VCC, 4 SW, 11 BST, 15, 18 AAM and 10 are left open. Search excerpts (read) say: AAM open = forced CCM; VCC has an integrated capacitor and floats; BST capacitor internal. These are the same on every board.
- **BAT54C D2:** pins A1 = +5V, A2 = V_PROG, K = VDD. Still fitted on Button, Wide, 7-Segment and Dual Encoder. Removed on Joystick and Throttle, where VDD = +5V = pot supply = ADC reference (1.10 applied correctly; V_PROG no longer exists there).
- **Planes:** inner planes are IN1 = +5V and IN2 = GND on all six. Every other-net plated hole is at least 0.41 mm from plane copper (`plane2.py`).
- **Outer pours:** every outer-layer pour region carries a single net (`rawpour.py`).
- **BOM:** values match the manufacturer part codes and footprints on all six. No 16 V 0402 capacitor sits on a 12 V net: C1525 is used only on +5V and V_3P3; 12 V nets use 25 V or 50 V parts. VR1 (Throttle) and the PB26 / Choc switches are out of the BOM, as the drawings say.

### Button (1800) and Wide Button (1810)
- **Firmware match:** the netlist matches `KBC_Config.h`: NEOPIX PA4, SR DATA PA5, CLK_EN PA6, LOAD PA7, CLK PB5, INT PA1.
- **74HC165 (TSSOP-16):** 1 SH/LD, 2 CLK, 15 CLK INH, 9 QH, 10 SER, 16 VCC, 8 GND.
  - Button: U16 (B0–7, A = B0, H = B7) → U17 (B8–15). U17 SER is on GND.
  - Wide: U18 → U19 (A–D = B8–11, E–H on GND, /QH pin 7 open) → U20 (B16–23). U20 SER is on GND.
  - The chain order and A–H mapping match the 16- and 24-input `KBC_SR_BUTTON_MAP`.
- **Shift-register decoupling:** 10 µF 0402 at about 3.5 mm from each register.
- **WS2811 chain (12):**
  - Pinout: 1/2/3 OUTR/G/B, 4 GND, 5 DOUT, 6 DIN, 7 SET, 8 VDD.
  - Each VDD through 100 Ω with 100 nF; DIN through 330 Ω from PA4.
  - SET is open, which selects high speed / 800 kbps (read, Worldsemi WS2811 SET pin). That matches tinyNeoPixel at 800 kHz, NEO_RGB.
  - PB26 LED: pins 1 and 5 on +5V; 4 / 7 / 6 go to OUTR / OUTG / OUTB.
  - The PB26 is listed as SPDT (read, vendor listings). The wiring (1 C, 2 NO with 10 kΩ pull-down, 3 NC open, 5 LED anode) is consistent with that; the owner's sample check remains in §4.
- **LED current:** 18.5 mA per channel (recalled), 666 mA at full white for 12 buttons. That is within the 1.2 A MPM3610 and F1.
- **Terminals:** CN2 (1–2 +5V, 3 B12, 4 B13) and Wide U16 / U17 match Hardware_Reference §4.6 / §5.4; RN1 / RN2 provide 10 kΩ pull-downs. CN1 is the exception (M-5).

### Joystick (1830)
- **Firmware match:** the netlist matches `KJC_Config.h`: AXIS1–3 on PA5 / PA6 / PA7 (AIN5–7), BTN_JOY PB5 (R13 pull-down), BTN01 PC2 (R6), BTN02 PB3 (R8), NEOPIX PC1 (330 Ω), INT PA1.
- **Stick terminal U6:** 6 +5V, 5–3 axes, 2 button, 1 GND, as Hardware_Reference §5.4 says.
- **ADC:** default VDD reference = +5V = pot supply, so the readings are ratiometric.
- **WS2811 U3 → U4:** SET open; VDD through 100 Ω + 100 nF; U4 DOUT open.
- **NeoPixel port:** the NeoPixel is on Port C. tinyNeoPixel in megaTinyCore 2.x accepts any port (recalled). The Rotation / Translation READMEs already say Port C.

### 7-Segment (1840)
- **Firmware match:** the netlist matches `K7SC_Config.h`: CLK PA7, DATA PA6, LOAD PA5, BTN01 PA1, BTN02 PC2, BTN03 PC1, BTN_EN PB3, NEOPIX PC3, ENC A / B PB4 / PB5, INT PC0.
- **MAX7219 (SOIC-24):**
  - Pinout: 1 DIN, 12 LOAD, 13 CLK, 19 V+, 4 / 9 GND, 18 ISET.
  - Digits and segments match the standard 12-pin common-cathode 4-digit pinout: A11, B7, C4, D2, E1, F10, G5, DP3; digits 12 / 9 / 8 / 6.
  - Decoupling: C9 100 nF at 3.5 mm and C10 10 µF 0805 25 V at 5.3 mm from pin 19 (1.12 applied).
  - RSET R13 = 9.53 kΩ, the datasheet minimum for 40 mA per segment (recalled).
  - Firmware: scan limit 3 (4 digits), so the per-digit current rule for three or fewer digits does not apply; default intensity 8/15.
  - Peak 40 mA per segment at 1/4 duty. The FJ4401AG's pulsed rating was not checked (no datasheet reachable).
- **SK6812MINI-EA ×3:** 1 VDD, 2 DOUT, 3 GND, 4 DIN; each has a 100 nF at about 4.5 mm; NEO_GRB in firmware. The DRC report lists only the 12 accepted pad-to-cutout entries.
- **Encoder SW1:** C (pin 2) on GND; A / B have 10 kΩ pull-ups and 10 kΩ series resistors. The 10 nF sits on the encoder side of the series resistor, so it filters only the opening edge. Bourns places it on the MCU side (recalled). The firmware counts the rising (opening) edge, so the filter acts on the edge that is counted. No change needed.
- **Push button:** pin 4 on +5V, pin 5 to BUTTON_EN with a 10 kΩ pull-down.
- **Choc keys:** 10 kΩ pull-downs.

### Dual Encoder (1860)
- **Firmware match:** the netlist matches `Config.h`: ENC1 A / B / SW on PC3 / PC2 / PC1, ENC2 on PA7 / PB5 / PB4, INT PA1. The ISRs use the PORTC / PORTA vectors to match.
- **Encoders:** same RC network and 10 kΩ push pull-downs as on the 7-Segment. Mounting lugs open. No LEDs, no terminal.

### Throttle (1870)
- **Firmware match:** the netlist matches `Config.h` and the construction test: MTR_FWD PA7, MTR_REV PA6, SPEED PC0 (TCD0 PWM, recalled), THRTL_100 PB4, UP PB3, DOWN PC1, 00 PC2, LED_ENA PC3, TOUCH_IND PA3, WIPER PA2 (AIN2), INT PA5. THRTL_ENA goes to PB5 with a pull-down and is not read by the firmware.
- **L293DD (SO-20):**
  - Pinout: 1 / 11 EN on SPEED; 2 / 12 IN1 / IN3 on FWD; 9 / 19 IN2 / IN4 on REV; 3 / 13 on MTR_A; 8 / 18 on MTR_B. The two halves are paralleled correctly.
  - Supplies: pin 10 Vs = +9V (C14 100 nF + C13 100 µF 16 V); pin 20 VSS = +5V (C12 100 nF).
  - GND pins 4–7 and 14–17 sit on a 214 mm² bottom GND pour, plus the plane through vias.
  - Internal clamp diodes are present (L293D "D" version).
  - C13's + pad (pad 1, chamfered side, "+" silk) is on +9V.
  - Motor traces are 0.508 mm on outer copper, about 1 A or more for a 10 °C rise.
  - Stall time is a firmware item already in §5. THR_PUSH_MAX_MS is 500 ms in hold mode.
- **AT42QT1010 (SOT-23-6):**
  - Pinout: 1 OUT → PA3 (active high; firmware reads HIGH = touched); 2 GND; 5 VDD +5V (C11 100 nF).
  - SYNC/MODE pin 6 on VDD; Cs = C9 22 nF X7R between SNSK and SNS.
  - The electrode (VR1-T) connects to SNSK through Rs = R15 10 kΩ. Per the datasheet (read), the electrode goes only to SNSK, through Rs.
  - C10 10 pF to GND on the electrode is acceptable (Cx 5–20 pF typical, Cs much larger than Cx).
- **Lamp drivers Q1–Q5 (2N3904S-RTK, KEC, C18536):** pinout E-B-C as closed in review 1. Base resistors are 10 kΩ from LED_ENA, about 0.43 mA each (2.2 mA total from PC3).
- **Panel terminals U5 / U7 / U8 / U10 / U11:** 1 +5V, 2 input with 10 kΩ pull-down, 3 +5V, 4 collector. This matches Hardware_Reference §5.4.
- **Fader VR1:** 1 GND, 3 +5V, 2 WIPER, A / B motor, T touch. VR1 is out of the BOM (1.7) and still in the pick-and-place as THT "No", which is fine.

### Not re-checked here
- MPM3610 SW / OUT pin assignment against the full datasheet (vendor PDF not reachable; unchanged since review 1).
- FJ4401AG segment ratings.
- The PB26-13M switch contact numbering (owner check §4).
- Encoder A / B and motor / wiper direction. These are firmware-correctable; confirm on the bench.
