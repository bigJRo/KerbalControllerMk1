![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-9000 Module Tester: drawing sources

Source files for the Rev A board drawings (board V2.0; first issue 2026-12-28) of the Module Tester, the bench fixture
for bringing up and testing a module on its own (schematic KC-01-9001, PCB KC-01-9002, BOM KC-01-9003, placement
KC-01-9004). There is no KC-01-9000 assembly drawing. The released PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-9000.json` | Drawing package config: titles, revisions, release status, notes, schematic blocks, layer colours | all drawings |
| `SCH_KC-01-9001_..._2026-12-28.pdf` | EasyEDA Pro schematic export (3 pages: main sheet, 5 V converter, 3.3 V regulator) | 9001 SCH |
| `Gerber_KC-01-9002_..._2026-12-28.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files, probe-test data | 9002 PWB, 9004 PLACE |
| `IPC-D-356A_KC-01-9002_..._2026-12-28.356a` | IPC-D-356A netlist (copper connectivity check). Inch units (`UNITS CUST 0`, 0.0001 in) | reference |
| `BOM_KC-01-9002_..._2026-12-28.csv` | EasyEDA BOM export (UTF-16, tab separated) | 9003 BOM, 9004 PLACE |
| `PickAndPlace_KC-01-9002_..._2026-12-28.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 9004 PLACE |
| `ProPrj_KC-01-9000_..._2026-12-28.epro2` | EasyEDA Pro project | reference |

The export files were renamed to the repository convention; their contents are as exported by the owner on 2026-12-28.

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number. `bom_parts` in the config describes C2832270
(PM254V-11-07-H85) as the female socket header it is, for this board only.

## The board

- 86 × 120 mm, 4 layers on the JLCPCB JLC04161H-7628 stackup (the EasyEDA project's layer setup): Top (every part),
  GND PL 1 (GND plane), 12V PL (12 V plane, the switched supply after the shunt), Bottom (signals, 3V3 pour).
- 12 V in on DC1 (2.5 mm centre pin), switched by a soft latch (push-button SW1, P-MOSFET Q1, N-MOSFET Q2),
  measured by an INA228 (U3, address 0x40, 15 mΩ shunt R3), then to the module connector P1 pins 1–4.
- 5 V from an MPM3610 (U1) for the XIAO, 3.3 V from an AP2112K (U2) for P1 pin 9, the INA228 and the display.
- Seeed XIAO RA4M1 on H2 / H3 and the display on the 2×20 header H1, both fitted by the builder and not in the BOM.
- P1 follows the module connector pinout (Hardware Reference §12): checked against the IPC netlist.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-9000/KC-01-9000.json --out <output folder>
```

`--docs 1,2,3,4` limits the run to the schematic, PWB, BOM or PLACE drawing.
Paths in the config are relative to the config file. The Gerber zip is unpacked
for each run.

## Rev A (2026-12-28)

First issue, from the owner's EasyEDA export of 2026-12-28 (board V2.0). Checked: BOM 30 lines, 36 parts, the same
36 designators as the pick-and-place file; 160 vias, 70 header holes, 4 mounting holes (Ø3.2 plated, no net);
DC1's pins 1 and 2 are routed 0.9 mm slots. The schematic's title blocks keep their EasyEDA dates (2026-05-23/24).

Released as drawn (owner, 2026-12-28; `Documents/Developer/Preorder_Review.md` 17). The pre-order review changes made on the
controller's boards are not on this board:

- U1 EN (pin 17) is tied straight to IN, without the 100 kΩ pull-up (`Preorder_Review.md` 1.1), and C1 is 4.7 µF,
  not 10 µF (1.2).
- C10 drives Q1's gate directly, without the 1 kΩ series resistor added on the Control Module (13.1).
- No I2C pull-ups on SDA_BUS / SCL_BUS: the Control Module has 4.7 kΩ to 3.3 V; here the bus relies on the XIAO, the
  display or the module under test.

Fab choices as the other 4-layer boards (owner, 2026-12-28): FR-4 1.6 mm, lead-free HASL, green solder mask, vias
tented or plugged, none in a pad.
