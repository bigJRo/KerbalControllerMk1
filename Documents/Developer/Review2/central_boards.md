# Pre-order review 2: central boards (board-level)

Scope: KC-01-1700 Control Module (Rev D, export 2026-11-28), KC-01-1710 Control Module Extension (Rev A, 2026-11-23),
KC-01-1730 Panel Hub (Rev B, 2026-11-28), KC-01-1900 2in TFT Display Driver (Rev C, 2026-11-28),
KC-01-1910 7in TFT Display Driver (Rev C, 2026-11-28). Cross-board interconnect and the system power budget are
covered by the other reviewer; Preorder_Review.md items 1.1–1.14 were taken as known and are not re-raised.

Sources used: IPC-D-356A netlists (parsed per pin), BOM / pick-and-place CSVs, Gerber zips (rendered per layer),
EasyEDA .epru (symbol pin names, footprint pads and silkscreen, track widths, pours), schematic PDFs, the two
display datasheets in the repo, `KCMk1_SystemConfig.h`. Scripts and renders:
`review2/cbscripts/` and `.../review2/cb/`.

Datasheet access: vendor sites (monolithicpower.com, ti.com, microchip.com, analog.com, lcsc.com, rs-online) were
not reachable from this session (proxy 403 / DNS). Values marked **(read)** came from a file or a search snippet,
**(recalled)** from memory. The ER-TFT070A2-6-5633 and ER-TFTM020-2 datasheets in the repo were read.

---

## (a) Findings

### C-1 · KC-01-1700 · SHOULD-FIX · Soft-latch hold time will be shorter than the documented 3.6 s (C9 DC bias)

- Evidence: hold network R12 150 kΩ (C22807) from Q2 gate (`$1N41120`) to the D1 anode node, C9 from Q2 gate to VCC.
  C9 is CL21A106KAYNNNE (C15850), 10 µF 25 V **X5R 0805** (BOM). During a hold, the voltage across C9 rises from 0 V to
  about 10–10.5 V before Q2 drops out (12 V − 0.6 V diode − VGS(th)), so most of the timing happens with 6–10 V bias on
  the capacitor. A 10 µF 25 V X5R 0805 keeps only about 40–60 % of its capacitance at 10 V (recalled, Samsung DC-bias
  curves). Integrating the charge with a bias-dependent C (two curves: 60 % and 45 % left at 10 V):

  | 2N7002 VGS(th) | ideal 10 µF | 60 % at 10 V | 45 % at 10 V |
  |---|---|---|---|
  | 1.0 V | 5.0 s | 3.4 s | 2.8 s |
  | 1.6 V | 3.6 s | 2.6 s | 2.2 s |
  | 2.5 V | 2.7 s | 2.0 s | 1.8 s |

  The 3.6 s (2.7–5 s) in Preorder_Review 1.5, README Rev D and Hardware Reference §6.2 is the ideal-capacitor figure.
  Expect about 2.2–2.6 s typical, 1.8–3.4 s range. The latch still works; only the timing (and the documents) are off.
- Fix (choose before ordering, since JLCPCB fits R12): either accept and change the documents to "about 2–3 s", or
  restore the intended timing with R12 → 220 kΩ 0603 (UNI-ROYAL 0603WAF2203T5E, LCSC C22961; recalled, confirm in
  EasyEDA), same footprint: about 3.3–3.8 s typical, 2.6–5 s range on the same model. The bench check in 1.5 stays.
- Confidence: medium (circuit and values read; the DC-bias fraction is recalled).

### C-2 · KC-01-1700 · SHOULD-FIX · Pressing the button while on drives Q1 VGS to about −22 V and puts a multi-amp pulse through Q2

