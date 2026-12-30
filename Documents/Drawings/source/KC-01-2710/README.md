![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-2710 KerbSKY Keyboard: drawing sources

**Renamed (owner, 2026-12-25):** the keyboard is titled "KerbSKY Keyboard" (KC-01-2710 to 2714 from Rev B). The EasyEDA exports keep the file names and their own "Expansion" text.

Source files for the Expansion Keyboard drawings (assembly KC-01-2710, schematic KC-01-2711 and PCB KC-01-2712,
now Rev D).
The released PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-2710.json` | Drawing package config: titles, revisions, release status, notes, schematic block layout and per-sheet scales, layer colours, extra BOM lines | all drawings |
| `Views_KC-01-2710_KerbSKY_Keyboard_2026-12-30.pdf` | Left, top, front and isometric views of the Rev D card at 1:1, hidden-line projections of the keyboard card in the owner's `KerbSKY Complete.step` (2026-12-30 14:27 PST) by `tools/kc_step_views.py` (polygon algorithm, 0.05 mm). Item 3 (90000001) is the MBK keycap; the model's key top is its own shape. Item 4 is the knob (B0DTZ1ZWLK) | 2710 ASSY |
| `SCH_KC-01-2711_..._2026-12-30.pdf` | EasyEDA Pro schematic export | 2711 SCH |
| `Gerber_KC-01-2712_..._2026-12-30.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files (PTH, NPTH, vias), probe-test data | 2712 PWB, 2714 PLACE |
| `IPC-D-356A_KC-01-2712_..._2026-12-30.356a` | IPC-D-356A netlist (copper connectivity check, pad and net data) | reference |
| `BOM_KC-01-2712_..._2026-12-30.csv` | EasyEDA BOM export (UTF-16, tab separated). The key switches are not in it; the config adds them | 2713 BOM, 2714 PLACE |
| `PickAndPlace_KC-01-2712_..._2026-12-30.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 2714 PLACE |
| `ProPrj_KC-01-2710_..._2026-12-30.epro2` | EasyEDA Pro project | reference |

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Export history

- **Rev D, 2026-12-30 export** (spec E-49; `Preorder_Review.md` 19.9): the keys in three blocks with 5 mm gaps, as
  the keycaps are one colour. Columns 1–3 (SW, D, LED, C of keys 1–3, 9–11, 17–19, 25–27) move 5 mm left and
  column 8 (keys 8, 16, 24, 32) 5 mm right, so the key centres run 11.5 to 168.5 mm; column 8's diodes stay on the
  right of their switches, at 176 mm. The encoder SW33 and R1–R5, C34, C35 move 8 mm left, to 155.5 mm, over the gap
  between key 3 and RESUME. Rerouted to suit. Board, outline (180 × 112 mm), mounting holes and the 32 LED
  cutouts (now under the moved LEDs) as Rev C. Checks: the netlist is Rev C's pin for pin (377 pins); every net one
  copper island, no shorts (85 nets); the schematic and BOM are unchanged; the drill tools and hole counts as Rev C.
  In the owner's model of 2026-12-30 14:27 the card is free of interference with the cover, screws and standoffs.
  The views are re-projected from that model (the silkscreen left out, as in Rev C); the view crops and balloons of
  Rev C still fit. DRC: not reported.
- **Rev C re-issued, 2026-12-29 export** (`Preorder_Review.md` 19.7): rerouted on 2 layers (5V pour on top, GND on
  the bottom; 46 vias); CN1 pins 5 and 6 swapped (LED_OUT on 5, GND on 6), with main board Rev D's matching
  re-export. BOM and placement unchanged. Copper check: every net one island, no shorts. The stackup, layer sheets
  and fab notes are back to 2 layers; the schematic crops and the assembly views are unchanged. DRC: not reported.
- **Rev C, 2026-12-28 export, released 2026-12-29** (board V1.0; `Preorder_Review.md` 19): the 32-key keyboard for
  the Shuttle-inspired interface (spec E-47). 4 × 8 matrix, SW1–SW32 row by row with D1–D32 (anode on the row) and
  LED1–LED32 chained left to right, top to bottom, decoupled by C1–C32; C33 the 100 µF; encoder SW33 above the
  top-right key with R1–R5, C34, C35 (the Rev A circuit, renumbered). CN1 re-pinned (COLUMN_7 on pin 8); main board
  Rev D matches it. 4 layers (JLC04161H-7628: 5V plane on layer 2, GND on layer 3), 180 × 112 mm, six mounting
  holes, 32 LED cutouts. The netlist matches the schematic. DRC: not reported with this export.
  The schematic is now one larger page, so its crops are new; the encoder block masks a corner of the EasyEDA title
  block (`masks`, new in `kc_package.py`). PWB at 5:4, layer and placement sheets at 3:2 for the larger board.
- **Assembly drawing Rev C, 2026-12-29:** no Fusion drawing of the Rev C card, so the views are projected from the
  owner's `KerbSKY Complete.step`: the keyboard card's 267 solids (board, parts, switches, keycaps, encoder and knob)
  picked by their box, without the panel, the standoffs and screws, and the 32 hot-swap sockets still in the model
  (the switches are soldered), then moved so the board's corner is the origin. Balloons on sheet 2 are placed from the
  projected model points.
- **Assembly drawing Rev A, 2026-12-24:** views from the owner's Fusion export of the Rev A card with the encoder
  and its knob (item 4, B0DTZ1ZWLK, 15 × 15 mm); orthographic views now at 5:4 so the knob fits. SW26 is fitted by
  JLCPCB (it is in the BOM, C143797). Standoffs and screws are left to the module's mechanical assembly drawing.
- **Rev A, 2026-12-24** (`Preorder_Review.md` 16): the encoder SW26 (PEC11R-4220F-S0024) on the board with its
  pull-ups, filters and push pull-down (R8–R12, C27, C28), run from 3V3 sent on CN1 pin 3; CN1 re-pinned (ENC_A,
  BTN_EN, 3V3, ENC_B on pins 1–4); the outline notch filled (147 × 100 mm, R3 corners) and a sixth mounting hole.
  The netlist matches the schematic; the outline is closed as in Rev -. DRC (owner, 2026-12-24; the report is not in the export): 100 errors, all
  "SMD Pad to Slot Region" in the same footprint, each of the 4 pads of LED1–LED25 0.10 mm from its own cutout against
  the 0.152 mm rule: the reverse-mount footprint by design, accepted as in Rev - (PWB note 8). Rev -'s report counted
  50 of the same kind. No other errors.

## Review notes of Rev - (2026-11-24)

- Copper connectivity: all 64 nets in the IPC netlist are single copper islands; no opens, no shorts.
- The PTH drill file repeats all 104 small holes that are also in the via file. The drawings
  count each hole once (268 holes); JLCPCB's CAM merges duplicate hits.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-2710/KC-01-2710.json --out <output folder>
```

`--docs 0,1,2,3,4` limits the run to the assembly, schematic, PWB, BOM or PLACE drawing.
