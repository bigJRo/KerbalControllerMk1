![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-2020 KerbSKY Stand: drawing sources

Part control drawing "KerbSKY Stand", the KerbSKY (expansion module) printed stand (owner's Fusion model,
2026-12-24). Two per unit, identical (owner, 2026-12-24). Each is an L, 16 mm thick: a foot
140 × 20 mm and a leg 20 mm thick leaning back 15°, so the panel face sits at 15° from
vertical. The leg's front face, 245 mm long, takes the enclosure's side flanges; four stand
screws pass through the Cover, Base and Back flanges into four heat-set inserts in the leg.

Material HP Multi Jet Fusion (MJF) PA12 (nylon 12), natural grey (not dyed), standard finish
(owner, 2026-12-25; was dyed black). The four inserts (McMaster 93365A132, 6-32) are on the drawing so that the print
service can fit them.

## Files

| File | What it is |
|---|---|
| `KC-01-2020_Stand.step` | The print model, the master for all geometry: the stand's solid alone, from the owner's export (which also held the four inserts). Send this to the print service |
| `make_drawings.py` | Projects the views, finds the insert holes and writes `KC-01-2020.json` |
| `KC-01-2020_Views.pdf` | Side view, view A (square to the leg's front face) and isometric view (1:1), made by `make_drawings.py` |
| `KC-01-2020.json` | Package config for `kc_package.py` (written by `make_drawings.py`) |

## Regenerate

```
python3 make_drawings.py
python3 ../../tools/kc_package.py KC-01-2020.json --out ../..
```

## Insert holes

Ø4.70, square to the leg's front face, at 16.0, 106.5, 138.5 and 229.0 mm along it from the
foot's top face: 213.0 apart end to end and centred on the face's 122.5 mm mid-point, matching
the flanges' screw holes at Y ±16.0 and ±106.5. A1 is 36.0 deep, the others 20.0.

## Changes

- **2026-12-25:** the title block's package row lists all the KerbSKY mechanical drawings, the
  assembly KC-01-2000 included (owner). Re-issued at the same revisions; nothing else changed.
- **2026-12-25:** released at Rev A (owner).
- **2026-12-25:** natural grey; title KerbSKY Stand; View A dims and label moved clear; views
  centred; tangent edges (the R24 bend, R2 corners) now drawn.
