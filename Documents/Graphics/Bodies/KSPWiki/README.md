# Celestial bodies from the KSP wiki

Sharper versions of the original body globes (the KSPedia-style renders), taken from the KSP
wiki (2026-12-05) and rebuilt for the Annunciator. The owner prefers these to the vector set
one folder up.

| Body | Source on wiki.kerbalspaceprogram.com | Size used |
|---|---|---|
| Kerbol, Eve, Kerbin, Mun, Minmus, Duna, Ike, Dres, Laythe, Vall, Tylo, Bop, Pol, Eeloo | `File:Tiny<Body>.png`: transparent render, the same set the original globes were cut from | 337 to 987 px |
| Jool | `File:Jool.jpg`: full disc on black, cut out with a fitted circle | 558 px |
| Moho | `File:Moho18.png`: screenshot, disc cut out with a fitted circle | 579 px |
| Gilly | `File:Gilly tracking.png`: screenshot, rock cut out by brightness | 211 px |

(`TinyJool`, `TinyMoho` and `TinyGilly` are only 110 to 150 px, smaller than the old globes.)

- `<Body>.png` / `.ai`: the body alone, transparent, at the source resolution (`.ai` holds the
  picture on an artboard of its size; these are renders, so they stay pixels).
- `Display/<Body>-Display_236x164.png` / `.ai`: the Annunciator globe on black: every body the
  same size (140 px, Kerbol 146 px) and centred; a moon 114 px with its parent (46 px) at the top
  left, as before. No grey boxes, no pixelation.
- `bmp/<Body>-Display_236x164.bmp`: the same for the microSD card (24-bit BMP).
- `Bodies_current_vs_wiki.png`: the current card globes beside these.

These are Kerbal Space Program game artwork, used for the owner's own controller; they are not
ours to redistribute beyond that. `tools/build_from_wiki.py OUTDIR` rebuilds the set from the
wiki.
