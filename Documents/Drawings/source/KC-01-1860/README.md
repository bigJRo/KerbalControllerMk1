![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1860 Dual Encoder Module: drawing sources

Source files for the Rev C drawings (released 2026-11-28, owner; supersedes Rev B) of the Dual Encoder Module, board V2.1 (assembly KC-01-1860,
schematic KC-01-1861, PCB KC-01-1862, BOM KC-01-1863, placement KC-01-1864). The released
PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1860.json` | Drawing package config: titles, revisions, release status, notes, schematic blocks, assembly views and parts list, layer colours | all drawings |
| `Fusion_KC-01-1860_..._2026-11-24.pdf` | Fusion 360 assembly drawing (views and parts list); views as Rev A | 1860 ASSY |
| `SCH_KC-01-1861_..._2026-11-28.pdf` | EasyEDA Pro schematic export | 1861 SCH |
| `Gerber_KC-01-1862_..._2026-11-28.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files, probe-test data | 1862 PWB, 1864 PLACE |
| `IPC-D-356A_KC-01-1862_..._2026-11-28.356a` | IPC-D-356A netlist (copper connectivity check) | reference |
| `BOM_KC-01-1862_..._2026-11-28.csv` | EasyEDA BOM export (UTF-16, tab separated) | 1863 BOM, 1864 PLACE |
| `PickAndPlace_KC-01-1862_..._2026-11-28.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 1864 PLACE |
| `ProPrj_KC-01-1860_..._2026-11-28.epro2` | EasyEDA Pro project | reference |

The EasyEDA design rule check passes (reported by the owner; no report file in the export).
The assembly parts list is written in the config (`assy_parts`), from the Rev A Fusion list
with the board number corrected to KC-01-1862.

## Board V2.1

- Both PEC11R encoders (SW1, SW2) now mount on the module, with the A / B RC filters and
  push-button pull-downs on board. V2.0 used two Encoder boards (KC-01-1850) on 5-pin headers.
- The safe-switch terminal is gone (it drove slot pin 16, which no hub connects).
- The PCA9306 level converter has VREF2 and EN joined and pulled up to +5V through R3
  (200 kΩ; R1 before Rev C), with C2 (100 pF; C1 before Rev C) on that node
  (TI SCPS113O §10).
- Every ATtiny816 pin matches the Dual Encoder firmware (`Software/Modules/Dual Encoder/Config.h`).
- No mounting holes. The Fusion parts list has items 1 and 3 only and the board as "KC_01_1862";
  the drawing lists the board (KC-01-1862) and the two knobs as items 1 and 2.
- The EasyEDA design rule check passes (reported by the owner; no report file in the export).

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Rev C (2026-11-28)

The pre-order review changes (`Documents/Developer/Preorder_Review.md` 1.1, 1.2, 1.2a, 1.3), from the owner's 2026-11-28 export (DRC clean, owner):

- MPM3610 U2: EN (pin 17) pulled up from IN through R19, 100 kΩ (C25741), instead of tied to IN. Input capacitor 10 µF (C3039694; was 4.7 µF), output 22 µF (C45783; was 10 µF).
- I²C pull-ups (SCL_MOD / SDA_MOD to +5 V) 47 kΩ (C25792; were 4.7 kΩ).
- Renumbered by the export: C1 / C2 swapped (100 pF on VREF2 now C2, V_3P3 decoupling now C1); C3 / C4 swapped (input now C4, output C3); R1 (200 kΩ VREF2/EN) → R3, R2 (SCL_MOD pull-up) → R1, R3 (SDA_MOD pull-up) → R2. U2, R4, R5 and the converter capacitors moved about 2.8 mm.
- Checked against Rev B (IPC netlists by net and pin, with the renames above): only the EN change; BOM matches; inner planes (+5 V, GND) clear every plated hole of another net by at least 0.41 mm; every outer-layer pour carries one net.
- The schematic export now has the level converter on page 3 and the MPM3610 on page 4; the config follows. Assembly views at 0.35 line weight.
- Retention (pre-order review 1.13, closed): the board hangs on the two PEC11R-4220F-S0024 bushings through the 3 mm panel; the fitted part's thread is 7 mm (owner), about 4 mm above the panel, and each encoder comes with its own nut, so no mounting holes are needed.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1860/KC-01-1860.json --out <output folder>
```

`--docs 0,1,2,3,4` limits the run to the assembly, schematic, PWB, BOM or PLACE drawing.
Paths in the config are relative to the config file. The Gerber zip is unpacked
for each run.

## PWB KC-01-1862 Rev D (2026-12-05, released)

Fab notes only (owner, 2026-12-05; `Documents/Developer/Preorder_Review.md` 12.1); the other drawings keep their revisions
(`doc_rev`, `doc_revisions`, `doc_date`). ENIG for the 0.4 mm-pitch ATtiny816; vias tented or plugged (JLCPCB now plugs by default; no via is in a pad). Every board stays 1.6 mm FR-4 (standard Tg) with 1 oz outer and 0.5 oz
inner copper.

