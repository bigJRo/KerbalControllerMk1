![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1020 Panel A1: drawing sources

Source files for the drawings of Panel A1, the left display panel: assembly KC-01-1020 and
base plate KC-01-1021 (part control drawing). Rev B supersedes the Rev A Fusion PDFs, which are
in git history. The released PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1020.json` | Package config: document types, titles, revisions, release status, view crops and placement, line weight, masks over stray parts, balloon relabels, parts list, hole table and notes | both drawings |
| `Fusion_KC-01-1020_Panel_A1_Complete_2026-11-29.pdf` | Fusion assembly drawing export (4 sheets): views, balloons and the Fusion parts list | 1020 ASSY |
| `Fusion_KC-01-1021_Panel_A1_Base_2026-11-25.pdf` | Fusion base plate drawing export (2 sheets): views | 1021 PART sheet 1 |
| `Panel_A1_Production_2026-11-26.ai` | Ponoko production (cut) file, Illustrator, artwork at 1:1 (red = cut, black = panel outline, also cut: map black to cut at the Ponoko upload and check the preview; no engraving) | 1021 PART sheet 2 (preview, hole table); fabrication |

## Rev F (2026-12-06)

Views from the owner's Fusion export of 2026-12-06. Sheet 3: the front view now has a bottom edge view under it,
where the gaskets (item 6) are ballooned; Fusion's numbers relabelled to the drawing's items (6 → 4, 7 → 6 on the
front; 5 → 3, 4 → 5 on the rear). The edge view is kept by turning off the automatic stray masks for that view (only
the Fusion title-block line is masked). The right-hand views on sheets 1 and 2 moved down 6 mm for the sixth
revision row.

## Review notes (2026-11-26)

- **Module set:** two 7" TFT Display Drivers (Annunciator 0x10 and Info Display 1 0x12, the
  panel hub) and the power button, as in Hardware Inventory §7.1.
- **Display drivers:**
  - Fusion lists the two drivers as labelled variants under auto-generated numbers. The parts
    list replaces them with the base driver, KC-01-1910, as one line: item 3, qty 2.
  - Balloons are relabelled to the drawing's item numbers (from Rev D: Fusion 4 → 3 on sheet 4, Fusion 5 → 4 on sheet 3, Fusion 6 → 5 on sheet 4; Fusion's second driver item is folded into item 3).
- **Speaker:** the speaker (701715519671) on the Rev A parts list now mounts in the enclosure
  and belongs to the top-level assembly (owner, 2026-11-26).
- **Fasteners:** the 8 screws (M3 × 16 from Rev D, M3 × 14 before) are 4 per driver, into the driver's standoffs. They
  match the 8 × Ø3.6 holes in the production file.
- **Production file:**
  - Outline 425 × 115.2 mm, two display windows of 154.2 × 86.0 mm, a Ø22 power button hole,
    8 × Ø3.6 screw holes and 4 × Ø3.8 mounting holes.
  - The mounting holes are offset as on A2: 10.5 mm from the left edge, 19.6 mm from the right,
    and the lower right one 27 mm up.
- **Lower brace-side hole (owner, 2026-11-27):** the hole 27 mm up is intentional. It matches the
  as-built internal brace, which was fabricated with its lower bracket hole in that position; the
  owner verified the dimensions on the real part. Do not move it to the KC-01-1071 drawing position.
  - The Fusion body agrees with the production file to within about 0.7 mm per edge. The
    production file is the master, as for A2.
- **Line weight:** the drawings scale every Fusion stroke by `line_scale` 0.35, as on A2.
- **Stray parts:** `tools/kc_strays.py` masks them in the views marked `auto_masks`.
  A stray touching the panel's bottom edge, about 365 mm from the left, is masked by hand
  (`extra_masks`) in the front, rear and front balloon views (owner: stray, 2026-11-26).
- **Hole table:** `tools/kc_holes.py` builds it from the cut layer (base sheet 2).

## Regenerating the drawings

```
python Documents/Drawings/tools/kc_strays.py Documents/Drawings/source/KC-01-1020/KC-01-1020.json --write
python Documents/Drawings/tools/kc_holes.py  Documents/Drawings/source/KC-01-1020/KC-01-1020.json --doc 1 --write
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1020/KC-01-1020.json --out <output folder>
```

## Rev C (2026-11-26, released)

The base plate KC-01-1021 is not changed and stays at Rev B (`doc_rev`, `doc_revisions`).

- **POWER button lamp (owner, 2026-11-26):** the lamp is lit from the switched 12 V on Control
  Module H1 (pin 2), so the fitted button is the 12 V LED variant. The Rev B description's
  "3–6 V LED" for item 2 was wrong.
- **Part number:** item 2, 32000001, becomes AE 3256807837994773, the power-symbol 12 V variant
  of that AliExpress listing, under the AliExpress part-number rule (Panel A2 Rev C). The
  manufacturer is Hanhai Electric Appliances and Accessories Store.

## Rev D (2026-11-29, released)

The base plate KC-01-1021 is not changed and stays at Rev B; the Fusion base export of 2026-11-29 has
the same views, so the 2026-11-25 file stays.

- **7in display spacers (design review 2, `Documents/Developer/Preorder_Review.md` 7.2.1):** the touch
  glass of the ER-TFT070A2-6-5633 stands 5.2 mm above the display board (datasheet p. 9), more than the
  4 mm spacers allowed. The displays now sit on 6 mm spacers (93657A209, in the KC-01-1910 package) and
  the 8 panel screws are M3 × 16, 92000A126 (were 90116A160 M3 × 14): about 5.4 mm of thread in the
  11 mm standoff. The Fusion model uses the display without touch glass.
- New Fusion export (owner, 2026-11-29): Fusion renumbered its parts list (driver 002 item 4, screws 5,
  DFPlayer 6); the relabels map them to drawing items 3, 4 and 5. The front balloon sheet now carries
  balloons 1, 2 and 4 only; the drivers (item 3) and the DFPlayer (item 5) are ballooned on the rear sheet.

## Rev E (2026-12-05, released)

The base plate stays at Rev B.

- **7in display gaskets (owner, 2026-12-05; `Documents/Developer/Preorder_Review.md` 9.4):** item 6,
  KC-01-1016, two per panel: a 1.5 mm extra-soft foam frame stuck to the back of the panel round each
  display window. It closes the 0.4–1.2 mm gap between the panel and the touch glass that the 6 mm
  spacers leave. New note 5 (the scale note is now 6); parts list text 2.4 pt so the list clears the balloons. The views are unchanged (the gaskets are not in the Fusion model).

