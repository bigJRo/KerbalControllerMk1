#!/usr/bin/env python3
"""
KC-01-1016 7in Display Gasket -- a flat foam frame stuck to the back of panel A1 or B1 round
each 7in display window. It closes the gap between the panel and the display's touch glass
(owner, 2026-12-05; Preorder_Review.md 9.4). Four per controller: two on A1, two on B1.

The display (ER-TFT070A2-6-5633) sits on 6 mm spacers. Its touch glass stands 5.2 +/- 0.3 mm
above the display board (datasheet p. 9), so the glass is 0.8 +/- 0.3 mm behind the panel, and
0.4 to 1.2 mm with the spacers' own tolerance. The gasket is 1.5 mm extra-soft urethane foam,
so it is always touching and at most about three-quarters compressed.

Coordinates: mm, seen from the FRONT of the panel, x right, y up, origin at the centre of the
display's four screw holes (174 x 98). The frame is symmetric about the window centre, so it
cannot be fitted the wrong way round.

    python3 display_gasket.py      # checks the fit, writes STEP, DXF, SVG and a fit picture
Needs build123d (pip install build123d) and matplotlib.
"""
import os
from build123d import (Rectangle, RectangleRounded, Pos, extrude, export_step, ExportDXF,
                       ExportSVG, Unit)

# ── Panel windows (KC-01-1021 / 1041 production files, 2026-11-26) ───────────────────
WIN_W, WIN_H = 154.30, 86.00   # each window, all four alike
WIN_CX, WIN_CY = 1.608, -2.27  # window centre from the screw-hole centre (front view)
# ── Display (ER-TFT070A2-6-5633 datasheet p. 9) ──────────────────────────────────────
GLASS_W, GLASS_H = 164.50, 99.60   # touch glass, +/- 0.2, centred on the hole pattern
TFT_W, TFT_H = 164.86, 99.96       # TFT body behind the glass, +/- 0.3
GLASS_Z = (4.9, 5.5)               # glass top above the display board
SPACER = 6.0                       # nylon spacers, 93657A209 (+/- 0.13 assumed)
SPACER_TOL = 0.13
# ── Gasket ───────────────────────────────────────────────────────────────────────────
WIN_CLR = 0.60     # inner edge this far outside the window: foam never shows in it
WIDTH = 2.40       # frame width, every side
OUTER_R = 1.0      # outer corner radius
INNER_R = 0.3
THICK = 1.5        # free thickness
GLASS_EDGE_MIN = 0.45   # the outer edge stays at least this far inside the glass edge

IN_W, IN_H = WIN_W + 2 * WIN_CLR, WIN_H + 2 * WIN_CLR
OUT_W, OUT_H = IN_W + 2 * WIDTH, IN_H + 2 * WIDTH


def profile():
    outer = Pos(WIN_CX, WIN_CY) * RectangleRounded(OUT_W, OUT_H, OUTER_R)
    inner = Pos(WIN_CX, WIN_CY) * RectangleRounded(IN_W, IN_H, INNER_R)
    return outer - inner


def fit_check():
    # outer edge inside the glass on every side
    margins = {
        "right":  GLASS_W / 2 - (WIN_CX + OUT_W / 2),
        "left":   GLASS_W / 2 - (OUT_W / 2 - WIN_CX),
        "top":    GLASS_H / 2 - (WIN_CY + OUT_H / 2),
        "bottom": GLASS_H / 2 - (OUT_H / 2 - WIN_CY),
    }
    for side, m in margins.items():
        assert m >= GLASS_EDGE_MIN, "gasket overhangs the glass at the %s (%.2f)" % (side, m)
    gap_lo = SPACER - SPACER_TOL - GLASS_Z[1]
    gap_hi = SPACER + SPACER_TOL - GLASS_Z[0]
    c_lo, c_hi = 1 - gap_hi / THICK, 1 - gap_lo / THICK
    assert c_lo > 0.1, "gasket may not touch the glass"
    assert c_hi < 0.8, "gasket over-compressed"
    area = OUT_W * OUT_H - IN_W * IN_H
    return margins, (gap_lo, gap_hi), (c_lo, c_hi), area


def picture(path):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import Rectangle as R, Circle
    fig, ax = plt.subplots(figsize=(10, 6.6), dpi=150)
    def rect(w, h, cx, cy, **k):
        ax.add_patch(R((cx - w / 2, cy - h / 2), w, h, **k))
    rect(180, 104, 0, 0, fc="#2e7d32", alpha=0.25, ec="#2e7d32", lw=1, label="Display board 180 × 104")
    rect(TFT_W, TFT_H, 0, 0, fc="none", ec="#888", lw=1, ls="--", label="TFT body 164.86 × 99.96")
    rect(GLASS_W, GLASS_H, 0, 0, fc="#cfd8dc", ec="#37474f", lw=1.2, label="Touch glass 164.5 × 99.6")
    ax.add_patch(R((WIN_CX - OUT_W / 2, WIN_CY - OUT_H / 2), OUT_W, OUT_H, fc="#111", ec="#111"))
    ax.add_patch(R((WIN_CX - IN_W / 2, WIN_CY - IN_H / 2), IN_W, IN_H, fc="#cfd8dc", ec="#111", lw=0.6))
    rect(WIN_W, WIN_H, WIN_CX, WIN_CY, fc="#fff", ec="#c62828", lw=1.2, label="Panel window 154.3 × 86.0")
    ax.plot([], [], color="#111", lw=6, label="Gasket %.1f × %.1f, %.1f wide" % (OUT_W, OUT_H, WIDTH))
    for sx in (-87, 87):
        for sy in (-49, 49):
            ax.add_patch(Circle((sx, sy), 2.25, fc="#fff", ec="#555", lw=1))
    ax.set_xlim(-95, 95); ax.set_ylim(-58, 58); ax.set_aspect("equal")
    ax.set_title("KC-01-1016 7in Display Gasket, seen from the front (mm; origin at the screw-hole centre)",
                 fontsize=10)
    ax.legend(loc="upper center", bbox_to_anchor=(0.5, -0.06), ncol=3, fontsize=8, frameon=False)
    ax.tick_params(labelsize=7)
    fig.savefig(path, bbox_inches="tight"); plt.close(fig)


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    m, gap, comp, area = fit_check()
    print("gasket outer %.2f x %.2f, inner %.2f x %.2f, width %.2f, area %.0f mm^2"
          % (OUT_W, OUT_H, IN_W, IN_H, WIDTH, area))
    print("glass margin: " + ", ".join("%s %.2f" % kv for kv in m.items()))
    print("panel-to-glass gap %.2f to %.2f mm: compression %.0f %% to %.0f %%"
          % (gap[0], gap[1], 100 * comp[0], 100 * comp[1]))
    face = profile()
    export_step(extrude(face, THICK), os.path.join(here, "KC-01-1016_Gasket.step"))
    dxf = ExportDXF(unit=Unit.MM); dxf.add_layer("CUT"); dxf.add_shape(face, layer="CUT")
    dxf.write(os.path.join(here, "KC-01-1016_Gasket.dxf"))
    svg = ExportSVG(unit=Unit.MM, line_weight=0.1); svg.add_layer("CUT", line_color=(255, 0, 0))
    svg.add_shape(face, layer="CUT"); svg.write(os.path.join(here, "KC-01-1016_Gasket.svg"))
    picture(os.path.join(here, "KC-01-1016_Fit.png"))
