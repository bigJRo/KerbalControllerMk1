#!/usr/bin/env python3
"""Fetch the KSP wiki's body renders and build the Annunciator globes (236 x 164 on black).

    python3 build_from_wiki.py OUTDIR      # needs wiki.kerbalspaceprogram.com reachable

Sources (KSP wiki, wiki.kerbalspaceprogram.com, File: pages; game artwork of the Kerbal Space
Program, used here for the owner's own controller): `Tiny<Body>.png` (transparent renders, the
set the original globes came from) for 14 bodies; for the three whose Tiny image is too small,
`Jool.jpg` (558 px disc), `Moho18.png` (screenshot, disc cut out with a fitted circle) and
`Gilly tracking.png` (screenshot, rock cut out by brightness).
"""
import io, json, os, sys, urllib.parse, urllib.request
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage

API = "https://wiki.kerbalspaceprogram.com/api.php?"
NAMES = ["Kerbol", "Moho", "Eve", "Gilly", "Kerbin", "Mun", "Minmus", "Duna", "Ike", "Dres",
         "Jool", "Laythe", "Vall", "Tylo", "Bop", "Pol", "Eeloo"]
SPECIAL = {"Jool": "Jool.jpg", "Moho": "Moho18.png", "Gilly": "Gilly tracking.png"}
PARENT = {"Mun": "Kerbin", "Minmus": "Kerbin", "Gilly": "Eve", "Ike": "Duna", "Laythe": "Jool",
          "Vall": "Jool", "Tylo": "Jool", "Bop": "Jool", "Pol": "Jool"}

def fetch(fname):
    q = API + urllib.parse.urlencode({"action": "query", "titles": "File:" + fname, "prop": "imageinfo",
                                     "iiprop": "url", "format": "json"})
    url = next(iter(json.load(urllib.request.urlopen(q, timeout=30))["query"]["pages"].values()))["imageinfo"][0]["url"]
    return Image.open(io.BytesIO(urllib.request.urlopen(url, timeout=60).read()))

def trim(im):
    a = np.asarray(im); ys, xs = np.where(a[:, :, 3] > 8)
    return im.crop((xs.min(), ys.min(), xs.max() + 1, ys.max() + 1))

def disc(im, cx, cy, r):
    a = np.asarray(im.convert("RGB")).astype(float); H, W = a.shape[:2]; yy, xx = np.mgrid[:H, :W]
    al = np.clip(r + 0.5 - np.hypot(xx - cx, yy - cy), 0, 1) * 255
    return trim(Image.fromarray(np.dstack([a, al]).astype(np.uint8), "RGBA"))

def fit_circle(im, c0, r0, span=8):
    """Circle whose rim has the largest inside-minus-outside brightness step, near (c0, r0)."""
    lum = np.asarray(im.convert("RGB")).astype(float).max(2); H, W = lum.shape
    th = np.linspace(0, 2 * np.pi, 180, endpoint=False); best = None
    for cx in range(c0[0] - span, c0[0] + span):
        for cy in range(c0[1] - span, c0[1] + span):
            for r in range(r0 - span, r0 + span):
                xi = (cx + (r - 4) * np.cos(th)).astype(int); yi = (cy + (r - 4) * np.sin(th)).astype(int)
                xo = (cx + (r + 4) * np.cos(th)).astype(int); yo = (cy + (r + 4) * np.sin(th)).astype(int)
                ok = (xo >= 0) & (xo < W) & (yo >= 0) & (yo < H)
                s = (lum[yi[ok], xi[ok]] - lum[yo[ok], xo[ok]]).mean()
                if best is None or s > best[0]: best = (s, cx, cy, r)
    return best[1:]

def rock(im, thr):
    a = np.asarray(im.convert("RGB")).astype(int); m = a.max(2) > thr
    m = ndimage.binary_opening(ndimage.binary_closing(m, iterations=3), iterations=1)
    lab, n = ndimage.label(m); k = np.argmax(ndimage.sum(m, lab, range(1, n + 1))) + 1
    m = ndimage.binary_fill_holes(lab == k)
    al = np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(0.7)))
    return trim(Image.fromarray(np.dstack([a, al]).astype(np.uint8), "RGBA"))

def body(name):
    if name == "Jool":
        im = fetch(SPECIAL[name]); cx, cy, r = fit_circle(im, (im.width // 2, im.height // 2), min(im.size) // 2 - 4)
        return disc(im, cx, cy, r)
    if name == "Moho":
        im = fetch(SPECIAL[name]); return disc(im, *fit_circle(im, (553, 411), 289, 6))
    if name == "Gilly":
        return rock(fetch(SPECIAL[name]), 48)
    return trim(fetch(f"Tiny{name}.png").convert("RGBA"))

def place(canvas, im, cx, cy, size):
    s = size / max(im.size)
    im = im.resize((max(1, round(im.width * s)), max(1, round(im.height * s))), Image.LANCZOS)
    canvas.alpha_composite(im, (round(cx - im.width / 2), round(cy - im.height / 2)))

def main(out):
    os.makedirs(os.path.join(out, "Display"), exist_ok=True)
    art = {n: body(n) for n in NAMES}
    for n, im in art.items():
        im.save(os.path.join(out, f"{n}.png"), optimize=True)
        c = Image.new("RGBA", (236, 164), (0, 0, 0, 255))
        if n in PARENT:
            place(c, art[PARENT[n]], 31, 31, 46); place(c, im, 130, 90, 114)
        else:
            place(c, im, 118, 82, 146 if n == "Kerbol" else 140)
        c.convert("RGB").save(os.path.join(out, "Display", f"{n}-Display_236x164.png"))

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else ".")
