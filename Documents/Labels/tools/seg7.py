#!/usr/bin/env python3
"""4-digit 7-segment graphic, 40.4 x 16 mm: LED green on black, unlit segments faintly
visible, leading zeros blank (as Kerbal7SegmentCore). The layout follows the owner's
reference drawing, so a full "8.8.8.8." -- four digits and four decimal points -- fits across.
With an SVG and PDF of it in vector/ beside OUT.png (tools/vec.py): the same segments and
points as filled paths; the glow, a blur in the PNG, as a few translucent outlines stepped
out from the lit segments.

Usage: seg7.py VALUE OUT.png      e.g. 200
       seg7.py 8.8.8.8. OUT.png   every segment and decimal point lit (fit check)"""
import sys, math
from PIL import Image, ImageDraw, ImageFilter
import vec

arg, out = sys.argv[1], sys.argv[2]
W_MM, H_MM, DPI = 40.4, 16.0, 600
W, H = round(W_MM / 25.4 * DPI), round(H_MM / 25.4 * DPI)
SS = 4                                            # supersample, then down for smooth edges
w, h = W * SS, H * SS

LIT = (70, 255, 90, 255)                          # LED green
OFF = (7, 16, 8, 255)                             # unlit segment, just visible on black
BG = (0, 0, 0, 255)                               # solid black

# Proportions from the owner's reference drawing (1121 x 454 px), as fractions of the
# window and of the digit height:
DH = h * 0.612                                    # digit height (278 / 454)
y0 = h * 0.198                                    # digit top (90 / 454)
DW = DH * 0.54                                    # upright digit width (150 / 278)
T = DH * 0.095                                    # segment thickness (26 / 278)
GAP = T * 0.10                                    # gap between segments
SLANT = 0.155                                     # x shift per unit of height (43 / 278, about 9 deg)
CELL = w * 0.2487                                 # digit pitch (279 / 1121)
x0 = w * 0.040                                    # bottom-left of the first digit (45 / 1121)
R_DP = DH * 0.047                                 # decimal point radius (13 / 278)
DP_DX = DH * 0.13                                 # decimal point centre, right of the digit's bottom-right corner
def seg_poly(cx, cy, length, horizontal):
    hl, ht = length / 2 - GAP, T / 2
    if horizontal:
        return [(cx - hl, cy), (cx - hl + ht, cy - ht), (cx + hl - ht, cy - ht), (cx + hl, cy),
                (cx + hl - ht, cy + ht), (cx - hl + ht, cy + ht)]
    return [(cx, cy - hl), (cx + ht, cy - hl + ht), (cx + ht, cy + hl - ht), (cx, cy + hl),
            (cx - ht, cy + hl - ht), (cx - ht, cy - hl + ht)]

def digit_segments(left, top):
    xl, xr = left + T / 2, left + DW - T / 2
    yt, ym, yb = top + T / 2, top + DH / 2, top + DH - T / 2
    hw, hv = xr - xl, ym - yt
    segs = {
        "a": seg_poly((xl + xr) / 2, yt, hw, True), "b": seg_poly(xr, (yt + ym) / 2, hv, False),
        "c": seg_poly(xr, (ym + yb) / 2, hv, False), "d": seg_poly((xl + xr) / 2, yb, hw, True),
        "e": seg_poly(xl, (ym + yb) / 2, hv, False), "f": seg_poly(xl, (yt + ym) / 2, hv, False),
        "g": seg_poly((xl + xr) / 2, ym, hw, True),
    }
    def slant(p):
        x, y = p
        return (x + (top + DH - y) * SLANT, y)
    out = {k: [slant(p) for p in v] for k, v in segs.items()}
    cx, cy = (left + DW + DP_DX, top + DH - R_DP)    # bottom row: no slant offset
    out["dp"] = [(cx - R_DP, cy - R_DP), (cx + R_DP, cy + R_DP)]
    return out

FONT = {0: "abcdef", 1: "bc", 2: "abdeg", 3: "abcdg", 4: "bcfg", 5: "acdfg", 6: "acdefg",
        7: "abc", 8: "abcdefg", 9: "abcdfg"}

if arg == "8.8.8.8.":
    cells = [("abcdefg", True)] * 4
    label = "8.8.8.8."