- Evidence (netlist): C10 1 µF (CL10A105KB8NNNC) sits between the button node `$1N57238` (H1-4, R5 10 kΩ to VIN, D1
  cathode) and Q1's gate `$1N41108`. C8 100 nF goes from gate to VIN, and Q2 (2N7002) drain goes from gate to GND. In the
  on state the gate is at 0 V and the button node at 12 V, so C10 holds 12 V. A press pulls the button node to GND
  through the switch. C10 cannot change voltage at once, so the gate is kicked toward −12 V. Charge sharing with C8 and
  Ciss gives about −10 to −11 V (C10 taken at its 12 V-bias value of about 0.5–0.6 µF): **VGS(Q1) ≈ −21 to −23 V**
  until Q2 pulls the gate back. That is past the IRF4905's ±20 V VGS rating (recalled; review 1 quotes ±20 V). Q2 is on
  (gate at VCC), so it discharges C10 in reverse through its channel. Peak current is about 12 V / RDS(on) (2N7002
  about 2–5 Ω at VGS 10 V, recalled), so roughly 2.5–6 A for 1–3 µs, against an IDM of about 0.8 A (recalled). The
  energy is small (½CV² ≈ 40–70 µJ), so failure is unlikely, but both parts are stressed beyond their ratings on every
  power-off press. The V2.0 board had the same topology; review 1 changed Q1, Q2 and R12 but not C8 and C10.
- Fix: put 1 kΩ 0603 in series with C10, between C10 and the button node (UNI-ROYAL 0603WAF1001T5E, LCSC C21190;
  recalled, JLCPCB basic). In the on state Q2 (a few ohms) then holds the gate within about 50 mV. In the off state C10
  still pulls the gate down by about 11 V, through 1 kΩ × 0.1 µF ≈ 0.1 ms, which is fast against R6·C10 ≈ 0.1 s.
  Alternative: a 12–15 V Zener from gate to VIN (cathode at VIN). If no change is made, scope Q1's gate at an off-press
  on the first board.
- Confidence: medium (topology and values read; magnitude depends on RDS(on) and lead inductance, which are recalled
  or estimated).

### C-3 · KC-01-1700 · SHOULD-FIX (verify before ordering) · DC1 footprint hole Ø1.2 mm, against Ø1.4 mm on the same terminal family elsewhere

- Evidence: DC1 (DORABO DB127S-5.08-2P-GN-S, C2997519) uses the library footprint `CONN-TH_DB127S-5.08-2P-GN`, with
  round holes 47.244 mil = **1.20 mm** finished and 2.0 mm pads (.epru; IPC D0472 = 1.199 mm). The 6-way of the same
  series (DB127S-5.08-6P-GN-S, C2997523) on the Panel Hub (U4) and the 7in driver (U3) uses
  `CONN-TH_6P-P5.08_DIBO_DB127S-5.08-6P-GN`, with **1.40 mm** holes. Both footprints come from the LCSC library but
  from different authors. 5.08 mm screw terminals of this kind usually have about 1.0 × 0.8 mm pins (recalled), a
  1.28 mm diagonal, which a 1.20 mm ±0.08 hole may not accept. JLCPCB fits DC1 (THT), so a misfit would stop
  assembly. DC1 is new in Rev D; no board has been built with it.
- Fix: check the pin section and recommended hole in the DORABO drawing for C2997519 (lcsc.com was not reachable
  here). If the pin is about 1.0 × 0.8 mm, set DC1's holes to Ø1.4 mm (as on the 6P footprint) and keep the 2.0 mm
  pads, or larger for current. JLCPCB's DFM check of the THT part may also flag it.
- Confidence: medium on the inconsistency (read); low–medium that 1.2 mm is actually too small (pin size recalled).

### C-4 · KC-01-1910 · SHOULD-FIX (budget / bench) · Audio amplifiers are not in the 5 V / 3.3 V load of the 7in driver

