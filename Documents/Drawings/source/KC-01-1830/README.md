![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1830 Joystick Module: drawing sources

Source files for the Rev F drawings (released 2026-11-29, owner; supersedes Rev E) of the Joystick Module, board V2.1 (assembly KC-01-1830,
schematic KC-01-1831, PCB KC-01-1832, BOM KC-01-1833, placement KC-01-1834). The released
PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1830.json` | Drawing package config: titles, revisions, release status, notes, schematic blocks, assembly views and parts list, layer colours | all drawings |
| `Fusion_KC-01-1830_..._2026-11-24.pdf` | Fusion 360 assembly drawing (views and parts list); views as Rev A | 1830 ASSY |
| `SCH_KC-01-1831_..._2026-11-28.pdf` | EasyEDA Pro schematic export | 1831 SCH |
| `Gerber_KC-01-1832_..._2026-11-28.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files, probe-test data | 1832 PWB, 1834 PLACE |
| `IPC-D-356A_KC-01-1832_..._2026-11-28.356a` | IPC-D-356A netlist (copper connectivity check) | reference |
| `BOM_KC-01-1832_..._2026-11-28.csv` | EasyEDA BOM export (UTF-16, tab separated) | 1833 BOM, 1834 PLACE |
| `PickAndPlace_KC-01-1832_..._2026-11-28.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 1834 PLACE |
| `ProPrj_KC-01-1830_..._2026-11-28.epro2` | EasyEDA Pro project | reference |

The EasyEDA design rule check passes (reported by the owner; no report file in the export).
The assembly parts list is written in the config (`assy_parts`), from the Rev A Fusion list
with the board number corrected to KC-01-1832.

## Board V2.1

- Rev C (2026-11-25) only corrects the stick in the notes to the JH-DX400B-R4 (4-axis; three axes wired to U6), as fitted on panels A2 and B2. Sources unchanged from Rev B.

- The PCA9306 level converter is the reusable sub-sheet "I2C Level Converter v2": VREF2 and
  EN joined and pulled up to +5V through R3$CBB14 (200 kΩ; R3$CBB15 before Rev E), with
  C2$CBB14 (100 pF; C2$CBB15 before Rev E) on that node (TI SCPS113O §10). Its parts carry
  the `$CBB14` suffix (`$CBB15` before Rev E); the netlist calls them UT1–UT6.
- R13 (10 kΩ) pulls BUTTON_JOY low, so the stick button, wired from U6 pin 6 (+5V) to pin 2,
  reads active-high as the firmware expects. The first V2.1 export had no pull-down.
- BUTTON01 (SW1) is on ATtiny816 PC2 (pin 17). KerbalJoystickCore 2.3.1 reads it there; 2.3.0
  and earlier read PC0, which is not connected.
- The Fusion drawing came with the first export; the update changed only the board (R13).

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Rev F (2026-11-29)

Note corrections only (design review 2, `Documents/Developer/Preorder_Review.md` 7.4.5; owner: new revision). No board, BOM or part change; the board exports are unchanged.

- PWB drawing (KC-01-1832): the switch-side note said "twelve PB26 switches" and the component-side note "terminals CN1 / CN2", copied from the Button Module; this board has the two PB26 switches SW1, SW2 and the stick terminal U6.
- Schematic (KC-01-1831) sheet 1 label and BOM (KC-01-1833) note 4: the 5 V converter block ($CBB15) is on schematic sheet 2 and the I²C level converter block ($CBB14) on sheet 3 (both said sheet 3).
- Layout: the isometric view (sheet 1) and the sheet 2 view moved down for the extra revision row; schematic sheet 3 at 0.435 to fit.

## Rev E (2026-11-28)

The pre-order review changes (`Documents/Developer/Preorder_Review.md` 1.1, 1.2, 1.2a, 1.3, 1.10), from the owner's 2026-11-28 export (DRC clean, owner):

- **D2 (BAT54C) removed (1.10):** +5V, V_PROG and the ATtiny VDD node (U5 pin 4, C7, C8) are one net, +5V. The stick pots on U6 pin 6 and the ADC reference are now the same supply, so the axes read their full range (before, VDD sat a Schottky drop below the pots and the top 5–7 % of travel read full scale). The UPDI pull-up R11 and H1-3 are on +5V. A programmer's 5 V powers the board's 5 V rail (ATtiny, PCA9306, WS2811 U3 / U4, pots: a few mA); on a powered module connect only UPDI and GND.
- 5 V converter as a reusable sub-sheet (`$CBB15`), I²C level converter moved to `$CBB14`, as on the Button Modules: U2 → U1$CBB15, C3 → C1$CBB15, C4 → C2$CBB15, R3 → R1$CBB15, R4 → R2$CBB15; U1$CBB15 (PCA9306) → U1$CBB14, R1–R3$CBB15 → R1–R3$CBB14, C1/C2$CBB15 → C1/C2$CBB14.
- MPM3610 EN pulled up from IN through R3$CBB15, 100 kΩ (C25741); input C1$CBB15 10 µF (C3039694), output C2$CBB15 22 µF (C45783).
- I²C pull-ups R1$CBB14 / R2$CBB14 47 kΩ (C25792; were 4.7 kΩ).
- Checked against Rev D (IPC netlists by net and pin, with the renames above): only the D2 and EN changes; BOM matches; inner planes (+5 V, GND) clear every plated hole of another net by at least 0.41 mm; every outer-layer pour carries one net.
- The schematic export reorders its pages (button channel now page 3, level converter 5, MPM3610 6); the config follows. Assembly views at 0.35 line weight; the isometric view moved down 8 mm to clear the fifth revision row.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1830/KC-01-1830.json --out <output folder>
```

`--docs 0,1,2,3,4` limits the run to the assembly, schematic, PWB, BOM or PLACE drawing.
Paths in the config are relative to the config file. The Gerber zip is unpacked
for each run.
- Rev D (2026-11-26, released) corrects the stick in the notes again, to the SaiDian JH-D400X-R4
  (owner, 2026-11-26). Rev C's JH-DX400B-R4 came from the Fusion part name. Sources unchanged.

## PWB KC-01-1832 Rev G (2026-12-05, released)

Fab notes only (owner, 2026-12-05; `Documents/Developer/Preorder_Review.md` 12.1); the other drawings keep their revisions
(`doc_rev`, `doc_revisions`, `doc_date`). ENIG for the 0.4 mm-pitch ATtiny816; vias tented or plugged (JLCPCB now plugs by default; no via is in a pad). Every board stays 1.6 mm FR-4 (standard Tg) with 1 oz outer and 0.5 oz
inner copper.

