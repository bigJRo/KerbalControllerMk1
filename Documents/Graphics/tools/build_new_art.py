#!/usr/bin/env python3
"""Sys Info Display splash, rear-panel labels, standby-screen concepts and the repository
banner / social preview, as SVG (text outlined with tools/textpath.py, logos from ../Logos).

    python3 build_new_art.py          # needs fontTools, Pillow, Node + Playwright (Chromium)

Writes
  Graphics/Splash/SysInfo_Splash_240x320.svg, .ai    (the card BMP: build_display_bitmaps.py)
  Labels/Rear/NAME.png (600 dpi), Labels/Rear/vector/NAME.svg, .pdf, and
      Labels/Rear/vector/Rear_{colour,black}_sheet.svg, .pdf (cut outlines in magenta)
  Graphics/Concepts/Standby/Standby_*.svg, .png and Standby_Concepts_sheet.png
  Graphics/Social/{Social_Preview_1280x640,README_Banner_1280x320}.svg, .ai, .png
The .ai files are PDFs (Illustrator opens them as editable vectors).
"""
import json, math, os, random, re, shutil, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from textpath import text_d

HERE = os.path.dirname(os.path.abspath(__file__))
G = os.path.normpath(os.path.join(HERE, ".."))
LABELS = os.path.normpath(os.path.join(G, "..", "Labels"))
GREEN, WHITE, GREY, LGREY, RED, NAVY = "#008000", "#FFFFFF", "#8C8C8C", "#C8C8C8", "#DF2226", "#0B1430"

def logo(name):
    t = open(os.path.join(G, "Logos", name + ".svg"), encoding="utf-8").read()
    vb = [float(v) for v in re.search(r'viewBox="([^"]+)"', t).group(1).split()]
    inner = re.search(r"</title>(.*)</svg>", t, re.S)
    body = inner.group(1) if inner else "".join(re.findall(r"<g id=.*?</g>", t, re.S))
    return vb[2], vb[3], re.sub(r"<defs>.*?</defs>", "", body, flags=re.S) if "<defs>" not in body else body

def place(name, x, y, w=None, h=None, gid=None):
    """A logo with its viewBox scaled to width w (or height h), top-left at x, y."""
    lw, lh, g = logo(name); s = (w / lw) if w else (h / lh)
    return f'<g id="{gid or name.lower()}" transform="translate({x:.2f} {y:.2f}) scale({s:.5f})">{g}</g>', lw * s, lh * s

def T(text, size, x, y, fill, weight=700, anchor="start", tracking=0.0, gid=None):
    d, w = text_d(text, size, x, y, weight, anchor, tracking)
    return f'<path{" id=%s" % chr(34) + gid + chr(34) if gid else ""} d="{d}" fill="{fill}"/>'

def fit(text, size, maxw, weight=700, tracking=0.0):
    """size, shrunk so the text is at most maxw wide."""
    _, w = text_d(text, size, 0, 0, weight, "start", tracking)
    return size if w <= maxw else size * maxw / w

def svg(w, h, body, title, units=""):
    size = f'width="{w}{units}" height="{h}{units}"'
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" {size}><title>{title}</title>{body}</svg>'

def save(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True); open(path, "w", encoding="utf-8").write(text)

def stars(seed, w, h, n, rmax=1.6, alpha=(0.35, 0.95)):
    r = random.Random(seed); out = []
    for _ in range(n):
        out.append(f'<circle cx="{r.uniform(0, w):.1f}" cy="{r.uniform(0, h):.1f}" r="{r.uniform(0.4, rmax):.2f}" '
                   f'fill="#FFFFFF" fill-opacity="{r.uniform(*alpha):.2f}"/>')
    return "".join(out)

# ---- 1. Sys Info Display splash, 240 x 320 (the firmware draws the version at y 280-320) ------
def sysinfo_splash():
    m, mw, mh = place("KASA_Meatball", 0, 0, w=172)
    m = m.replace("translate(0.00 0.00)", f"translate({(240 - 172) / 2 + 4:.2f} 22)")
    body = ('<rect width="240" height="320" fill="#000000"/>' + m +
            T("KCMk1", 46, 120, 222, WHITE, 800, "middle", gid="wordmark") +
            T("SYS INFO", 26, 120, 262, LGREY, 700, "middle", 0.04, gid="sys_info"))
    save(os.path.join(G, "Splash", "SysInfo_Splash_240x320.svg"),
         svg(240, 320, body, "Systems Information Display splash (240 x 320); version drawn by the firmware below y 280"))