- Evidence: U2 MPM3610 (1.2 A) supplies 5V: the display VDD (H3-3/4/37/38, ≤520 mA, datasheet §4.6, read), the
  Teensy 4.1 VIN (H2-1), U1 AP2112K, and U5 **PAM8302A** (VDD pin 6 = 5V; output to SPKR1). U1 AP2112K (600 mA)
  supplies 3V3, which includes the **DFPlayer Mini** VCC (P5-1), whose built-in amplifier drives SPKR2 (P5-6/8,
  `DFB_SPK1/2`). Power_Budget.md §131–132 counts 660 / 760 mA per carrier (display + Teensy + 80–120 mA of 3.3 V logic)
  with 440 mA of headroom, and leaves out both amplifiers. At full volume into 8 Ω (the speaker named in
  `KCMk1_SystemConfig.h`), the PAM8302A draws about 0.3–0.4 A from 5V and the DFPlayer amplifier about 0.2–0.4 A
  peaks from 3V3 (recalled, class-D/AB estimates). Together that exceeds the headroom, and the DFPlayer peaks
  approach the AP2112K's 600 mA. The DFPlayer also runs at 3.3 V, close to its 3.2 V minimum supply (recalled), so a
  dip on 3V3 can brown it out mid-clip.
- Fix: no layout change needed if firmware caps the volume, which is already listed in Preorder_Review §5. Add the two
  amplifiers to Power_Budget.md (the other reviewer's area; flagged here because it is this board's converter rating).
  Bench-check 5V and 3V3 on one driver at maximum display brightness, with a tone and a DFPlayer clip together at the
  capped volume.
- Confidence: medium (connections read; amplifier currents estimated).

### C-5 · Hardware Reference §7.4 · DOC-ONLY · Upstream USB-C data-pin table is wrong

- Evidence: netlist USBC1 A6/B6 (D+) = net `DPU` = U8 pin 15 (DPU); A7/B7 (D−) = `DMU` = U8 pin 14 (DMU). §7.4 says
  "D+ (A6, B6) | DMU — Hub 1 pin 13" and "D− (A7, B7) | DPU — Hub 1 pin 14": the net names are swapped and the pin
  numbers are off by one. (Pin 13 is LED3/SCL, not connected.) The board is correct. §7.7 (USBC2 → DP4 pin 6 / DM4 pin 5) is
  correct.
- Fix: §7.4 → "D+ (A6, B6) | DPU — Hub 1 pin 15"; "D− (A7, B7) | DMU — Hub 1 pin 14".
- Confidence: high.

### C-6 · KC-01-1910 · NOTE (firmware) · LT7683 /RESET is bidirectional open-collector, driven push-pull by the Teensy

- Evidence: ER-TFT070A2-6-5633 datasheet JP1 pin 11 (read): "/RESET … bidirectional power-on reset input/output.
  Output is open collector. While internal POR active, this pin will output internal reset event (active low)". On
  the board `/RESET` = H3-12 → Teensy pin 35 (H2-22), with R12 10 kΩ pull-up to 3V3. If firmware drives pin 35 HIGH
  while the panel is still in its internal POR, the Teensy output fights the panel's pull-down. The overlap is short,
  since the Teensy boots in hundreds of ms and the POR lasts microseconds, so the risk is low.
- Fix: in the driver, assert reset by driving LOW, then release by switching to INPUT, or use OUTPUT_OPENDRAIN (R12
  pulls up). No hardware change.
- Confidence: medium.

### C-7 · all five boards · NOTE · Copper 0.257 mm from the board outline

- Evidence: on every copper layer the extents stop 0.257 mm from the outline centreline (Gerber bounding boxes: e.g.
  1700 copper x 0.257–329.743 mm, outline −0.127…330.127; same pattern on 1710, 1730, 1900, 1910). This includes the
  inner V_12 plane (1700 In4), the V_IN planes (1730 In1, 1910 In3) and the Extension's bottom V_12 pour. The fab
  notes give an outline tolerance of ±0.2 mm. JLCPCB's routed-edge minimum is about 0.2–0.3 mm (recalled), so this is
  at the limit; a worst-case cut could expose plane copper on the board edge.
- Fix: optional. A 0.4–0.5 mm board-outline clearance for pours and planes would clear it with margin. Otherwise
  accept; JLCPCB DFM may pull it back itself.
