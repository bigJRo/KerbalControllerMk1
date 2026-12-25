![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)


**Renamed (owner, 2026-12-25):** the keyboard is now titled "KerbSKY Keyboard" (KC-01-2710 to 2714 Rev B), no design change. The source exports (schematic PDF, Gerbers, BOM and placement CSVs, Fusion assembly drawing) keep their file names and their own "Expansion" text until they are next exported.
# KC-01-2710 Expansion Keyboard: drawing sources

Source files for the Expansion Keyboard drawings (assembly KC-01-2710, schematic KC-01-2711 and PCB KC-01-2712,
all Rev A).
The released PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-2710.json` | Drawing package config: titles, revisions, release status, notes, schematic block layout and per-sheet scales, layer colours, extra BOM lines | all drawings |
| `Fusion_KC-01-2710_..._2026-12-24.pdf` | Fusion 360 assembly drawing of the Rev A card (views and parts list). Item 3 (90000001) is the MBK keycap; the model's key top is a placeholder shape. Item 4 is the knob (B0DTZ1ZWLK) | 2710 ASSY |
| `SCH_KC-01-2711_..._2026-12-24.pdf` | EasyEDA Pro schematic export | 2711 SCH |
| `Gerber_KC-01-2712_..._2026-12-24.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files (PTH, NPTH, vias), probe-test data | 2712 PWB, 2714 PLACE |
| `IPC-D-356A_KC-01-2712_..._2026-12-24.356a` | IPC-D-356A netlist (copper connectivity check, pad and net data) | reference |
| `BOM_KC-01-2712_..._2026-12-24.csv` | EasyEDA BOM export (UTF-16, tab separated). The key switches are not in it; the config adds them | 2713 BOM, 2714 PLACE |
| `PickAndPlace_KC-01-2712_..._2026-12-24.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 2714 PLACE |
| `ProPrj_KC-01-2710_..._2026-12-24.epro2` | EasyEDA Pro project | reference |

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Export history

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