# ---- 2. Rear-panel labels (mm) -------------------------------------------------------------
PORTS = [("DC_IN", "12 V DC IN", "5 A MAX"), ("USB_HOST", "USB HOST", "TO PC"),
         ("USB_EXP", "USB EXP", "EXPANSION"), ("EXPANSION", "EXPANSION I/O", "GX16-10")]

def nameplate(style):
    dark = style == "colour"
    W, H = (98.0 if dark else 72.0), 34.0
    bg, ink, sub = ("#1A1A1A", WHITE, LGREY) if dark else ("none", "#000000", "#333333")
    m = (place("KASA_Meatball", 3.2, 5.0, w=26.0)[0] if dark else "")
    tx = 31.5 if dark else 3.5
    body = ([f'<rect width="{W}" height="{H}" rx="2.5" fill="{bg}"/>'] if dark else []) + [m,
        T("KERBAL CONTROLLER MK1", 4.15, tx, 9.2, ink, 800),
        T("KC-01-1000  ·  FINAL ASSEMBLY", 2.5, tx, 13.4, sub, 500),
        T("INPUT  12 V DC,  5 A MAX", 3.0, tx, 19.2, ink, 700),
        T("S/N", 3.0, tx, 25.2, ink, 700),
        f'<rect x="{tx + 6.2:.2f}" y="24.6" width="{W - tx - 9.7:.2f}" height="0.3" fill="{sub}"/>',
        T("JEB'S CONTROLLER WORKS  ·  MADE ON KERBIN", 2.05, tx, 30.6, sub, 500)]
    save(os.path.join(LABELS, "Rear", "vector", f"Nameplate_{style}.svg"), svg(W, H, "".join(body), f"Rear nameplate ({style})", "mm"))

def port_label(key, line1, line2, style):
    W, H = 30.0, 9.0
    dark = style == "colour"
    bg, ink, sub = ("#1A1A1A", WHITE, LGREY) if dark else ("none", "#000000", "#333333")
    body = ([f'<rect width="{W}" height="{H}" rx="1.2" fill="{bg}"/>'] if dark else []) + [
        T(line1, 3.3, W / 2, 4.6, ink, 800, "middle"), T(line2, 2.2, W / 2, 7.6, sub, 600, "middle", 0.04)]
    save(os.path.join(LABELS, "Rear", "vector", f"Port_{key}_{style}.svg"), svg(W, H, "".join(body), f"Rear port label {line1} ({style})", "mm"))

# ---- 3. Standby-screen concepts, 1024 x 600 ------------------------------------------------
DISPLAYS = [("Annunciator", "ANNUNCIATOR"), ("InfoDisp1", "INFORMATION DISPLAY 1"),
            ("InfoDisp2", "INFORMATION DISPLAY 2"), ("ResourceDisp", "RESOURCE DISPLAY")]

def concept_a(key, name):            # today's screen, plus the display's name
    m = place("KASA_Meatball", 147, 330, w=0.258 * 900)[0]
    j = place("JCW_Logo_White", 647, 352, w=223 * 672 / 663)[0]
    body = ('<rect width="1024" height="600" fill="#000000"/>' +
            T("STAND BY FOR LINK", 74, 512, 150, GREEN, 700, "middle") +
            T(name, 34, 512, 222, LGREY, 600, "middle", 0.08) +
            f'<rect x="312" y="250" width="400" height="3" fill="{GREY}" fill-opacity="0.5"/>' + m + j)
    return body

def concept_b(key, name):            # mission patch
    s, sw, sh = place("KASA_Retro_Shield", 80, 70, h=460)
    body = ('<rect width="1024" height="600" fill="#0B1020"/>' + stars(key, 1024, 600, 140) + s +
            T(name, 40, 700, 250, WHITE, 700, "middle", 0.06) +
            f'<rect x="470" y="282" width="460" height="3" fill="{RED}"/>' +
            T("STAND BY FOR LINK", 52, 700, 360, "#3FCF5A", 700, "middle") +
            T("KERBAL CONTROLLER MK1", 22, 700, 420, GREY, 600, "middle", 0.12))
    return body

