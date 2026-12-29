#!/usr/bin/env python3
"""Expansion Module keyboard (KC-01-2711 Rev C) keycap legends: 32 MBK 1u caps,
17.5 x 16.5 mm, white text on transparent, Jost Regular, as the GPWS and Pre-Warp caps.

The LEDs are north-facing: each SK6812MINI-EA shines through the Choc V1's LED window
4.7 mm north of the switch centre (pick-and-place of KC-01-2712 Rev C: SW2 centre
37.5, -18.7 mm; LED2 37.5, -14.0 mm). On a 16.5 mm cap that is LED_Y = 3.55 mm below
the cap's top edge. For the most shine-through every legend's ink is centred on that
point, or as near it as the edge margin allows:

  - one character (digits, signs, the point, A, B, C): 16 pt, centred on the LED;
  - one word: 12 pt, narrowed to fit MAX_W, centred on the LED;
  - two words (FAULT SUMM, MSG RESET, SYS SUMM): two lines at 10 pt, the block raised
    until its top meets the MARGIN; its centre is then 0.6 mm below the LED, which lies
    in the first line's ink.

Nothing comes nearer an edge than MARGIN. File names are the switch number and legend
(01_A ... 32_PRO; SWn is key n, LEDn lights it). An SVG and PDF of each legend, and the
set's sheet, go to OUTDIR/vector (tools/vec.py); _layout.png previews all 32 on caps of
their colour (expansion spec Figure 7-2), with the LED position marked.

Usage: exp_key_labels.py FONT OUTDIR [--weight 400]"""
import sys, os
from PIL import Image, ImageDraw
import vec

font_path, out = sys.argv[1], sys.argv[2]
WEIGHT = int(sys.argv[sys.argv.index("--weight") + 1]) if "--weight" in sys.argv else 400
W_MM, H_MM, DPI = 17.5, 16.5, 600
W, H = round(W_MM / 25.4 * DPI), round(H_MM / 25.4 * DPI)
PX = DPI / 25.4                             # pixels per mm
LED_Y = H_MM / 2 - 4.7                      # mm below the top edge: 3.55
MARGIN = 1.2                                # mm, ink to any edge
MAX_W = 13.0                                # mm, the widest a line may be
LINE_GAP = 0.8                              # mm between the two lines' ink
INK = (255, 255, 255, 255)

KEYS = ["A", "B", "C", "ITEM", "1", "2", "3", "RESUME",
        "FAULT SUMM", "ACK", "MSG RESET", "EXEC", "4", "5", "6", "CLEAR",
        "SYS SUMM", "INFO", "PAGE", "OPS", "7", "8", "9", ".",
        "MENU", "MARK", "HOLD", "SPEC", "\u2212", "0", "+", "PRO"]
SAFE = {".": "POINT", "\u2212": "MINUS", "+": "PLUS"}
CAP = {"page": (69, 90, 100), "entry": (224, 228, 231), "go": (255, 183, 77)}   # Figure 7-2


def group(n, leg):
    if leg in ("EXEC", "PRO"):
        return "go"
    return "page" if (n - 1) % 8 < 3 else "entry"


fonts = {}
def font(pt):
    if pt not in fonts:
        fonts[pt] = vec.truetype(font_path, round(pt / 72 * DPI), WEIGHT)
    return fonts[pt]


def ink(d, text, f):
    """The drawn ink's box about the baseline origin (textbbox gives the font's box,
    which for the minus sign reaches well above its ink)."""
    l, t, r, b = d.textbbox((0, 0), text, font=f, anchor="ls")
    ox, oy = 10 - l, 10 - t
    m = Image.new("L", (r - l + 20, b - t + 20), 0)
    ImageDraw.Draw(m).text((ox, oy), text, font=f, fill=255, anchor="ls")
    x0, y0, x1, y1 = m.getbbox()
    return x0 - ox, y0 - oy, x1 - ox, y1 - oy


def fit(d, text, pt):
    """The size, from pt down, at which text is at most MAX_W wide."""
    while pt > 6:
        l, t, r, b = ink(d, text, font(pt))
        if (r - l) / PX <= MAX_W:
            return pt
        pt -= 0.25
    return pt


def place(d, lines, pt):
    """Draw the lines centred across, the block's ink centred on the LED, held MARGIN in."""
    f = font(pt)
    boxes = [ink(d, s, f) for s in lines]
    hs = [(b - t) / PX for l, t, r, b in boxes]
    block = sum(hs) + LINE_GAP * (len(lines) - 1)
    top = max(MARGIN, LED_Y - block / 2)
    top = min(top, H_MM - MARGIN - block)
    y = top
    report = []
    for s, (l, t, r, b), h in zip(lines, boxes, hs):
        x = (W - (r - l)) / 2 - l
        d.text((x, y * PX - t), s, font=f, fill=INK, anchor="ls")
        report.append((s, (r - l) / PX, y, y + h))
        y += h + LINE_GAP
    return top, block, report


os.makedirs(out, exist_ok=True)
rows = []
for n, leg in enumerate(KEYS, 1):
    name = "%02d_%s" % (n, SAFE.get(leg, leg.replace(" ", "_")))
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = vec.Draw(im, (W_MM, H_MM))
    words = leg.split(" ")
    if len(leg) == 1:
        pt, lines = (24 if leg == "." else 16), [leg]
    elif len(words) == 1:
        pt, lines = fit(d, leg, 12), [leg]
    else:
        pt, lines = min(fit(d, w, 10) for w in words), words
    top, block, rep = place(d, lines, pt)
    im.save(os.path.join(out, name + ".png"), dpi=(PX * 25.4, PX * 25.4))
    vec.save(d, os.path.join(out, name + ".png"))
    centre = top + block / 2
    rows.append((n, leg, group(n, leg), im))
    print("%-14s %5.2f pt  %5.2f mm wide  ink %.2f-%.2f mm from the top, centre %.2f (LED %.2f)"
          % (name, pt, max(r[1] for r in rep), top, top + block, centre, LED_Y))
vec.sheet(out)

# _layout.png: the 32 caps in 4 rows of 8 on the 21 mm grid, coloured, the LED marked
S = 0.25                                    # preview scale against the 600 dpi art
P = round(21 * PX * S)
cw, ch = round(W * S), round(H * S)
lay = Image.new("RGBA", (8 * P + 40, 4 * P + 40), (255, 255, 255, 255))
dl = ImageDraw.Draw(lay)
for n, leg, g, im in rows:
    r, c = (n - 1) // 8, (n - 1) % 8
    x0, y0 = 20 + c * P + (P - cw) // 2, 20 + r * P + (P - ch) // 2
    dl.rounded_rectangle((x0, y0, x0 + cw, y0 + ch), radius=round(1.5 * PX * S), fill=CAP[g] + (255,),
                         outline=(38, 50, 56, 255), width=2)
    lx, ly = x0 + cw / 2, y0 + LED_Y * PX * S
    rr = 1.4 * PX * S                       # the LED's light, about 2.8 mm across
    dl.ellipse((lx - rr, ly - rr, lx + rr, ly + rr), outline=(255, 64, 129, 255), width=2)
    art = im.resize((cw, ch), Image.LANCZOS)
    if g != "page":                         # on the light caps, show the legend dark so it reads
        a = art.split()[3]
        art = Image.new("RGBA", art.size, (33, 33, 33, 255)); art.putalpha(a)
    lay.alpha_composite(art, (x0, y0))
lay.save(os.path.join(out, "_layout.png"))
print("%d x %d px, weight %d; the LED %.2f mm below the top edge" % (W, H, WEIGHT, LED_Y))