- Confidence: medium (geometry read, fab limit recalled).

### C-8 · KC-01-1700 · NOTE · Vias inside the CH334F exposed pads and the Q1 tab, with tented vias

- Evidence: from IPC via positions against pad outlines: U8 and U9 pin 25 (EP 2.8 × 2.8 mm) each contain 4 × Ø0.30 mm
  GND vias; the Q1 drain tab (10.6 × 7.2 mm) contains 30 × Ø0.30 mm VCC vias. Fab note 3 says "Vias tented". Solder
  paste on these pads can wick into the open-on-top vias, which leaves voids and outgassing under the QFN EPs.
- Fix: either order via-in-pad filling (JLCPCB POFV; free on 6-layer boards as of 2025, recalled), or accept, which is
  common for 0.3 mm thermal vias.
- Confidence: medium.

### C-9 · KC-01-1900 · NOTE · microSD DAT1/DAT2 float; socket shell not grounded

- Evidence: CARD1 pins 1 (DAT2) and 8 (DAT1) are N/C, and the shell pins 10–13 and CD are N/C. The SD specification
  recommends pull-ups on unused DAT lines in SPI mode (recalled). Most cards work without them.
- Fix: none required. Fit 47–100 kΩ pull-ups to 3V3 if a board revision happens anyway.
- Confidence: medium.

### C-10 · KC-01-1910 · NOTE (cosmetic) · A bottom-silkscreen line runs through all six U3 pads

- Evidence: a long rectangle on the bottom silk (about x 7–87 mm, y −13 to −93 mm, around P2–P4 / CN1) has its left
  side at x ≈ 6.0 mm, which passes through the centre of every U3 terminal pad (y −65.3 … −90.7). The Gerbers overlap
  0.54 mm² of exposed copper per pad. JLCPCB clips silkscreen off pads, so the result is cosmetic only. Smaller
  overlaps of the same kind: 1730 R4 designator on its pad, 1700 C6 outline over its pad ends.
- Fix: optionally move the line off the terminal.
- Confidence: high (geometry); low impact.

### C-11 · KC-01-1700 · NOTE · EMC2101 remote-diode inputs have no filter capacitor

- Evidence: U5 DP/DN (pins 2/3) go only to H4 (DP, DN); there is no capacitor between DP and DN. Microchip
  recommends about 2200 pF across DP/DN (recalled). Nothing is fitted on H4 and the firmware reads the internal sensor
  (documented), so there is no effect today.
- Fix: none now. If a remote sensor is ever fitted, add 2200 pF across H4 at the sensor end.
- Confidence: medium.

---

## (b) Checked and found correct

### KC-01-1700 Control Module (Rev D)
- **Files:** BOM, pick-and-place and netlist designators match one to one (86 parts). README Rev D statements were
  checked against the netlist: DC1 terminal, Q1/Q2/R12, R2 EN pull-up, C1/C2 values, F1, renumbering R3–R27, and
  USB1–USB6 left to right (x 112…214 mm).
- **MPM3610 U1:** pin names from the symbol (1 FB, 2 VCC, 3 AGND, 4 SW, 9 OUT, 10/15 NC, 11 BST, 12–14 PGND, 16 IN, 17 EN/SYNC,
  18 AAM). IN = V_12 with C1 10 µF 25 V X7R; OUT = +5V with C2 22 µF 25 V; EN fed through R2 100 kΩ from V_12 (no
  direct link); FB = R1 100 kΩ to +5V / R3 19.1 kΩ to GND → 0.8 × (1 + 100/19.1) = 4.99 V (0.8 V reference, from a
  search snippet); AGND and PGND on GND; VCC, BST and SW left open. AAM open = forced PWM (search snippet). The
  MPM3610 has **no PG pin** (PG is on the MPM3610A), so there is no PG to check. The copper is checked: U1.16, C1 and R2
  share one top island; U1.9 with C2; EN and FB nodes are single islands.