def concept_c(key, name):            # mission-control terminal
    lines = "".join(f'<rect x="0" y="{y}" width="1024" height="1" fill="#0F2A12" fill-opacity="0.55"/>' for y in range(0, 600, 4))
    box = '<rect x="40" y="40" width="944" height="520" fill="none" stroke="#2BD14A" stroke-width="3" stroke-opacity="0.8"/>'
    G2 = "#2BD14A"
    body = ('<rect width="1024" height="600" fill="#020802"/>' + lines + box +
            T("KASA MISSION CONTROL", 30, 80, 110, G2, 600, tracking=0.1) +
            T("KCMk1 // " + name, 30, 80, 160, G2, 500, tracking=0.06) +
            f'<rect x="80" y="190" width="864" height="2" fill="{G2}" fill-opacity="0.6"/>' +
            T("STAND BY FOR LINK", 80, 80, 330, G2, 700, tracking=0.04) +
            f'<rect x="80" y="352" width="40" height="8" fill="{G2}"/>' +
            T("AWAITING KERBAL SIMPIT ON USB", 26, 80, 450, "#1E9A36", 500, tracking=0.08) +
            T("NO FLIGHT IN PROGRESS", 26, 80, 495, "#1E9A36", 500, tracking=0.08))
    return body

def concept_d(key, name):            # worm, minimal
    w = place("KASA_Worm", 512 - 300, 170, w=600)[0]
    body = ('<rect width="1024" height="600" fill="#000000"/>' + w +
            T(name, 30, 512, 440, LGREY, 600, "middle", 0.12) +
            T("STAND BY FOR LINK", 26, 512, 490, GREEN, 600, "middle", 0.12))
    return body

def concepts():
    for tag, fn in (("A_Named", concept_a), ("B_Patch", concept_b), ("C_Terminal", concept_c), ("D_Worm", concept_d)):
        for key, name in DISPLAYS:
            save(os.path.join(G, "Concepts", "Standby", f"Standby_{tag}_{key}.svg"),
                 svg(1024, 600, fn(key, name), f"Standby concept {tag}: {name}"))

# ---- 5. Repository banner and social preview -----------------------------------------------
def social(W, H, fname):
    tall = H > 400
    mh = 470 if tall else 250
    m = place("KASA_Meatball", 60 if tall else 40, (H - mh) / 2, h=mh)[0]
    tx = 590 if tall else 380
    maxw = W - tx - 50
    big = fit("KERBAL CONTROLLER", 62 if tall else 54, maxw, 800)
    mid = fit("A hardware console for Kerbal Space Program", 30 if tall else 24, maxw, 500)
    y1 = H / 2 - (40 if tall else 22)
    parts = [T("KERBAL CONTROLLER", big, tx, y1, WHITE, 800),
             T("MARK 1", big * 0.92, tx, y1 + big * 1.05, "#E8F0FF", 300, tracking=0.25),
             T("A hardware console for Kerbal Space Program", mid, tx, y1 + big * 1.05 + mid * 1.9, "#9FB4D9", 500)]
    if tall:
        small = fit("Teensy 4.1  ·  Kerbal Simpit  ·  I2C panel modules", 22, maxw - 190, 500)
        parts.append(T("Teensy 4.1  ·  Kerbal Simpit  ·  I2C panel modules", small, tx, H - 70, "#6F82A8", 500))
        parts.append(place("JCW_Logo_White", W - 190, H - 170, w=150)[0])
    body = (f'<rect width="{W}" height="{H}" fill="{NAVY}"/><rect width="{W}" height="{H}" fill="url(#glow)"/>' +
            stars("social" + fname, W, H, int(260 * W * H / 819200), 1.7) + m + "".join(parts))
    defs = ('<defs><radialGradient id="glow" cx="0.28" cy="0.5" r="0.75"><stop offset="0" stop-color="#2E3192" stop-opacity="0.55"/>'
            '<stop offset="1" stop-color="#0B1430" stop-opacity="0"/></radialGradient></defs>')
    save(os.path.join(G, "Social", fname), svg(W, H, defs + body, "Kerbal Controller Mk1"))

# ---- sheets and renders ----------------------------------------------------------------------
CUT, CUT_W, GAP, SHEET_W = "#FF00FF", 0.1, 2.0, 190.0     # as Labels/tools/vec.py

