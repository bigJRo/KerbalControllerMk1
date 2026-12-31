# KCMk1 Pre-Order Design Review and Change Queue

**Organization:** Jeb's Controller Works  
**Author:** J. Rostoker  
**Version:** 1.3  
**Date:** 2026-12-05  
**Location:** `Documents/Developer/Preorder_Review.md`

A check of the main controller's electronics and hardware before components, boards and panels are
ordered, for errors that cannot be fixed in firmware afterwards. It covered power, board-to-board
connections, every board's schematic, BOM and assembly files, mechanical fit (with the full Fusion
assembly STEP, `Documents/Drawings/source/KC-01-1000/1000 STP.zip`), and the completeness of the
order lists. Vendor datasheets were read for the parts in question (2026-11-28).

This document is the change queue. Each item says what changes, where, and its status:
**Decided** (owner agreed, not yet applied), **Open** (owner to decide or check), **Done**.

## Open items (2026-12-05)

Everything still to do, gathered from the sections below; the numbers point at the detail. All
design work is released and merged (`main`, PR #134); the manual is at **Revision B, December 5,
2026** (Revisions C to E of 2026-12-05 were folded into B, owner). Nothing here blocks ordering.

| Area | Item | Owner / when | Refs |
|---|---|---|---|
| Order | **Boards ordered at JLCPCB (owner, 2026-12-06):** all 11 designs, with the per-build quantities and fab choices in 12.1 (Control Module Rev E, Extension Rev B 2-layer re-export, the rest as released). Order from the manual's parts tables and KC-01-1000 Rev E; the 16-pin 20 cm ribbon comes in 2-packs (order 4 for 7). Print the labels (`Documents/Labels`, Letter pages) and load the cards: the display card image ×5 and the DFPlayer voice card (`Software/Displays/SD_Cards`) | Owner | 3.1 |
| Parts on arrival | Diode-test one PB26 (common anode); print the DC input bezel KC-01-1015 and fit it (the supply plug must be 5.5 × 2.5 mm); 4218 USB data with the plug both ways round; joystick M2 screw length with the seal | Owner | 4, 3.2.1, 7.2.3, 9.1 |
| Bench (first build) | **12 V input heat check:** the Tensility 10-06256 jack and the supply's plug after 30 minutes at normal load; then decide whether to raise the firmware current caution and warning (4.5 / 5 A) | Bench | 9.1 |
| Bench (first build) | Turn-off hold time (then set the manual and Hardware Reference to it); Q1 gate at turn-off; turn-on inrush; SDA_BUS low level and edges at the far slots; Throttle 9 V with only the programmer; Annunciator audio rails; enclosure temperature rise | Bench | 7.1.3, 7.1.4, 7.3.4–7.3.6, 7.3.1; manual Table 25-1 |
| Bench (first build) | Firmware of 2026-12-05 on hardware: RST restarts the 7in displays; current alarms 4.5 / 5.0 A under real load; LED brightness and DFPlayer volume caps acceptable; each display finds its standby screen and the Sys Info splash on the card; build with `KCM_I2C_100KHZ` only if the bus edges are poor | Bench | 5, 8.3 |
| Bench (first build) | Internal labels: check one panel's addresses, slots and INT lines against the build | Bench | 8.4 |
| Fit | 7in display gaskets KC-01-1016: order a sheet of 1.5 mm PORON 4790-92 (or equal, black, adhesive one side), cut four, fit them before the displays, then check for no gap and no pale patches at the picture edges; throttle handle 0.45 mm over the screw heads | Assembly | 10.1, 7.5.3 |
| Next revisions | KC-01-2710 assembly views done (Rev A, 2026-12-24); KC-01-2700 assembly drawing withdrawn, the 7" unit is built on the module's mechanical drawings | Owner / next revision | 7.4.11, 15, 16 |
| Fusion model | The update list in section 14 (new rear jack and bezel, PL173 coupler, Extension Rev B, patch cord, display glass stand-in and gaskets, and the earlier leftovers) | Owner | 14 |
| Repository | Upload `Documents/Graphics/Social/Social_Preview_1280x640.png` as the GitHub social preview (Settings → General) | Owner | 8.5 |

---

## 1. Board changes (EasyEDA projects; re-export BOM, pick-and-place, Gerbers)

| # | Change | Boards | Kind | Status |
|---|---|---|---|---|
| 1.1 | **MPM3610 EN pull-up.** EN (pin 17) is tied straight to the 12 V input on every converter. The datasheet clamps EN with an internal 6.5 V Zener and requires a pull-up of at least 55 kΩ from VIN at 12 V (MPS uses 100 kΩ). Add 100 kΩ 0402 from IN to EN on each converter, close to pin 17, breaking the present EN–IN link: UNI-ROYAL 0402WGF1003TCE, LCSC C25741 (JLCPCB basic; 0603 alternative 0603WAF1003T5E, C25803). It sees about 5.5 V at 55 µA. | 1700 U1 (R2), 1730 U1, 1800 U2, 1810 U2, 1830 U2, 1840 U2, 1860 U2, 1870 U3 and U1 (were U2, U12), 1900 U1, 1910 U2 | Layout | Done; 1700 done (R2, Rev D); 1910 done (R3, Rev C); 1900 done (R3, Rev C); 1730 done (R3, Rev B); 1800 done (R3$CBB15, Rev C); 1810 done (R3$CBB15, Rev C); 1830 done (R3$CBB15, Rev E); 1840 done (R20, Rev C); 1860 done (R19, Rev C); 1870 done (R8 / R2, Rev D) |
| 1.2 | **MPM3610 input capacitor 4.7 µF → 10 µF.** Datasheet recommends 10 µF. Value swap on the existing 0805: Samsung CL21B106KAYQNNE, 10 µF 25 V X7R, LCSC C3039694 (the part the outputs use today; was CL21B475KAFNNNE C98195). Control Module C1, Panel Hub C1, Button / Wide Button / Joystick / 7-Segment / Dual Encoder C3, Throttle C3 and C15, 2in driver C1, 7in driver C4. | as 1.1 | BOM | Done; 1700 done (C1, Rev D); 1910 done (C5, Rev C); 1900 done (C1, Rev C); 1730 done (C1, Rev B); 1800 done (C1$CBB15, Rev C); 1810 done (C1$CBB15, Rev C); 1830 done (C1$CBB15, Rev E); 1840 done (C4, Rev C); 1860 done (C4, Rev C); 1870 done (C5 / C1, Rev D) |
| 1.2a | **MPM3610 output capacitor 10 µF → 22 µF.** Every 12 V reference circuit in the datasheet uses 22 µF; ceramics lose much of their value under DC bias. Value swap on the existing 0805: Samsung CL21A226MAQNNNE, 22 µF 25 V X5R, LCSC C45783 (JLCPCB basic; confirm in EasyEDA). 25 V also covers the Throttle's 9 V U12. Control Module C2, Panel Hub C2, Button / Wide Button / Joystick / 7-Segment / Dual Encoder C4, Throttle C4 and C16, 2in driver C2, 7in driver C5. | as 1.1 | BOM | Done; 1700 done (C2, Rev D); 1910 done (C4, Rev C); 1900 done (C2, Rev C); 1730 done (C2, Rev B); 1800 done (C2$CBB15, Rev C); 1810 done (C2$CBB15, Rev C); 1830 done (C2$CBB15, Rev E); 1840 done (C3, Rev C); 1860 done (C3, Rev C); 1870 done (C6 / C2, Rev D) |
| 1.3 | **Module I2C pull-ups 4.7 kΩ → 47 kΩ** (owner, 2026-11-28; was proposed as 33 kΩ). Each module's two pull-ups go from the PCA9306's 5 V side (SDA_MOD / SCL_MOD) to +5 V. The PCA9306 is a pass switch, so whatever pulls SDA_BUS low also sinks every module's pull-up: at 4.7 kΩ that is 13 × 1.06 mA + 0.7 mA ≈ 14.5 mA (I2C limit 3 mA at 0.4 V). Sized for every module position filled: 16 Panel Hub slots + 6 slots on the two 7in hub displays = 22 modules, 22 × 0.106 mA + 0.7 mA ≈ 3.0 mA (13 as planned: 2.1 mA). The pull-up only drives the last 3.3 → 3.5 V of a rising edge (the bus side and LTC4311 do the rest): about 90 ns with ~15 pF, inside 300 ns at 400 kHz. Part UNI-ROYAL 0402WGF4702TCE, LCSC C25792. Bench check: SDA_BUS low level under 0.4 V while the master polls. | 1800, 1810, 1830 R1$CBB15 / R2$CBB15; 1840, 1870 R1 / R2; 1860 R2 / R3 | BOM | Done; 1800 done (R1/R2$CBB14, Rev C); 1810 done (R1/R2$CBB14, Rev C); 1830 done (R1/R2$CBB14, Rev E); 1840 done (R1/R2, Rev C); 1860 done (R1/R2, Rev C); 1870 done (R5/R6, Rev D) |
| 1.4 | **Soft-latch FET Q1** IRF9540NS (117 mΩ, about 2 W at the typical 3.3 A) → **IRF4905STRLPBF** (20 mΩ, same D2PAK and pinout, VGS ±20 V), LCSC C2620 (JLCPCB extended, in stock). | 1700 Q1 | BOM | Done (1700 Rev D) |
| 1.5 | **Latch transistor Q2** AO3400A (gate held at 12 V = its ±12 V maximum) → **2N7002** (VGS ±20 V, VGS(th) 1.0–2.5 V, same SOT-23 pinout), LCSC C8545 (JLCPCB basic). With it, **R11 300 kΩ → 150 kΩ**, UNI-ROYAL 0603WAF1503T5E, LCSC C22807 (same 0603 footprint; JLCPCB basic) (C9 stays 10 µF) for a turn-off hold of about 3.6 s typical (2.7–5 s). Bench-check the hold time. | 1700 Q2, R11 (now R12) | BOM | Done (1700 Rev D: Q2, R12) |
| 1.6 | **Power input.** DC1 (DC-042Z-10A-2.5, 2.5 mm centre pin) does not take the 5.5 × 2.1 mm plug of the Adafruit 5607. Replace DC1 with a **fixed 2-way 5.08 mm screw terminal** (owner, 2026-11-28): DORABO DB127S-5.08-2P-GN-S, LCSC C2997519 (owner), the 2-way of the family already on the boards (6-way C2997523), 12 A, 26–14 AWG, placed by JLCPCB where DC1 is, on the rear edge with the wire entry facing the back panel, nets VIN and GND, silkscreen "+12V" / "GND". Cut the 5607's inner plug, crimp 0.5 mm² ferrules on its 20 AWG leads (red = centre = +12 V, black = shell = GND per Adafruit's drawing; the ALITOVE supply is centre-positive) and land them in the terminal. Besides the fit, this removes one 5 A-class barrel contact from the power path; the remaining one is the supply plug in the 5607 socket (hence the ≤ 5 A firmware warning). A pluggable terminal pair was considered and dropped: the input is wired once and the board already has about ten connectors to undo for removal. The straight run from the rear socket to DC1 is about 16 cm, so the 30 cm lead reaches with about 10 cm spare. **No reverse-polarity protection** (owner, 2026-11-28): the lead is internal once wired; check polarity with a meter before install. | 1700 DC1 | Layout | Done (1700 Rev D) |
| 1.7 | **Fader VR1 do-not-place.** VR1 (RSA0N11M9A0J, C470594) is in the JLCPCB BOM but is fitted after delivery and bought separately. | 1870 VR1 | BOM | Done (1870 Rev D: VR1 out of the EasyEDA BOM) |
| 1.8 | **Panel Hub V_3P3 bleeder.** V_3P3 (AP2112K U2 output, C4 / C5, slot pin 9 on P1–P8) has no DC load, and an LDO cannot sink: leakage back through the modules' PCA9306 references could lift it toward 4 V. Add a 10 kΩ 0402 bleeder from V_3P3 to GND near U2's output (owner, 2026-11-28): UNI-ROYAL 0402WGF1002TCE, LCSC C25744 (JLCPCB basic, already on the hub as R3). About 0.33 mA. | 1730 | Layout | Done (1730 Rev B, R5) |
| 1.9 | UPDI: 10 kΩ pull-up from UPDI to V_PROG. **Kept at 10 kΩ** (owner, 2026-11-28): the same value as Adafruit's ATtiny8x6 breakout (R1, UPDI to VCC), and the module test firmware is already loaded with SerialUPDI. Caveat: with the pull-up, the programmer's series resistor sets the low level (5 V × R / (R + 10 kΩ)); SerialUPDI with 470 Ω–1 kΩ gives 0.2–0.5 V, fine, but a jtag2updi with a 4.7 kΩ series resistor gives about 1.6 V, above the 0.2 × VDD input-low limit. Use SerialUPDI. | all ATtiny modules (R31, R11, R12, R17, R12 (Throttle, was R7)) | BOM | Closed (owner) |
| 1.10 | **Pot supply vs ADC reference: remove D2 (BAT54C) on the Joystick and Throttle** (owner, 2026-11-28). The pots (joystick axes on U6, the fader) are fed from +5 V, while the ATtiny VDD and ADC reference come through D2, one Schottky drop lower (about 4.7 V), so the top 5–7 % of travel reads full scale. D2 isolated the programmer's supply from the LED load on the Button Modules; these two boards have no such load (Joystick: ATtiny, PCA9306, the two WS2811 LED drivers and the pots, a few mA; Throttle: also the L293D logic supply, about 16–24 mA; their LEDs are ATtiny-driven and off while programming). Delete D2 and join +5V, V_PROG and the ATtiny VDD node into one net: the ADC becomes ratiometric with the pots, and the UPDI pull-up (Joystick R11, Throttle R12, was R7) goes to +5 V. The programmer's 5 V then powers the board's 5 V rail; back-feed into the MPM3610 output only charges its input capacitor and stops at the input diode D1. Programming note: on an unpowered module use a 5 V SerialUPDI adapter with VCC; on a powered module connect only UPDI and GND. | 1830, 1870 | Layout | Done; 1830 done (Rev E); 1870 done (Rev D) |
| 1.11 | **Power-button lamp feed fuse.** Switched 12 V (VCC) on H1-2 feeds the button lamp through the harness, unfused: a short there is fed by the full supply. Add a PTC F1 between VCC and H1-2 on the board, near H1 (owner, 2026-11-28: on the board, not in the harness): Yageo/Brightking SMD1206B010TF, LCSC C269108, 1206, 100 mA hold, 270 mA trip, 30 V, 100 A interrupt, about 1.5 Ω. The lamp draws tens of mA, under half the hold current even at the 85 °C derating (about 0.09 A). H1-2 becomes its own net; H1-1, H1-3 and H1-4 unchanged. | 1700 H1, new F1 | Layout | Done (1700 Rev D) |
| 1.12 | **MAX7219 bulk capacitor C10 → 0805.** C10 is 10 µF 0402 6.3 V (CL05A106MQ5NUNC, C15525), which keeps only about 2–3 µF at 5 V against the MAX7219's scan current pulses. Replace with 10 µF 0805 25 V X7R, Samsung CL21B106KAYQNNE, LCSC C3039694 (owner, 2026-11-28; the converter input part already on these boards). Footprint 0402 → 0805, next to the MAX7219 supply pin. | 1840 | Layout | Done (1840 Rev C) |
| 1.13 | Dual Encoder retention: the board has no mounting holes and hangs on the two encoder bushings through the 3 mm panel. **Closed (owner, 2026-11-28):** on the fitted PEC11R-4220F-S0024 the bushing thread is 7 mm, leaving about 4 mm above the 3 mm panel for the nut (the EasyEDA model's 0.75 mm was wrong); no mounting holes needed. Each encoder comes with its own panel nut, so none is added to the parts list. | 1860 | Check | Closed (owner) |
| 1.14 | **Control Module designators.** The owner renumbered the board in the 2026-11-28 export: the new EN pull-up is R2, so the released R2–R26 are now R3–R27 (shunt R4, hold resistor R12, LED resistors R8–R11, RST series R15, EXT_INT_1 pull-up R16 and series R17). Capacitors, ICs, Q1, Q2, DC1 and connectors keep their numbers. Connectivity is unchanged apart from the intended edits (terminal, EN pull-up, EN–IN link removed); the BOM matches 1.1–1.6. The same export also swapped USB2–USB5 (USB1, USB3, USB5, USB2, USB4, USB6 left to right), against the silkscreen labels "USB 1"–"USB 6": the owner renamed them back (export 2026-11-28, second). The ports also moved 1.0 mm in from the top edge and H1 6.6 mm right. Hardware Reference 2.16 updated. | 1700 | Layout / docs | Done (Rev D released) |

## 2. Panel production files (Ponoko) and panel drawings

| # | Change | Panels | Status |
|---|---|---|---|
| 2.1 | LA38 holes cut at Ø22.00; the model's LA38 selector has a Ø22.23 section in the hole. Cut Ø22.4 for the LA38 parts (A2 ABORT, B2 MODE). Test-fit the 22 mm metal buttons (A1 POWER, B2 STAGE) before changing theirs. The selector has no anti-rotation key. | A2, B2 (A1) | Closed (owner, 2026-11-29): the current holes are proven, the parts were already fitted on 3 mm panels |
| 2.2 | 12 mm toggle holes cut 12.00 × 11.91 (D); the A2 toggles overlap them in the model. Consider Ø12.3. | A2, B2 | Closed (owner, 2026-11-29): the current holes are proven, the parts were already fitted on 3 mm panels |
| 2.3 | 7-segment keycap cut-outs leave 0.10–0.28 mm to the moving caps; widen about 0.5 mm per side. Caps stand 0.7 mm proud. **Owner (2026-11-29): widen 0.5 mm per side:** the three 18.0 × 17.0 cut-outs on each panel become **19.0 × 18.0**, same centres (Illustrator frame, Y down from the top edge: A2 (275, 159), (296, 159), (317, 159); B2 (42, 240), (63, 240), (84, 240)). Webs then 2.0 mm between caps (was 3.0) and about 2.3 mm to the Ø3.2 screw holes. | A2, B2 | Done (KC-01-1031 Rev C, 1051 Rev C) |
| 2.4 | Joystick screw holes on a 32.5 mm square; the stick's pattern is 33.0 mm (0.15 mm play per screw with M2 in Ø3.0). Consider 33.0 mm; compare the Ø38 cut-out with the joystick's recommended cut-out. **Owner (2026-11-29): 33.0 mm square.** Each Ø3.0 hole moves 0.25 mm outward in X and Y from the Ø38 centre (Illustrator frame, Y down from the top edge): A2 centre (366, 220), holes (349.5, 203.5), (382.5, 203.5), (349.5, 236.5), (382.5, 236.5); B2 centre (373, 220), holes (356.5, 203.5), (389.5, 203.5), (356.5, 236.5), (389.5, 236.5). | A2, B2 | Done (KC-01-1031 Rev C, 1051 Rev C) |

The A1 and B1 lower brace-side mounting hole (27 mm up) is intentional: it matches the as-built internal brace (owner, 2026-11-27). Closed.

## 3. Purchased parts, drawings and manual (queued for the next revisions)

### 3.1 Cables

| Cable | Length | Qty | Runs |
|---|---|---|---|
| 50-pin IDC ribbon | 20 cm | 1 | Control Module CN2 → Extension CN1 (lies flat through the internal brace's bottom slot) |
| 34-pin IDC ribbon | 30 cm | 4 | Control Module CN3 → A2 Panel Hub; CN4 → A1 Information Display 1; Extension CN4 → B2 Panel Hub; CN5 → B1 Resource Display |
| 16-pin IDC ribbon | 10 cm | 2 | A2 hub P8 → Function Control (Wide); B2 hub P4 → Vehicle Control (Wide) |
| 16-pin IDC ribbon | 20 cm | 7 | A2 hub P1 Action, P2 2in Sys Info driver, P4 UI, P6 GPWS, P7 Translation; B2 hub P3 Time Control, P8 Rotation |
| 16-pin IDC ribbon | 30 cm | 7 | A2 hub P3 Throttle; B2 hub P2 Pre-Warp, P6 Stability, P7 AUX; B1 Resource P2 → Information Display 2, P4 → Dual Encoder; A1 Information Display 1 P2 → Annunciator |
| USB-A to micro-B | (B07G934SJ9) | 5 | Control Module USB1–USB5 → master Teensy and the four 7in drivers |
| Power-button lead | 22 AWG, 2×2 Dupont housing + 4 contacts | 1 | Control Module H1: 1 GND → lamp −, 2 switched 12 V → lamp +, 3 GND → switch common, 4 → switch NO |
| Terminal harnesses | hookup wire, ferrules | — | Panel Hub U4 (ABORT / STAGE + arming), Wide Button U16/U17 (Switch Groups 1 and 2), Throttle U5/U7/U8/U10/U11, Time Control CN2 (mode selector), Joystick U6 |

Lengths are the shortest of 10, 20 or 30 cm (owner: sizes easy to buy) that gives at least 3 cm of
slack on the routed estimate from the STEP and covers its high estimate. Every IDC cable must be pin 1 to pin 1, with
both sockets keyed the same way: a flipped 34- or 16-pin cable puts 12 V on GND.

**Owner decisions (2026-11-29):** the IDC ribbons are bought ready-made (2.54 mm, female–female, straight,
both sockets keyed the same side) and listed as purchased parts, one row per length; all cables are listed
on the final assembly KC-01-1000 (one re-issue), not on the panel drawings; the five USB leads are one
short multi-pack (B07G934SJ9) that reaches every run; the fans' own 4-pin leads reach CN1 / CN3; the two
joysticks' own leads are wired into Joystick Module U6 with ferrules; the power-button lead and the
terminal harnesses are made items, with their materials (wire, ferrules, Dupont housing and contacts,
heat-shrink) listed as purchased consumables. Part numbers for the ribbons and consumables to come.

**Ribbon ASINs and wire (owner, 2026-11-29):** 50-pin 20 cm B0GR8KFMT9; 34-pin 30 cm B0817MJL55;
16-pin 10 cm B0GJ6FK18V, 20 cm B01D9M4RLS (2-pack), 30 cm B07FZWH9S6; 22 AWG hookup wire kit
B089D3LVYK. Colour rule (owner): red supply, black GND; signal and lamp wires white,
yellow, blue or green, a different colour on each pin of a terminal (owner: ABORT / STAGE, switch
groups, mode selector). Consumables: insulated ferrules 0.5 mm² E0508
(B0DHRX91G2) and 0.25 mm² E0258 (B0DHRVVP8R), HKS packs (owner); no part numbers (owner) for the 2.54 mm Dupont 2 × 2 housing and female crimp contacts;
2:1 polyolefin heat-shrink Ø3 and Ø6 mm. Cut lengths: straight run from the STEP × 1.3 + 60 mm,
rounded up to 50 mm (power button 300, safe switch 200 / 300, switch groups 400 trim on fit,
Throttle buttons and mode selector 150 mm).
**Status: KC-01-1000 Rev C released (owner, 2026-11-29):** items 29 to 41 and a new sheet 4 (parts list
continued, cable and harness tables; steps move to sheets 5 to 14). Manual r22 (Revision B, owner, 2026-11-30): Tables 20-1, 21-1, 23-1 and the wiring figures.

Was: apply to manual Table 21-1 (purchased parts, one row per length), Table 23-1 and the cable figures
(lengths); the panel assembly drawings' parts lists (KC-01-1020, 1030, 1040, 1050: the 16-pin
cables of each panel) and KC-01-1000 (50- and 34-pin cables, USB leads, power-button lead).

### 3.2 Other parts and corrections

| # | Change | Where | Status |
|---|---|---|---|
| 3.2.1 | Rear USB-C: Adafruit **4218** (USB-C round panel-mount extension, plug inside) ×2 replaces the 4259. Fits the Ø22.7 holes and panels up to 16 mm. Its wire list does not show the jack's second USB 2 pair: test both plug orientations on arrival. | KC-01-1000 item 13, Table 21-1, Table 23-1 | Done (KC-01-1000 Rev B, manual r21) |
| 3.2.2 | Joystick screws M2 × 12, 8 (4 per stick), missing from the lists. **Closed: the screws come with the joystick, no line item (owner, 2026-11-29); length check in 7.2.3.** | KC-01-1030, 1050, Table 21-1 | Closed (owner) |
| 3.2.3 | Power input: the 5607's leads go to the new Control Module terminal (1.6); add the power lead to Table 23-1. | KC-01-1000, Table 23-1 | Done (manual r20, KC-01-1000 Rev B) |
| 3.2.4 | Board part changes 1.3–1.6 in the BOM drawings (KC-01-xxx3) and Table 21-1 where listed. | drawings, manual | Done (BOM drawings at the board revisions; Table 21-1 lists none of these parts) |
| 3.2.5 | Dual Encoder: the manual still shows KC-01-1850 encoder carriers on 5-pin H1/H2 (Tables 22-6, 23-1, Figure 23-3). In V2.1 both encoders are on the module and H1 is the UPDI header. Do not order 1850 boards for the controller. | manual | Done (manual r22, Rev B: Tables 22-6, 23-1, Figure 23-3) |
| 3.2.6 | Button Module CN1 pin numbering is swapped in Hardware_Inventory §5.2 and Table 22-6 (netlist: CN1-1 BUTTON14, CN1-2 BUTTON15). | docs | Done (manual r22, Rev B: Table 22-6) |
| 3.2.7 | PEC11R count: JLCPCB places 4 (2 on the Dual Encoder, 1 on each 7-Segment), not 2. | Table 21-1 | Done (manual r22, Rev B: Table 21-1) |
| 3.2.8 | KC-01-1000 item 20 (Control Module Extension) should read assembled, not bare PWB. | KC-01-1000 | Done (KC-01-1000 Rev B) |
| 3.2.9 | Fan screws 6-32 × 2" are about 14 mm longer than needed; 1-3/4" suffices. 7-Segment panel screws M3 × 5 engage 2 mm; M3 × 6 gives 3 mm. **Owner (2026-11-29): 7-Segment panel screws M3 × 6** (**92000A116**, 8: 4 on A2, 4 on B2; 3.0 + 3.4 = 6.4 mm in the 7 mm standoff, tips do not meet). **Fan screws stay 6-32 × 2"** (long but harmless). | KC-01-1030, 1050 | Done (KC-01-1030 Rev D, 1050 Rev D, manual r22) |

## 4. Owner checks on parts

| Part | Check |
|---|---|
| PB26-13M RGB buttons | Common-anode LED needed (anode pin 1/5, cathodes 4/7/6). Diode-test one sample: meter + on pin 1, − on 4/6/7 lights each colour. Datasheet not found. |
| Adafruit 5607 | 20 AWG pigtail, no current rating published; the 5.5 × 2.1 barrel is about 5 A class. Set the firmware current warning at or below 5 A (done: 4.5 / 5.0 A). The rear labels say 8 A MAX (owner, 2026-12-05; 8.1). Its thread is M22 (Adafruit also quotes 23 mm): the model's rear holes are Ø22.7 with 21.2 mm flats, which an M22 thread won't pass. If the built back panel doesn't already take it, file the flats off that hole; the nut holds the jack. **Superseded 2026-12-05 (9.1): the input is now a Tensility 10-06256 in the printed bezel KC-01-1015.** |
| Adafruit 4218 | Test USB data with the plug both ways round. |
| Joystick JH-D400X-R4 | Mounting screws (M2?) and recommended cut-out vs Ø38. |
| PEC11R-4220F-S0024 | Closed (owner, 2026-11-28): bushing thread 7 mm, about 4 mm above the 3 mm panel; each encoder comes with its own nut (1.13). |

## 5. Firmware follow-ups (no ordering impact)

**Done (firmware of 2026-12-05: master 0.11.0, displays, module libraries, Throttle 2.6.0):** current alarms 4.5 / 5.0 A; EMC2101 DAC bit cleared (open-drain PWM); safe lines INPUT_PULLDOWN (INT lines already pulled); 7in drivers' RST and AUDIO_BUSY INPUT_PULLUP; RGB brightness cap 96/255 and DFPlayer volume cap 8/30; fader stall limit 500 ms; `KCM_I2C_100KHZ` build option (default 400 kHz). Capped peak about 5.0 A sustained, 5.5 A momentary with the fader stalled (Power Budget 1.5).

- Current caution and warning thresholds at or below 5 A (barrel connector).
- Configure the EMC2101 PWM output as open drain; keep the fan curve.
- Pull-ups or pull-downs on the master's INT and safe-line inputs so unplugged panels don't float; INPUT_PULLUP on the 7in drivers' RST input (pin 1) and AUDIO_BUSY (pin 11).
- Cap the DFPlayer volume and RGB brightness; limit fader stall time.
- Drop the I2C bus to 100 kHz if the bench rise times are poor.

**Also done (2026-12-05, later):** each 7in display shows its own standby screen (Annunciator 3.12.0,
Information Display 1.21.0, Resource Display 3.17.0, KerbalDisplayCommon 3.13.0, falling back to the
shared `StandbySplash_1024x600.bmp`); the Sys Info Display's splash is the KASA worm and SYSTEM
INFO with its version, from the card or built in (`KCMk1_SysInfo` 1.3.0). All of this is built and
tested on the host only; the hardware checks are in the open items above.

## 6. Checked and closed

- **7in display connector:** H3 meets the display's JP1 face to face, so H3 pin N carries JP1 pin N±1; all 40 pins land on the right signal (datasheet, 2026-11-27).
- **2in display:** pin order matches; BLK is a logic-level backlight control.
- **CH334F hub:** load capacitors are built in (about 16 pF); RESET#, PSELF, OVCUR# and the LED pins may float; no upstream VBUS needed.
- **KEC 2N3904S:** pin order is E-B-C as the board has it (do not substitute another maker's SOT-23 2N3904).
- **EMC2101 FAN pin:** open drain, 5 V tolerant, 8 mA sink: fine for two fans.
- **Terminal blocks** (DB127S, DB125, KF127S): fixed screw terminals, no mating plugs.
- **Cables and signals:** 50-, 34- and 16-pin pinouts match on every board; INT map and I2C addresses free of conflicts; no 5 V signal reaches a Teensy or XIAO pin; no Teensy back-feeds USB.
- **Mechanical:** every panel hole pattern and cut-out lines up with its board; no board or enclosure clearance under 1 mm in the STEP; the panel braces clear everything, with Dual Lock fitted too (closest 1.4 mm); overall 862 × 412 × 218.7 mm.
- **Assembly files:** BOM and pick-and-place match one to one; Gerbers complete.

---

## 7. Review 2 (2026-11-28, on the released Rev files)

The reviewers' reports, with the evidence and the lists of what was checked and found correct, are in `Documents/Developer/Review2/`.

A second full pass after every board was re-released: power and interconnect, the central boards,
the ATtiny modules, mechanical fit and the panel files, and document consistency. Nothing above was
raised again. **No board-to-board, power-pin or level fault was found:** every 50-, 34- and 16-pin
connection matches pin 1 to pin 1, all 11 converters carry the review-1 changes, no 5 V reaches a
Teensy or XIAO pin, and the module and driver pin maps match their firmware. Vendor sites were not
reachable for this pass; values marked (recalled) are from memory, the rest were read from the
repo's files and datasheets.

### 7.1 Board changes

| # | Change | Board | Severity | Status |
|---|---|---|---|---|
| 7.1.1 | **Motor-direction LEDs light together.** LED1 (KT-0603R red) and LED2 (LTST-C190KGKT green), same footprint LED0603-RD, both have pad 1 on the MTR_B side (LED1 via R21) and pad 2 on the MTR_A side (LED2 via R20): both conduct in one direction, neither in the other, and both see about 6 V reverse then (10 kΩ limits it). The project symbol for LED1 has pin 1 = anode, the LCSC part pin 1 = cathode, so the schematic shows them anti-parallel while the copper is not. Same in Rev C. Fix: correct the LED1 symbol, update the PCB and turn LED1 180°; correct the PLACE note and README ("anti-parallel"). Checked in the netlist. **Owner (2026-11-29): replace both with the Control Module's LEDs**, KENTO KT-0805R (C2295, LED1 red) and KT-0805G (C2297, LED2 green), footprint LED0805-R-RD (pad 2 = cathode: arrow tip and chamfer) and the Control Module's symbol (pin 1 = A, 2 = K). Expected netlist: LED2 anode MTR_A, cathode via R20 to MTR_B; LED1 anode via R21 to MTR_B, cathode MTR_A (green when MTR_A is higher, red when MTR_B is). | 1870 LED1, LED2 | Should fix | Done (1870 Rev E) |
| 7.1.2 | **DC1 hole size.** The DB127S-5.08-2P footprint has Ø1.20 mm holes; the 6-way of the same family (U4 Panel Hub, U3 7in driver) has Ø1.40 mm. If the pin is about 1.0 × 0.8 mm (recalled), 1.2 mm is too small and JLCPCB's THT fit would stop. Check the DORABO drawing for C2997519; if so, set Ø1.4 mm, 2.0 mm pads. Hole sizes checked in the netlists. **Closed (owner, 2026-11-29):** keep the LCSC library footprint; JLCPCB's assembly review raises it if the pins don't fit. | 1700 DC1 | Verify | Closed (owner) |
| 7.1.3 | **Turn-off hold shorter than 3.6 s.** C9 (10 µF 25 V X5R 0805) times at 6–10 V, where it keeps about 40–60 % (recalled): about 2.2–2.6 s typical. Either accept and update the docs after the bench check (1.5), or R12 150 kΩ → 220 kΩ (about 3.3–3.8 s). **Owner (2026-11-29): no board change;** measure the hold on the first board (1.5) and set the manual and Hardware Reference to the measured value. | 1700 C9, R12 | Decide | Decided (bench) |
| 7.1.4 | **Turn-off stress on Q1 / Q2.** Pressing the button with the controller on kicks Q1's gate through C10 to about −11 V (VGS about −21 to −23 V against ±20 V), and Q2 discharges C10 with a few amperes for microseconds (2N7002 pulse about 0.8 A, recalled). Small energy, failure unlikely. Fix: 1 kΩ in series with C10 (C21190), or a 12–15 V Zener gate to VIN; else scope Q1's gate on the first board. **Owner (2026-11-29): no board change;** scope Q1's gate-source at turn-off on the first board; if it goes past −20 V, add the series resistor at the next revision. **Owner (2026-12-05): fix it before ordering (13.1).** | 1700 Q1, Q2, C10 | Decide | Superseded by 13.1 |
| 7.1.5 | **L293DD inputs float during reset and programming** (SPEED and the direction inputs have no pull-down); the motor is more likely braked than driven. Optional: 10 kΩ 0402 SPEED to GND. **Owner (2026-11-29): add it** in Throttle Rev E: 10 kΩ 0402 (UNI-ROYAL 0402WGF1002TCE, C25744, the board's existing 10 kΩ, JLCPCB basic) from SPEED (U9 pins 1 / 11) to GND, near U9 or the ATtiny's PC0. | 1870 | Optional | Done (1870 Rev E, R22) |
| 7.1.6 | Notes, no change needed now: pours and planes stop 0.257 mm from the outline (pull back 0.4–0.5 mm optionally, all central boards); via-in-pad under the CH334F pads and the Q1 tab (closed 2026-12-05: JLCPCB fills and caps vias on 6-layer boards by default, KC-01-1702 Rev E note 3, 12.1); 1900 microSD DAT1/DAT2 float and the shell is not grounded; 1910 bottom silkscreen line across U3's pads (JLCPCB clips it); 1700 EMC2101 remote-sensor input has no 2200 pF capacitor (added in Control Module Rev E, 13.2); the 7in drivers without a DFPlayer have no load on 3V3 (same as 1.8, bounded to about 3.6 V by R12; add a bleeder on a future revision). | various | Note | — |

### 7.2 Panels and hardware

| # | Change | Where | Severity | Status |
|---|---|---|---|---|
| 7.2.1 | **7in touch glass taller than the spacers.** The ER-TFT070A2-6-5633 capacitive-touch outline (datasheet p. 9, read) puts the glass top 5.2 ± 0.3 mm above the display board (3.6 mm without touch); the 4 mm spacers (93657A205) leave 4.0 mm, so the glass would sit about 1.2 mm into the panel. The model uses the no-touch display. Fix: 6 mm spacers and M3 × 16 screws (the driver boards sit 2 mm deeper: re-check clearance). Confirm against the original build if it used these displays. **Owner (2026-11-29): 6 mm spacers and M3 × 16 screws** (replace 93657A205 4 mm with **93657A209** 6 mm nylon spacers, owner, and 90116A160 M3 × 14 with M3 × 16 **92000A126** on the four displays, 4 each); driver clearance 2 mm deeper re-checked (2026-11-29): no new contact, closest 1.48 mm (B1 stack to an internal-brace bracket). Update KC-01-1910 item 5, KC-01-1020 / 1040 and Tables 19-1 / 21-1. | A1, B1; KC-01-1910, 1020, 1040; Table 21-1 | Must fix | Done (KC-01-1910 Rev D, 1020 Rev D, 1040 Rev C, manual r22) |
| 7.2.2 | **Fader slot too tight.** Slot 2.0 × 110 mm; the model's slider top is 1.98 × 11.15 mm and rises into the slot, 0.01 mm a side, and runs 0.57 mm past the slot end at full travel. Fix: 3.0 × 112 mm, centred at (52, 89) in the production file. Check against the throttle handle on the sample. **Owner (2026-11-29): cut 3.0 × 112.0 mm, centred at (52.0, 89.0) as now** (Y 33.0–145.0), in the A2 production file and the Fusion model. | A2 | Must fix | Done (KC-01-1031 Rev C) |
| 7.2.3 | **Joystick screws (3.2.2) too short with the seal.** M2 × 12 threads 2 mm into the stick body in the model, 1 mm with the 4 mm ring and 4 mm seal. Use M2 × 16 flat head (or × 14), or leave the seal out. The model's ring and seal sit inside the panel and differ between A2 and B2. **Owner (2026-11-29): seal fitted, M2 × 16 flat (countersunk) head**, 8 (4 per stick). The M2 screws come with the joystick (owner): no separate line item; check that the supplied screws give at least 3 mm of thread with the 4 mm ring and seal (M2 × 14 or longer), else buy M2 × 16 flat head. | A2, B2; KC-01-1030, 1050 | Should fix | Decided (supplied with the joystick; check length on arrival) |
| 7.2.4 | **2in window off the active area.** Window 30.6 × 40.0 mm, centred 0.69 mm from the active area (30.6 × 40.8 mm, offset 2.91 mm toward the header): about 1.1 mm (9 rows) hidden at one end. Fix: 31.0 × 41.2 mm centred at (143.5, 140.3). **Owner (2026-11-29): adopted.** Panel coordinates (origin lower-left of the 425 × 270 panel, Y up): now X 128.2–158.8, Y 121.0–161.0; new X 128.0–159.0, Y 119.7–160.9 (lower edge down 1.3 mm, upper edge, at the display's pin-header end, down 0.1 mm, each side out 0.2 mm). In the Illustrator file's frame (Y down from the panel's top edge): centre (143.5, 129.0) → **(143.5, 129.7)**, W 31.0, H 41.2; edges Y 109.1–150.3, X 128.0–159.0. | A2 | Should fix | Done (KC-01-1031 Rev C) |
| 7.2.5 | **Ponoko colours.** Cuts are red 0.353 mm strokes, the outline is black 0.176 mm, engraving blue fill (CMYK). Map black to cut at upload (or make the outline red). Otherwise the files pass: closed paths, outlined text, no duplicates, webs ≥ 2.36 mm, no kerf offset needed. **Owner (2026-11-29): files unchanged; map black to cut at the Ponoko upload** and check the preview shows each outline cut (noted in the four panel READMEs). | all four panels | Should fix | Decided (at upload) |
| 7.2.6 | 2in display screws M3 × 10 engage 2.8 mm; M3 × 12 gives 4.8 mm. **Owner (2026-11-29): M3 × 12, 92000A122**, 4. Stack from the panel top: panel 3, spacer 3, display board 1.2, standoff 7.2–18.2, driver board 18.2–19.8; panel-side tip at 12.0, board-side M3 × 5 tip at 14.8: 2.8 mm apart, no interference, provided 94868A720 is tapped through or at least 5 mm per end (else M3 × 11). | A2; KC-01-1030 | Should fix | Done (KC-01-1030 Rev D, manual r22) |
| 7.2.7 | Add to the 2.1 / 2.2 test-fit: the ABORT LA38's thread must clamp 5 mm (2 mm ring + 3 mm panel) with its nut; the toggle guards' Ø11.95 holes overlap the toggles in the model. | A2, B2 **Closed (owner, 2026-11-29): already fitted on 3 mm panels.** | Check | Closed (owner) |
| 7.2.8 | Speaker lead lengths are not given anywhere: about 25 and 45 cm (if the Annunciator is the left driver). **Closed (owner, 2026-11-29): the speakers' own JST-PH leads reach** (as built); Table 23-1 to say "speaker's own lead" at the next manual revision. | Table 21-1 / 23-1 | Decide | Closed (owner) |

### 7.3 Firmware and bench checks

| # | Item | Severity |
|---|---|---|
| 7.3.1 | **Audio is in no power budget.** Each 7in driver's PAM8302A (5 V) and DFPlayer (from the 600 mA AP2112K, 3.3 V, near the DFPlayer's 3.2 V minimum) drive 4 Ω speakers: worst case about 1.6 A on one 1.2 A MPM3610 (recalled). Cap R10's trim and the DFPlayer volume; bench-measure both rails at full brightness and capped volume. | Done (firmware 2026-12-05: RGB cap 96/255, DFPlayer volume cap 8/30; bench check of the rails remains) |
| 7.3.2 | **RST has no consumer.** No display sketch reads `KCM_I2C_RST_PIN` and the master never calls `boardDisplayReset()`. Either use it (pull low, then release: the display's /RESET is open collector, so pin 35 should go to input, not drive high) or drop the claim from the docs. | Done (master 0.11.0 pulses RST at start-up and MSTR RESET; 7in drivers restart I2C/display state on it) |
| 7.3.3 | Safe lines (master pins 31, 8, 35, 34) are plain `INPUT` (`boot.cpp`); use `INPUT_PULLDOWN` like the INT lines so an unplugged cable doesn't float ABORT / STAGE. | Done (master 0.11.0: safe lines INPUT_PULLDOWN) |
| 7.3.4 | I2C sink current with the Teensy (22 kΩ ×5, recalled) and XIAO internal pull-ups: about 2.9 mA as planned, 3.5 mA with every slot (1.3 says 3.0). Keep the SDA low-level bench check; disabling the internal pull-ups is optional. About 5.1 m of ribbon on SDA_BUS (600–800 pF estimated) and the bus now relies on the LTC4311: scope the far slots. | Bench |
| 7.3.5 | Turn-on inrush into about 220 µF of converter inputs: VIN dips to about 5–6 V; check the latch holds on the first press. | Bench |
| 7.3.6 | Throttle programmed unpowered: the programmer's 5 V back-feeds about 4.3 V onto the 12 V node, so the 9 V converter may start (1.10 said the 9 V rail stays off). Check +12V and +9V with only the programmer; if +9V comes up, program the Throttle in its slot (UPDI and GND only). | Bench |

### 7.4 Documents

| # | Correction | Where | Status |
|---|---|---|---|
| 7.4.1 | INT divider and pin per module (not "PA1, R5/R6"): Button / Wide R29/R30, Joystick R9/R10, 7-Segment R5/R10 on PC0, Dual Encoder R6/R7, Throttle R10/R11 on PA5; idle level about 3.1 V where the BAT54C remains. §13.1 "must not include I2C pull-ups" contradicts 1.3. | Hardware_Reference §8.2, §13.1, §13.4 | Done (Hardware Reference 2.20) |
| 7.4.2 | Button Module CN1 swap (3.2.6) is also in §5.4. | Hardware_Reference §5.4 | Done (Hardware Reference 2.20, Inventory 1.1, manual r22) |
| 7.4.3 | Hardware_Inventory has no review-1 changes and pre-renumbering designators (Throttle R23/C2 → R4/C3, 7-Segment R19 → R3, Dual Encoder R1/C1 → R3/C2), yet is named the authority. | Hardware_Inventory §5.4, §5.6, §5.8 | Done (Inventory 1.1) |
| 7.4.4 | Source READMEs, "Board V2.1" sections: 1840, 1860, 1870 old designators; 1800/1810/1830 `R3$CBB15` → `R3$CBB14`; Throttle "VR1 is in the EasyEDA BOM". | KC-01-18x0 READMEs | Done |
| 7.4.5 | PWB layer notes copied from other boards: 1812 "CN1 / CN2" (U16/U17); 1832 and 1842 "twelve PB26 switches", "CN1 / CN2"; 1872 "only the two encoders SW1, SW2". 1831/1833: 5 V converter on sheet 2, not 3. **Owner (2026-11-29): new revisions; 1872 corrected in Throttle Rev E; released 1810 Rev D, 1830 Rev F, 1840 Rev D.** | drawing JSON, re-issue | Done (released) |
| 7.4.6 | KC-01-1014 note 3 still names the 4259. **KC-01-1014 Rev B released (owner, 2026-11-29); 1010–1013 stay at Rev A.** | KC-01-1010 JSON, README, re-issue | Done (released) |
| 7.4.7 | Table 20-1 orders 2 "USB-C panel cable" assemblies the 4218 replaces, and uses KC-01-1710 / 1730 for 1712 / 1732. Hardware_Reference §10.3/§10.4 and Expansion_Module_Spec describe a feedthrough plus cable, not the 4218. | manual, Hardware_Reference, Expansion spec | Done (Hardware Reference, Expansion spec, manual r22) |
| 7.4.8 | Programming: 14 module READMEs still say jtag2updi; manual §11.3 and the READMEs power the module with the programmer connected; add "on a powered module connect UPDI and GND only" (1.10). | module READMEs, manual §11.3 | Done (READMEs, manual r22 §11.3) |
| 7.4.9 | Throttle README pin map / "4 discrete LEDs"; button-module READMEs (KerbalButtonCore etc.) describe V2.0 parts (discrete LEDs, U14–U16, P2–P4, BUTTON01–12); Kerbal7SegmentCore designators; KCM_Touch.h R3/R4 → R5/R6, KCM_DFPlayer.h "U8"; README "Hardware:" lines → V2.1. | Software READMEs and comments | Done |
| 7.4.10 | Power_Budget v1.3: no fan rows, display drivers count the panel only (about 0.3 A at 12 V missing), Ctrl Module overhead about 70–120 mA not 50, mode selector on UI Ctrl, no review-1 update; every slot filled is about 10.3 A (an I2C sizing case only). Also 7.3.1. | Power_Budget | Done (Power Budget 1.4); bench values pending |
| 7.4.11 | Manual front matter: Revision A / Nov 9 / "V2.0 hardware", no r17–r21 history; List of Tables still shows the old 21-1, 21-2 and "Configuration Baseline"; Table 27-1 cites Hardware Reference 2.15; Table 18-1 says A1 is etched (it has no engraving); Table 21-1 "DISPL" → DISP; Figure 17-1 "3–4 s". | manual | Done (manual r22, Revision B); KC-01-1030 item 19 says DISPL, which is now the name everywhere: the owner kept the engraved DISPL and RST, and the manual and developer documents follow them (2026-12-28) |
| 7.4.12 | Hardware_Reference cross-references: I2C spec 2.21 → 2.23, Module UI 6.3 → 6.7, Expansion spec 0.9 → 0.10 (§15 #4 still argues against v0.3), the retired "Expansion Routing Board", address range 0x20–0x2E vs the spec's 0x20–0x2D, EXT bus roles reversed in §8.1/§8.4 (the Ctrl Module is master), §5.5 encoder header pin 1 is 3.3 V on the expansion board, §7.3 VIN–VUSB pad (do not cut; a Teensy plugged straight into a PC ties its VBUS to the 5 V rail), §7.4 upstream USB-C D+ A6/B6 = DPU (hub pin 15), D− A7/B7 = DMU (pin 14). Annunciator and Info Display 2 slots P2–P4 have no working INT: document as unusable. Add the review-1 bench checks to §15 and Table 25-1. | Hardware_Reference, manual | Done (Hardware Reference 2.20; manual Table 25-1, Revision B) |
| 7.4.13 | Module_UI_Reference lines 306, 309, 950, 964 and the wiring-diagram generators still show the V2.0 Dual Encoder (1850 carriers, safe terminal); extends 3.2.5. | Module_UI_Reference, assets | Done (Module UI 6.8, wiring figures, manual r22) |
| 7.4.14 | Expansion board KC-01-2702 (draft, not in this order) still has EN tied to 12 V and 4.7 / 10 µF; carry 1.1–1.2a over when it is revised. | KC-01-2700 | Done (KC-01-2702 Rev A, 2026-12-21, section 15) |
| 7.4.15 | The STEP still has the Rev C Control Module (barrel jack); the Rev D terminal area, screwdriver access and wire run were checked clear. Update the model at the next export. | KC-01-1000 STEP | Done (STEP updated by the owner, 2026-11-29; checked clear, 7.5.6) |

### 7.5 Final assembly check (2026-11-29 STEP)

Review 1's clash run repeated on the owner's full KC-01-1000 STEP of 2026-11-29: 1,586 of 1,588 part
pairs done (the two fan-screw-through-fan pairs timed out; intended). Detail in the review-2
mechanical notes. **No new interferences**: every overlap over 0.5 mm³ was in the 2026-11-27 model
at the same volume.

| # | Finding | Where | Status |
|---|---|---|---|
| 7.5.1 | Resolved in the model: fader slot (7.2.2, 0.50 mm a side, 0.43 mm at the ends); 2in window (7.2.4, matches production); M3 × 12 2in screws engage 4.8 mm (7.2.6); 7-Segment M3 × 6 engage 3.0 mm (3.2.9); keycap gaps 0.60–0.78 mm (2.3); joystick 33.0 mm pattern, screws centred with 0.5 mm all round (2.4). | A2, B2 | Confirmed |
| 7.5.2 | 7in displays (7.2.1): 6 mm spacers and M3 × 16 (5.4 mm engagement) are in the model, but the 1.6 mm touch-glass stand-in plate is not in the export; the model gives 2.6 mm display to panel; from the datasheet's 5.2 mm glass height the real gap is about 0.9 ± 0.3 mm. Drawing-only (no display model exists); check on the first fit. **Owner (2026-12-05): close it with a foam gasket, spacers stay 6 mm (10.1).** | A1, B1 | Done (gasket, 10.1); check on fit |
| 7.5.3 | **Throttle handle over the screw heads.** The handle's underside passes 0.45 mm over the two M3 × 6 ULP screw heads (Y 29 and 149) at the ends of travel; in the old model too. Check on assembly; if it rubs, raise the handle about 1 mm or recess the heads. | A2 Throttle | Check on fit |
| 7.5.4 | Joystick screws and seal (7.2.3): the model still has M2 × 12 with 2 mm engagement and the seal / ring overlapping the panel (1,056–1,743 mm³, X-3). Decided: supplied screws, length checked on arrival. Model only. | A2, B2 model | Model only: errata E-3 (KC-01-1000 README) |
| 7.5.5 | Model leftovers that repeat in every clash run: internal brace about 0.18 mm proud into A1 / B1, fan frames 0.2 mm into the back panel, A2 model panel still has Ø2.5 2in and Ø3.6 Throttle holes (production Ø3.2), LA38 body into A2 (X-7), toggles and guards (2.2, X-12), mode selector (2.1). Production files unchanged on 2.1 and 2.2 (decided: test fit). | Fusion model | Model only: errata E-1, E-2, E-4 to E-6 (KC-01-1000 README); the A2 holes are fixed (14.7) |
| 7.5.6 | DC1 screw terminal (Control Module Rev D, 7.4.15): nothing within 1 mm; screwdriver access from above and the run to the back panel clear. | KC-01-1000 STEP | Closed |

---

## 8. After the reviews (2026-12-05)

Items raised by the graphics, label and SD-card work of 2026-12-05. That work is done and merged:
vector logos, the manual's cover and page art, vector title blocks on every drawing (re-issued at
the same revisions), body globes from the KSP wiki, per-display standby screens and the Sys Info
splash, rear and internal labels with US Letter print pages, one SD card image for the displays
plus the DFPlayer voice card, the separate display references archived (manual chapter 4), and the
manual at Revision B.

| # | Item | Where | Status |
|---|---|---|---|
| 8.1 | **Rear label rating.** The nameplate and DC IN label read INPUT 12 V DC, 8 A MAX (owner, 2026-12-05: the peak draw is above 5 A), while the Adafruit 5607's 5.5 × 2.1 barrel is about 5 A class (section 4) and the manual's Table 17-1 says so. Confirm the rating to print, or change the input connector | `Documents/Labels/Rear`, Table 17-1 | Done (9.1): 8 A MAX stands |
| 8.2 | KC-01-2713 and 2714 (Expansion Keyboard BOM and placement, draft) were not re-issued with the vector title blocks: their BOM's part C3347 is missing from the drawing tool's parts list (`Documents/Drawings/tools/parts.json`) | KC-01-2710 package | Done (KC-01-2713 / 2714 Rev A, 2026-12-24, section 16: vector title blocks, C3347 from `parts.json`) |
| 8.3 | Firmware of 2026-12-05 not yet run on hardware: RST restart, alarm thresholds under load, the brightness and volume caps, the standby and splash files from the cards, the 100 kHz option | firmware | Bench |
| 8.4 | Internal labels carry the I2C address, panel, slot and INT line of each board, from Hardware Reference §8.3; check one panel against the build before fitting them | `Documents/Labels/Internal` | Bench |
| 8.5 | The repository's social preview image is not set (GitHub has no API for it) | GitHub settings | Done (owner, 2026-12-07: custom image set; the repository page's og:image is served from repository-images.githubusercontent.com) |
| 8.6 | Manual Revisions C, D and E (2026-12-05) folded into Revision B, December 5, 2026 (owner) | manual | Done (PR #134) |

## 9. 12 V input (2026-12-05)

The question behind 8.1 was the rear input's rating. The supply (10 A), the Control Module's DC1
(12 A terminal), the soft latch and the 12 V distribution are all good for 10 A; the limit was the
Adafruit 5607 barrel jack (5.5 × 2.1 mm, no published rating, about 5 A class). With the
expansion powered from the console, the peak is about 8.0 A (Power Budget v1.6).

| # | Item | Where | Status |
|---|---|---|---|
| 9.1 | **Rear 12 V input: Tensility 10-06256 in a printed bezel (owner, 2026-12-05).** A 5.5 × 2.5 mm panel-mount jack (54-00402) rated 10 A at 48 V (the maker's operating rating, 20 % below its maximum), with 305 mm 18 AWG leads, red to the centre. It takes panels 1.5–4.5 mm, so it is held in a Ø22.70 back-panel hole (with its 21.2 mm flats) by the printed bezel KC-01-1015 (bezel and ring nut, `Documents/Drawings/source/KC-01-1015`). Leads to DC1 in 0.75 mm² ferrules. The supply plug must be 5.5 × 2.5 mm: the owner's ALITOVE 12 V 10 A is (retailer listings; its listing suggests loads under 96 W). Each half is rated on its own, not as a pair, so the first build gets a heat check. The rear labels' 8 A MAX stands (closes 8.1). Firmware current caution and warning stay at 4.5 / 5 A until the heat check. Considered and not taken: a 4-pin DIN input with a Mean Well GST160A12-R7B; a Switchcraft ST10U, rated only with its own S10 plug; generic "10 A" jacks rated by the seller only. | KC-01-1014 Rev C (note 3, which now also gives the holes' flats); KC-01-1000 Rev D (items 12, 42, 43; cable table; step 3); KC-01-1015 (new); Hardware Reference 2.22 §6.1; Power Budget 1.6; wiring figures | Done (drawings); print and fit, heat check on the first build |
| 9.2 | Manual (Revision B): Table 17-1 input connector, Tables 20-1 / 21-1 parts, Table 23-1 power lead, the wiring figures | manual | Done (manual of 2026-12-07, Revision B) |
| 9.3 | Fusion model: replace the 5607 with the 10-06256 and the bezel at the next export (`KC-01-1015_Assembly.step`) | Fusion | Done (export of 2026-12-06: jack and bezel KC-01-1015 in the model, checked in 14.1) |

## 10. 7in display gap (2026-12-05)

The 6 mm spacers (7.2.1) leave the touch glass 0.8 ± 0.3 mm behind the panel (0.4 to 1.2 mm with
the spacers' tolerance), and the gap shows round the window at an angle (7.5.2).

| # | Item | Where | Status |
|---|---|---|---|
| 10.1 | **Foam gasket, spacers stay 6 mm (owner, 2026-12-05).** New part KC-01-1016 (`Documents/Drawings/source/KC-01-1016`): a 1.5 mm black extra-soft urethane frame (PORON 4790-92 or equal, at or under about 20 kPa at 25 %), 160.3 × 92.0 mm outside, 2.4 mm wide, adhesive on the panel side only. It sits round each window with its inner edge 0.6 mm outside it, stays at least 0.45 mm inside the glass, and is compressed 18–75 % across the tolerance range. Four per controller. Considered and not taken: 5 mm spacers, which put the glass 0.1 mm clear to 0.5 mm into the panel and can press it hard when a display is tall (safe only shimmed to each display); a flush-mount panel revision, which needs a window about 166 × 101 round the TFT body, leaves a 0.85 mm seam round the glass, puts the screw heads about 1.1 mm from the window on 2.1 mm acrylic webs, and may meet the display's flex tails at the top edge. | KC-01-1016 (new); KC-01-1020 Rev E (item 6, note 5); KC-01-1040 Rev D (item 5, note 4) | Done (drawings); cut and fit on the first build |
| 10.2 | Manual (Revision B): Tables 19-1 / 21-1 parts (the gaskets), and the display fitting step | manual | Done (manual of 2026-12-07, Revision B) |

## 11. Parts availability (2026-12-05)

| # | Item | Where | Status |
|---|---|---|---|
| 11.1 | **Button and Wide Button shift registers: Nexperia 74HC165PW,118 (owner, 2026-12-05).** The TI SN74HC165PWR (LCSC C43420) was short of stock at JLCPCB. Replaced by the Nexperia 74HC165PW,118 (C80696, in stock): the same 74HC165 function, pinout, TSSOP-16 footprint and 2–6 V supply. Considered and not taken: the TI SN74HCS165PWR (C2867845), Schmitt-trigger inputs at about three times the price, no gain with switch inputs on 10 kΩ pull-downs and firmware debounce; it stays the fallback. Two per Button Module (U16, U17), three per Wide Button Module (U18–U20), 16 per build. | KC-01-1803 Rev D, KC-01-1813 Rev E; BOM and pick-and-place CSVs; `tools/parts.json` | Done (drawings); swap the part in the two EasyEDA projects at the next export (owner). The manual does not name the part |

## 12. PCB fabrication choices (2026-12-05)

From a survey of JLCPCB's current options (owner's quotes for the Button Module, 10 assembled: baseline green,
lead-free HASL, Economic $154.55; ENIG $167.95; green on Standard assembly $188.04; black, which forces Standard,
$196.04). Every board stays 1.6 mm (the stack heights and display gaps depend on it), FR-4 at the standard Tg
(TG135; nothing runs hot, so TG155 is not worth paying for), 1 oz outer and 0.5 oz inner copper. Vias: JLCPCB now
plugs vias with mask ink by default on 2- and 4-layer boards, free; no via on those boards is in a pad.

| # | Item | Where | Status |
|---|---|---|---|
| 12.1 | **Per-board fab choices (owner, 2026-12-05), in the PWB fab notes.** Assembly side from the pick-and-place files: a board with JLCPCB-fitted parts on both sides must use Standard assembly. | PWB drawings below | Done; ordered 2026-12-06 |
| 12.2 | Leaded or lead-free HASL: lead-free, as drawn (a few dollars dearer; leaded hand solder works on it). OSP not used: it does not survive the wait between JLCPCB's reflow and the hand-fitted switches and sockets. | all HASL boards | Decided |

| Board | Per build | PWB | Layers / stackup | Finish | Mask | Vias | JLCPCB assembly |
|---|---|---|---|---|---|---|---|
| Control Module | 1 | KC-01-1702 Rev E | 6, JLC06161H-3313 (USB pairs about 90 Ω) | ENIG (forced) | Green | Filled and capped | Economic, top side (check the quote accepts the 3313 stackup) |
| Control Module Extension | 1 | KC-01-1712 Rev B | 2 | Lead-free HASL | Green | Tented or plugged | Economic (through-hole connectors only) |
| Panel Hub | 2 | KC-01-1732 Rev C | 4, JLC04161H-7628 | Lead-free HASL | Green | Tented or plugged | Economic, bottom side |
| Button Module | 5 | KC-01-1802 Rev D | 4, 7628 | ENIG | Green | Tented or plugged | Economic, bottom side |
| Wide Button Module | 2 | KC-01-1812 Rev E | 4, 7628 | ENIG | Green | Tented or plugged | Economic, bottom side |
| Joystick Module | 2 | KC-01-1832 Rev G | 4, 7628 | ENIG | Green | Tented or plugged | Economic, bottom side |
| 7-Segment Display Module | 2 | KC-01-1842 Rev E | 4, 7628 | ENIG | **Black** (shows in the panel window) | Tented or plugged | Standard (display, encoder and keys on top) |
| Dual Encoder Module | 1 | KC-01-1862 Rev D | 4, 7628 | ENIG | Green | Tented or plugged | Standard (encoders on top) |
| Throttle Module | 1 | KC-01-1872 Rev F | 4, 7628 | ENIG | Green | Tented or plugged | Economic, bottom side |
| 2in TFT Display Driver | 1 | KC-01-1902 Rev D | 4, 7628 | Lead-free HASL | Green | Tented or plugged | Standard (display header on top) |
| 7in TFT Display Driver | 4 | KC-01-1912 Rev D | 6, JLC06161H-3313 or any JLCPCB 6-layer 1.6 mm (no impedance need) | ENIG (forced) | Green | Filled and capped | Standard (display header on top) |

22 boards per build: 13 ATtiny modules, 2 Panel Hubs, 5 display drivers, the Control Module and its Extension. The
Encoder (KC-01-1852) is no longer needed (the expansion's encoder is on its keyboard PCB from KC-01-2712 Rev A), and the Expansion Unit and Keyboard (KC-01-2702, 2712) are decided
when they are ordered. JLCPCB makes at least 5 bare boards of a design and assembles at least 2, so a board needed
once comes with assembled spares.

## 13. Board changes before ordering (2026-12-05)

The expansion link is settled as a Cat6 cable carrying 12 V on one wire and all five signals (owner, 2026-12-05;
pin layout below), with USB kept on its own USB-C cable through the 4218s. The owner is taking the Control Module
and the Control Module Extension through one more revision each before ordering, item by item.

Cat6 pin layout (both ends, straight through): pair 4/5: pin 4 +12 V (V_12), pin 5 GND; pair 1/2: pin 1 SDA_EXT,
pin 2 GND; pair 3/6: pin 3 SCL_EXT, pin 6 RST; pair 7/8: pin 7 EXT_INT_1, pin 8 EXT_INT_2; shield to GND at the
console end only.

| # | Item | Where | Status |
|---|---|---|---|
| 13.1 | **Q1 gate protection (owner, 2026-12-05; was 7.1.4).** Add **R28, 1 kΩ 0603 (UNI-ROYAL 0603WAF1001T5E, LCSC C21190)** in series with C10: C10 pin 2 moves to a new net that goes through R28 to the Q1 gate net (Q1.1, C8.2, Q2.3, R6.1). Place R28 beside C10 (C10 at X 36.4, Y −27.1; Q1 gate net at C8 / R6). It limits the current when the button is pressed with the controller on, so Q2 holds the gate instead of the 1 µF kick driving it to about −11 V (VGS about −21 to −23 V against ±20 V), and it limits Q2's discharge pulse. Turn-on still works: R28 × Q1's input capacitance is a few microseconds; the turn-off hold time (C9, R12) is unchanged. | KC-01-1700 Rev E: schematic, layout | Done (Control Module Rev E, export 2026-12-05) |
| 13.2 | **EMC2101 remote-diode filter (owner, 2026-12-05; was 7.1.6, design review 2 C-11).** Add **C24, 2.2 nF 0402 X7R 50 V (FH 0402B222K500NT, LCSC C1531)** across U5 DP and DN (pins 2 and 3), as close to U5 as it fits. Microchip recommends about 2200 pF across the remote-diode inputs; it matters only when a sensor is fitted on H4, and costs nothing otherwise. | KC-01-1700 Rev E: schematic, layout | Done (Control Module Rev E, export 2026-12-05) |
| 13.3 | Control Module Rev E release (13.1, 13.2, 13.5): new export (BOM, pick-and-place, Gerbers, netlist, schematic PDF); the drawing package goes to Rev E. The PWB fab notes issued as KC-01-1702 Rev E today (12.1) fold into that release, since nothing has been ordered. Hardware Reference §6.2, §8.4 and §15 #4, #12 updated then. | KC-01-1700 package | Done (KC-01-1700 Rev E, 2026-12-06; Hardware Reference 2.23) |
| 13.4 | Extension Rev B, in order: (1) RJ45 panel feed-through for the GX16 hole: **PENGLIN PL173 (owner, 2026-12-06)**, a round Cat6A jack-to-jack coupler with a Ø28 mm front flange that covers the Ø22.7 hole; a short patch cord runs inside to the Extension. Its thread is not stated (the drawing scales to about 22–23 mm, so likely M22): if it does not pass, file the hole's two flats from 21.20 to about 22.3–22.4 mm apart (and the round part to about 23.3 mm if it is larger than M22); the flange hides the filing. Fallback: Delock 88146 (M20 with a 25 cm lead) in a printed double-D bush; (2) RJ45 jack in place of CN2 to the pin layout above: **Ckmtw R-RJ45R08P-C000, LCSC C386757 (owner, 2026-12-06)**, 8P8C through-hole right-angle, shielded (2 shell pins, 2 pegs), no magnetics, 1.5 A / 125 V AC per contact, 30 mΩ, two optional LEDs (4 pins); pins numbered 1:1 with the plug; placed at CN2's spot facing the board edge (considered: Amphenol RJHSE-5380 C464586; Ckmtw R-RJ45R10P-B000 C386758, a 10P8C housing whose contacts are offset one position from the plug's numbering); (3) resettable fuse on the expansion 12 V: **Bourns MF-MSMF150/24X-2, LCSC C78695, 1812 (owner, 2026-12-06)**, 1.5 A hold, 3 A trip, 24 V, the Button Modules' F1, in series from V_12 to jack pin 4, next to the jack; (4) ESD protection on the five signals: **2 × TI TPD4E05U06DQAR, LCSC C138714 (owner, 2026-12-06)**, 4-channel line-to-ground clamps, 5.5 V working, 0.5 pF, USON-10, no supply pin; SDA_EXT, SCL_EXT, EXT_INT_1, EXT_INT_2 and RST, the 3 spare channels unconnected; placed right behind the jack with short ground connections (for ESD; a 12 V short onto a signal is guarded by the pinout and the fuse, not by these); (5) moved to the Control Module (13.5); (6) **shield, test points, LEDs (owner, 2026-12-06):** the jack's two shell pins straight to GND (no chassis or earth to keep it apart from; the expansion end's shell is decided with the expansion board); an unfitted 1×8 2.54 mm test header next to the jack (GND, SDA_EXT, SCL_EXT, EXT_INT_1, EXT_INT_2, RST, V_12 after the fuse, GND); the jack's LEDs unconnected (not visible from outside). Closes Hardware Reference §15 #5 (GX16 harness). | KC-01-1710 Rev B | Done (KC-01-1710 Rev B, 2026-12-06) |
| 13.5 | **EXT_INT_2 source resistor (owner, 2026-12-06; Hardware Reference §15 #4; moved from the Extension list).** Add **R29, 47 Ω 0603 (UNI-ROYAL 0603WAF470JT5E, LCSC C23182, as R15 and R17)** in series with EXT_INT_2: H2 pin 24 (the Teensy's pin 32) to R29, R29 to the net that goes on to CN2 pin 6. Place it at H2 pin 24, at the driving end, like R15 on RST. It limits the current if the expansion cable shorts or is hit by ESD while the master drives the line, and damps the ringing on the 50-pin and Cat6 run. | KC-01-1700 Rev E: schematic, layout | Done (Control Module Rev E, export 2026-12-05) |
| 13.6 | **Extension Rev B change list for the EasyEDA edit (2026-12-06).** Replace terminal CN2 (DB125-3.81-10P) with the RJ45 jack, keeping the designator **CN2** (Ckmtw R-RJ45R08P-C000, C386757), at CN2's place near X 270 with its opening facing the board edge and the front about 2.7 mm past the pin row. Today's CN2 nets: pins 1–2 V_12, 3–4 GND, 5 EXT_INT_2, 6 EXT_INT_1, 7 RST, 8 SCL_EXT, 9 SDA_EXT, 10 not connected. New CN2: pin 1 SDA_EXT, 2 GND, 3 SCL_EXT, 4 V_12_EXP, 5 GND, 6 RST, 7 EXT_INT_1, 8 EXT_INT_2; shell pins GND; LED pins not connected. **F1** MF-MSMF150/24X-2 (C78695, 1812) from V_12 to the new net V_12_EXP, next to the jack. **U1, U2** TPD4E05U06DQAR (C138714): channels on SDA_EXT, SCL_EXT, EXT_INT_1, EXT_INT_2 and RST, spare channels open, GND pins to GND with short wide connections, right behind the jack. **H1** 1×8 2.54 mm header footprint, not fitted (DNP); as built: 1 GND, 2 SCL_EXT, 3 SDA_EXT, 4 EXT_INT_2, 5 EXT_INT_1, 6 RST, 7 GND, 8 V_12_EXP (12 V at the end next to ground only). Check the jack symbol's pin numbers against the datasheet (front view: top row 8 6 4 2, bottom row 7 5 3 1) before routing. All parts on the top side, so JLCPCB still assembles in one pass. | KC-01-1710 Rev B | Done (KC-01-1710 Rev B, export 2026-12-05) |
| 13.7 | **Final assembly for the RJ45 link (owner, 2026-12-06).** Item 25 the PENGLIN PL173 coupler (B09WM84YRF) in the former GX16 hole; item 14 one hole plug; new item 44, Cable Matters 160012 1 ft shielded Cat6A patch cord, 5-pack (B0CBHM34ZL), from the coupler to Extension CN2, under the Extension-side fan (route about 200–220 mm from the assembly model). Rear port label `Port_EXPANSION` now reads "EXPANSION I/O / NOT ETHERNET" (owner, 2026-12-06; `Documents/Labels`, rear sheets and Letter pages regenerated) | KC-01-1000 Rev E; KC-01-1010 README; labels | Done |

## 14. Fusion model update (2026-12-06)

For the owner's next Fusion export; afterwards the assembly clash check is re-run and the drawing views (KC-01-1000,
1020, 1040) refreshed. Order of work: the changed parts first (14.1–14.6), then the long-standing leftovers (14.7–14.10).

| # | Item | Where | Status |
|---|---|---|---|
| 14.1 | Rear 12 V input: replace "Panel Mount - Power Plug Connector" (Adafruit 5607) with the Tensility 10-06256 in the printed bezel and ring nut (`Documents/Drawings/source/KC-01-1015/KC-01-1015_Assembly.step`); the jack itself from Tensility's model or a simple stand-in (M11 body; the web it clamps is 12–15 mm in from the outer face, the jack's face 9.5 mm in). Was 9.3 | Back panel, hole at X −195 | Done (export of 2026-12-06, a4ede3b): jack seated on the web, face 9.5 mm in; double-D web hole; ring nut on the panel; bezel flats aligned with the hole's (14.11) |
| 14.2 | Expansion port: replace "Panel Mount - GX16" (GX16-10 in a drilled hole plug) with the PENGLIN PL173 coupler: Ø28 mm × 3.3 mm flange outside, about 25 mm behind the outer face, Ø17.5 rear barrel (maker's drawing, thread not stated, about 22–23 mm). If the thread is M22, the back panel's hole flats go to 22.3 mm in the model | Back panel, hole at X 195 | Done (export of 2026-12-05): PL173 in the X 195 hole, flange on the outer face, no interference with the hole as modelled |
| 14.3 | Control Module Extension: re-import the Rev B board (EasyEDA 3D export of 2026-12-05, 2-layer): RJ45 CN2 at the board edge (X 326 in the assembly), F1, D1, D2, H1 footprint. Check the jack's height against the Extension-side fan (bottom 22 mm above the floor) and the space in front of it | Extension | Done (export of 2026-12-05): Rev B board, CN2 RJ45 at X 326; 57 mm clear of the fan, 129 mm in a straight line from the PL173 |
| 14.4 | Patch cord: a simple sweep for the 1 ft Cat6A cord (about 6 mm Ø, plug bodies about 20 mm with boots) from CN2 to the PL173, low under the fan, to confirm the route (about 200–220 mm) and the bend clearance (about 20 mm to the fan) | Between Extension and back panel | Closed (owner, 2026-12-06): cables are not modelled; the patch cord is in the parts list (item 44), the cable table and step 5, and the manual's Tables 21-1 and 23-1 |
| 14.5 | 7in displays: add the 1.6 mm touch-glass stand-in plate the export lacks (164.5 × 99.6 mm, centred on the display's hole pattern, top 5.2 mm above the display board) and the four gaskets KC-01-1016 (`KC-01-1016_Gasket.step`, 1.5 mm, on the panel's back face round each window). The gasket then shows as about 0.6 mm interference with the glass: that is its compression, not a clash | A1, B1 | Done (export of 2026-12-05): glass plates and the four gaskets; each gasket overlaps its glass by about 0.5 mm (its compression, inside the 18–75 % range) |
| 14.6 | Control Module: re-import the Rev E board (R28, R29, C24, all small SMD; no mechanical change expected) | Control Module | Done (export of 2026-12-06, a4ede3b): Rev E board in the model, R28, R29 and C24 present |
| 14.7 | A2 model panel holes to production: 2in display holes Ø2.5 → Ø3.2, Throttle holes Ø3.6 → Ø3.2 (7.5.5) | A2 | Done (export of 2026-12-05): A2 holes Ø3.2; the A2 and B2 models now also match the production files of 2026-11-29 (keycap cut-outs 19 × 18 with R1.75 corners, fader slot 3 × 112, 2in window 31.0 × 41.2, joystick holes on 33.0 mm) |
| 14.8 | Internal brace about 0.18 mm proud into A1 / B1; fan frames 0.2 mm into the back panel (7.5.5) | Brace, fans | Closed (owner, 2026-12-06): left in the model; errata E-1 and E-2 in `Documents/Drawings/source/KC-01-1000/README.md` |
| 14.9 | Joystick M2 × 12 screws with 2 mm engagement, seal / ring overlapping the panel (7.5.4); LA38 body into A2 (X-7), toggles and guards (X-12), mode selector (2.1) (7.5.5) | A2, B2 | Closed (owner, 2026-12-06): left in the model; errata E-3 to E-6 in `Documents/Drawings/source/KC-01-1000/README.md` |
| 14.10 | Hole plug (KC-01-1000 item 14): one, in the spare hole only, now the GX16's plug is gone | Back panel, hole at X 115 | Done (export of 2026-12-05): one blank plug at X 115 |
| 14.11 | Back-panel DC bezel (KC-01-1015) rotated 90° in the export of 2026-12-05: the hole's flats are left and right (X), the sleeve's flats up and down, so the thread crests cross the hole's flats (five slivers at 0° and 180°, about 0.18 mm deep, 6.2 mm³). Rotate the bezel 90° about its axis so its flats meet the hole's; the jack turns with it | Back panel, hole at X −195 | Done (export of 2026-12-06, a4ede3b): the bezel turned 90°, its flats now left and right like the hole's (the back panel's holes unchanged); the 6.2 mm³ overlap is gone. Clash check otherwise identical to the export of 2026-12-05 |
| 14.12 | Drawing views refreshed from the Fusion export of 2026-12-06: KC-01-1000 Rev F (Pt4, Pt6, Pt8, Pt10; balloons Fusion dropped drawn back), KC-01-1020 Rev F and KC-01-1040 Rev E (gaskets ballooned on a new edge view), KC-01-1030 Rev E / 1031 Rev D and KC-01-1050 Rev E / 1051 Rev D (19 × 18 keycap cut-outs, production holes; balloons relabelled to the renumbered Fusion parts lists), KC-01-1910 Rev E (touch glass). Manual Figure 2-1 redrawn from the new rear view | Drawings, manual draft | Done (KC-01-1000 sheets 1 and 2 from the rebuilt Pt1) |
| 14.13 | Manual accepted into `Documents/User/Technical_Information_Manual.docx` (Revision B; owner's review of the draft, 2026-12-07): the hardware changes of sections 9 to 14, Information Display 1.27.0 and master 0.13.0 in chapter 4, new Figure 2-1 and display renders, the THC (3.2.5) and RHC (3.4.6) descriptions in one subsection per mode with a new THC EVA figure (3-7), the ROVER MAP on Information Display 2 (3.3.1, 4.4), chapter 9 renamed Craft Configuration Checklists, Figure 17-1 at 88 %, the 0.75 mm² ferrule as B0986YNNKR. Open item 22 added: confirm the THC stick directions of Figures 3-5 to 3-7 on the bench | manual | Done; item 22 open (bench) |
| 14.14 | Top cover plate model of 2026-12-26 (owner): each speaker grille is 73 × Ø3.175 holes on a staggered 3.00 × 6.00 grid, in place of the obround opening with diamond holes; outline and A / B holes unchanged | KC-01-1060, 1061, 1000; manual | Done (2026-12-26): KC-01-1061 Rev B and KC-01-1060 Rev B with views projected from the owner's STEP files by `tools/kc_step_pages.py` (no Fusion export); KC-01-1000 Rev G from the Fusion re-exports of Pt1 and Pt11; manual Table 19-1 revisions updated (1000 G, 1060 B, 1061 B) |

## 15. Expansion Main Board Rev A (2026-12-21)

The owner's EasyEDA export of 2026-12-21 (board V2.0), released as Rev A of KC-01-2701 to 2704. The assembly drawing
KC-01-2700 stays at Rev - until a Fusion export with the new board. Not part of the order of 2026-12-06; the expansion
is not built.

| # | Item | Where | Status |
|---|---|---|---|
| 15.1 | RJ45 link at the expansion end (spec E-29): terminal block CN1 → Ckmtw R-RJ45R08P-C000 (C386757), pinout as Hardware Reference §10.2, shell pins to GND (owner's choice in the export, as the main end); 2 × TPD4E05U06DQAR (C138714) wired as on the Extension | KC-01-2702 | Done |
| 15.2 | Converter fix (7.4.14, spec E-28): EN 100 kΩ pull-ups R3, R6; 10 µF inputs C5, C7; 22 µF outputs C4, C6 | KC-01-2702 | Done |
| 15.3 | EXT_INT_1 source resistor: the first export of 2026-12-21 dropped it, the second fitted R19 as 4.7 kΩ (the master would see about 1.65 V for a low against its 4.7 kΩ pull-up); the third has R19 47 Ω 0402, UNI-ROYAL 0402WGF470JTCE (C25118) | KC-01-2702 | Done |
| 15.4 | Check of the released export: every net of the Teensy, panel header, encoder header, TCA8418, level shifter and keyboard connector is the same as Rev - (parts renumbered only); 5V and 5V_LED separate; outline unchanged (180 × 104 mm). DRC: no errors (owner, 2026-12-21; the report is not in the export) | KC-01-2700 sources | Done |
| 15.5 | Drawings: schematic crops re-mapped to the new page order; fab notes to the 2026-12-05 choices (FR-4 standard Tg; vias tented or plugged, none in a pad; ENIG, 15.7); BOM note 3 no longer names U4 as the Teensy (U4 is now the TCA8418); `parts.json` gains C25118, C386757 and C138714 | KC-01-2701 to 2704 Rev A | Done |
| 15.6 | Expansion enclosure: **a PENGLIN PL173 coupler and a short shielded Cat6 patch cord to CN1, as the main enclosure (owner, 2026-12-21)**; the coupler hole and cord length come with the enclosure (spec E-12) | Expansion enclosure | Decided; enclosure open |
| 15.7 | Finish: **ENIG (owner, 2026-12-21)** for the 0.5 mm-pitch TCA8418 and the MPM3610s, as the Button Modules; Rev - was lead-free HASL. PWB fab note 2; KC-01-2702 Rev A re-issued the same day, before any order | KC-01-2702 fab notes | Done |

## 16. Expansion encoder on the keyboard (2026-12-24)

The owner's EasyEDA exports of 2026-12-24, released as KC-01-2701 to 2704 Rev B (main board, board V2.0) and KC-01-2711
to 2714 Rev A (keyboard, board V1.0). The assembly drawings KC-01-2700 and 2710 stay at Rev - until Fusion exports with
the new boards. Not built.

| # | Item | Where | Status |
|---|---|---|---|
| 16.1 | The encoder moves from the Encoder board on H4 to the keyboard PCB as SW26, with the Encoder board's circuit (R8–R12, C27, C28). The first schematic of 2026-12-23 ran its pull-ups and push switch from the keyboard's 5 V, which would have put 5 V on Teensy pins 10, 29 and 30; the second sends 3V3 from the main board's U1 on CN pin 3 and runs them from that | KC-01-2711 / 2712, 2701 / 2702 | Done |
| 16.2 | Check of the exports: both IPC netlists match their schematics; the 34-pin connector is the same pin for pin at both ends (CN2 pin 6, LED_DOUT, is open on the main board, as before); against Rev A the main board changes only on CN2 and H1 pins 21 / 22 (ENC_A, ENC_B swapped: now Teensy pins 29, 30) and loses H4; keyboard outline 147 × 100 mm with R3 corners and six mounting holes (the Rev - notch is gone), outline closed as before. DRC (owner, 2026-12-24): main board no errors; keyboard 100 errors, all the LED pads 0.10 mm from their own cutouts (4 pads × 25 LEDs against the 0.152 mm rule), by design and accepted as in Rev - (PWB note 8) | KC-01-2700, 2710 sources | Done |
| 16.3 | Fit in the enclosure model of 2026-12-24: no interferences; encoder on the old axis within 0.25 mm, 0.5 mm radial clearance in its Ø7.5 hole; RJ45 and USB-C panel mounts 10 mm further back (about 40 mm free in front of them); Teensy USB clear for 35 mm. About 1 mm of bushing thread shows through the 3 mm panel, too little for the nut: no nut, the keyboard standoffs locate the encoder (owner, 2026-12-24; spec E-30 closed) | Expansion enclosure | Done |

## 17. Module Tester Rev A (2026-12-28)

The owner's EasyEDA export of 2026-12-28 (board V2.0), released as Rev A of KC-01-9001 to 9004 (schematic, PWB, BOM,
placement; no KC-01-9000 assembly drawing). A bench fixture, not part of the controller or the order of 2026-12-06.

| # | Item | Where | Status |
|---|---|---|---|
| 17.1 | Check of the export: BOM 30 lines, 36 parts, the same designators as the pick-and-place file; P1 matches the module connector (Hardware Reference §12) pin for pin; INA228 at 0x40; 4 layers (GND plane, switched 12 V plane), JLC04161H-7628 | KC-01-9001 to 9004 | Done |
| 17.2 | **Released as drawn (owner, 2026-12-28).** The board keeps what the controller's boards were changed for: MPM3610 EN tied to VIN without the 100 kΩ pull-up (1.1) and a 4.7 µF input (1.2); C10 straight to Q1's gate without the 1 kΩ series resistor (13.1); no I2C pull-ups of its own | KC-01-9000 README | Decided |
| 17.3 | Fab choices as the other 4-layer boards: lead-free HASL, green, vias tented or plugged (owner, 2026-12-28) | KC-01-9002 notes | Decided |
| 17.4 | `parts.json` gives C2832270 (PM254V-11-07-H85) as a male header; it is a female socket. KC-01-9003 overrides it; the released KC-01-1903 BOM takes the fix at its next revision | `parts.json`, KC-01-1903 | Open (next revision) |

## 18. Panel A2 names and label typeface (2026-12-28)

From the panel-by-panel check of the manual against the engraving artwork (issue #122).

| # | Item | Where | Status |
|---|---|---|---|
| 18.1 | **MSTR OPER / RST and DISPL (owner):** the engraving and the render are correct. The manual (Table 3-14 and every MSTR RESET / DISP mention, 18 places) and the developer documents (Hardware Reference 2.28, Hardware Inventory 1.2, I2C Protocol Specification 2.39 (2.27 on main, renumbered at the merge), Master Firmware Design, Module UI Reference 6.10) now use RST and DISPL. Reverses the DISP of 7.4.11 | manual, `Documents/Developer` | Done |
| 18.2 | Firmware strings read RESET and DISP: the master's switch table (`switches.cpp`, debug output), the Systems Information Display's switch table (`AAA_Config.ino`, SWITCH ERR screen; Sys Info Display Design §5 copies it) and the Function Control tester's prompts | `Software` | Done (2026-12-30): master 0.26.1, Systems Information Display 1.3.1, expansion 0.19.1 (checklists), the Function Control tester and the Module Tester catalog, the tester simulator; Sys Info Display Design §5 |
| 18.3 | **Label typeface (owner):** the Jost renders are adopted as they are; no Futura PT re-render. Manual Table 18-2 specifies Jost Bold / Regular for the button labels and keycap legends; the panel engraving stays Futura PT | manual, `Documents/Labels/README.md` | Done |
| 18.4 | Panel A2 render (Figure 3-3): the A/P switch showed NORM. Rebuilt on the owner's new render of 2026-12-28 (ENAB) with the callouts of the old figure, by `Documents/User/assets/make_panel_figure.py`; render, old figure and result kept in `Documents/User/assets` | manual | Done |
| 18.5 | **THC/RHC NORM / PREC (owner):** the documents are correct; the Panel B2 engraving changes OFF → NORM. The owner's production file of 2026-12-28 (`Panel_B2_Production_2026-12-28.ai`) differs from the file of 2026-11-29 in that word only (after a uniform 0.14 mm shift of the artwork on the page); KC-01-1051 Rev E shows it (sheet 2 now at 3:5), hole table unchanged | KC-01-1051 Rev E | Done |
| 18.6 | Panel B2 render (Figure 3-11): rebuilt on the owner's render of 2026-12-28 (EVA CHUTE, THC/RHC NORM) with the old figure's callouts, by `make_panel_figure.py` (a keep box restores the A of "Auxiliary", which overlaps the panel edge). The render shows HELMET, which the owner keeps (18.7) | manual | Done |
| 18.7 | **AUX CTRL B7 HELMET (owner):** written out, as on the panel render; reverses the HELM of issue #121 for this button. The label (`b2_labels.py`) is HELMET again, byte for byte the label of before #121; the manual (five places: the Auxiliary Control tables, the checkout list and the key map), Hardware Inventory, Module UI Reference, the Auxiliary Control tester and its simulator and the master's comment say HELMET. Tests: master self-test 567 checks, tester simulations pass | labels, manual, docs, tester | Done |

## 19. The 32-key keyboard (2026-12-29)

The owner's EasyEDA exports of 2026-12-28 for the Shuttle-inspired interface (`Expansion_Module_Spec.md` E-47,
`Expansion_Interface_Design.md`), released as KC-01-2710 to 2714 Rev C (keyboard, board V1.0) and KC-01-2701 to 2704
Rev D (main board, board V2.0), and re-issued at the same revisions from the owner's re-exports of 2026-12-29 (19.7). Not built, not ordered.

| # | Item | Where | Status |
|---|---|---|---|
| 19.1 | Keyboard: 32 keys in 4 rows of 8 on the 21 mm grid (SW1–SW32 row by row, D1–D32 anode on the row line, LED1–LED32 chained left to right and top to bottom with C1–C32); C33 the 100 µF; the encoder SW33 above RESUME (over the gap left of it from Rev D, 19.9) with R1–R5, C34, C35 (the Rev A circuit renumbered); 2 layers, a 5 V pour on top and GND on the bottom (4 layers in the first export); 180 × 112 mm, six mounting holes, 32 LED cutouts. The switches are soldered (owner, 2026-12-29) | KC-01-2711 / 2712 | Done |
| 19.2 | The 34-pin connector is re-pinned for COLUMN_7 (on pin 8) rather than taking pin 34. The first keyboard export alone would have put the keyboard's 5 V pins on main board Rev C grounds; the main board was re-exported to match: CN2 re-pinned, TCA8418 COL7 (pin 16) to COLUMN_7, its pull-up R11 removed | KC-01-2712, 2702 | Done |
| 19.3 | Check of the exports: the two connectors match pin for pin (main board names 5V_LED for the keyboard's 5V; CN2's LED_DOUT pin open as before); the keyboard netlist matches its schematic; against Rev C the main board changes only at CN2, U4 pin 16 and R11. DRC reports were not sent with these exports | KC-01-2700, 2710 sources | Done; DRC not reported |
| 19.4 | Fit, in the owner's `KerbSKY Complete.step` of 2026-12-28 22:27 PST: no interferences; keycaps 2.48 mm proud of the face, the screen opening 158.3 × 90 mm, the encoder body in a 16 × 16 × 1.5 mm pocket in the plate, the keyboard on 30 mm standoffs (`Expansion_Interface_Design.md` §2.4). Rechecked in the model of 2026-12-29 08:39 PST, which has main board Rev D (CN2 at x 53.0 and U4 at 60.3, as its placement file; the old 5-pin encoder header gone): no interferences, the keyboard unchanged, and CN2 now within 3.4 mm of the keyboard's CN1 along the panel (was 14.6) | Expansion enclosure | Done |
| 19.5 | Drawings: KC-01-2710 Rev C's views are projected from the keyboard card in that model (`kc_step_views.py`; the hot-swap sockets still in the model left out, as the switches are soldered), as there is no Fusion drawing of the new card; PWB at 5:4, layers and placement at 3:2 for the larger board | KC-01-2710 to 2714 Rev C | Done |
| 19.6 | Key LED power: full white on 32 keys would draw about 1.4 A at 5 V, above the key-LED MPM3610's 1.2 A, so the firmware's 0.9 A backlight cap (E-02) must stay and must count 32 LEDs when E-47 is built (spec §5.2). Done in expansion 0.12.0: `KEY_COUNT` 32, and `key_leds.cpp` scales the chain to `LED_CAP_MA` (900 mA) | Expansion firmware | Done |
| 19.7 | Re-exports of 2026-12-29, before any order, released at the same revisions (as Rev A's re-exports of 2026-12-21): the keyboard is rerouted on **2 layers** (5 V pour on top, GND on the bottom; 46 vias, was 113) and both connectors swap pins 5 and 6 (keyboard LED_OUT on pin 5 and GND on pin 6; main board pin 5 open and pin 6 GND), so they still match pin for pin; the main board's routing is touched up (two more vias). BOMs and placement files are unchanged; the netlists change only at those two pins. Copper check of both exports (each layer rasterised, joined through the plated holes, against the IPC netlist): every net one island and no shorts on either board. The main board's one via named `gnd` is on the GND copper, as in the first export. DRC not reported | KC-01-2700, 2710 sources and drawings | Done |
| 19.8 | Enclosure for the 32-key panel, from the shells in the owner's `KerbSKY Complete.step` of 2026-12-29 08:39: KC-01-2011 Cover Rev B (32 key holes, the encoder hole Ø7.5 with the 16 × 16 × 1.5 mm pocket behind, display opening 158.3 × 90, no centre boss), KC-01-2012 Base Rev B (centre bar now a 6 mm plate, keyboard tabs at X 0 and ±86, Y −14.5 and −106.5), KC-01-2013 Back Rev D (no centre insert: eight inserts and eight enclosure screws). KC-01-2000 Rev C drawn from that model: 30 mm standoffs 94868A181, sixteen M3 × 10 screws (no M3 × 6), 19 items. The Stand (KC-01-2020) is unchanged. The model's ninth stand screw duplicates another (four per stand) | Expansion enclosure | Done |
| 19.9 | Keyboard **Rev D** from the owner's export of 2026-12-30 (spec E-49): one keycap colour, so the keys are in three blocks with 5 mm gaps (columns 1–3 and 8 moved; key centres 11.5 to 168.5 mm on the same 180 × 112 board) and the encoder SW33 moves 8 mm left, over the gap between key 3 and RESUME, clear of the top-right corner screw. Checked: netlist as Rev C pin for pin, every net one copper island, schematic and BOM unchanged, drill tools as Rev C, LED cutouts under the moved LEDs. Fit in the owner's model of 2026-12-30 14:27: no interference (the cover's encoder hole re-centred on the shaft and its pocket 0.85 mm clear, after the 08:32 and 14:05 models). Redrawn from that model: the cover KC-01-2011 Rev C (key holes in the three blocks; encoder hole C1 at X 65.5, its 16 × 16 × 1.5 mm pocket centred on it) and the final assembly KC-01-2000 Rev D | Keyboard, cover, assembly | Done |
