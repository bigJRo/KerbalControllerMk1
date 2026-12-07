![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1840 7-Segment Display Module: drawing sources

Source files for the Rev D drawings (released 2026-11-29, owner; supersedes Rev C) of the 7-Segment Display Module, board V2.1 (assembly KC-01-1840,
schematic KC-01-1841, PCB KC-01-1842, BOM KC-01-1843, placement KC-01-1844). The released
PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1840.json` | Drawing package config: titles, revisions, release status, notes, schematic blocks, assembly views and parts list, layer colours | all drawings |
| `Fusion_KC-01-1840_..._2026-11-24.pdf` | Fusion 360 assembly drawing (views and parts list); views as Rev A | 1840 ASSY |
| `SCH_KC-01-1841_..._2026-11-28.pdf` | EasyEDA Pro schematic export | 1841 SCH |
| `Gerber_KC-01-1842_..._2026-11-28.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files, probe-test data | 1842 PWB, 1844 PLACE |
| `IPC-D-356A_KC-01-1842_..._2026-11-28.356a` | IPC-D-356A netlist (copper connectivity check) | reference |
| `BOM_KC-01-1842_..._2026-11-28.csv` | EasyEDA BOM export (UTF-16, tab separated) | 1843 BOM, 1844 PLACE |
| `DRC_KC-01-1842_..._2026-11-28.txt` | EasyEDA design rule check report: 12 SK6812MINI-EA pad-to-cutout clearances (0.10 mm), accepted by design (PWB fab note 8) | reference |
| `PickAndPlace_KC-01-1842_..._2026-11-28.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 1844 PLACE |
| `ProPrj_KC-01-1840_..._2026-11-28.epro2` | EasyEDA Pro project | reference |

The assembly parts list is written in the config (`assy_parts`), from the Rev A Fusion list
with the board number corrected to KC-01-1842.

## Board V2.1

- The PCA9306 level converter has VREF2 and EN joined and pulled up to +5V through R3
  (200 kΩ; R19 before Rev C), with C2 (100 pF) on that node (TI SCPS113O §10). Flat
  designators on this board.
- Every ATtiny816 pin matches `Kerbal7SegmentCore` (`K7SC_Config.h`).
- The three key switches SW2–SW4 (Kailh Choc V1 White, CPG135001D03) are not in the EasyEDA
  BOM; the BOM drawing adds them as a line fitted after delivery. Their keycaps are the MBK
  keycap 90000001, the same part as on the Expansion Keyboard (the Fusion list calls it a
  22 mm button cover).
- The Fusion list carries a file-name part number for the board; the drawing uses KC-01-1842.
- The silkscreen reads "7-Segment Module V2.1".

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Rev D (2026-11-29)

Note corrections only (design review 2, `Documents/Developer/Preorder_Review.md` 7.4.5; owner: new revision). No board, BOM or part change; the board exports are unchanged.

- PWB drawing (KC-01-1842): the layer notes, copied from the Button Module, said "twelve PB26 switches" and "terminals CN1 / CN2". The top side carries the 7-segment display LED4, the encoder SW1 and the key switches SW2–SW4; the component side has all SMT parts (with the SK6812 LEDs LED1–LED3), P1 and H1, and no terminals.
- Layout: the isometric view moved down for the extra revision row; schematic sheet 2 at 0.405 to fit.

## Rev C (2026-11-28)

The pre-order review changes (`Documents/Developer/Preorder_Review.md` 1.1, 1.2, 1.2a, 1.3, 1.12), from the owner's 2026-11-28 export:

- MPM3610 U2: EN (pin 17) pulled up from IN through R20, 100 kΩ (C25741), instead of tied to IN. Input capacitor 10 µF (C3039694; was 4.7 µF), output 22 µF (C45783; was 10 µF).
- I²C pull-ups R1 / R2 (SCL_MOD / SDA_MOD to +5 V) 47 kΩ (C25792; were 4.7 kΩ).
- MAX7219 bulk capacitor C10: 10 µF 0805 25 V (C3039694), was 0402 6.3 V (C15525), which kept only about 2–3 µF at 5 V.
- Renumbered by the export: input capacitor C3 → C4 and output C4 → C3 (swapped); feedback resistors R3 → R4 and R4 → R19; the PCA9306 VREF2/EN pull-up R19 → R3. U2 and its parts moved about 2 mm.
- Checked against Rev B (IPC netlists by net and pin, with the renames above): only the EN change; BOM matches; inner planes (+5 V, GND) clear every plated hole of another net by at least 0.41 mm; every outer-layer pour carries one net. DRC: the same 12 SK6812MINI-EA pad-to-cutout entries as Rev B (fab note 8), nothing else.
- The schematic export now has the level converter on page 3 and the MPM3610 on page 4; the config follows. Assembly views at 0.35 line weight.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1840/KC-01-1840.json --out <output folder>
```

`--docs 0,1,2,3,4` limits the run to the assembly, schematic, PWB, BOM or PLACE drawing.
Paths in the config are relative to the config file. The Gerber zip is unpacked
for each run.

## PWB KC-01-1842 Rev E (2026-12-05, released)

Fab notes only (owner, 2026-12-05; `Documents/Developer/Preorder_Review.md` 12.1); the other drawings keep their revisions
(`doc_rev`, `doc_revisions`, `doc_date`). ENIG for the 0.4 mm-pitch ATtiny816; **black** solder mask, because the board shows round the display through the panel window (the board is on Standard assembly anyway, with parts on both sides); vias tented or plugged (JLCPCB now plugs by default; no via is in a pad). Every board stays 1.6 mm FR-4 (standard Tg) with 1 oz outer and 0.5 oz
inner copper.

