"""Colour-separate a raster logo and trace each colour with potrace into one layered SVG."""
import sys, json
import numpy as np
from PIL import Image, ImageFilter
import potrace

def trace_mask(mask, s, turd=6, alphamax=1.0, opttol=0.2):
    bm = potrace.Bitmap(~mask)   # potracer traces the False pixels
    path = bm.trace(turdsize=turd, turnpolicy=potrace.POTRACE_TURNPOLICY_MINORITY, alphamax=alphamax,
                    opticurve=True, opttolerance=opttol)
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

def run(src, out, palette, order, scale=4, bg=None, crop=None, title="", median=5, turd=6,
        soft=0.0, alphamax=1.0, opttol=0.2, weights=None, mix=False):
    im = Image.open(src).convert("RGBA")
    if crop: im = im.crop(crop)
    W, H = im.size
    names = list(palette)
    cols = np.array([palette[n] for n in names])
    if soft:
        # soft mode: per-colour coverage at the source resolution (nearest colour, alpha as its
        # own class), upsampled bicubic and blurred by `soft` source pixels, then the largest
        # coverage wins: sub-pixel, smooth boundaries instead of the pixel staircase.
        a0 = np.asarray(im).astype(np.int32)
        d0 = ((a0[:, :, None, :3] - cols[None, None, :, :]) ** 2).sum(-1)
        c0 = d0.argmin(-1); c0[a0[:, :, 3] < 128] = len(names)
        n = len(names)
        if mix:
            # unmix each pixel as a blend of the two palette colours that explain it best, so an
            # antialiased hairline keeps its share of coverage instead of snapping to one colour
            px = a0[:, :, :3].astype(np.float32); cf = cols.astype(np.float32)
            best = np.full(px.shape[:2], np.inf, np.float32); cov = np.zeros(px.shape[:2] + (n + 1,), np.float32)
            for i in range(n):
                for j in range(i + 1, n):
                    v = cf[j] - cf[i]; vv = float((v * v).sum()) or 1.0
                    t = np.clip(((px - cf[i]) * v).sum(-1) / vv, 0, 1)
                    r = ((px - (cf[i] + t[..., None] * v)) ** 2).sum(-1)
                    m = r < best; best[m] = r[m]
                    cov[m] = 0; cov[m, i] = 1 - t[m]; cov[m, j] = t[m]
            cov[a0[:, :, 3] < 128] = 0; cov[a0[:, :, 3] < 128, n] = 1
        covs = []
        for i in range(n + 1):
            src_m = (cov[:, :, i] * 255).astype(np.uint8) if mix else ((c0 == i) * 255).astype(np.uint8)
            m = Image.fromarray(src_m).resize((W * scale, H * scale), Image.BICUBIC)
            m = m.filter(ImageFilter.GaussianBlur(soft * scale))
            covs.append(np.asarray(m).astype(np.float32) * ((weights or {}).get(names[i], 1.0) if i < len(names) else 1.0))
        cls = np.stack(covs, -1).argmax(-1)
        cls[cls == len(names)] = -1
    else:
        big = im.resize((W * scale, H * scale), Image.LANCZOS)
        a = np.asarray(big).astype(np.int32)
        rgb, alpha = a[:, :, :3], a[:, :, 3]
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
        layers.append((n, hexc, trace_mask(mask, scale, turd, alphamax, opttol)))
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
