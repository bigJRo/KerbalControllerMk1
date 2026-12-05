#!/usr/bin/env python3
"""Vector illustrations of the 17 bodies of the Kerbol system, for the Annunciator's body
globes (SOI screen and Main globe frame, 236 x 164 on black) and as stand-alone artwork.

Original flat-shaded drawings (not traced): each body is a disc or a lumpy outline filled with
a base gradient, with its surface features (seas, continents, maria, bands, craters, ice caps,
cracks) as smooth vector shapes clipped to it, a light-from-the-upper-left shading overlay and,
where it has one, an atmosphere rim. Seeded, so every run gives the same artwork. Only paths,
solid fills and linear / radial gradients are used (no filters), so the PDF (.ai) stays vector.

    python3 gen_bodies.py OUTDIR          # OUTDIR/<Body>.svg and OUTDIR/<Body>-Display_236x164.svg
"""
import math, os, random, sys

def f(v): return f"{v:.2f}"

def smooth_closed(pts):
    """Closed Catmull-Rom spline through pts as an SVG path."""
    n = len(pts); d = [f"M{f(pts[0][0])},{f(pts[0][1])}"]
    for i in range(n):
        p0, p1, p2, p3 = pts[i - 1], pts[i], pts[(i + 1) % n], pts[(i + 2) % n]
        c1 = (p1[0] + (p2[0] - p0[0]) / 6, p1[1] + (p2[1] - p0[1]) / 6)
        c2 = (p2[0] - (p3[0] - p1[0]) / 6, p2[1] - (p3[1] - p1[1]) / 6)
        d.append(f"C{f(c1[0])},{f(c1[1])} {f(c2[0])},{f(c2[1])} {f(p2[0])},{f(p2[1])}")
    return "".join(d) + "Z"

def smooth_open(pts):
    """Open Catmull-Rom spline through pts."""
    d = [f"M{f(pts[0][0])},{f(pts[0][1])}"]
    for i in range(len(pts) - 1):
        p0, p1, p2 = pts[max(i - 1, 0)], pts[i], pts[i + 1]; p3 = pts[min(i + 2, len(pts) - 1)]
        c1 = (p1[0] + (p2[0] - p0[0]) / 6, p1[1] + (p2[1] - p0[1]) / 6)
        c2 = (p2[0] - (p3[0] - p1[0]) / 6, p2[1] - (p3[1] - p1[1]) / 6)
        d.append(f"C{f(c1[0])},{f(c1[1])} {f(c2[0])},{f(c2[1])} {f(p2[0])},{f(p2[1])}")
    return "".join(d)

def clouds(rng, R, n, alpha=0.6):
    """Thin streaks of cloud along the latitudes."""
    out = []
    for _ in range(n):
        x, y = rng.uniform(-0.85, 0.85) * R, rng.uniform(-0.75, 0.75) * R
        L, h = rng.uniform(0.14, 0.32) * R, rng.uniform(0.025, 0.05) * R
        pts = [(x - L, y), (x - L * 0.4, y - h), (x + L * 0.5, y - h * 0.8), (x + L, y + h * 0.2), (x + L * 0.3, y + h), (x - L * 0.5, y + h * 0.8)]
        out.append(f'<path d="{smooth_closed(pts)}" fill="#ffffff" fill-opacity="{alpha}"/>')
    return "".join(out)

def blob(rng, cx, cy, r, irr=0.35, n=11, sx=1.0, sy=1.0):
    pts = []
    ph = [rng.uniform(0, 6.28) for _ in range(3)]
    for i in range(n):
        a = 2 * math.pi * i / n
        k = 1 + irr * (0.55 * math.sin(2 * a + ph[0]) + 0.3 * math.sin(3 * a + ph[1]) + 0.25 * math.sin(5 * a + ph[2])) \
            + rng.uniform(-irr, irr) * 0.35
        pts.append((cx + r * k * sx * math.cos(a), cy + r * k * sy * math.sin(a)))
    return smooth_closed(pts)

