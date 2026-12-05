#!/usr/bin/env python3
"""Vector output for the label scripts: an SVG and a one-page PDF per label, at the label's
finished size in millimetres, and a print sheet per set with a cut outline round each label.

The scripts draw their PNGs as before. vec.Draw wraps Pillow's ImageDraw: every call goes
to Pillow unchanged (so the PNGs do not change), and the same shape is recorded as a
vector path in millimetres. Text is converted to outlines with fontTools, from the same
font file at the same weight, each glyph at the pen position Pillow (HarfBuzz, with
kerning) gave it, on the same whole-pixel grid. Everything is a filled path: no
strokes, no fonts, no images.

In a script:
    f = vec.truetype(FONT, em, 700)       # as ImageFont.truetype + set_variation_by_axes
    d = vec.Draw(im, (W_MM, H_MM))        # as ImageDraw.Draw(im)
    ... draw ..., im.save(PNG)
    vec.save(d, PNG)                      # DIR/vector/NAME.svg and NAME.pdf
    vec.sheet(DIR)                        # DIR/vector/<DIR name>_sheet.svg and .pdf

From the shell, on SVGs this module wrote:
    vec.py sheet NAME FILE.svg...         # NAME_sheet.svg / .pdf beside the first file
    vec.py pdf FILE.svg...                # the PDF for each SVG
"""
import os, re, sys, math, zlib
import xml.etree.ElementTree as ET
from PIL import ImageDraw, ImageFont

PT = 72 / 25.4                   # PDF points per mm
GAP = 2.0                        # sheet: gap between labels and margin, mm
SHEET_W = 110.0                  # sheet: a row is filled up to this width, mm
CUT_W, CUT_RGB = 0.1, (255, 0, 255)

# ---------------------------------------------------------------- geometry (paths in mm)
# A path is a list of commands: ("M", x, y), ("L", x, y), ("C", x1, y1, x2, y2, x, y), ("Z",)

def poly_path(pts):
    return [("M",) + tuple(pts[0])] + [("L",) + tuple(p) for p in pts[1:]] + [("Z",)]

def arc_cmds(cx, cy, rx, ry, a0, a1, move=True):
    """Elliptical arc, angles in degrees clockwise from 3 o'clock (y down, as Pillow)."""
    n = max(1, math.ceil(abs(a1 - a0) / 90 - 1e-9))
    da = math.radians(a1 - a0) / n
    k = 4 / 3 * math.tan(da / 4)
    a = math.radians(a0)
    pt = lambda t: (cx + rx * math.cos(t), cy + ry * math.sin(t))
    out = [("M",) + pt(a)] if move else [("L",) + pt(a)]
    for _ in range(n):
        b = a + da
        x0, y0 = math.cos(a), math.sin(a)
        x1, y1 = math.cos(b), math.sin(b)
        out.append(("C", cx + rx * (x0 - k * y0), cy + ry * (y0 + k * x0),
                         cx + rx * (x1 + k * y1), cy + ry * (y1 - k * x1)) + pt(b))
        a = b
    return out

def ellipse_path(x0, y0, x1, y1):
    """Wound clockwise on screen, as offset_convex."""
    cx, cy, rx, ry = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2
    return arc_cmds(cx, cy, rx, ry, 0, 360) + [("Z",)]

def _area(pts):
    return sum(pts[i][0] * pts[i - 1][1] - pts[i - 1][0] * pts[i][1] for i in range(len(pts))) / 2

def inset_convex(pts, d):
    """A convex polygon moved in by d on every side (mitred corners)."""
    s = 1 if _area(pts) < 0 else -1                   # _area < 0: clockwise on screen
    n = len(pts)
    lines = []
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        L = math.hypot(x1 - x0, y1 - y0)
        nx, ny = -(y1 - y0) / L * s, (x1 - x0) / L * s      # inward normal
        lines.append(((x0 + nx * d, y0 + ny * d), (x1 - x0, y1 - y0)))
    out = []
    for i in range(n):
        (p, r), (q, t) = lines[i - 1], lines[i]
        den = r[0] * t[1] - r[1] * t[0]
        u = ((q[0] - p[0]) * t[1] - (q[1] - p[1]) * t[0]) / den
        out.append((p[0] + u * r[0], p[1] + u * r[1]))
    return out

