# Celestial bodies (vector)

New artwork for the 17 bodies of the Kerbol system, drawn as vector illustrations
(2026-12-05) to replace the KSPedia-based globes the Annunciator shows on its SOI screen and in
the Main screen's globe frame (`Software/Displays/assets/<Body>-Display_236x164.bmp`).

## Review of the current globes

- Small, low-resolution crops of game renders: pixelated edges and blocky texture on the
  irregular moons (Pol, Vall, Gilly, Bop), and visible lighter rectangles around several bodies
  where the source background was not pure black (Moho, Kerbol, Laythe).
- Inconsistent size, position and lighting from body to body; Laythe and Eve are lit from
  different sides; Kerbol has no glow.
- Game artwork (KSPedia), so not ours to redistribute or edit.

## The new set

- Original drawings (not traced): each body is a disc, or a lumpy outline for Gilly, Bop and
  Pol, with a base gradient, its surface features as smooth vector shapes (seas and continents,
  maria and craters, Jool's bands, ice caps, Eeloo's and Vall's cracks, clouds on Kerbin and
  Laythe), one light from the upper left and an atmosphere rim on Kerbin, Eve, Duna, Jool and
  Laythe. Kerbol has a glow. Paths, solid fills and gradients only, so the `.ai` files are pure
  vector.
- `<Body>.ai` / `.svg`: the body alone, 512 × 512, transparent background.
- `Display/<Body>-Display_236x164.ai` / `.svg`: the Annunciator globe, 236 × 164 on black. A
  moon shows its parent at the top left (Mun, Minmus: Kerbin; Gilly: Eve; Ike: Duna; Laythe,
  Vall, Tylo, Bop, Pol: Jool), as the current set does.
- `bmp/<Body>-Display_236x164.bmp`: the display versions rendered for the microSD card (24-bit
  BMP, `Software/Displays/tools/kcm_bmp.py png2bmp`), for trying on the Annunciator. The card
  files in `Software/Displays` are unchanged until the owner chooses this set.
- `Bodies_old_vs_new.png`: the current and new display globes side by side.

## Regenerating

`python3 tools/gen_bodies.py OUTDIR` writes every SVG (seeded: the same artwork on every run);
edit the body's entry in `draw()` to change it. The `.ai` files are the SVGs printed to PDF
with `../Logos/tools/render.js`.
