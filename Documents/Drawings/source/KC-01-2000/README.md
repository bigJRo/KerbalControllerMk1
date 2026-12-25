![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-2000 KerbSKY Final Assembly: drawing sources

The top-level assembly drawing of KerbSKY (the expansion module): the unit on its two stands,
the parts list and six assembly steps. Drawn from the models by `make_drawings.py`; no Fusion
drawing is involved.

| File | What it is |
|------|------------|
| `KerbSKY Main STP.zip` | The owner's Fusion assembly (KerbSKY Main, 2026-12-24): boards, display, Teensy, hardware, rear connectors and the shells, in the unit frame |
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

- **Shells:** the released KC-01-2011/2012/2013 models (`../KC-01-2010`), placed where the owner's
  model has its shells. The released Cover's counterbores are 3.0 deep, so the nine shell
  screws (91772A161) sit 1.0 lower than in the owner's model.
- **Stands:** not in KerbSKY Main. The released KC-01-2020 model, placed as in the owner's earlier
  Expansion Complete model (checked: the same desk-frame extents): the unit's bottom edge on the
  stands' front faces, its back (the Back's flange, unit Z = −28) on them, the stands' centres
  under the flange holes at X ±113.5.
- **Stand screws:** 91772A158 (6-32 × 1-3/4 in, from the owner's Expansion Complete model),
  made from the owner's 91772A161 cut to 44.45 under the head, seated on the Cover flange's
  counterbore floor (Z = 5): 11.5 mm into each stand.
- **Quantities:** `make_drawings.py` checks every parts-list quantity against the instances in
  the model.
- **Views:** the polygon hidden-line algorithm (`kc_step_views.render(..., poly=0.05)`); solids
  under 3 mm (SMD parts) are left out.
- **Overall size on the stands:** 244.0 wide, 205.7 deep, 274.3 high (desk to the stands' tops).

## Open items

- Item 21, the USB-C socket to Micro-B plug adapter: part not chosen (TBD).
- Item 20, the 34-pin ribbon: the 30 cm cable of the main controller is listed; a shorter one may suit.