- **AP2112K U2:** VIN = EN = +5V, VOUT = V_3P3, 1 µF in (C3), 1 µF + 100 nF out (C5, C4).
- **Soft latch:** Q1 IRF4905S G-1 / S-3 (VIN) / D-4 tab (VCC) is the correct high-side P-FET orientation. R6 100 kΩ and
  C8 100 nF hold the gate at VIN, and C8 is what stops a false turn-on at supply hot-plug (gate follows VIN, about −0.2 V
  VGS). Q2 2N7002 G-1/S-2/D-3 (SOT-23 pad order checked). D1 1N4148WS cathode on the button node (footprint bar at pad
  1 = symbol K). The turn-on and turn-off sequence was traced and works (aside from C-1 and C-2). VGS: Q1 −12 V in
  steady state; Q2 +12 V steady, about −10 V after turn-off as C9 carries the drop (within ±20 V).
- **F1 / H1:** F1 C269108 between VCC and H1-2. H1-1 GND (LED−), H1-2 lamp+ (LED+), H1-3 GND (BTN−), H1-4 button node
  (BTN+); the silkscreen labels match the pins. DC1 pin 1 VIN under "+12V", pin 2 GND under "GND". DC1 pads are
  solidly connected to the VIN / GND pours.
- **INA228 U3:** A1/A0 to GND through 10 kΩ → 0x40; VS = V_3P3 with C11 100 nF beside it; VBUS = VCC; IN+ = VCC,
  IN− = V_12 across R4 15 mΩ 2512 3 W (5 A → 0.38 W). The sense traces leave from the inner edges of the shunt pads
  as a pair (Kelvin). ALERT open.
- **EMC2101 U5:** VDD 3.3 V with 10 µF + 100 nF (C14, C15) beside it; FAN = FAN_PWM (10 kΩ R25 to 3.3 V; to CN1-1 and
  50-pin pin 1); pin 6 ALERT#/TACH = FAN_TACH with R24 10 kΩ to 3.3 V (firmware must set TACH mode).
- **LTC4311 U6/U7:** VCC = V_3P3, ENABLE pulled up with 10 kΩ (R22/R23), BUS1/BUS2 on SDA/SCL BUS and EXT, 10 nF
  bypass (C16/C17) at each part; 4.7 kΩ pull-ups R18–R21.
- **CH334F U8/U9:** V5 = +5V (1 µF C18/C21), VDD33 isolated per hub (10 µF + 100 nF), EP pin 25 GND, XI/XO to X1/X2
  (crystal pins 1/3, 2/4 GND). Cascade U8 DM4/DP4 → U9 DMU/DPU (H2_DMU/H2_DPU). USB-A pin 2 D− / 3 D+ on all six;
  USBC1 A6/B6 D+ = DPU, A7/B7 D− = DMU; CC1/CC2 5.1 kΩ (R26/R27); VBUS not connected; shells on GND. USBC2 D7 pair.
  Port map matches §7.6. All USB pairs are 0.165 mm (6.5 mil) on top over the In1 GND plane; matched within 1 mm
  (arcs excluded); the cascade pair uses 2 vias each to the bottom for about 3 mm.
- **Teensy H2/H3:** every connected pin against the Teensy 4.1 pinout and §8.5. INT_1–8 on 9,10,25–30; INT_SAFE 31;
  INT_9–12 on 4–7; INT_SAFE2 8; B_INT_1–8 on 23,22,21,20,15,14,41,40; B_INT_9–12 on 39–36; B_INT_SAFE 35/34; Wire
  18/19, Wire1 17/16; RST from pin 2 through R15 47 Ω; EXT_INT_2 pin 32 direct; EXT_INT_1 pin 33 through R17 47 Ω with
  R16 4.7 kΩ pull-up. VIN = +5V; the Teensy's 3.3 V pin is not connected. No signal above 3.3 V reaches a Teensy pin
  (the safe lines are 10k/20k dividers on the hubs).