class Art:
    def __init__(self, uid):
        self.defs = []; self.uid = uid; self.n = 0
    def id(self, p):
        self.n += 1; return f"{self.uid}-{p}{self.n}"
    def radial(self, stops, cx=0.5, cy=0.5, r=0.5, fx=None, fy=None, units="objectBoundingBox"):
        i = self.id("rg"); fxy = f' fx="{fx}" fy="{fy}"' if fx is not None else ""
        s = "".join(f'<stop offset="{o}" stop-color="{c}" stop-opacity="{a}"/>' for o, c, a in stops)
        self.defs.append(f'<radialGradient id="{i}" gradientUnits="{units}" cx="{cx}" cy="{cy}" r="{r}"{fxy}>{s}</radialGradient>')
        return f"url(#{i})"
    def linear(self, stops, x1=0, y1=0, x2=0, y2=1):
        i = self.id("lg")
        s = "".join(f'<stop offset="{o}" stop-color="{c}" stop-opacity="{a}"/>' for o, c, a in stops)
        self.defs.append(f'<linearGradient id="{i}" x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}">{s}</linearGradient>')
        return f"url(#{i})"
    def clip(self, shape):
        i = self.id("cp"); self.defs.append(f'<clipPath id="{i}">{shape}</clipPath>'); return f"url(#{i})"

def craters(rng, a, R, n, rmin, rmax, dark, light, spread=0.92, alpha=0.35):
    out = []
    for _ in range(n):
        rr = R * spread * math.sqrt(rng.random()); th = rng.uniform(0, 6.283)
        x, y = rr * math.cos(th), rr * math.sin(th); r = rng.uniform(rmin, rmax) * R
        fore = math.sqrt(max(0.15, 1 - (rr / R) ** 2))           # foreshortened toward the limb
        ang = math.degrees(th)
        out.append(f'<g transform="translate({f(x)} {f(y)}) rotate({f(ang)})">'
                   f'<ellipse cx="{f(-0.10 * r)}" cy="0" rx="{f(r * fore)}" ry="{f(r)}" fill="{light}" fill-opacity="{alpha * 0.8}"/>'
                   f'<ellipse cx="{f(0.06 * r)}" cy="0" rx="{f(r * fore * 0.86)}" ry="{f(r * 0.86)}" fill="{dark}" fill-opacity="{alpha}"/></g>')
    return "".join(out)

def shading(a, shape, strength=0.72):
    """Light from the upper left: a soft highlight and a dark terminator side."""
    g = a.radial([(0, "#ffffff", 0.30), (0.30, "#ffffff", 0.0), (0.52, "#000000", 0.0), (0.82, "#000000", strength * 0.75),
                  (1, "#000000", strength)], cx=0.36, cy=0.34, r=0.84)
    return shape.replace("/>", f' fill="{g}"/>', 1) if shape.endswith("/>") else shape

def sphere(a, R, base, features="", atmo=None, shade=0.85, outline=None):
    """A round body centred on 0,0. base: (light, dark) colours."""
    disc = f'<circle cx="0" cy="0" r="{f(R)}"/>'
    cp = a.clip(disc)
    fill = a.radial([(0, base[0], 1), (1, base[1], 1)], cx=0.4, cy=0.38, r=0.75)
    out = [f'<circle cx="0" cy="0" r="{f(R)}" fill="{fill}"/>',
           f'<g clip-path="{cp}">{features}</g>', shading(a, disc, shade)]
    if atmo:
        rim = a.radial([(0, atmo, 0), (0.86, atmo, 0), (0.955, atmo, 0.55), (1, atmo, 0)],
                       cx=0.5, cy=0.5, r=0.5)
        out.append(f'<circle cx="0" cy="0" r="{f(R * 1.08)}" fill="{rim}"/>')
    return "".join(out)

def lumpy(a, rng, R, base, features_fn, irr=0.18, n=13, sx=1.0, sy=0.88):
    path = blob(rng, 0, 0, R, irr, n, sx, sy)
    shape = f'<path d="{path}"/>'
    cp = a.clip(shape)
    fill = a.radial([(0, base[0], 1), (1, base[1], 1)], cx=0.4, cy=0.38, r=0.75)
    g = a.radial([(0, "#ffffff", 0.25), (0.3, "#ffffff", 0.0), (0.6, "#000000", 0.0), (1, "#000000", 0.7)],
                 cx=0.36, cy=0.34, r=0.8)
    return (f'<path d="{path}" fill="{fill}"/><g clip-path="{cp}">{features_fn()}</g>'
            f'<path d="{path}" fill="{g}"/>')

