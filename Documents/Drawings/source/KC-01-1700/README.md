![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1700 Control Module: drawing sources

Source files for the Control Module drawings (assembly KC-01-1700, schematic KC-01-1701,
PCB KC-01-1702), board V2.1. Rev E (released 2026-12-06, owner) supersedes Rev D, and Rev D superseded Rev C (pre-order review
changes, same board version: no V2.1 board had been fabricated); earlier revisions and their sources are in git history. The released PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1700.json` | Drawing package config: titles, revisions, release status, notes, schematic blocks and per-sheet scales, layer colours, placement split | all drawings |
| `Fusion_KC-01-1700_Control_Module_2026-11-28.pdf` | Fusion 360 assembly drawing (owner, 2026-11-28; views at 3:5 with the Teensy fitted, parts list and balloons on page 2; its title block still shows Rev A and item 1 as KC-01-1700, the drawing uses KC-01-1702). Re-exported with F1, balloons 1 and 2 from Fusion. Lines drawn at 0.35 of Fusion's weight (`line_scale`), as on the mechanical drawings | 1700 ASSY |
| `SCH_KC-01-1701_Control_Module_2026-12-05.pdf` | EasyEDA Pro schematic export (4 pages) | 1701 SCH |
| `Gerber_KC-01-1702_Control_Module_PCB_2026-12-05.zip` | Fabrication zip as sent to JLCPCB: 6-layer Gerbers, drill files (with routed slots), probe-test data | 1702 PWB, 1704 PLACE |
| `IPC-D-356A_KC-01-1702_Control_Module_PCB_2026-12-05.356a` | IPC-D-356A netlist (units: 0.0001 in) | reference |
| `BOM_KC-01-1702_Control_Module_PCB_2026-12-05.csv` | EasyEDA BOM export (UTF-16, tab separated) | 1703 BOM, 1704 PLACE |
| `PickAndPlace_KC-01-1702_Control_Module_PCB_2026-12-05.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 1704 PLACE |
| `ProPrj_KC-01-1700_Control_Module_2026-12-05.epro2` | EasyEDA Pro project | reference |

## Rev D (review 2026-11-28)

The pre-order review changes (`Documents/Developer/Preorder_Review.md` 1.1–1.6, 1.14):

- DC1 is a 2-way 5.08 mm screw terminal, DORABO DB127S-5.08-2P-GN-S (C2997519): pin 1 +12 V (VIN), pin 2 GND, wire entry towards the top edge, silkscreen "+12V" / "GND". The Rev C jack (DC-042Z, 2.5 mm pin) did not take the 5.5 × 2.1 mm plug of the rear-panel Adafruit 5607, whose leads then went to DC1 in ferrules. Since 2026-12-05 the rear jack is a Tensility 10-06256 (5.5 × 2.5 mm, 10 A) in the printed bezel KC-01-1015, its 18 AWG leads into DC1 in 0.75 mm² ferrules (`Preorder_Review.md` 9.1); DC1 itself is unchanged. No reverse-polarity protection, by decision.
- Soft latch: Q1 IRF4905STRLPBF (C2620, 20 mΩ; was IRF9540NS), Q2 2N7002 (C8545; was AO3400A, whose ±12 V gate rating the 12 V gate drive reached), hold resistor R12 150 kΩ (C22807; was 300 kΩ) with C9 10 µF: about 3.6 s to turn off (2.7–5 s).
- MPM3610 (U1): EN pulled up from 12 V through R2, 100 kΩ (C25741), instead of being tied to 12 V (the EN pin's internal clamp needs ≥ 55 kΩ); input capacitor C1 10 µF (C3039694; was 4.7 µF), output C2 22 µF (C45783; was 10 µF).
- Power-button lamp fuse F1 (pre-order review 1.11, owner: on the board): Yageo / Brightking SMD1206B010TF (C269108), 1206 PTC, 100 mA hold, 270 mA trip, 30 V, between VCC and H1-2. H1-2 (lamp +) was switched 12 V with no fuse; H1-1, H1-3 and H1-4 are unchanged. F1 sits just above H1.
- Renumbering: the new R2 moves the Rev C R2–R26 to R3–R27. Capacitors, ICs, transistors, connectors and USB1–USB6 keep their numbers.
- Placement: the power block (Q1, Q2, U3, H1, D1, LED4, C6–C11, R4–R14) moved about 6.6–8 mm right to make room for the terminal; USB1–USB6 moved 1.0 mm in from the top edge, so their bodies now reach about to the edge rather than 1 mm past it.
- Checked against the Rev C board (IPC netlists, part by part on pads and nets): connectivity unchanged apart from the changes above; EasyEDA DRC clean (owner, export with F1); inner planes clear every plated hole of another net by at least 0.41 mm; every outer-layer pour carries one net. BOM matches the decisions.

## Board V2.1 (review 2026-11-25)

- Copper connectivity on all six layers: the 86 nets in the IPC netlist are single copper islands; no opens, no shorts.
- The EasyEDA design rule check passes (reported by the owner; no report file in the export).
- Layers: Top (components, signals, GND pour), GND plane, 3.3 V plane, GND plane, 12 V plane, Bottom (signals, GND pour); stackup JLC06161H-3313.
- Status LEDs, all 0805 at about 0.5 mA: LED1 green on V_12 (R8, 20 kΩ), LED2 blue on +5V (R9, 4.7 kΩ, new), LED3 red on V_3P3 (R10, 2.7 kΩ), LED4 yellow on VIN (R11, 20 kΩ) (Rev D numbers). V2.0 ran them at about 5 mA (2 kΩ / 270 Ω).
- Test port TP1 is a 1×5 header (C492404): 1 V_12, 2 GND, 3 +5V, 4 GND, 5 V_3P3, so no two rails are adjacent. Labelled on the silkscreen; LED1–LED3 sit below their pins.
- USB1–USB6 are vertical USB-A receptacles (C456015), numbered left to right under the silkscreen labels "USB 1" to "USB 6": hub 1 (U8) ports 1–3, then hub 2 (U9) ports 1–3 (nets D1–D6). VBUS is not connected, as on V2.0; each downstream Teensy runs from its own board.
- The shells of USB1–USB6, USBC1 and USBC2 are on GND (V2.0: not connected).
- USB-A pin order (1 VBUS, 2 D−, 3 D+, 4 GND) checked by the owner against the part's pinout (2026-11-25). The SHOU HAN drawing gives the 2.50 / 2.00 / 2.50 mm pin pitch, Ø0.95 mm pins and the pin row 2.30 mm from the shell legs, all matched by the footprint, but does not number the pins. Its shell legs are 12.90 ± 0.15 mm apart in 0.80 × 2.30 mm slots; the footprint has 13.10 mm and 0.80 × 2.20 mm.
- The connector bodies of USB1–USB6 reached about 1 mm past the top board edge in Rev C; Rev D moves the ports 1.0 mm in. Enclosure clearance for the ports, plugs and cables confirmed by the owner (2026-11-25).
- H4 (EMC2101 remote sensor header) is fitted; nothing plugs into it yet.
- Fan header CN1 is numbered 1 PWM, 2 TACH, 3 12 V, 4 GND, but its key ramp covers pins 2–4 with PWM outside, so a standard fan plug mates correctly (Hardware Reference §6.6).
- No fuse on the 12 V input, by decision (Hardware Reference §6.1).

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1700/KC-01-1700.json --out <output folder>
```

## PWB fab notes (2026-12-05, folded into Rev E)

Issued first as a PWB-only Rev E on 2026-12-05 (`Documents/Developer/Preorder_Review.md` 12.1), then folded into the
whole-package Rev E below, since nothing had been ordered. ENIG (JLCPCB offers no HASL on 6-layer boards); vias epoxy filled and capped, JLCPCB's 6-layer default, which fills the vias in the U8 and U9 exposed pads and the Q1 tab (closes `Preorder_Review.md` 7.1.6); note 8 now says the USB pairs get their 90 Ω from the JLC06161H-3313 stackup, so order that stackup (no impedance control ordered). Every board stays 1.6 mm FR-4 (standard Tg) with 1 oz outer and 0.5 oz
inner copper.

## Rev E (2026-12-06, released)

All five drawings go to Rev E; new export from the owner (EasyEDA Pro 4.1.126, 2026-12-05). Changes
(`Documents/Developer/Preorder_Review.md` 13.1, 13.2, 13.5):

- **R28, 1 kΩ 0603 (C21190), in series with C10** on the way to Q1's gate (Q1.1, C8, Q2 drain, R6). Pressing the
  button with the controller on no longer kicks Q1's gate to about −21 to −23 V against its ±20 V rating, and Q2's
  discharge pulse is limited (was 7.1.4; Hardware Reference §15 #12 closed). Placed beside C10.
- **C24, 2.2 nF 0402 X7R (C1531, an Extended part), across U5 DP / DN**, the EMC2101's remote-diode inputs, as
  Microchip recommends (design review 2 C-11). Placed between U5 and H4.
- **R29, 47 Ω 0603 (C23182, as R15 and R17), in series with EXT_INT_2** between H2 pin 24 (Teensy pin 32) and the
  50-pin CN2 pin 6 (Hardware Reference §15 #4 closed). Placed 2.8 mm from H2 pin 24.
- PWB fab notes as issued on 2026-12-05 (ENIG, filled and capped vias, 3313 stackup for the USB pairs).

Checked against Rev D: the IPC netlist differs only by these three parts (C10.2 now reaches the gate net through
R28; H2.24 reaches EXT_INT_2 through R29; C24 on DP and DN), 91 nets; the BOM and pick-and-place differ only by
R28, R29 and C24 (all top side), with no part moved. Drill counts unchanged apart from two vias at Ø0.406 (were
Ø0.305). Schematic sheets 2 and 4 drawn at 0.45 and 0.375 (were 0.465 and 0.38) to make room for the fifth
revision row. The Fusion assembly drawing (2026-11-28) is unchanged: the new parts are small SMD parts on the
same side.