- **Capacitor voltage ratings vs rail:** all ≥ 2 × the rail except the 10 V 0603 10 µF parts (C12 on +5V, others on
  3.3 V), which is acceptable. The electrolytic C6 is 25 V on 12 V; its pad 1 ('+', chamfer side) = VIN. LEDs: in the
  LED0805-R-RD footprint the cathode mark (triangle and chamfer) is at pad 2, and pad 2 = GND on LED1–LED4. LED
  currents are about 0.5 mA each.
- **Resistor power:** R5 14 mW worst case, R4 within rating, others negligible.
- **Inner planes (Gerbers):** In1 GND, In2 V_3P3, In3 GND, In4 V_12. Every other-net hole (pads, vias, N/C mounting
  holes) clears by ≥ 0.41 mm (re-run of plane2.py).
- **High-current path:** DC1 → VIN top pour (about 8 mm wide) → Q1 → VCC top pour (about 15 mm) plus 2 mm bottom tracks →
  R4 → V_12 top pour → 28 vias → In4 plane. Wide enough for 6 A on 1 oz.
- **Silkscreen:** "+12V"/"GND" at DC1, H1 labels, TP1 rail labels, USB 1–6 order (from README and earlier rendering).

### KC-01-1710 Control Module Extension (Rev A)
- 50-pin CN1 identical to Control Module CN2 pin for pin; CN4 (B2) and CN5 (B1) 34-pin pinouts; CN3 fan 1 PWM / 2 NC /
  3 V_12 / 4 GND; CN2 terminal order as in §10.4. BOM, pick-and-place and netlist 1:1; DRC report clean.
- Copper (rendered and island-labelled): bottom V_12 pour is one island holding all 31 V_12 pads; top GND pour is one
  island holding all 47 GND pads; signals on 0.406 mm tracks. The only bottom cuts are SDA/SCL_BUS, RST and
  B_INT_SAFE, so the V_12 feed is not necked.
- Mounting holes: plated, N/C, Ø6.0 pads with 0.3 mm to the pour. The stainless 4.5 mm hex standoff (5.2 mm across
  corners) sits inside the pad. Keep the 7 mm M3 washers on the top (GND-pour) side, not on the V_12 bottom.

### KC-01-1730 Panel Hub (Rev B)
- MPM3610 U1 as on the 1700 (R3 EN from V_IN, C1 10 µF, C2 22 µF, R1/R2 100k/19.1k), island-checked. AP2112K U2 with
  C3/C4/C5, and the R5 10 kΩ bleeder on V_3P3 (1.8 applied correctly).
- Slots P1–P8: 1–4 V_IN, 5–8/10/15 GND, 9 V_3P3, 11/12 SDA/SCL, 13 INT_n, 14 RST, 16 N/C; CN1 34-pin; U4 1 +5V,
  2/3/5 V_EN, 4 GND, 6 → R6 10 kΩ → INT_SAFE, R4 20 kΩ to GND (3.33 V). All parts on the bottom, as the place notes
  say.
- Planes: In1 V_IN, In2 GND; other-net holes clear by ≥ 0.41 mm.

### KC-01-1900 2in TFT Display Driver (Rev C)
- V_IN → D1 SS34 (cathode pad 1 = symbol K, checked against the footprint mark) → F1 1.5 A PTC (24 V) → MPM3610 U1
  (R3 EN pull-up, C1 10 µF, C2 22 µF, R1/R2 → 5.0 V), island-checked. AP2112K U2 → 3V3 (C3/C4/C5, plus C6/C7 at the
  card).
- XIAO H1/H2 against the XIAO pinout: D0 BACKLITE, D1 TFT_CS, D2 TFT_DC, D3 RESET, D4/D5 SDA/SCL_BUS (I2C1), D6
  INT_BUS, D7 SD_CS, D8 SCK, D9 MISO, D10 MOSI; 5V pin through D2 SS14 (cathode at the XIAO; blocks back-feed); the
  XIAO 3V3 pin is not connected. Display H3 order GND, VCC (board 3V3), SCL, SDA, RES, DC, CS, BLK matches the
  ER-TFTM020-2. microSD pin map correct (2 CS, 3 CMD/MOSI, 4 VDD, 5 CLK, 6 VSS, 7 DAT0/MISO); SD_CS and TFT_CS have
  10 kΩ pull-ups. Slot P1 pins 9, 14 and 16 not connected, as documented.