def patches(rng, R, n, rmin, rmax, colour, alpha, irr=0.45, spread=0.95, sy=1.0):
    out = []
    for _ in range(n):
        rr = R * spread * math.sqrt(rng.random()); th = rng.uniform(0, 6.283)
        out.append(f'<path d="{blob(rng, rr * math.cos(th), rr * math.sin(th) * sy, rng.uniform(rmin, rmax) * R, irr)}" '
                   f'fill="{colour}" fill-opacity="{alpha}"/>')
    return "".join(out)

def cracks(rng, R, n, colour, width, alpha):
    out = []
    for _ in range(n):
        x, y = rng.uniform(-R, R), rng.uniform(-R, R); th = rng.uniform(0, 6.283); pts = [(x, y)]
        for _ in range(rng.randint(4, 7)):
            th += rng.uniform(-0.7, 0.7); L = R * rng.uniform(0.12, 0.3)
            x += L * math.cos(th); y += L * math.sin(th); pts.append((x, y))
        d = smooth_open(pts)
        out.append(f'<path d="{d}" fill="none" stroke="{colour}" stroke-opacity="{alpha}" '
                   f'stroke-width="{f(width * R)}" stroke-linecap="round" stroke-linejoin="round"/>')
    return "".join(out)

def caps(R, colour, top=0.22, bottom=0.16, alpha=0.95, rng=None):
    out = []
    for sgn, h in ((-1, top), (1, bottom)):
        if h <= 0: continue
        cy = sgn * R * (1.0 - h * 0.25)
        d = blob(rng, 0, cy, R * h * 2.2, 0.25, 12, 1.25, 0.55) if rng else ""
        out.append(f'<path d="{d}" fill="{colour}" fill-opacity="{alpha}"/>')
    return "".join(out)

def bands(a, rng, R, colours):
    out = []; y = -R * 1.05; k = 0
    while y < R * 1.05:
        h = R * rng.uniform(0.1, 0.26); c = colours[k % len(colours)]; k += 1
        amp = R * rng.uniform(0.01, 0.035); ph = rng.uniform(0, 6.28)
        top = [(x, y + amp * math.sin(x / R * 5 + ph)) for x in [R * (-1.1 + 0.1 * i) for i in range(23)]]
        bot = [(x, y + h + amp * math.sin(x / R * 4 + ph + 1)) for x in [R * (1.1 - 0.1 * i) for i in range(23)]]
        d = "M" + " L".join(f"{f(px)},{f(py)}" for px, py in top + bot) + "Z"
        out.append(f'<path d="{d}" fill="{c}" fill-opacity="0.32"/>'); y += h
    return "".join(out)

