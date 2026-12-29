![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-2700 7in TFT KerbSKY Unit: drawing sources

**Renamed (owner, 2026-12-25):** the unit is now titled 7" TFT KerbSKY Unit (KC-01-2701 to 2704 Rev C), no design change. The source exports (schematic PDF, Gerbers, BOM and placement CSVs) keep their file names and their own "Expansion" text until they are next exported.

Source files for the released Rev D board drawings of the Expansion Main Board
(schematic KC-01-2701, PCB KC-01-2702, BOM 2703, placement 2704; board V2.0). The package has no assembly
drawing: the 7" unit (card, Teensy, display, standoffs) is built from its parts on the module's mechanical and
assembly drawings, which carry its parts list and standoffs (owner, 2026-12-24; the Rev - KC-01-2700 drawing is
withdrawn). The released PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-2700.json` | Drawing package config: titles, revisions, release status, notes, schematic block layout, layer colours (`package_docs` 1234: no assembly drawing) | all drawings |
| `SCH_KC-01-2701_..._2026-12-29.pdf` | EasyEDA Pro schematic export | 2701 SCH |
| `Gerber_KC-01-2702_..._2026-12-29.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files, probe-test data | 2702 PWB, 2704 PLACE |
| `IPC-D-356A_KC-01-2702_..._2026-12-29.356a` | IPC-D-356A netlist (copper connectivity check, pad and net data) | reference |
| `BOM_KC-01-2702_..._2026-12-29.csv` | EasyEDA BOM export (UTF-16, tab separated) | 2703 BOM, 2704 PLACE |
| `PickAndPlace_KC-01-2702_..._2026-12-29.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 2704 PLACE |
| `ProPrj_KC-01-2700_..._2026-12-29.epro2` | EasyEDA Pro project | reference |

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Export history

- **Rev D re-issued, 2026-12-29 export** (`Preorder_Review.md` 17.7): CN2 pins 5 and 6 swapped (pin 5 open, pin 6
  GND) to match the keyboard's re-export; routing touched up (two more vias). BOM and placement unchanged. Copper check
  of all four layers: every net one island, no shorts. DRC: not reported.
- **Rev D, 2026-12-28 export, released 2026-12-29** (board V2.0; `Preorder_Review.md` 17): for the 32-key keyboard
  (spec E-47). CN2 is re-pinned to match the Rev C keyboard's CN1 (COLUMN_7 on pin 8, the column, row, 5V_LED and
  GND pins moved; ENC_A, BTN_EN, 3V3, ENC_B stay on 1–4, LED_DIN on 33); the TCA8418's COL7 (U4 pin 16) goes to
  COLUMN_7 and its pull-up R11 is removed. Checked against the Rev C netlist: no other net changes; outline unchanged.
  The schematic pages keep their layout, so the crops are as before. DRC: not reported with this export.
- **Rev B, 2026-12-24** (board V2.0; `Preorder_Review.md` 16): the encoder moves to the keyboard PCB, so header H4
  is gone; CN2 is re-pinned with ENC_A, BTN_EN, 3V3 and ENC_B on pins 1–4 (3V3 from U1 for the encoder's pull-ups);
  ENC_A and ENC_B change places on H1 (Teensy pins 29, 30). Checked against the Rev A netlist: no other net changes;
  outline unchanged. DRC: no errors (owner, 2026-12-24; the report is not in the export).
- **Rev A, 2026-12-21** (board V2.0; `Preorder_Review.md` 15): RJ45 link jack CN1 with ESD clamps D2, D3 in place of
  the GX16-10 terminal block; converter fix (EN 100 kΩ pull-ups, 10 µF in, 22 µF out); R19 47 Ω 0402 on EXT_INT_1.
  Parts renumbered. Checked against the Rev - netlist: the other nets are unchanged. The owner's DRC of this export shows
  no errors; the report is not in the export.
- **Rev -, 2026-11-23** (board V1.0): the BOM, pick-and-place and `.epro2` files were re-exported after H4 was given
  its part (XFCN PZ254V-11-05P, C492404); part positions did not change. The fabrication zip was re-exported from the
  updated project with every layer and all 411 holes geometrically identical to the first export. The DRC report of
  that export showed no issues.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-2700/KC-01-2700.json --out <output folder>
```

`--docs 1,2,3,4` limits the run to the schematic, PWB, BOM or PLACE drawing.
Paths in the config are relative to the config file. The Gerber zip is unpacked
for each run.
