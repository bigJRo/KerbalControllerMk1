"""Colour-separate a raster logo and trace each colour with potrace into one layered SVG."""
import sys, json
import numpy as np
from PIL import Image, ImageFilter
import potrace

def trace_mask(mask, s, turd=6):
    bm = potrace.Bitmap(~mask)   # potracer traces the False pixels
    path = bm.trace(turdsize=turd, turnpolicy=potrace.POTRACE_TURNPOLICY_MINORITY, alphamax=1.0,
                    opticurve=True, opttolerance=0.2)
    d = []
    f = lambda p: f"{p.x / s:.2f},{p.y / s:.2f}"
    for c in path.curves:
        d.append("M" + f(c.start_point))
        for seg in c.segments:
            if seg.is_corner:
                d.append("L" + f(seg.c) + "L" + f(seg.end_point))
            else:
                d.append("C" + f(seg.c1) + " " + f(seg.c2) + " " + f(seg.end_point))
        d.append("Z")
    return "".join(d)

def run(src, out, palette, order, scale=4, bg=None, crop=None, title="", median=5, turd=6):
    im = Image.open(src).convert("RGBA")
    if crop: im = im.crop(crop)
    W, H = im.size
    big = im.resize((W * scale, H * scale), Image.LANCZOS)
    a = np.asarray(big).astype(np.int32)
    rgb, alpha = a[:, :, :3], a[:, :, 3]
    names = list(palette)
    cols = np.array([palette[n] for n in names])
    dist = ((rgb[:, :, None, :] - cols[None, None, :, :]) ** 2).sum(-1)
    cls = dist.argmin(-1)
    cls[alpha < 128] = -1
    layers = []
    for n in order:
        i = names.index(n)
        m = Image.fromarray(((cls == i) * 255).astype(np.uint8))
        m = m.filter(ImageFilter.MedianFilter(median)).filter(ImageFilter.MaxFilter(3))   # clean, then 1 px overlap
        mask = np.asarray(m) > 127
        if mask.sum() == 0: continue
        hexc = "#%02X%02X%02X" % tuple(palette[n])
        layers.append((n, hexc, trace_mask(mask, scale, turd)))
        print(n, hexc, len(layers[-1][2]))
    svg = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}">',
           f"<title>{title}</title>"]
    if bg: svg.append(f'<rect width="{W}" height="{H}" fill="{bg}"/>')
    for n, hexc, d in layers:
        svg.append(f'<g id="{n}"><path fill="{hexc}" fill-rule="evenodd" d="{d}"/></g>')
    svg.append("</svg>")
    open(out, "w").write("\n".join(svg))

if __name__ == "__main__":
    cfg = json.loads(sys.argv[1]); run(**cfg)