def offset_convex(pts, d):
    """A convex polygon grown by d with round corners (its Minkowski sum with a disc),
    wound one way (clockwise on screen) whatever the input, so that a set of them filled
    nonzero gives their union."""
    if _area(pts) > 0: pts = pts[::-1]
    n, out = len(pts), []
    normals = []
    for i in range(n):
        (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
        L = math.hypot(x1 - x0, y1 - y0)
        normals.append(((y1 - y0) / L, -(x1 - x0) / L))       # outward, for this winding
    for i in range(n):
        (vx, vy), na, nb = pts[i], normals[i - 1], normals[i]
        a0, a1 = math.degrees(math.atan2(na[1], na[0])), math.degrees(math.atan2(nb[1], nb[0]))
        while a1 < a0: a1 += 360
        out += arc_cmds(vx, vy, d, d, a0, a1, move=not out)
    return out + [("Z",)]

def round_stroke(pts, half):
    """Outline of a smooth open curve stroked with round ends (no cusps assumed)."""
    n = len(pts)
    left, right = [], []
    for i in range(n):
        a, b = pts[max(0, i - 1)], pts[min(n - 1, i + 1)]
        L = math.hypot(b[0] - a[0], b[1] - a[1])
        nx, ny = -(b[1] - a[1]) / L, (b[0] - a[0]) / L
        left.append((pts[i][0] + nx * half, pts[i][1] + ny * half))
        right.append((pts[i][0] - nx * half, pts[i][1] - ny * half))
    def cap(p, q):            # half circle round point p, from its left offset q
        a = math.degrees(math.atan2(q[1] - p[1], q[0] - p[0]))
        return arc_cmds(p[0], p[1], half, half, a, a - 180, move=False)[1:]
    out = [("M",) + left[0]] + [("L",) + p for p in left[1:]]
    out += cap(pts[-1], left[-1])
    out += [("L",) + p for p in right[::-1][1:]]
    out += cap(pts[0], right[0])
    return out + [("Z",)]

# ---------------------------------------------------------------- scene and the drawing wrapper

class Scene:
    """A label: width and height in mm, and filled paths painted in order."""
    def __init__(self, w_mm, h_mm, name=""):
        self.w, self.h, self.name, self.items = w_mm, h_mm, name, []

    def fill(self, cmds, colour, rule="nonzero", alpha=1.0):
        if colour is None or not cmds: return
        rgb = tuple(colour[:3])
        a = alpha * (colour[3] / 255 if len(colour) > 3 else 1.0)
        if a > 0: self.items.append((cmds, rgb, a, rule))

def truetype(path, em, weight=None):
    """ImageFont.truetype at em pixels, with a variable font set to weight; the font
    remembers the weight for the outlines."""
    f = ImageFont.truetype(path, em)
    if weight is not None:
        try: f.set_variation_by_axes([weight])
        except Exception: pass
    f.vec_weight = weight
    return f

_fonts = {}
def _glyphs(path, weight):
    key = (path, weight)
    if key not in _fonts:
        from fontTools.ttLib import TTFont
        tt = TTFont(path, fontNumber=0, lazy=True)
        if weight is not None and "fvar" in tt:
            gs = tt.getGlyphSet(location={tt["fvar"].axes[0].axisTag: weight})
        else:
            gs = tt.getGlyphSet()
        _fonts[key] = (gs, tt.getBestCmap(), tt["head"].unitsPerEm)
    return _fonts[key]

def _colour(c):
    if c is None: return None
    if isinstance(c, int): return (c, c, c, 255)
    return tuple(c) if len(c) == 4 else tuple(c) + (255,)

class Draw:
    """ImageDraw.Draw(im) that also records each shape as a vector path. size_mm is the
    finished size the image stands for. Shapes follow Pillow's pixel-centre coordinates
    (a polygon vertex at (0, 0) is the middle of the first pixel), text its pixel-edge ones."""
    def __init__(self, im, size_mm, name=""):
        self.d = ImageDraw.Draw(im)
        self.kx, self.ky = size_mm[0] / im.size[0], size_mm[1] / im.size[1]
        self.scene = Scene(size_mm[0], size_mm[1], name)

    def __getattr__(self, n):                 # textbbox, textlength, ...: Pillow's
        return getattr(self.d, n)

    def _mm(self, pts, c=0.5):
        return [((x + c) * self.kx, (y + c) * self.ky) for x, y in pts]

    def _box(self, xy):                        # Pillow's inclusive box to its pixel edges
        (x0, y0, x1, y1) = xy if len(xy) == 4 else (xy[0][0], xy[0][1], xy[1][0], xy[1][1])
        return x0 * self.kx, y0 * self.ky, (x1 + 1) * self.kx, (y1 + 1) * self.ky

    def polygon(self, xy, fill=None, outline=None, width=1):
        self.d.polygon(xy, fill=fill, outline=outline, width=width)
        pts = self._mm(xy)
        if fill is not None:
            self.scene.fill(poly_path(pts), _colour(fill))
        if outline is not None and outline != fill:
            # Pillow keeps a wide outline inside the polygon
            inner = inset_convex([(x / self.kx, y / self.ky) for x, y in pts], width)
            self.scene.fill(poly_path(pts) + poly_path(self._mm(inner, 0)), _colour(outline), "evenodd")

    def ellipse(self, xy, fill=None, outline=None, width=1):
        self.d.ellipse(xy, fill=fill, outline=outline, width=width)
        x0, y0, x1, y1 = self._box(xy)
        if fill is not None:
            self.scene.fill(ellipse_path(x0, y0, x1, y1), _colour(fill))
        if outline is not None and outline != fill:
            wx, wy = width * self.kx, width * self.ky
            self.scene.fill(ellipse_path(x0, y0, x1, y1) +
                            ellipse_path(x0 + wx, y0 + wy, x1 - wx, y1 - wy), _colour(outline), "evenodd")

    def line(self, xy, fill=None, width=0):
        self.d.line(xy, fill=fill, width=width)
        pts = self._mm(xy)
        h = max(width, 1) / 2
        for (x0, y0), (x1, y1) in zip(pts, pts[1:]):      # flat ends, as Pillow
            L = math.hypot((x1 - x0) / self.kx, (y1 - y0) / self.ky)
            nx, ny = -(y1 - y0) / self.ky / L * h * self.kx, (x1 - x0) / self.kx / L * h * self.ky
            self.scene.fill(poly_path([(x0 + nx, y0 + ny), (x1 + nx, y1 + ny),
                                       (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)]), _colour(fill))

    def arc(self, xy, start, end, fill=None, width=1):
        self.d.arc(xy, start=start, end=end, fill=fill, width=width)
        x0, y0, x1, y1 = self._box(xy)
        cx, cy, rx, ry = (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2
        ix, iy = rx - width * self.kx, ry - width * self.ky
        self.scene.fill(arc_cmds(cx, cy, rx, ry, start, end) +
                        arc_cmds(cx, cy, ix, iy, end, start, move=False) + [("Z",)], _colour(fill))

    def dot_stroke(self, centres, diameter, fill):
        """A curve drawn as a run of dots, each ellipse(centre -+ diameter / 2) in Pillow;
        recorded as one outline with round ends."""
        r = diameter / 2
        for x, y in centres:
            self.d.ellipse((x - r, y - r, x + r, y + r), fill=fill)
        step = max(1, len(centres) // 100)
        pts = self._mm(centres[::step] if (len(centres) - 1) % step == 0 else centres[::step] + [centres[-1]])
        self.scene.fill(round_stroke(pts, (r + 0.5) * self.kx), _colour(fill))

    def text(self, xy, text, fill=None, font=None, anchor=None, **kw):
        self.d.text(xy, text, fill=fill, font=font, anchor=anchor, **kw)
        if anchor not in ("ls",):
            raise ValueError("vec.Draw.text: only anchor 'ls' is supported")
        gs, cmap, upm = _glyphs(font.path, getattr(font, "vec_weight", None))
        s = font.size / upm                          # font units to pixels (size is the em)
        # Pillow sets the baseline on a whole pixel (rounding .5 down) and each glyph at
        # its pen position (HarfBuzz advances and kerning) rounded to a whole pixel
        x, y = xy[0], math.ceil(xy[1] - 0.5)
        cmds = []
        for i, ch in enumerate(text):
            pen = self.d.textlength(text[:i + 1], font=font) - self.d.textlength(ch, font=font)
            gx = math.floor(x + pen + 0.5)
            tf = lambda p, gx=gx: ((gx + p[0] * s) * self.kx, (y - p[1] * s) * self.ky)
            pen_ = _Pen(gs, tf)
            gs[cmap[ord(ch)]].draw(pen_)
            cmds += pen_.cmds
        self.scene.fill(cmds, _colour(fill))

try:
    from fontTools.pens.basePen import BasePen
    class _Pen(BasePen):
        def __init__(self, gs, tf):
            super().__init__(gs); self.tf, self.cmds = tf, []
        def _moveTo(self, p): self.cmds.append(("M",) + self.tf(p))
        def _lineTo(self, p): self.cmds.append(("L",) + self.tf(p))
        def _curveToOne(self, a, b, c): self.cmds.append(("C",) + self.tf(a) + self.tf(b) + self.tf(c))
        def _closePath(self): self.cmds.append(("Z",))
        def _endPath(self): self.cmds.append(("Z",))
except ImportError:          # fontTools is needed only for text
    pass

# ---------------------------------------------------------------- SVG

def _n(v):
    s = "%.4f" % v
    s = s.rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s

def path_d(cmds):
    return "".join(c[0] + " ".join(_n(v) for v in c[1:]) for c in cmds)

def _hex(rgb): return "#%02X%02X%02X" % rgb

def _svg_paths(items, indent):
    out = []
    for cmds, rgb, a, rule in items:
        attrs = 'fill="%s"' % _hex(rgb)
        if a < 1: attrs += ' fill-opacity="%s"' % _n(a)
        if rule == "evenodd": attrs += ' fill-rule="evenodd"'
        out.append('%s<path %s d="%s"/>' % (indent, attrs, path_d(cmds)))
    return out

_HEAD = ('<?xml version="1.0" encoding="UTF-8"?>\n'
         '<svg xmlns="http://www.w3.org/2000/svg" '
         'xmlns:inkscape="http://www.inkscape.org/namespaces/inkscape" '
         'width="%smm" height="%smm" viewBox="0 0 %s %s">\n<title>%s</title>\n')

def svg_label(scene):
    lines = [_HEAD % (_n(scene.w), _n(scene.h), _n(scene.w), _n(scene.h), scene.name),
             '<g id="artwork" inkscape:groupmode="layer" inkscape:label="artwork">']
    lines += _svg_paths(scene.items, "  ")
    lines += ["</g>", "</svg>", ""]
    return "\n".join(lines)

def read_svg(path):
    """A Scene from an SVG this module wrote (paths only, in the viewBox's millimetres)."""
    root = ET.parse(path).getroot()
    vb = [float(v) for v in root.get("viewBox").split()]
    title = root.find("{http://www.w3.org/2000/svg}title")
    sc = Scene(vb[2], vb[3], title.text if title is not None and title.text else
               os.path.splitext(os.path.basename(path))[0])
    for el in root.iter("{http://www.w3.org/2000/svg}path"):
        rgb = tuple(int(el.get("fill")[i:i + 2], 16) for i in (1, 3, 5))
        sc.fill(_parse_d(el.get("d")), rgb, el.get("fill-rule", "nonzero"), float(el.get("fill-opacity", 1)))
    return sc

def _parse_d(d):
    toks = re.findall(r"[MLCZ]|-?(?:\d+\.?\d*|\.\d+)(?:e-?\d+)?", d)
    out, i, n = [], 0, {"M": 2, "L": 2, "C": 6, "Z": 0}
    while i < len(toks):
        c = toks[i]; k = n[c]
        out.append((c,) + tuple(float(v) for v in toks[i + 1:i + 1 + k]))
        i += 1 + k
    return out

# ---------------------------------------------------------------- PDF

def _pdf_path(cmds):
    ops = {"M": "m", "L": "l", "C": "c"}
    return " ".join(("h" if c[0] == "Z" else " ".join(_n(v) for v in c[1:]) + " " + ops[c[0]])
                    for c in cmds)

def pdf_bytes(w_mm, h_mm, layers, title=""):
    """One page, w x h mm. layers: [(layer name or None, [(dx, dy, items)...], cuts)];
    items are Scene items, cuts rectangles (x, y, w, h) stroked as cut lines. A named
    layer becomes an optional content group (a layer in Acrobat, Illustrator, RIPs)."""
    gstates, ocgs, body = {}, [], []
    body.append("q %s 0 0 %s 0 %s cm" % (_n(PT), _n(-PT), _n(h_mm * PT)))
    for name, groups, cuts in layers:
        if name:
            ocgs.append(name)
            body.append("/OC /oc%d BDC" % len(ocgs))
        for dx, dy, items in groups:
            if dx or dy: body.append("q 1 0 0 1 %s %s cm" % (_n(dx), _n(dy)))
            for cmds, rgb, a, rule in items:
                gs = ""
                if a < 1:
                    g = gstates.setdefault(round(a, 4), "/ca%d" % (len(gstates) + 1))
                    gs = "q %s gs " % g
                body.append("%s%s %s %s rg %s %s%s" % (gs, _n(rgb[0] / 255), _n(rgb[1] / 255), _n(rgb[2] / 255),
                            _pdf_path(cmds), "f*" if rule == "evenodd" else "f", " Q" if gs else ""))
            if dx or dy: body.append("Q")
        if cuts:
            body.append("%s %s %s RG %s w" % (tuple(_n(c / 255) for c in CUT_RGB) + (_n(CUT_W),)))
            body += ["%s %s %s %s re S" % tuple(_n(v) for v in r) for r in cuts]
        if name: body.append("EMC")
    body.append("Q")
    content = zlib.compress("\n".join(body).encode("ascii"), 9)

    objs = []                                   # object n is objs[n - 1]
    def add(o): objs.append(o); return len(objs)
    cat, pages, page, cont = add(None), add(None), add(None), add(None)
    ocg_ids = [add(b"<< /Type /OCG /Name (%s) >>" % n.encode()) for n in ocgs]
    gs_ids = {g: add(b"<< /Type /ExtGState /ca %s >>" % _n(a).encode()) for a, g in gstates.items()}
    info = add(b"<< /Title (%s) /Producer (KCMk1 Labels tools/vec.py) >>" % title.encode("latin-1", "replace"))
    W, H = _n(w_mm * PT), _n(h_mm * PT)
    res = "<< "
    if gs_ids: res += "/ExtGState << %s >> " % " ".join("%s %d 0 R" % (g, i) for g, i in gs_ids.items())
    if ocg_ids: res += "/Properties << %s >> " % " ".join("/oc%d %d 0 R" % (k + 1, i) for k, i in enumerate(ocg_ids))
    res += ">>"
    objs[page - 1] = ("<< /Type /Page /Parent %d 0 R /MediaBox [0 0 %s %s] /TrimBox [0 0 %s %s] "
                      "/Resources %s /Contents %d 0 R >>" % (pages, W, H, W, H, res, cont)).encode()
    objs[cont - 1] = b"<< /Length %d /Filter /FlateDecode >>\nstream\n" % len(content) + content + b"\nendstream"
    objs[pages - 1] = b"<< /Type /Pages /Kids [%d 0 R] /Count 1 >>" % page
    c = "<< /Type /Catalog /Pages %d 0 R" % pages
    if ocg_ids:
        refs = " ".join("%d 0 R" % i for i in ocg_ids)
        c += " /OCProperties << /OCGs [%s] /D << /Order [%s] /ON [%s] >> >>" % (refs, refs, refs)
    objs[cat - 1] = (c + " >>").encode()

    out = bytearray(b"%PDF-1.7\n%\xe2\xe3\xcf\xd3\n")
    offs = []
    for i, o in enumerate(objs, 1):
        offs.append(len(out))
        out += b"%d 0 obj\n" % i + o + b"\nendobj\n"
    x = len(out)
    out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1)
    out += b"".join(b"%010d 00000 n \n" % o for o in offs)
    out += b"trailer\n<< /Size %d /Root %d 0 R /Info %d 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, cat, info, x)
    return bytes(out)

def pdf_label(scene):
    return pdf_bytes(scene.w, scene.h, [(None, [(0, 0, scene.items)], [])], scene.name)

# ---------------------------------------------------------------- files

_saved = {}                                     # vector dir -> [Scene], this run

def save(d, png_path):
    """Write the vector twins of png_path: DIR/vector/NAME.svg and NAME.pdf."""
    sc = d.scene if isinstance(d, Draw) else d
    folder, fn = os.path.split(png_path)
    sc.name = os.path.splitext(fn)[0]
    vdir = os.path.join(folder, "vector")
    os.makedirs(vdir, exist_ok=True)
    with open(os.path.join(vdir, sc.name + ".svg"), "w") as fh: fh.write(svg_label(sc))
    with open(os.path.join(vdir, sc.name + ".pdf"), "wb") as fh: fh.write(pdf_label(sc))
    _saved.setdefault(os.path.normpath(vdir), []).append(sc)

def layout(scenes, max_w=SHEET_W, gap=GAP):
    """Rows, left to right, wrapped at max_w: [(scene, x, y)], sheet width, height (mm)."""
    pos, x, y, row_h, W = [], gap, gap, 0.0, 0.0
    for sc in scenes:
        if x > gap and x + sc.w + gap > max_w:
            x, y, row_h = gap, y + row_h + gap, 0.0
        pos.append((sc, x, y))
        x += sc.w + gap
        row_h = max(row_h, sc.h)
        W = max(W, x)
    return pos, W, y + row_h + gap

def write_sheet(base, scenes, title):
    """base.svg and base.pdf: the labels at 1:1, GAP mm apart, each in a cut outline
    (CUT_W mm, magenta) on a layer of its own named "cut"."""
    pos, W, H = layout(scenes)
    lines = [_HEAD % (_n(W), _n(H), _n(W), _n(H), title),
             '<g id="artwork" inkscape:groupmode="layer" inkscape:label="artwork">']
    for sc, x, y in pos:
        lines.append('  <g id="label_%s" inkscape:label="%s" transform="translate(%s %s)">'
                     % (sc.name, sc.name, _n(x), _n(y)))
        lines += _svg_paths(sc.items, "    ")
        lines.append("  </g>")
    lines += ["</g>", '<g id="cut" inkscape:groupmode="layer" inkscape:label="cut" '
              'fill="none" stroke="%s" stroke-width="%s">' % (_hex(CUT_RGB), _n(CUT_W))]
    lines += ['  <rect x="%s" y="%s" width="%s" height="%s"/>' % (_n(x), _n(y), _n(sc.w), _n(sc.h))
              for sc, x, y in pos]
    lines += ["</g>", "</svg>", ""]
    with open(base + ".svg", "w") as fh: fh.write("\n".join(lines))
    pdf = pdf_bytes(W, H, [("artwork", [(x, y, sc.items) for sc, x, y in pos], []),
                           ("cut", [], [(x, y, sc.w, sc.h) for sc, x, y in pos])], title)
    with open(base + ".pdf", "wb") as fh: fh.write(pdf)
    return W, H

def sheet(outdir, name=None, scenes=None):
    """The sheet of the labels saved into outdir this run, in file name order:
    outdir/vector/<name>_sheet.svg / .pdf; name defaults to outdir's folder name."""
    vdir = os.path.normpath(os.path.join(outdir, "vector"))
    name = name or os.path.basename(os.path.normpath(outdir))
    scenes = sorted(scenes if scenes is not None else _saved.get(vdir, []), key=lambda s: s.name)
    W, H = write_sheet(os.path.join(vdir, name + "_sheet"), scenes, name)
    print("  sheet %s: %d labels, %.1f x %.1f mm" % (name, len(scenes), W, H))

if __name__ == "__main__":
    if len(sys.argv) > 3 and sys.argv[1] == "sheet":
        files = sys.argv[3:]
        scenes = sorted((read_svg(f) for f in files), key=lambda s: s.name)
        W, H = write_sheet(os.path.join(os.path.dirname(files[0]), sys.argv[2] + "_sheet"), scenes, sys.argv[2])
        print("sheet %s: %d labels, %.1f x %.1f mm" % (sys.argv[2], len(scenes), W, H))
    elif len(sys.argv) > 2 and sys.argv[1] == "pdf":
        for f in sys.argv[2:]:
            with open(os.path.splitext(f)[0] + ".pdf", "wb") as fh: fh.write(pdf_label(read_svg(f)))
    else:
        sys.exit(__doc__)