# ---- the bodies ----------------------------------------------------------------
def draw(name, R, uid):
    a = Art(uid); rng = random.Random(name)
    if name == "Kerbol":
        glow = a.radial([(0, "#fff6c8", 0.9), (0.45, "#ffd35a", 0.55), (0.75, "#ff9a1f", 0.18), (1, "#ff8000", 0)], r=0.5)
        body = a.radial([(0, "#fffbe8", 1), (0.55, "#ffe27a", 1), (0.85, "#ffb22e", 1), (1, "#f07a12", 1)], cx=0.47, cy=0.46, r=0.55)
        spots = patches(rng, R, 6, 0.03, 0.07, "#d8661a", 0.45, spread=0.75)
        gran = patches(rng, R, 26, 0.05, 0.12, "#fff2b0", 0.25, spread=0.9)
        cp = a.clip(f'<circle r="{f(R)}"/>')
        return a, (f'<circle r="{f(R * 1.55)}" fill="{glow}"/><circle r="{f(R)}" fill="{body}"/>'
                   f'<g clip-path="{cp}">{gran}{spots}</g>')
    if name == "Kerbin":
        shapes = "".join(f'<path d="{blob(rng, x * R, y * R, s * R, 0.55, 13)}"/>'
                         for x, y, s in ((-0.42, -0.18, 0.42), (0.38, 0.22, 0.36), (0.05, 0.62, 0.22), (-0.1, -0.62, 0.18)))
        lc = a.clip(shapes)
        land = shapes.replace("/>", ' fill="#4f8a3a"/>')
        hi = patches(rng, R, 12, 0.06, 0.16, "#b49a5c", 0.8, spread=0.85) + patches(rng, R, 8, 0.05, 0.12, "#2f6a2a", 0.6, spread=0.85)
        shelf = shapes.replace("/>", ' fill="none" stroke="#6fb4e6" stroke-opacity="0.55" stroke-width="%s"/>' % f(R * 0.05))
        feats = shelf + land + f'<g clip-path="{lc}">{hi}</g>' + caps(R, "#f4f8fb", 0.2, 0.14, rng=rng) + clouds(rng, R, 12)
        return a, sphere(a, R, ("#3f8fd6", "#123a73"), feats, atmo="#8cc8ff")
    if name == "Mun":
        feats = patches(rng, R, 7, 0.12, 0.3, "#5d5d60", 0.45) + craters(rng, a, R, 34, 0.03, 0.12, "#3c3c3f", "#d8d8d8")
        return a, sphere(a, R, ("#b8b8b8", "#55565a"), feats)
    if name == "Minmus":
        feats = patches(rng, R, 6, 0.12, 0.26, "#d7fff1", 0.6) + patches(rng, R, 6, 0.06, 0.12, "#5aa58c", 0.35) \
            + craters(rng, a, R, 8, 0.03, 0.07, "#5b9c88", "#ffffff", alpha=0.25)
        return a, sphere(a, R, ("#bff0dc", "#4e8c7b"), feats)
    if name == "Moho":
        feats = patches(rng, R, 6, 0.12, 0.28, "#5f4b3e", 0.45) + craters(rng, a, R, 26, 0.03, 0.11, "#4a3a30", "#e2cbb5")
        return a, sphere(a, R, ("#b99a80", "#4e3b2f"), feats)
    if name == "Eve":
        seas = patches(rng, R, 8, 0.12, 0.3, "#2a0d4f", 0.75, irr=0.6)
        feats = seas + patches(rng, R, 8, 0.05, 0.12, "#c79bf0", 0.35)
        return a, sphere(a, R, ("#9b5fd6", "#3a1468"), feats, atmo="#c79bff")
    if name == "Gilly":
        return a, lumpy(a, rng, R, ("#d9a99a", "#6e4236"),
                        lambda: craters(rng, a, R, 10, 0.05, 0.14, "#7a4a3e", "#f4d3c6") + patches(rng, R, 4, 0.1, 0.2, "#a8705f", 0.35),
                        irr=0.28, n=11, sx=1.08, sy=0.8)
    if name == "Duna":
        feats = patches(rng, R, 8, 0.1, 0.3, "#7a2a12", 0.5) + patches(rng, R, 6, 0.06, 0.14, "#e2875a", 0.4) \
            + caps(R, "#f3e6df", 0.16, 0.12, rng=rng) + craters(rng, a, R, 8, 0.03, 0.07, "#6e2510", "#f0a27a", alpha=0.3)
        return a, sphere(a, R, ("#d4643a", "#5e1c0b"), feats, atmo="#ffb08c")
    if name == "Ike":
        feats = patches(rng, R, 5, 0.12, 0.28, "#444446", 0.45) + craters(rng, a, R, 24, 0.03, 0.12, "#36363a", "#c8c8c8")
        return a, sphere(a, R, ("#8f8f92", "#3a3a3e"), feats)
    if name == "Dres":
        feats = patches(rng, R, 6, 0.1, 0.25, "#6a6660", 0.45) + cracks(rng, R, 3, "#4a4642", 0.04, 0.6) \
            + craters(rng, a, R, 30, 0.03, 0.1, "#55524d", "#e8e4dc")
        return a, sphere(a, R, ("#c4beb4", "#55514b"), feats)
    if name == "Jool":
        feats = bands(a, rng, R, ["#8fcb55", "#4a9532", "#a9d867", "#3d8129", "#7fbf4b", "#5aa63c"]) \
            + "".join(f'<ellipse cx="{f(x * R)}" cy="{f(y * R)}" rx="{f(w * R)}" ry="{f(w * R * 0.45)}" fill="#d9f09a" fill-opacity="0.55"/>'
                      for x, y, w in ((-0.3, 0.32, 0.12), (0.35, -0.22, 0.07), (0.1, 0.55, 0.05)))
        return a, sphere(a, R, ("#7dc04c", "#1f4f17"), feats, atmo="#b6f08a")
    if name == "Laythe":
        isl = patches(rng, R, 9, 0.04, 0.12, "#d8c08a", 0.95, irr=0.6, spread=0.8)
        feats = isl + patches(rng, R, 8, 0.04, 0.1, "#5f8f4a", 0.6, spread=0.7) + caps(R, "#eef6fb", 0.1, 0.08, rng=rng) \
            + clouds(rng, R, 9, 0.5)
        return a, sphere(a, R, ("#2f74c6", "#0b2550"), feats, atmo="#7fc0ff")
    if name == "Vall":
        feats = patches(rng, R, 7, 0.1, 0.25, "#7fa9c6", 0.45) + cracks(rng, R, 7, "#5c87a8", 0.025, 0.7) \
            + craters(rng, a, R, 10, 0.03, 0.08, "#6d97b5", "#ffffff", alpha=0.3)
        return a, sphere(a, R, ("#dbeef8", "#5d86a3"), feats)
    if name == "Tylo":
        feats = patches(rng, R, 9, 0.1, 0.3, "#6d6a68", 0.5) + craters(rng, a, R, 26, 0.03, 0.1, "#5a5755", "#ffffff")
        return a, sphere(a, R, ("#eceae6", "#6b6865"), feats)
    if name == "Bop":
        return a, lumpy(a, rng, R, ("#a08a74", "#3e3126"),
                        lambda: craters(rng, a, R, 12, 0.05, 0.14, "#4e3f32", "#d8c4ad") + patches(rng, R, 4, 0.1, 0.22, "#6b5847", 0.4),
                        irr=0.24, n=12, sx=1.0, sy=0.86)
    if name == "Pol":
        return a, lumpy(a, rng, R, ("#f0dc9a", "#8a6f3a"),
                        lambda: patches(rng, R, 14, 0.06, 0.16, "#fff3c4", 0.5) + patches(rng, R, 8, 0.05, 0.12, "#a88a4c", 0.45),
                        irr=0.2, n=14, sx=1.0, sy=0.92)
    if name == "Eeloo":
        feats = patches(rng, R, 6, 0.1, 0.25, "#c9d3d8", 0.5) + cracks(rng, R, 14, "#8b6f55", 0.018, 0.55) + cracks(rng, R, 6, "#6e5440", 0.03, 0.7) \
            + craters(rng, a, R, 8, 0.03, 0.07, "#9aa7ad", "#ffffff", alpha=0.3)
        return a, sphere(a, R, ("#f4f8fa", "#7d8a91"), feats)
    raise KeyError(name)

