![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1016 7in Display Gasket

A flat foam frame on the back of panel A1 or B1, round each 7in display window. It closes the
gap between the panel and the display's touch glass (owner, 2026-12-05; `Preorder_Review.md`
9.4). Four per controller: two on A1 (KC-01-1020 item 6), two on B1 (KC-01-1040 item 5).

![Fit](KC-01-1016_Fit.png)

## Why

The ER-TFT070A2-6-5633 sits on 6 mm spacers (KC-01-1910 item 5). Its touch glass stands
5.2 ± 0.3 mm above the display board (datasheet p. 9), so the glass is 0.8 ± 0.3 mm behind the
panel: 0.4 to 1.2 mm with the spacers' own tolerance. Without a gasket that gap shows round the
window at an angle. The owner chose the gasket over 5 mm spacers (which can press the glass into
the panel when a display is tall) and over a flush-mount panel revision (2026-12-05).

## Part

| Item | Value |
|---|---|
| Outline | 160.30 × 92.00 mm outside, 155.50 × 87.20 inside: a 2.40 mm frame. Outer corners R1.0, inner R0.3 |
| Position | Centred on the window: the inner edge is 0.60 mm outside the 154.30 × 86.00 window all round. The frame is symmetric, so it cannot go on the wrong way round |
| Thickness | 1.5 mm free (1/16 in or 0.059 in) |
| Material | Extra-soft microcellular urethane foam, black: Rogers PORON 4790-92 (2–17 kPa at 25 % compression) or an equal at or under about 20 kPa at 25 % |
| Adhesive | Pressure-sensitive, on the panel side only. The glass side is bare foam |
| Cut file | `KC-01-1016_Gasket.dxf` (layer CUT) or `.svg` (red = cut), 1:1, seen from the front of the panel. Knife, die or laser |
| Model | `KC-01-1016_Gasket.step` |
| Source | `display_gasket.py` (build123d): checks the fit, writes the files and the picture above |

## Checks the script runs

- **Glass margins:** the frame stays at least 0.45 mm inside the touch glass on every side:
  right 0.49, left 3.71, top 6.07, bottom 1.53 mm. The window is 1.61 mm right of and 2.27 mm
  below the screw-hole centre (production files), while the glass is centred on it.
- **Contact:** the panel-to-glass gap is 0.37 to 1.23 mm, which compresses the 1.5 mm foam
  18 % to 75 %. It always touches; at the tight end the extra-soft grade keeps the load on the
  glass small (the frame is about 1,190 mm²).

## Fitting

1. Clean the back of the panel round the window (isopropyl alcohol).
2. Peel the liner and lay the gasket round the window with the inner edge 0.6 mm outside the
   window's edge all round; check from the front that no foam shows in the window.
3. Fit the display as before: 6 mm spacers, M3 × 16 screws. Tighten until the board's corners
   sit on the spacers; the foam takes up the rest.
4. Check from the front at an angle: no gap round the glass, and no pale patches at the edges
   of the picture with the display on. If a patch shows, the foam is too firm: use a softer grade
   or a thinner sheet.

No drawing package yet: the DXF and STEP are the definition. A KC-frame drawing can be made
from them when the part is released.
