![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1710 Control Module Extension: drawing sources

Source files for the Rev B board drawings (board V2.1; Rev A, board V2.0, is in git history) of the Control Module Extension
(schematic KC-01-1711, PCB KC-01-1712, BOM KC-01-1713, placement KC-01-1714). There is no
KC-01-1710 assembly drawing. The released PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1710.json` | Drawing package config: titles, revisions, release status, notes, schematic block layout, layer colours, placement split | all drawings |
| `SCH_KC-01-1711_..._2026-12-05.pdf` | EasyEDA Pro schematic export | 1711 SCH |
| `Gerber_KC-01-1712_..._2026-12-05.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files, probe-test data | 1712 PWB, 1714 PLACE |
| `IPC-D-356A_KC-01-1712_..._2026-12-05.356a` | IPC-D-356A netlist (copper connectivity check). Exported in inch units (`UNITS CUST 0`, 0.0001 in), unlike the other boards | reference |
| `BOM_KC-01-1712_..._2026-12-05.csv` | EasyEDA BOM export (UTF-16, tab separated) | 1713 BOM, 1714 PLACE |
| `PickAndPlace_KC-01-1712_..._2026-12-05.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 1714 PLACE |
| `ProPrj_KC-01-1710_..._2026-12-05.epro2` | EasyEDA Pro project | reference |

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1710/KC-01-1710.json --out <output folder>
```

`--docs 1,2,3,4` limits the run to the schematic, PWB, BOM or PLACE drawing.
Paths in the config are relative to the config file. The Gerber zip is unpacked
for each run.

## PWB KC-01-1712 Rev B (2026-12-05, released)

Fab notes only (owner, 2026-12-05; `Documents/Developer/Preorder_Review.md` 12.1); the other drawings keep their revisions
(`doc_rev`, `doc_revisions`, `doc_date`). Vias tented or plugged (JLCPCB now plugs by default; no via is in a pad). Finish stays lead-free HASL. Every board stays 1.6 mm FR-4 (standard Tg) with 1 oz outer and 0.5 oz
inner copper.

## Rev B (2026-12-06, released)

Board V2.1, new export from the owner (2026-12-05; `Documents/Developer/Preorder_Review.md` 13.4, 13.6). The
expansion link becomes a Cat6 cable carrying 12 V and all five signals, through a PENGLIN PL173 coupler in the back
panel's old GX16 hole and a short shielded patch cord to this board.

- **CN2** is now an RJ45 jack, Ckmtw R-RJ45R08P-C000 (C386757): 8P8C, right angle, shielded, no magnetics, 1.5 A per
  contact. Pins: 1 SDA_EXT, 2 GND, 3 SCL_EXT, 4 V_12_EXP, 5 GND, 6 RST, 7 EXT_INT_1, 8 EXT_INT_2 (pairs 1/2, 3/6,
  4/5, 7/8 as twisted in the cable); shell pins to GND; LED pins not connected. It replaces the 10-way terminal
  block (DB125-3.81-10P) and the hand-wired GX16-10 harness.
- **F1** MF-MSMF150/24X-2 (C78695), 1.5 A hold, 3 A trip: V_12 to V_12_EXP, the jack's 12 V pin.
- **D1, D2** TPD4E05U06DQAR (C138714): ESD clamps on SDA_EXT, SCL_EXT (D1) and RST, EXT_INT_1, EXT_INT_2 (D2).
- **H1** 1×8 2.54 mm test header footprint, not fitted: 1 GND, 2 SCL_EXT, 3 SDA_EXT, 4 EXT_INT_2, 5 EXT_INT_1,
  6 RST, 7 GND, 8 V_12_EXP (12 V at the end, next to ground only).
- PWB fab notes as issued on 2026-12-05 (vias tented or plugged), folded into this release.

Re-exported the same day as a 2-layer board: the first Rev B export had the project set to 4 copper layers (inner-layer Gerbers G1, G2 with pads and fills), which JLCPCB would have built as a 4-layer board. The 2-layer export has the same netlist, BOM and placement; routing moved off the inner layers adds vias (13, were 6: 4 × Ø0.305, 9 × Ø0.559).

Checked against the change list: the netlist differs from Rev A only at CN2, F1, D1, D2 and H1 (every other net
unchanged); the BOM adds C386757, C138714 ×2 and C78695 (all Extended), H1 is placed but not in the BOM. New holes:
12 × Ø0.91 (jack contacts and LED pins), 2 × Ø1.9 (shield), 2 × Ø3.3 NPTH (locating pegs). The owner checked the
jack's opening faces the board edge in EasyEDA's 3D view. Schematic drawn at 0.48 (was 0.49) for the new blocks.