else:
    v = max(0, min(9999, int(arg)))
    digits = [v // 1000, v // 100 % 10, v // 10 % 10, v % 10]
    cells, leading = [], True
    for i, d in enumerate(digits):
        if leading and d == 0 and i < 3: cells.append(("", False))
        else: leading = False; cells.append((FONT[d], False))
    label = "".join(" " if not c[0] else "x" for c in cells)

bg = Image.new("RGBA", (w, h), BG)
off = Image.new("RGBA", (w, h), (0, 0, 0, 0))
lit = Image.new("RGBA", (w, h), (0, 0, 0, 0))
do, dl = ImageDraw.Draw(off), ImageDraw.Draw(lit)
right = 0
shapes = []                                       # (lit, "dp" or "seg", geometry), for the vector copy
for i, (on, dp) in enumerate(cells):
    segs = digit_segments(x0 + i * CELL, y0)
    for k, poly in segs.items():
        if k == "dp":
            (dl if dp else do).ellipse(poly, fill=LIT if dp else OFF)
            shapes.append((dp, "dp", poly))
            right = max(right, poly[1][0])
            continue
        (dl if k in on else do).polygon(poly, fill=LIT if k in on else OFF)
        shapes.append((k in on, "seg", poly))
        right = max(right, max(p[0] for p in poly))

glow = lit.filter(ImageFilter.GaussianBlur(T * 0.45))
g = glow.split()
glow = Image.merge("RGBA", (g[0], g[1], g[2], g[3].point(lambda a: int(a * 0.55))))
img = Image.alpha_composite(Image.alpha_composite(Image.alpha_composite(bg, off), glow), lit)
img = img.resize((W, H), Image.LANCZOS)
img.save(out, dpi=(W / (W_MM / 25.4), H / (H_MM / 25.4)))

# The vector copy, in mm. Pillow's coordinates are pixel centres (+0.5) and its ellipse box
# is inclusive (+1). The glow: across a segment's edge, the blurred copy of a strip T wide
# covers c = Phi(-x / s) - Phi(-(x + T) / s); the blur takes the colour down with the alpha
# (straight RGBA), so on black the PNG shows LIT at 0.55 * c * c. Outlines of the lit
# shapes grown by the outer edge of each band are painted in LIT at an opacity that brings
# the stacked coverage in each band to that profile at the band's middle.
k = W_MM / w                                      # mm per supersampled pixel
sig, t_mm = T * 0.45 * k, T * k
BANDS = [0, 0.3, 0.65, 1.0, 1.4, 1.85, 2.4, 3.1]  # band edges, in s
phi = lambda z: 0.5 * (1 + math.erf(z / math.sqrt(2)))
prof = lambda x: 0.55 * (phi(-x / sig) - phi(-(x + t_mm) / sig)) ** 2
glow_layers, above = [], 0.0                      # above: coverage of the bands further out
for b0, b1 in reversed(list(zip(BANDS, BANDS[1:]))):
    a = 1 - (1 - prof((b0 + b1) / 2 * sig)) / (1 - above)
    glow_layers.append((b1 * sig, a))
    above = 1 - (1 - above) * (1 - a)

def vshape(kind, g, grow=0.0):
    if kind == "dp":
        (x0, y0), (x1, y1) = g
        cx, cy, r = (x0 + x1 + 1) / 2 * k, (y0 + y1 + 1) / 2 * k, (x1 - x0 + 1) / 2 * k + grow
        return vec.ellipse_path(cx - r, cy - r, cx + r, cy + r)
    pts = [((x + 0.5) * k, (y + 0.5) * k) for x, y in g]
    return vec.offset_convex(pts, grow) if grow else vec.poly_path(pts)

sc = vec.Scene(W_MM, H_MM)
sc.fill(vec.poly_path([(0, 0), (W_MM, 0), (W_MM, H_MM), (0, H_MM)]), BG)
for lit_, kind, g in shapes:
    if not lit_: sc.fill(vshape(kind, g), OFF)
for grow, a in glow_layers:                       # each layer one path: the union, painted once
    sc.fill(sum((vshape(kind, g, grow) for lit_, kind, g in shapes if lit_), []), LIT, alpha=a)
for lit_, kind, g in shapes:
    if lit_: sc.fill(vshape(kind, g), LIT)
vec.save(sc, out)
print("%s: %d x %d px; digits %.1f x %.1f mm; 8.8.8.8. spans %.1f-%.1f mm of %.1f" % (
    out, W, H, DW / SS / DPI * 25.4, DH / SS / DPI * 25.4, x0 / SS / DPI * 25.4, right / SS / DPI * 25.4, W_MM))
