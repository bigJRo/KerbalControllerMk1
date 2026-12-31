![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-2010 KerbSKY Enclosure: drawing sources

Part control drawings for the KerbSKY (expansion module) printed shells, titled "KerbSKY
Cover", "KerbSKY Base" and "KerbSKY Back" (owner, 2026-12-25). Drawn from the owner's Fusion
models (2026-12-24; from 2026-12-29 the shells of `KerbSKY Complete.step`, for the 32-key panel; the Cover from the model of 2026-12-30 14:27):

| Drawing | Part | Size (mm) | Colour and finish |
|---|---|---|---|
| KC-01-2011 | Cover: the front shell, with the panel face, key holes, display window and encoder hole | 244 × 245 × 42 | Grey, colour vapor smoothed |
| KC-01-2012 | Base: the frame between Cover and Back that carries the board standoffs | 244 × 245 × 20 | Dyed black, standard finish |
| KC-01-2013 | Back: the rear shell, with the eight enclosure-screw inserts and the rear connector holes | 244 × 245 × 48 | Dyed black, standard finish |

All three are HP Multi Jet Fusion (MJF) PA12 (nylon 12) from a print service (owner,
2026-12-24; Xometry being considered). The Back's heat-set inserts (McMaster 93365A132,
6-32; eight from Rev D) are on its own drawing so that the service can fit them. There is no separate enclosure
assembly drawing: the shells, the eight enclosure screws (91772A161) and the rest go on the
final assembly, KC-01-2000 (to come). The stands are KC-01-2020 (natural grey).

## Files

