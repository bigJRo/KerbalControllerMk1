![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1910 7in TFT Display Driver: drawing sources

Source files for the Rev C drawings (released 2026-11-28, owner; supersedes Rev B) of the 7in TFT Display Driver, board V2.1 (assembly KC-01-1910,
schematic KC-01-1911, PCB KC-01-1912, BOM KC-01-1913, placement KC-01-1914). The released
PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1910.json` | Drawing package config: titles, revisions, release status, notes, schematic blocks, assembly views and parts list, layer colours | all drawings |
| `Fusion_KC-01-1910_..._2026-11-24.pdf` | Fusion 360 assembly drawing (views and parts list); views unchanged from Rev A | 1910 ASSY |
| `SCH_KC-01-1911_..._2026-11-28.pdf` | EasyEDA Pro schematic export | 1911 SCH |
| `Gerber_KC-01-1912_..._2026-11-28.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files, probe-test data | 1912 PWB, 1914 PLACE |
| `IPC-D-356A_KC-01-1912_..._2026-11-28.356a` | IPC-D-356A netlist (copper connectivity check) | reference |
| `BOM_KC-01-1912_..._2026-11-28.csv` | EasyEDA BOM export (UTF-16, tab separated) | 1913 BOM, 1914 PLACE |
| `PickAndPlace_KC-01-1912_..._2026-11-28.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 1914 PLACE |
| `ProPrj_KC-01-1910_..._2026-11-28.epro2` | EasyEDA Pro project | reference |
| `Datasheet_ER-TFT070A2-6-5633.pdf` | EastRising datasheet of the 7in display (pin header JP1 table, outline, electrical). H3 on the PWB meets JP1 face to face, so H3 pin N carries the signal of JP1 pin N±1 (odd/even swapped); all 40 pins checked 2026-11-27 | reference |

The EasyEDA design rule check passes (reported by the owner; no report file in the export).
The assembly parts list is written in the config (`assy_parts`): the Fusion list has the board
as "KC_01_1912" and no descriptions, so the descriptions come from the Rev A drawing.

## Rev E of KC-01-1910 only (2026-12-06)

Views from the owner's Fusion export of 2026-12-06: the 1.6 mm touch-glass stand-in plate is in the model (the glass
5.2 mm above the display board). Sheet 1's views moved down 6 mm for the fifth revision row.

## Rev C (2026-11-28)

The pre-order review converter changes (`Documents/Developer/Preorder_Review.md` 1.1, 1.2, 1.2a), from the owner's 2026-11-28 export:

- MPM3610 U2: EN (pin 17) pulled up from IN through R3, 100 kΩ 0402 (C25741), instead of tied to IN; the EN pin's internal clamp needs at least 55 kΩ at 12 V.
- Input capacitor 10 µF (C3039694; was 4.7 µF), output capacitor 22 µF (C45783; was 10 µF). The export swaps their numbers: the input capacitor is now C5 and the output C4 (Rev B: C4 input, C5 output).
- The new R3 renumbers the Rev B R3 (100 Ω on TONE_EN) to R15; nothing else is renumbered. U2, its feedback resistors and the capacitors moved about 1 mm.
- Checked against Rev B (IPC netlists, part by part on pads and nets): connectivity unchanged apart from EN; inner planes (5 V, GND, V_IN, GND) clear every plated hole of another net by at least 0.41 mm; every outer-layer pour carries one net. EasyEDA DRC clean (owner). The Fusion views are unchanged (owner: the 0402 is too small to show).
- The schematic export now has the 3.3 V regulator on page 3 and the MPM3610 on page 4; the config follows. Assembly views at 0.35 line weight.

## Board V2.1

- Schematic and PCB are both V2.1 (Rev A had a V2.1 schematic with V2.0 PCB drawings). V2.1
  wires the DFPlayer BUSY line back to the Teensy (AUDIO_BUSY, pin 11).
- Every connected Teensy pin matches `Software/Displays/libraries/KCMk1_SystemConfig` and
  `KerbalDisplayAudio`.
- Safe-switch terminal U3: pin 1 on 5V, V_EN on pins 2, 3, 5, pin 6 to INT_SAFE through the
  10 kΩ / 20 kΩ divider, as on the Panel Hub V2.1.
- Six layers, JLCPCB JLC06161H-3313 stackup: GND pour top, 5V / GND / V_IN / GND planes, 3V3 pour
  bottom.
- The schematic PDF and project were re-exported once to remove a stale "*Safe Switch
  Connection" note beside slot P2; nothing else changed.

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1910/KC-01-1910.json --out <output folder>
```

`--docs 0,1,2,3,4` limits the run to the assembly, schematic, PWB, BOM or PLACE drawing.
Paths in the config are relative to the config file. The Gerber zip is unpacked
for each run.

## Rev D of KC-01-1910 only (2026-11-29, released)

KC-01-1911 to 1914 stay at Rev C (`doc_rev`, `doc_revisions`, `doc_date` give the assembly its own revision).

- **Display spacers (design review 2, `Documents/Developer/Preorder_Review.md` 7.2.1):** the
  ER-TFT070A2-6-5633's capacitive touch glass stands 5.2 ± 0.3 mm above the display board (datasheet p. 9),
  more than the 4 mm spacers allowed. Item 5 is now 6 mm, McMaster 93657A209 (was 93657A205, 4 mm); the
  panel screws (in the panel packages KC-01-1020 / 1040) are M3 × 16. Expected glass-to-panel gap about
  0.8 ± 0.3 mm. The panels close it with a foam gasket, KC-01-1016 (owner, 2026-12-05; KC-01-1020 Rev E,
  KC-01-1040 Rev D).
- **Model:** no touch-version model of the display exists, so the Fusion model uses the no-touch display
  with a 1.6 mm plate on the TFT face as the touch glass, sized from the datasheet outline (owner,
  2026-11-29). In the A1 and B1 STEPs the plate sits 1.0 mm under the panel (the model TFT body is 0.2 mm
  thinner than the datasheet's 3.6 mm).
- New Fusion export (owner, 2026-11-29): item numbers and view positions unchanged.

## PWB KC-01-1912 Rev D (2026-12-05, released)

Fab notes only (owner, 2026-12-05; `Documents/Developer/Preorder_Review.md` 12.1); the other drawings keep their revisions
(`doc_rev`, `doc_revisions`, `doc_date`). ENIG (JLCPCB offers no HASL on 6-layer boards); vias epoxy filled and capped (JLCPCB's 6-layer default); note 1 allows any JLCPCB 6-layer 1.6 mm stackup, since the board has no controlled-impedance lines. Sheet 2 stack-up table: the inner layers are now named and described as the Gerbers and layer sheets have them (5V_PL, GND_PL, VIN_PL, GND2_PL); they had been copied from the Control Module. Every board stays 1.6 mm FR-4 (standard Tg) with 1 oz outer and 0.5 oz
inner copper.