- Planes: In1 3V3, In2 GND; other-net holes clear by ≥ 0.41 mm. Parts on the bottom except H3.

### KC-01-1910 7in TFT Display Driver (Rev C)
- Input: D1 SS34 → F1 → U2 MPM3610 (R3 EN, C5 10 µF in, C4 22 µF out, R1/R2 → 5.0 V), island-checked. U1 AP2112K
  → 3V3 (C1 in; C2/C3 out; C12 100 µF 10 V electrolytic on 3V3 with pad 1 '+' = 3V3, polarity checked).
- Teensy H1/H2: every pin matches `KCMk1_SystemConfig.h`: DB0–DB15, /CS 34, RS 33, /RESET 35, /WR 36, /RD 37,
  WAIT 32, INT 31, BL 9, CTP 3/4/5/6, Serial2 7/8 to the DFPlayer, BUSY 11, TONE 29, TONE_EN 30, Wire2 24/25,
  INT_BUS 0, RST 1. VIN = 5V; the Teensy's 3.3 V pin is not connected.
- H3 to the display JP1 (face to face, N±1): all 40 pins re-checked against the datasheet table. The panel is set
  for 5 V VDD (J29 open by default), with 3.3 V logic (VIH 2.0 V, VOH ≥ 2.4 V), so no level shifting is needed.
- PAM8302A U5 (symbol: 1 SD#, 3 IN+, 4 IN−, 5 VO+, 6 VDD, 7 GND, 8 VO−): SD# pulled low with R4 100 kΩ and driven
  from TONE_EN through R15 100 Ω (off by default); differential AC-coupled input (R8/R11 150 kΩ, C10/C11 100 nF, R10
  10 kΩ trim); BTL output to SPKR1, neither side to GND; 1 µF + 100 nF (C8/C9) at VDD.
- DFPlayer P5/P6: pin 1 VCC = 3V3, 2 RX ← AUDIO_TX, 3 TX → AUDIO_RX, 6/8 SPK → SPKR2, 7 GND; P6-2 GND (pin 10),
  P6-8 BUSY (pin 16), on 17.78 mm row spacing with pin 16 opposite pin 1. BUSY LED: Q1 SS8550 (B-E-C, emitter 3V3,
  10 kΩ base), R14 470 Ω, LED1. The KT-0603R footprint marks pad 2 as cathode, and pad 2 = GND.
- Hub function: CN1 21–23 → P2–P4 INT, CN1-24 = own INT_BUS (also P1-13), RST to P1-14, CN1-19 and P2–P4-14; P2–P4
  pin 9 = board 3V3, which has DC load so needs no bleeder; U3 safe-switch terminal identical to the Panel Hub's
  (R7 10 kΩ / R9 20 kΩ).
- Planes: In1 5V, In2 GND, In3 V_IN, In4 GND; other-net holes clear by ≥ 0.41 mm.

### All boards
- BOM ↔ pick-and-place ↔ netlist designators 1:1 on all five. LCSC numbers fit the stated parts (resistor and
  capacitor codes decoded: CL05A105KA5 = 1 µF 25 V, CL05B104KO5 = 100 nF 16 V, CL10A106KP8 = 10 µF 10 V,
  CL10A105KB8 = 1 µF 50 V, CL21A106KAY = 10 µF 25 V X5R, RVT1A = 10 V, RVT1E = 25 V). Footprint sizes match the part
  packages.
- Mounting holes are plated and N/C, clear of the planes.
- Test points: only the Control Module has a rail test port (TP1); the others can be probed at their slot or Teensy /
  XIAO headers. No findings.
