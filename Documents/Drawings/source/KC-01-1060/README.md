![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1060 Top Panel: drawing sources

Source files for the Rev A drawings of the top panel: assembly KC-01-1060 (Top Panel Complete)
and plate KC-01-1061 (Top Cover Plate, part control drawing). They replace the 2022 Fusion
drawing `KC-01-1060_Rev-_Top Cover Plate.pdf`, which numbered the plate KC-01-1060 and is in git
history. The released PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1060.json` | Package config: document types, titles, revisions, release status, view crops and placement, line weight, parts list and notes | both drawings |
| `Top_Panel_Complete_2026-12-26.step` | The assembly model (owner, 2026-12-26): plate, 2 speakers, 8 screws and nuts | the assembly views |
| `KC-01-1060_views.json` | View spec for `tools/kc_step_views.py` (mesh-based HLR, `poly`): front, side, top, isometric; rear, side, top, rear isometric; all at 1:4, isometrics at 0.235 | the assembly views PDF |
| `KC-01-1060_Views_2026-12-26.pdf` | The assembly views projected from the STEP (page 1 from the front, page 2 from the rear). Replaces the Fusion assembly export of 2026-11-25, which is in git history | 1060 ASSY sheets 1–3 |
| `KC-01-1061_views.json` | View spec for `tools/kc_step_views.py`: front, side and top at 1:3, isometric at 0.26 | the views PDF |
| `KC-01-1061_Views_2026-12-26.pdf` | The plate's views projected from the STEP by `tools/kc_step_views.py` (replaces the Fusion plate drawing export of 2026-11-25, which is in git history) | 1061 PART sheet 1 (views) |
| `Top_Cover_Plate_2026-12-26.step` | The plate model (owner, 2026-12-26): one body, the grilles drilled through the plate (the model of 2026-11-25, with each grille a separate body, is in git history) | the cut file |
| `Top_Cover_Plate_Cut_2026-12-26.pdf` | The plate's top face flattened to 1:1 by `tools/kc_step2d.py`: outline, cuts in red (like a production file's cut layer); the grille holes are cuts like the rest | 1061 PART sheet 2 (hole locations, hole table, detail A) |

## Review notes (2026-12-26): speaker grilles

- **New grille (owner's model of 2026-12-26):**
  - Each grille is now 73 round holes, Ø3.175 (1/8") THRU, drilled in the plate. The model has
    one body; the obround openings and the diamond grille bodies are gone.
  - The holes are on a staggered grid: columns 3.00 apart, holes 6.00 apart in a column, and
    alternate columns offset 3.00. That is a square grid at 45° with a 4.24 pitch, leaving webs
    of about 1.07 between holes.
  - There are 17 columns of 3-4-5-4-5-…-5-4-3 holes, spanning 48.00 × 24.00 between hole
    centres.
  - The grid is centred exactly on the speaker screw patterns: X 349.00 / 513.00, Y 45.13.
  - The outline, the A holes (Ø3.4 ×8) and the B holes (Ø4.76 ×6) are unchanged; checked
    against the old model face by face.
- **KC-01-1061 Rev B, sheet 2 (built from the model):**
  - Cut file regenerated.
  - The hole table now has `min_dia` 3.3 (new `kc_holes.py` setting), so the grille holes stay
    out of it. It is unchanged: A ×8, B ×6.
  - Detail A redrawn with the new grid.
  - The GRILLES table and note 3 give 73 × Ø3.175.
  - The G1 and G2 tags moved below the hole fields.
- **KC-01-1061 Rev B, sheet 1 (views from the model):**
  - The front, side, top and isometric views are projected from the STEP by the new
    `tools/kc_step_views.py`, with no Fusion export.
  - The projection uses OpenCascade hidden-line removal and draws visible edges and
    silhouettes only.
  - The overall dimensions are re-anchored to the new views.
- **KC-01-1060 Rev B (views from the owner's assembly STEP of 2026-12-26):**
  - Sheets 1 and 2 are projected as the Fusion views were: front/rear, side, top and isometric, at 1:4.
  - Sheet 3 reuses the front and rear views. The generator draws its balloons (items 1–4) in place of
    Fusion's baked-in ones.
  - The vendor screw models (threaded) take the exact hidden-line algorithm many minutes, so this
    package uses the mesh-based one (`"poly": true`, 0.02 mm mesh). All views take about 12 s.
  - In the front view the speaker shows through the grille holes, as it does in the part.
- **KC-01-1000 Rev G:** sheets 1, 2 and 14 come from the Fusion re-exports of Pt1 and Pt11 (2026-12-26).

## Review notes (2026-11-26)

- **Numbering:** the panel scheme is used. KC-01-1060 is the assembly and KC-01-1061 the
  plate. The Fusion title blocks carry placeholders (KC-01-1XX0, KC-01-1XX2), and the plate
  drawing carries KC-01-1031, which is the Panel A2 base. The KC frame replaces them.
- **Scales:** the Fusion title blocks give "X:X" and "1:4". The assembly views are at 1:4 and
  the plate views at 1:3, as drawn.
- **Speakers:**
  - 2 × XIITIA 3 W 4 Ω enclosed speaker with a JST-PH2.0 lead, Amazon B0D5HPZB4Y (owner).
  - The Fusion list gives no part number.
  - They moved here from Panel A1, whose Rev A list had one 3 W 8 Ω speaker (701715519671).
  - Both plug into the Annunciator's 7" TFT Display Driver: SPKR1 on the PAM8302A amplifier
    (alarm tones) and SPKR2 on the DFPlayer (GPWS voice).
- **Fasteners:** each speaker is held by 4 × M3 × 14 screws (90116A160) and M3 nuts (94150A325)
  through the Ø3.4 holes A1–A8, which form two 64 × 24 mm patterns.
- **Plate:**
  - Same outline as the 2022 drawing: 862 × 78.27 × 6 mm, opaque black acrylic, TAP Plastics.
  - It is screwed down (owner, 2026-11-25), not glued: the 2022 note "all edges machined for
    gluing" is dropped.
  - The six Ø4.76 bracket holes are unchanged.
- **Hole table:**
  - Generated like the panels' (owner, 2026-11-26), by `tools/kc_holes.py` from the cut file.
  - A Ø3.4 × 8 (speaker screws) and B Ø4.76 × 6 (enclosure brackets).
  - Datum: the lower-left corner, as in the model.
- **Speaker grilles:**
  - The grilles are cut in one piece with the plate (owner, 2026-11-26), although the model
    has each as its own body.
  - Each is a 55.00 × 29.00 obround (R14.50) centred at X 349.00 / 513.00, Y 45.13: the
    centres of the speaker screw patterns.
  - In it are 100 diamond holes (squares at 45°, 4.00 across corners), at alternate positions
    of a 2.475 mm square grid centred on the grille. Every position whose diamond lies inside
    the obround is cut.
  - The webs between diamonds are about 0.67 mm.
  - Detail A on sheet 2 gives the grille. The pattern centre is 0.02 mm off the obround centre
    in the model, which is within tolerance.
- **Dimensions:** overall 862.00 × 78.27 × 6.00 on sheet 1, and again on the hole locations
  view.
- **Line weight:** the drawings scale every Fusion stroke by `line_scale` 0.35, as on the
  panels.

## Regenerating the drawings

```
python Documents/Drawings/tools/kc_step2d.py Documents/Drawings/source/KC-01-1060/Top_Cover_Plate_2026-12-26.step \
    Documents/Drawings/source/KC-01-1060/Top_Cover_Plate_Cut_2026-12-26.pdf
python Documents/Drawings/tools/kc_step_views.py Documents/Drawings/source/KC-01-1060/Top_Cover_Plate_2026-12-26.step \
    Documents/Drawings/source/KC-01-1060/KC-01-1061_views.json Documents/Drawings/source/KC-01-1060/KC-01-1061_Views_2026-12-26.pdf
python Documents/Drawings/tools/kc_step_views.py Documents/Drawings/source/KC-01-1060/Top_Panel_Complete_2026-12-26.step \
    Documents/Drawings/source/KC-01-1060/KC-01-1060_views.json Documents/Drawings/source/KC-01-1060/KC-01-1060_Views_2026-12-26.pdf
python Documents/Drawings/tools/kc_holes.py  Documents/Drawings/source/KC-01-1060/KC-01-1060.json --doc 1 --write
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1060/KC-01-1060.json --out <output folder>
```