def rear_sheet(style):
    """Every rear label of one style at 1:1, GAP mm apart, each in a magenta cut outline
    (on its own group, "cut"), as Labels/tools/vec.py does for the panel labels."""
    names = [f"Nameplate_{style}"] + [f"Port_{k}_{style}" for k, _, _ in PORTS]
    x = y = GAP; row = 0.0; W = 0.0; art = []; cuts = []
    for n in names:
        t = open(os.path.join(LABELS, "Rear", "vector", n + ".svg"), encoding="utf-8").read()
        w, h = (float(v) for v in re.search(r'viewBox="0 0 ([\d.]+) ([\d.]+)"', t).groups())
        if x > GAP and x + w + GAP > SHEET_W:
            x, y, row = GAP, y + row + GAP, 0.0
        inner = re.search(r"</title>(.*)</svg>", t, re.S).group(1)
        art.append(f'<g id="{n}" transform="translate({x:.2f} {y:.2f})">{inner}</g>')
        rx = 2.5 if n.startswith("Nameplate") else 1.2
        cuts.append(f'<rect x="{x:.2f}" y="{y:.2f}" width="{w}" height="{h}" rx="{rx}"/>')
        x += w + GAP; row = max(row, h); W = max(W, x)
    H = y + row + GAP
    body = (f'<g id="artwork">{"".join(art)}</g><g id="cut" fill="none" stroke="{CUT}" '
            f'stroke-width="{CUT_W}">{"".join(cuts)}</g>')
    save(os.path.join(LABELS, "Rear", "vector", f"Rear_{style}_sheet.svg"),
         svg(round(W, 2), round(H, 2), body, f"Rear labels ({style}): print sheet, cut outlines magenta", "mm"))

def render_all():
    j = []
    sp = os.path.join(G, "Splash", "SysInfo_Splash_240x320")
    j.append({"svg": sp + ".svg", "pdf": sp + ".ai"})
    rv = os.path.join(LABELS, "Rear", "vector")
    for f in sorted(os.listdir(rv)):
        if f.endswith(".svg"):
            n = f[:-4]
            j.append({"svg": os.path.join(rv, f), "pdf": os.path.join(rv, n + ".pdf"),
                      **({} if n.endswith("_sheet") else {"png": os.path.join(LABELS, "Rear", n + ".png"),
                                                          "scale": 600 / 25.4})})
    cd = os.path.join(G, "Concepts", "Standby")
    for f in sorted(os.listdir(cd)):
        if f.endswith(".svg"):
            j.append({"svg": os.path.join(cd, f), "png": os.path.join(cd, f[:-4] + ".png"), "bg": "#000000"})
    for n in ("Social_Preview_1280x640", "README_Banner_1280x320"):
        b = os.path.join(G, "Social", n)
        j.append({"svg": b + ".svg", "pdf": b + ".ai", "png": b + ".png", "bg": NAVY})
    tmp = tempfile.mkdtemp(); jf = os.path.join(tmp, "jobs.json"); json.dump(j, open(jf, "w"))
    subprocess.run(["node", os.path.join(HERE, "render_vector.js"), jf], check=True)
    shutil.rmtree(tmp)
    concept_sheet(cd)

def concept_sheet(cd):
    from PIL import Image, ImageDraw, ImageFont
    tags = [("A_Named", "A  Named"), ("B_Patch", "B  Patch"), ("C_Terminal", "C  Terminal"), ("D_Worm", "D  Worm")]
    tw, th, pad, lw, top = 384, 225, 16, 150, 40
    sheet = Image.new("RGB", (lw + 4 * (tw + pad) + pad, top + 4 * (th + pad) + pad), "#202020")
    d = ImageDraw.Draw(sheet)
    f = ImageFont.truetype(os.path.join(HERE, "fonts", "Jost-wght.ttf"), 22)
    for c, (key, _) in enumerate(DISPLAYS):
        d.text((lw + pad + c * (tw + pad) + tw / 2, top / 2 + 4), key, fill="#DDDDDD", font=f, anchor="mm")
    for r, (tag, label) in enumerate(tags):
        y = top + pad + r * (th + pad)
        d.text((pad, y + th / 2), label, fill="#DDDDDD", font=f, anchor="lm")
        for c, (key, _) in enumerate(DISPLAYS):
            im = Image.open(os.path.join(cd, f"Standby_{tag}_{key}.png")).convert("RGB").resize((tw, th), Image.LANCZOS)
            sheet.paste(im, (lw + pad + c * (tw + pad), y))
    sheet.save(os.path.join(cd, "Standby_Concepts_sheet.png"))

if __name__ == "__main__":
    sysinfo_splash()
    for st in ("colour", "black"):
        nameplate(st)
        for p in PORTS: port_label(*p, st)
    concepts()
    social(1280, 640, "Social_Preview_1280x640.svg")
    social(1280, 320, "README_Banner_1280x320.svg")
    for st in ("colour", "black"):
        rear_sheet(st)
    render_all()
    print("ok")