| File | What it is |
|---|---|
| `KC-01-2011_Cover.step`, `KC-01-2012_Base.step`, `KC-01-2013_Back.step` | The print models, the masters for all geometry. Each is the part's solid alone, taken from the owner's model (from 2026-12-29, from `KerbSKY Complete.step`, turned into the part's own frame; no inserts). Send these to the print service |
| `make_drawings.py` | Projects the views, finds the holes and writes `KC-01-2010.json`: view crops, hole tags, hole tables, key-hole and display tables, overall sizes and notes, all from the models' coordinates |
| `KC-01-201x_Views.pdf` | Front, right and bottom views with hidden lines (1:1), made by `make_drawings.py` |
| `KC-01-201x_Holes.pdf` | Front view without hidden lines (the hole view) and the isometric view (1:1), made by `make_drawings.py` |
| `KC-01-201x_Sections.pdf` | Sections A–A and B–B (1:1, cut faces hatched to ISO 128-50), made by `make_drawings.py` |
| `KC-01-2010.json` | Package config for `kc_package.py` (written by `make_drawings.py`; edit the script, not this) |

## Regenerate

```
python3 make_drawings.py
python3 ../../tools/kc_package.py KC-01-2010.json --out ../..
```

`make_drawings.py` needs the OpenCascade bindings (`pip install cadquery-ocp`). It checks the
hole counts it expects (Cover 8 + 8 + 1 and 32 keys, Base 16 + 10, Back 8 + 8) and stops if a
changed model gives others.

## Conventions

- **Front** is the side towards the panel face: the Cover's face, the Base's top and the
  Back's mating face. Each drawing's FRONT VIEW looks at that side, Y up; the other views are
  third-angle from it.
- **Hole positions** are from the model origin, at the centre of each part, with X right and Y
  up as the sheet 2 FRONT VIEW shows them. For the Back that view looks at the mating face, so
  its X runs opposite to the model's.
- **Rear connector holes** (Back): C, Ø25.0 with flats 24.0 apart, for the RJ45 panel mount
  (Adafruit 4215, in place of the PL173 coupler, owner 2026-12-25); D, Ø24.0 with flats 22.0 apart
  (Rev C; Ø22.0 with flats 21.2 at Rev A, 21.5 at Rev B), for the USB-C panel mount (Adafruit 4218,
  which asks for a hole of 21.5 to 27 mm).
- **Sheets:** sheet 1 has all views at 1:2 with the overall sizes and the notes; sheet 2 the
  front view at 3:5 with the hole tags and tables and the cutting planes; sheet 3 the two
  sections at 1:1 (three on the Base), sized and called out (walls, plates, flanges, bosses, tabs, the connector
  step), with a features table that gives every internal feature and the fillet and corner
  radii (owner, 2026-12-25). The model stays the master (note 1).

## Changes

- **2026-12-30:** **KC-01-2011 Cover Rev C**, from the shell of the owner's `KerbSKY Complete.step`
  (2026-12-30 14:27; spec E-49), for the Rev D keyboard. The key holes are in three blocks with 5.0 mm gaps,
  as the keycaps are one colour: X −78.5, −57.5, −36.5 | −10.5, 10.5, 31.5, 52.5 | 78.5 (were ±10.5 to
  ±73.5 on one 21.0 grid), Y as before. The encoder hole C1 (Ø7.5) moves to X 65.5, Y −7.75 (was 73.5), with
  its 16.0 × 16.0 × 1.5 pocket centred on it. Nothing else changed: placed in the part frame, the model's
  previous shell matches the Rev B model exactly (volume, area, faces and inertia). Base and Back
  unchanged (their files regenerate the same).
- **2026-12-29:** the 32-key panel, from the shells of the owner's `KerbSKY Complete.step`
  (2026-12-29 08:39):
  - **KC-01-2011 Cover Rev B:** 32 key holes (4 × 8 on a 21.0 grid, X ±10.5 to ±73.5, Y −29.0 to
    −92.0); the encoder hole Ø7.5 at X 73.5, Y −7.75 (was Ø7.6 at 63.0, −23.75), through the 1.5 mm
    of plate left by a 16.0 × 16.0 × 1.5 pocket in the back for the encoder's body; the display
    opening 158.3 × 90.0 (was 154.3 × 86.0), the recess 166.3 × 98.0 and the bezel 174.3 × 106.0;
    the centre boss and its screw hole gone (eight A holes). Section A–A now runs through the
    encoder pocket (Y −7.75).
  - **KC-01-2012 Base Rev B:** the 10 mm centre bar is now a 6.0 mm plate (Y −22.0 to −7.0, with
    wings to Y 16.31 at the sides); the keyboard's six tabs moved to X 0 and ±86.0, Y −14.5 and
    −106.5, for the 180 × 112 keyboard; the centre hole gone (16 A holes). Section A–A at Y −106.5.
  - **KC-01-2013 Back Rev D:** the centre boss and its insert hole gone: eight inserts. Nothing
    else changed (the connector holes are as Rev C).
- **2026-12-26:** KC-01-2013 Back to Rev C from the owner's model: hole D Ø24.0 (was Ø22.0) with
  flats 22.0 apart (were 21.5), for the Adafruit 4218 USB-C panel mount. Nothing else changed.
- **2026-12-25:** the title block's package row lists all the KerbSKY mechanical drawings, the
  assembly KC-01-2000 included (owner). Re-issued at the same revisions; nothing else changed.
- **2026-12-25:** KC-01-2013 Back to Rev B from the owner's new model: hole D's flats 21.5 apart
  (were 21.2), for the Adafruit 4218 USB-C panel mount. Nothing else in the model changed (same
  faces and holes; 9.5 mm³ less material). The Cover and the Base stay at Rev A.
- **2026-12-25:** released at Rev A (owner).
- **2026-12-25:** all views draw tangent edges (fillet boundaries such as the Back's centre
  post R5.0 and the cavity corners), which were missing.
- **2026-12-25:** sections hatched to ISO 128-50 (thin 45° lines, 2.0 apart) on all section
  views; Base gains section C–C through the upper tabs (holes B1 and B3).
- **2026-12-25:** sheet 3 (sections and features) added to all three drawings; titles prefixed
  "KerbSKY" (file names follow); subtitle "Kerbal Controller Mk1 · KerbSKY".
- **2026-12-25:** the Cover's 17 counterbores (A1 to A9 on the face, B1 to B8 on the flanges)
  are 3.0 deep, were 2.0 (owner's re-exported model). At 2.0 the 91772A161's pan heads (about
  2.5 mm) stood about 0.5 mm proud of the panel face; at 3.0 they sit about 0.5 mm below it.
  The enclosure screws' tips go 1 mm further into the Back: they end about 0.5 mm past the
  inserts' inner ends, with about 3 mm of the 10 mm holes still free. No other change to the
  model (its volume changed by the counterbores' alone).
