![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1050 Panel B2: drawing sources

Source files for the drawings of Panel B2, the right input panel: assembly KC-01-1050 and
base plate KC-01-1051 (part control drawing). Rev B supersedes the Rev A Fusion PDFs, which are
in git history. The released PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1050.json` | Package config: document types, titles, revisions, release status, view crops and placement, line weight, masks over stray parts, balloon relabels, parts list, hole table and notes | both drawings |
| `Fusion_KC-01-1050_Panel_B2_Complete_2026-11-29.pdf` | Fusion assembly drawing export (4 sheets): views, balloons and the Fusion parts list | 1050 ASSY |
| `Fusion_KC-01-1051_Panel_B2_Base_2026-11-29.pdf` | Fusion base plate drawing export (2 sheets): views and overall dimensions | 1051 PART sheet 1 |
| `Panel_B2_Production_2026-12-28.ai` | Ponoko production (cut and engrave) file, Illustrator, artwork at 1:1 (red = cut, black = panel outline, also cut: map black to cut at the Ponoko upload and check the preview, blue = engrave) | 1051 PART sheets 2 (preview) and 3 (hole table); fabrication |

## Rev E of KC-01-1051 (2026-12-28)

Production file of 2026-12-28 from the owner (`Documents/Developer/Preorder_Review.md` 18.5): the THC/RHC upper legend
is engraved NORM (was OFF), as the manual and the developer documents name the switch (NORM / PREC). Checked against the
file of 2026-11-29: after a uniform shift of the artwork on the page (0.14 mm left, 0.06 mm up; the panel and its
features moved together), the one difference is that word; cut paths, holes and the rest of the engraving are
unchanged, and the hole table of sheet 3 is the same. Sheet 2 is drawn at 3:5 (was 2:3) to clear the revision block's
new row and the title block. KC-01-1050 stays at Rev E: its views come from the Fusion model.

## Rev E of KC-01-1050 and Rev D of KC-01-1051 (2026-12-06)

Views from the owner's Fusion export of 2026-12-06 (keycap cut-outs 19 × 18 with R1.75 corners in the model, as in the
production file). Sheet 3: Fusion renumbered its parts list; every balloon whose Fusion number differs from the drawing's
item is relabelled (screws 4 → 5, button modules 3/5/6 → 4, wide button 9 → 8, joystick 7/8 → 6/7, selector 10 → 9,
STAGE button 11 → 10, cover 12 → 11, toggles 13 → 12, guards 14 → 13); the added balloon 3 (7-Segment screws) is kept.
The front and side views on sheets 1 and 2 moved down 6 mm.

## Review notes (2026-11-26)

- **Module set:** matches Hardware Inventory §7.4. Pre-Warp Time (7-Segment Module); Time
  Control, Stability Control and AUX CTRL (Button Module); Vehicle Control (Wide Button Module,
  with the Panel Hub mounted behind it); Rotation (Joystick Module). Slots P1 and P5 are empty.
- **Module variants:**
  - Fusion lists each module under an auto-generated number for its labelled variant. The parts
    list replaces them with the base module: KC-01-1840, 1800, 1830 and 1810.
  - The three Button Modules (Fusion items 4, 14 and 15) are one line, item 4, qty 3.
  - Balloons 14 and 15 on Fusion sheets 3 and 4 are relabelled 4.
- **Descriptions:** the new export leaves the Fusion descriptions blank. The parts list gives
  them in the style of Panel A2.
- **Fasteners:**
  - 28 × M3 × 8: 3 Button Modules × 6, plus the Wide Button × 6 and the Joystick × 4.
  - 4 × M3 × 5: the 7-Segment module.
  - Together they match the 32 × Ø3.2 holes in the production file.
- **Switches:** 9 toggle switches (Switch Group 2 and the stage arming switch under the green
  cover) and 8 switch guards.
- **Production file 2026-11-29 (owner; design review 2, `Preorder_Review.md` 2.3, 2.4):** 7-segment keycap cut-outs 19.0 × 18.0 (were 18.0 × 17.0, same centres); joystick screw holes on a 33.0 mm square (was 32.5; each hole 0.25 mm outward). Checked cut by cut against the 2026-11-26 file: nothing else changed. The PART drawing KC-01-1051 is re-issued with the Fusion rebuild.
- **Production file:**
  - Outline 425 × 270 mm.
  - The 7 × Ø3.8 mounting holes are A2's mirror image: 19.6 mm from the left edge and 10.5 mm
    from the right, with the lower holes at 22.5, 212.5 and 414.5 mm.
  - 4 × Ø3.0 around the joystick, as on A2, and a Ø7.6 hole for the Pre-Warp Time encoder.
- **Balloon views:** they are at 1:4 in Fusion. The drawing shows them at 1:5 so that both fit
  beside the parts list. Their crops are clipped clear of the Fusion title block.
- **Line weight:** the drawings scale every Fusion stroke by `line_scale` 0.35, as on A1, A2
  and B1.
- **Stray parts:** `tools/kc_strays.py` masks them in the views marked `auto_masks`.
- **Hole table:** `tools/kc_holes.py` builds it from the cut layer (base sheet 3).

## Rev D of KC-01-1050 and Rev C of KC-01-1051 (2026-11-29, released)

Design review 2 (`Documents/Developer/Preorder_Review.md` 2.3, 2.4, 3.2.9), from the owner's Fusion export of
2026-11-29 and the production file of the same date:

- **KC-01-1051 Rev C:** 7-segment keycap cut-outs 19.0 × 18.0 (were 18.0 × 17.0, same centres); joystick
  screw holes on a 33.0 mm square (were 32.5). Hole table rebuilt from the production file.
- **KC-01-1050 Rev D:** item 3, the 7-Segment Display Module screws, M3 × 6, 92000A116 (were M3 × 5, 92000A114).
- **Fusion renumbering:** Button Modules 6 and 7 (were 14, 15), Joystick Module 8, joystick 9, Wide Button 10,
  selector 11, green button 12, cover 13, toggles 14, guards 15. Relabels on sheets 3 and 4 map them to the
  drawing items (4, 6, 7, 8, 9, 10, 11, 12, 13). The new export has no balloon on item 3, so the generator
  draws it where Fusion had it, to the 7-Segment's lower-left screw. The views did not move.

## Regenerating the drawings

```
python Documents/Drawings/tools/kc_strays.py Documents/Drawings/source/KC-01-1050/KC-01-1050.json --write
python Documents/Drawings/tools/kc_holes.py  Documents/Drawings/source/KC-01-1050/KC-01-1050.json --doc 1 --write
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1050/KC-01-1050.json --out <output folder>
```

## Rev C (2026-11-26, released)

These are the owner's part decisions of 2026-11-26, as Panel A2 Rev C applies them. The base
plate KC-01-1051 is not changed and stays at Rev B (`doc_rev`, `doc_revisions`).

| Item | Part | Was | Now |
|---|---|---|---|
| 7 | Joystick | JH-DX400B-R4 | JH-D400X-R4, SaiDian (Amazon B08CGYGMJL) |
| 10 | STAGE push button, 22 mm green | 31000001 (Benkpak) | AE 3256807837994773, Hanhai Electric Appliances and Accessories Store, 22 mm green 3–6 V variant (lit from +5 V) |
| 11 | Toggle switch cover, green | 11000002 (Omval) | AE 3256805484145709, HC Electrical Store, green variant |
| 12 | 9 toggle switches | 10000001 (Omval) | FLP12-FJ-1021P-L, FILN 12 mm SPST latching, 15 A 250 V |

- **Toggles:** none of the nine B2 toggles is momentary (owner, 2026-11-26). Item 12 now names
  them: CHUTE, GEAR, BRAKE, EXT LT, SAS, RCS, THC/RHC, AUDIO (Switch Group 2) and the stage
  arming switch.
- The views and balloons are not changed.
