"""Text as SVG outlines (no font needed in Illustrator or the viewer).

    from textpath import text_d
    d, width = text_d("STAND BY", size=80, x=512, y=200, weight=700, anchor="middle", tracking=0.02)

size is the em in SVG units, (x, y) the baseline point; anchor start / middle / end; tracking
is extra letter spacing in em. Glyph positions are the shaped ones (HarfBuzz advances and
kerning, through Pillow at a large em), outlines from the same font at the same weight.
Default font: fonts/Jost-wght.ttf (variable; weight 100 to 900), the panels' Futura stand-in.
"""
import os
from PIL import ImageFont, Image, ImageDraw
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen

FONT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "fonts", "Jost-wght.ttf")
_cache = {}

def _font(path, weight):
    k = (path, weight)
    if k not in _cache:
        tt = TTFont(path)
        gs = tt.getGlyphSet(location={"wght": weight}) if "fvar" in tt else tt.getGlyphSet()
        pil = ImageFont.truetype(path, 1000)
        try: pil.set_variation_by_axes([weight])
        except Exception: pass
        _cache[k] = (gs, tt.getBestCmap(), tt["head"].unitsPerEm, pil)
    return _cache[k]

def text_d(text, size, x, y, weight=700, anchor="start", tracking=0.0, path=FONT):
    gs, cmap, upm, pil = _font(path, weight)
    d = ImageDraw.Draw(Image.new("L", (1, 1)))
    k = size / 1000.0                                  # Pillow em 1000 -> size
    pens = [d.textlength(text[:i + 1], font=pil) - d.textlength(ch, font=pil) for i, ch in enumerate(text)]
    total = d.textlength(text, font=pil) * k + tracking * size * (len(text) - 1)
    x0 = x - (total / 2 if anchor == "middle" else total if anchor == "end" else 0)
    sp = SVGPathPen(gs); s = size / upm
    for i, ch in enumerate(text):
        if ch == " " or ord(ch) not in cmap: continue
        gx = x0 + pens[i] * k + tracking * size * i
        gs[cmap[ord(ch)]].draw(TransformPen(sp, (s, 0, 0, -s, gx, y)))
    return sp.getCommands(), total
