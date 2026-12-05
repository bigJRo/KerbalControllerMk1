#!/usr/bin/env python3
"""MBK 1u keycap legends: 17.5 x 16.5 mm, white text on transparent, 12 pt regular,
centred horizontally, the text's ink centred at LEGEND_Y of the height (the upper
legend position, as in the owner's drawing). An SVG and PDF of each legend, and a sheet
of the set, go to OUTDIR/vector (tools/vec.py).
Usage: mbk_warp_labels.py FONT OUTDIR [--weight 400]"""
import sys, os
from PIL import Image, ImageDraw, ImageFont
import vec

font_path, out = sys.argv[1], sys.argv[2]
WEIGHT = int(sys.argv[sys.argv.index("--weight") + 1]) if "--weight" in sys.argv else 400
W_MM, H_MM, DPI = 17.5, 16.5, 600
W, H = round(W_MM / 25.4 * DPI), round(H_MM / 25.4 * DPI)
EM = round(12 / 72 * DPI)                 # 12 pt
LEGEND_Y = 0.35                           # ink centre, from the top (the drawing: about a third down)
INK = (255, 255, 255, 255)
LABELS = [("01_5_MIN", "5 MIN"), ("02_1_HR", "1 HR"), ("03_1_DAY", "1 DAY")]

f = vec.truetype(font_path, EM, WEIGHT)
os.makedirs(out, exist_ok=True)
for name, text in LABELS:
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = vec.Draw(im, (W_MM, H_MM))
    l, t, r, b = d.textbbox((0, 0), text, font=f, anchor="ls")
    x = (W - (r - l)) / 2 - l
    print("%s: %.1f of %.1f mm wide" % (text, (r - l) / DPI * 25.4, W_MM))
    y = H * LEGEND_Y - (t + b) / 2
    d.text((x, y), text, font=f, fill=INK, anchor="ls")
    im.save(os.path.join(out, name + ".png"), dpi=(W / (W_MM / 25.4), H / (H_MM / 25.4)))
    vec.save(d, os.path.join(out, name + ".png"))
vec.sheet(out)
print("%d x %d px, weight %d" % (W, H, WEIGHT))
