![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1810 Wide Button Module: drawing sources

Source files for the Rev D drawings (released 2026-11-29, owner; supersedes Rev C) of the Wide Button Module, board V2.1 (assembly KC-01-1810,
schematic KC-01-1811, PCB KC-01-1812, BOM KC-01-1813, placement KC-01-1814). The released
PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1810.json` | Drawing package config: titles, revisions, release status, notes, schematic blocks, assembly views and parts list, layer colours | all drawings |
| `Fusion_KC-01-1810_..._2026-11-24.pdf` | Fusion 360 assembly drawing (views and parts list); views as Rev A | 1810 ASSY |
| `SCH_KC-01-1811_..._2026-11-28.pdf` | EasyEDA Pro schematic export | 1811 SCH |
| `Gerber_KC-01-1812_..._2026-11-28.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files, probe-test data | 1812 PWB, 1814 PLACE |
| `IPC-D-356A_KC-01-1812_..._2026-11-28.356a` | IPC-D-356A netlist (copper connectivity check) | reference |
| `BOM_KC-01-1812_..._2026-11-28.csv` | EasyEDA BOM export (UTF-16, tab separated) | 1813 BOM, 1814 PLACE |
| `PickAndPlace_KC-01-1812_..._2026-11-28.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 1814 PLACE |
| `ProPrj_KC-01-1810_..._2026-11-28.epro2` | EasyEDA Pro project | reference |

The EasyEDA design rule check passes (reported by the owner; no report file in the export).
The assembly parts list is written in the config (`assy_parts`), from the Rev A Fusion list
with the board number corrected to KC-01-1812.

## Board V2.1

- The PCA9306 level converter is the reusable sub-sheet "I2C Level Converter v2": VREF2 and
  EN joined and pulled up to +5V through R3$CBB14 (200 kΩ; R3$CBB15 before Rev C), with
  C2$CBB14 (100 pF; C2$CBB15 before Rev C) on that node (TI SCPS113O §10). Its parts carry
  the `$CBB14` suffix (`$CBB15` before Rev C); the netlist calls them UT1–UT6.
- Shift register U19 uses only inputs A–D; E–H (pins 3–6) are grounded. The first V2.1 export
  also grounded pin 7 (/QH, an output), shorting it whenever QH was low. These files are the
  corrected export: pin 7 is unconnected, and only the bottom copper there changed.
- The silkscreen reads "Wide Button Module V2.1" (fabrication zip and project re-exported for
  that change only; netlist, BOM and placement files unchanged).
- The assembly includes a Panel Hub (item 5), listed as KC-01-1732.

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Rev D (2026-11-29)

Note corrections only (design review 2, `Documents/Developer/Preorder_Review.md` 7.4.5; owner: new revision). No board, BOM or part change; the board exports are unchanged.

- PWB drawing (KC-01-1812): the component-side layer note named terminals "CN1 / CN2", copied from the Button Module; this board's terminals are U16 / U17.

## Rev C (2026-11-28)

The pre-order review changes (`Documents/Developer/Preorder_Review.md` 1.1, 1.2, 1.2a, 1.3), from the owner's 2026-11-28 export, made as on the Button Module (KC-01-1800 Rev C):

- The 5 V converter is a reusable sub-sheet (`$CBB15`); the I²C level converter moves to `$CBB14`. Rev B → Rev C: U2 → U1$CBB15 (MPM3610), C3 → C1$CBB15, C4 → C2$CBB15, R3 → R1$CBB15, R4 → R2$CBB15; U1$CBB15 (PCA9306) → U1$CBB14, R1–R3$CBB15 → R1–R3$CBB14, C1/C2$CBB15 → C1/C2$CBB14.
- MPM3610 EN pulled up from IN through R3$CBB15, 100 kΩ (C25741). Input C1$CBB15 10 µF (C3039694), output C2$CBB15 22 µF (C45783).
- I²C pull-ups R1$CBB14 / R2$CBB14 47 kΩ (C25792; were 4.7 kΩ), sized for 22 module positions on SDA_BUS.
- Checked against Rev B (IPC netlists by net and pin, with the renames above): connectivity unchanged apart from EN; BOM matches; inner planes (+5 V, GND) clear every plated hole of another net by at least 0.41 mm; every outer-layer pour carries one net. The converter parts moved about 1.3 mm.
- The schematic export now has the level converter on page 3 and the MPM3610 on page 4; the config follows. Assembly views at 0.35 line weight.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1810/KC-01-1810.json --out <output folder>
```

`--docs 0,1,2,3,4` limits the run to the assembly, schematic, PWB, BOM or PLACE drawing.
Paths in the config are relative to the config file. The Gerber zip is unpacked
for each run.

## BOM KC-01-1813 Rev E (2026-12-05, released)

The other drawings of the package stay at Rev D (`doc_rev`, `doc_revisions`, `doc_date` give the BOM its own revision).

- **Shift registers U18–U20 (owner, 2026-12-05; `Documents/Developer/Preorder_Review.md` 11.1):** the TI SN74HC165PWR
  (LCSC C43420) was short of stock at JLCPCB. They are now the Nexperia 74HC165PW,118 (C80696): the same
  74HC165 function, pinout, TSSOP-16 package and 2–6 V supply. The TI SN74HCS165PWR (C2867845, Schmitt-trigger
  inputs) was considered and not taken: about three times the price for no gain with switch inputs on 10 kΩ
  pull-downs and firmware debounce. No schematic, layout or firmware change (the
  firmware's 5 µs load and clock pulses suit either part).
- The BOM and pick-and-place CSVs were edited by hand to match (part, LCSC number, device name); they keep their
  2026-11-28 export names. The schematic (KC-01-1811) still names the SN74HC165PWR, as BOM note 6 says, until the
  part is swapped in the EasyEDA project and re-exported (owner).

## PWB KC-01-1812 Rev E (2026-12-05, released)

Fab notes only (owner, 2026-12-05; `Documents/Developer/Preorder_Review.md` 12.1); the other drawings keep their revisions
(`doc_rev`, `doc_revisions`, `doc_date`). ENIG for the 0.4 mm-pitch ATtiny816; vias tented or plugged (JLCPCB now plugs by default; no via is in a pad). Every board stays 1.6 mm FR-4 (standard Tg) with 1 oz outer and 0.5 oz
inner copper.

