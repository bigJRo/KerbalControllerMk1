![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-2000 KerbSKY Final Assembly: drawing sources

The top-level assembly drawing of KerbSKY (the expansion module): the unit on its two stands,
the parts list and six assembly steps. Drawn from the models by `make_drawings.py`; no Fusion
drawing is involved.

| File | What it is |
|------|------------|
| `KerbSKY Complete STP.zip` | The owner's Fusion assembly (KerbSKY Complete, 2026-12-30 14:27; 2026-12-29 08:39 until Rev C): the stands and their screws, and KerbSKY Main (boards, display, Teensy, hardware, rear connectors and the shells) in the unit frame. Only KerbSKY Main's parts are used. Until Rev B the source was `KerbSKY Main STP.zip` (2026-12-24), now in git history only |
| `make_drawings.py` | Builds the assembly and writes the view PDFs and `KC-01-2000.json` |
| `KC-01-2000_Overall.pdf` | Front and right views (1:2) and the isometric view of the unit on its stands |
| `KC-01-2000_Step1.pdf` … `Step6.pdf` | The exploded view of each assembly step |
| `KC-01-2000.json` | The `kc_package.py` config (written by `make_drawings.py`) |

```bash
cd Documents/Drawings/source/KC-01-2000
python3 make_drawings.py
python3 ../../tools/kc_package.py KC-01-2000.json --out ../..
```

The first run unpacks the owner's model and caches each top-level part in `.cache/` (not in
git; a few minutes). `KC_REUSE=1 python3 make_drawings.py` reuses the view PDFs and their page
maps, for layout work (balloons, tables, text) only.

## How the assembly is put together

- **Shells:** the released KC-01-2011/2012/2013 models (`../KC-01-2010`, taken from this model),
  placed where the owner's model has its shells. The eight shell screws (91772A161) are where the
  model has them (until Rev B they were moved 1.0 down, for the released Cover's deeper counterbores).
- **Screws M3 x 10 (item 12):** sixteen: ten from the back of the Base into the standoffs, and six
  through the keyboard into its standoffs (the M3 x 6 screws are gone). The script keeps the six
  apart (`KB_SCREWS`) so that step 1 and step 2 each show their own.
- **Stands:** not in KerbSKY Main. The released KC-01-2020 model, placed as in the owner's earlier
  Expansion Complete model (checked: the same desk-frame extents): the unit's bottom edge on the
  stands' front faces, its back (the Back's flange, unit Z = −28) on them, the stands' centres
  under the flange holes at X ±113.5. The owner's KerbSKY Complete has the stands too, with nine
  91772A158 of which :5 duplicates :1; the drawing has four per stand.
- **Stand screws:** 91772A158 (6-32 × 1-3/4 in, from the owner's Expansion Complete model),
  made from the owner's 91772A161 cut to 44.45 under the head, seated on the Cover flange's
  counterbore floor (Z = 5): 11.5 mm into each stand.
- **Quantities:** `make_drawings.py` checks every parts-list quantity against the instances in
  the model.
- **Assembly paths:** dashed lines along each small part's explode axis to where it seats
  (`explode_paths`), cut where parts in front hide them (rays from the viewer). Balloons go on a
  visible point of each item, their leaders kept from crossing (`place_balloons`).
- **Steps 1 and 3** each have a second view from the back: the M3 x 10 screws into the standoffs
  (step 1) and the Teensy going into H1 and H2 of the main CCA (step 3).
- **Leaders** that cross no other part are preferred; leaders cross neither each other nor labels.
- **Views:** the polygon hidden-line algorithm (`kc_step_views.render(..., poly=0.05)`); solids
  under 3 mm (SMD parts) are left out.
- **Overall size on the stands:** 244.0 wide, 205.7 deep, 274.3 high (desk to the stands' tops).

## Changes

- **2026-12-30:** Rev D, for the keys in three blocks (spec E-49), drawn from the owner's KerbSKY Complete
  (2026-12-30 14:27): item 1 to the Cover Rev C (key holes in the blocks, the encoder hole moved) and item 5
  to the keyboard Rev D (5 mm gaps, the encoder over the gap left of RESUME). Parts and quantities as Rev C
  (checked against the model); the balloons as Rev C.
- **2026-12-29:** Rev C, for the 32-key panel, drawn from the owner's KerbSKY Complete
  (2026-12-29 08:39): items 1, 2 and 3 to the Cover Rev B, Base Rev B and Back Rev D; item 5 the
  keyboard Rev C (32 keys, 180 × 112) and item 6 the main CCA Rev D; item 9 the 30 mm standoffs
  94868A181 (were 28 mm, 94868A745); item 12 sixteen M3 x 10 screws, the six M3 x 6 gone, so the
  items after 12 move up one (now 19 items); item 14 eight enclosure screws (were nine).
- **2026-12-26:** Rev B: item 3 calls up the Back at Rev C (hole D Ø24.0, flats 22.0); views redrawn
  with it.
- **2026-12-25:** released at Rev A (owner).

## Notes

- **Item 16 (17 until Rev B), RJ45 panel mount:** Adafruit 4215 (owner, 2026-12-25) in place of the PENGLIN PL173.
  The views still show the PL173 from the owner's model. The 4215 sits in the Back's hole C
  (Ø25.0, flats 24.0), the size made for the Adafruit round panel mounts.
- **Patch cord dropped** (owner, 2026-12-25): the 4215's own lead plugs into CN1 of the main CCA.
  The ribbon cable and the adapter are items 18 and 19 (19 and 20 until Rev B).
- **Hole D for the USB-C panel mount (item 17, Adafruit 4218):** Ø24.0 with flats 22.0 from the Back's
  Rev C, inside the 21.5 to 27 mm hole Adafruit gives for the 4218.