PARENT = {"Mun": "Kerbin", "Minmus": "Kerbin", "Gilly": "Eve", "Ike": "Duna", "Laythe": "Jool",
          "Vall": "Jool", "Tylo": "Jool", "Bop": "Jool", "Pol": "Jool"}
BODIES = ["Kerbol", "Moho", "Eve", "Gilly", "Kerbin", "Mun", "Minmus", "Duna", "Ike", "Dres",
          "Jool", "Laythe", "Vall", "Tylo", "Bop", "Pol", "Eeloo"]

def svg(w, h, defs, body, title, bg=None):
    b = f'<rect width="{w}" height="{h}" fill="{bg}"/>' if bg else ""
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}">'
            f'<title>{title}</title><defs>{"".join(defs)}</defs>{b}{body}</svg>')

def main(out):
    os.makedirs(out, exist_ok=True)
    for name in BODIES:
        # stand-alone artwork: 512 x 512, transparent
        R = 200 if name != "Kerbol" else 150
        a, g = draw(name, R, name.lower())
        open(os.path.join(out, f"{name}.svg"), "w").write(
            svg(512, 512, a.defs, f'<g id="{name.lower()}" transform="translate(256 256)">{g}</g>', f"{name}"))
        # Annunciator globe: 236 x 164 on black; a moon shows its parent at the top left
        if name in PARENT:
            a, g = draw(name, 56, name.lower() + "d")
            p, pg = draw(PARENT[name], 21, name.lower() + "p")
            body = (f'<g id="parent_{PARENT[name].lower()}" transform="translate(30 30)">{pg}</g>'
                    f'<g id="{name.lower()}" transform="translate(130 88)">{g}</g>')
            defs = a.defs + p.defs
        else:
            R = 66 if name != "Kerbol" else 52
            a, g = draw(name, R, name.lower() + "d")
            body = f'<g id="{name.lower()}" transform="translate(118 82)">{g}</g>'; defs = a.defs
        open(os.path.join(out, f"{name}-Display_236x164.svg"), "w").write(
            svg(236, 164, defs, body, f"{name} (Annunciator globe, 236 x 164)", bg="#000000"))

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else ".")
