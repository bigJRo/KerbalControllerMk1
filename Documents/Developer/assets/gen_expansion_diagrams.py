#!/usr/bin/env python3
"""
gen_expansion_diagrams.py -- figures for the Expansion Module Specification.

Draws two figures for Documents/Developer/Expansion_Module_Spec.md:

  Expansion_Block_Diagram   §4.1: the enclosure connectors, the Expansion Main
                            Board, the 7" panel, keyboard and encoder,
                            and every power, I2C, USB and signal path between them
  Expansion_Keypad_Layout   §7.1: the 32 keys (4 × 8) and the encoder on the 21 mm grid,
                            with matrix rows / columns and the LED chain order

Writes the SVGs next to this script, and with --png also PNGs rendered by the
pre-installed Chromium (Playwright) at --scale (default 2).

    python3 gen_expansion_diagrams.py            # SVGs only
    python3 gen_expansion_diagrams.py --png      # SVGs + PNGs

The drawing style follows gen_wiring_diagram.py. Change the figures here when
the spec's §4.1 or §7.1 changes.
"""
import argparse
import os
import subprocess
from xml.sax.saxutils import escape

FONT = "Liberation Sans, Arial, Helvetica, sans-serif"

KIND = {
    "pwr":  ("#c62828", 2.8, None,  "Power (V_12, 5 V, 3.3 V)"),
    "i2c":  ("#6a1b9a", 2.6, None,  "I2C (EXT bus, local bus)"),
    "usb":  ("#1565c0", 2.6, None,  "USB 2.0"),
    "sig":  ("#2e7d32", 2.4, None,  "Discrete signals (INT, RST, matrix, encoder, LED data)"),
    "bus":  ("#455a64", 4.5, None,  "Display bus and panel cable (LT7683 8080 16-bit)"),
}


class Svg:
    def __init__(self, w, h):
        self.w, self.h, self.o = w, h, []

    def t(self, x, y, s, size=12, weight="normal", anchor="middle", fill="#212121", italic=False):
        st = ' font-style="italic"' if italic else ""
        self.o.append('<text x="%.1f" y="%.1f" font-size="%s" font-weight="%s" text-anchor="%s" fill="%s"%s>%s</text>'
                      % (x, y, size, weight, anchor, fill, st, escape(s)))

    def rect(self, x0, y0, x1, y1, fill="#ffffff", stroke="#263238", sw=1.6, r=6, dash=None):
        d = ' stroke-dasharray="%s"' % dash if dash else ""
        self.o.append('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" rx="%s" fill="%s" stroke="%s" stroke-width="%s"%s/>'
                      % (x0, y0, x1 - x0, y1 - y0, r, fill, stroke, sw, d))

    def circle(self, cx, cy, r, fill, stroke="#263238", sw=1.6):
        self.o.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="%s" stroke="%s" stroke-width="%s"/>' % (cx, cy, r, fill, stroke, sw))

    def wire(self, pts, kind):
        col, w, dash, _ = KIND[kind]
        d = ' stroke-dasharray="%s"' % dash if dash else ""
        p = " ".join("%.1f,%.1f" % q for q in pts)
        self.o.append('<polyline points="%s" fill="none" stroke="%s" stroke-width="%s" stroke-linejoin="round" '
                      'stroke-linecap="round"%s/>' % (p, col, w, d))

    def lbl(self, x, y, s, kind, anchor="middle", size=11):
        self.t(x, y, s, size=size, weight="bold", anchor=anchor, fill=KIND[kind][0])

    def board(self, x0, y0, x1, y1, title, sub, fill="#ffffff"):
        self.rect(x0, y0, x1, y1, fill=fill)
        self.t(x0 + 14, y0 + 22, title, size=14, weight="bold", anchor="start")
        self.t(x0 + 14, y0 + 39, sub, size=11.5, anchor="start", fill="#455a64")

    def item(self, x0, y0, x1, y1, rows, size=11.5, fill="#f1f8e9", stroke="#558b2f"):
        self.rect(x0, y0, x1, y1, fill=fill, stroke=stroke, sw=1.3, r=5)
        n = len(rows)
        gap = size * 1.3
        cy = (y0 + y1) / 2 - (n - 1) * gap / 2 + size * 0.36
        for i, r in enumerate(rows):
            bold = i == 0
            self.t((x0 + x1) / 2, cy + i * gap, r, size=size + (1 if bold else 0),
                   weight="bold" if bold else "normal", fill="#212121" if bold else "#37474f")

    def legend(self, x, y, kinds, step=None):
        cx = x
        for k in kinds:
            col, w, dash, text = KIND[k]
            self.wire([(cx, y - 4), (cx + 34, y - 4)], k)
            self.t(cx + 42, y, text, size=11.5, anchor="start", fill="#37474f")
            cx += 60 + 6.4 * len(text)

    def finish(self):
        return ('<svg xmlns="http://www.w3.org/2000/svg" width="%d" height="%d" viewBox="0 0 %d %d" '
                'font-family="%s">\n<rect width="100%%" height="100%%" fill="#ffffff"/>\n%s\n</svg>\n'
                % (self.w, self.h, self.w, self.h, FONT, "\n".join(self.o)))


# --------------------------------------------------------------------------- block diagram

def block_diagram():
    s = Svg(1400, 890)
    s.t(30, 30, "KCMk1 Expansion Module: block diagram", size=19, weight="bold", anchor="start")
    s.t(30, 50, "Expansion Module Specification v0.51, §4.1. One board, one Teensy 4.1: it draws the 7\" display, reads the keypad and is the master's EXT target.",
        size=12, anchor="start", fill="#607d8b")

    # Enclosure panel connectors
    s.rect(24, 96, 226, 800, fill="#fafafa", stroke="#90a4ae", sw=1.4, r=12, dash="8 5")
    s.t(36, 118, "Enclosure panel", size=14, weight="bold", anchor="start", fill="#37474f")
    s.t(36, 135, "Cat6 from the main controller", size=11, anchor="start", fill="#607d8b")
    s.rect(42, 150, 208, 440, fill="#eceff1", stroke="#455a64", r=6)
    s.t(125, 172, "RJ45 (CN1)", size=14, weight="bold")
    pins = [(196, "4", "V_12"), (216, "2, 5", "GND"),
            (268, "1", "SDA_EXT"), (288, "3", "SCL_EXT"),
            (350, "7", "EXT_INT_1"), (370, "8", "EXT_INT_2"), (390, "6", "RST"),
            (424, "shell", "GND")]
    for y, n, sig in pins:
        s.t(58, y, n, size=11.5, anchor="start", fill="#455a64")
        s.t(90, y, sig, size=11.5, anchor="start", weight="bold", fill="#263238")
    s.rect(42, 610, 208, 700, fill="#eceff1", stroke="#455a64", r=6)
    s.t(125, 636, "USB-C panel mount", size=13.5, weight="bold")
    s.t(125, 656, "from Hub 2 Port 4", size=11, fill="#455a64")
    s.t(125, 672, "(USBC2), ≤ 1 m cable", size=11, fill="#455a64")
    s.t(125, 688, "VBUS not connected", size=11, fill="#455a64")

    # Expansion Main Board
    s.board(266, 96, 1112, 800, "Expansion Main Board", "KC-01-2701 (schematic) / 2702 (board)", fill="#e3f2fd")
    s.item(286, 150, 520, 262, ["Power", "Input: SS34 + polyfuse", "MPM3610 A: 5 V display, Teensy",
                                "MPM3610 B: 5 V key LEDs", "AP2112K: 3.3 V logic"], size=11)
    s.item(286, 268, 520, 318, ["SDA_EXT / SCL_EXT: ESD only", "pull-ups on the Ctrl Module"], size=11)
    s.item(286, 336, 520, 454, ["Signal conditioning", "ESD clamps D2, D3 (all five)", "EXT_INT_1: 47 Ω series",
                                "EXT_INT_2: 4.7 kΩ pull-up", "RST: 10 kΩ pull-up, 100 Ω + 100 nF"], size=11)
    s.t(403, 700, "USB: no hub, no conditioner", size=11, fill="#455a64", italic=True)
    s.t(403, 716, "(≈ 2 m from the Ctrl Module hub port)", size=11, fill="#455a64", italic=True)

    s.item(596, 150, 812, 724, ["Teensy 4.1", "Display: 8080 16-bit bus", "to the LT7683 (as the 1911)",
                                "Touch + keypad: software", "I2C on pins 4 / 5",
                                "EXT target on Wire2", "(pins 24 / 25), 0x15",
                                "EXT_INT_1 pin 0, RST pin 1", "EXT_INT_2 pin 11 (spare)",
                                "Keypad INT pin 2, RESET pin 7", "Encoder pins 29, 30, 10", "LED data pin 28",
                                "microSD: assets",
                                "Pages, programs, DSKY UI", "Own Kerbal Simpit link"],
           size=11, fill="#fff8e1", stroke="#f9a825")

    s.item(872, 150, 1092, 220, ["Panel header", "LT7683 bus, backlight,", "touch I2C"], size=10.5, fill="#eceff1", stroke="#455a64")
    s.item(872, 248, 1092, 318, ["TCA8418", "keypad scanner, 0x34", "debounce, event FIFO"], size=10.5)
    s.item(872, 350, 1092, 420, ["CN2, 34-pin, to the keyboard", "rows, columns, LED, 5V_LED,", "encoder A, B, push, 3V3"], size=10.5, fill="#eceff1", stroke="#455a64")
    s.item(872, 450, 1092, 510, ["SN74AHCT1G125 + 470 Ω", "LED data 3.3 V → 5 V"], size=10.5)

    # Enclosure → board
    s.wire([(208, 206), (286, 206)], "pwr"); s.lbl(240, 199, "12 V", "pwr", size=10)
    s.wire([(208, 278), (286, 278)], "i2c"); s.lbl(240, 271, "I2C", "i2c", size=10)
    s.wire([(208, 370), (286, 370)], "sig"); s.lbl(240, 363, "INT, RST", "sig", size=9.5)

    # Column 1 → Teensy
    s.wire([(520, 196), (596, 196)], "pwr"); s.lbl(558, 189, "5 V, 3.3 V", "pwr", size=10.5)
    s.wire([(520, 293), (596, 293)], "i2c"); s.lbl(558, 286, "EXT I2C", "i2c", size=10.5)
    s.wire([(520, 385), (596, 385)], "sig"); s.lbl(558, 378, "INT, RST", "sig", size=10.5)
    s.wire([(208, 655), (596, 655)], "usb"); s.lbl(403, 648, "Shielded USB lead to the Teensy's Micro-USB", "usb", size=10.5)

    # Teensy → column 3
    s.wire([(812, 185), (872, 185)], "bus"); s.lbl(842, 178, "8080", "bus", size=10.5)
    s.wire([(812, 283), (872, 283)], "i2c"); s.lbl(842, 276, "I2C, INT", "i2c", size=10.5)
    s.wire([(982, 318), (982, 350)], "sig"); s.lbl(990, 338, "ROW_0–3, COL_0–6", "sig", anchor="start", size=10)
    s.wire([(812, 480), (872, 480)], "sig"); s.lbl(842, 473, "LED", "sig", size=10.5)
    s.wire([(982, 450), (982, 420)], "sig")
    s.wire([(812, 565), (1120, 565), (1120, 405), (1092, 405)], "sig"); s.lbl(842, 558, "ENC", "sig", size=10.5)

    # Outside parts
    s.board(1160, 96, 1380, 300, "7\" panel", "ER-TFT070A2-6-5633")
    s.t(1270, 166, "LT7683 controller", size=11, fill="#37474f")
    s.t(1270, 184, "1024 × 600, landscape", size=11, fill="#37474f")
    s.t(1270, 202, "FT5316 capacitive touch", size=11, fill="#37474f")
    s.t(1270, 220, "Same panel as the main", size=11, fill="#37474f")
    s.t(1270, 238, "controller's four displays", size=11, fill="#37474f")
    s.wire([(1092, 185), (1160, 185)], "bus")

    s.board(1160, 330, 1380, 520, "Keyboard Matrix PCB", "KC-01-2711 / 2712")
    for k, line in enumerate(["32 × Kailh Choc V1", "32 × 1N4148W (anode on row)", "32 × SK6812MINI-EA",
                              "4 × 8 matrix, 21 mm grid", "100 µF bulk (C33)",
                              "PEC11R encoder (SW33), push"]):
        s.t(1270, 400 + k * 18, line, size=11, fill="#37474f")
    s.wire([(1092, 385), (1160, 385)], "sig"); s.lbl(1136, 378, "ribbon", "sig", size=10)



    s.legend(30, 860, ["pwr", "i2c", "usb", "sig", "bus"])
    return s.finish()


# --------------------------------------------------------------------------- keypad

KEYS = [  # (row 0..3, col 0..7, legend lines): SWn and LEDn at n = row * 8 + col + 1
    (0, 0, ["A"]), (0, 1, ["B"]), (0, 2, ["C"]), (0, 3, ["ITEM"]),
    (0, 4, ["1"]), (0, 5, ["2"]), (0, 6, ["3"]), (0, 7, ["RESUME"]),
    (1, 0, ["FAULT", "SUMM"]), (1, 1, ["ACK"]), (1, 2, ["MSG", "RESET"]), (1, 3, ["EXEC"]),
    (1, 4, ["4"]), (1, 5, ["5"]), (1, 6, ["6"]), (1, 7, ["CLEAR"]),
    (2, 0, ["SYS", "SUMM"]), (2, 1, ["INFO"]), (2, 2, ["PAGE"]), (2, 3, ["OPS"]),
    (2, 4, ["7"]), (2, 5, ["8"]), (2, 6, ["9"]), (2, 7, ["."]),
    (3, 0, ["MENU"]), (3, 1, ["MARK"]), (3, 2, ["HOLD"]), (3, 3, ["SPEC"]),
    (3, 4, ["−"]), (3, 5, ["0"]), (3, 6, ["+"]), (3, 7, ["PRO"]),
]
CAP_BG, CAP_FG = "#455a64", "#ffffff"   # one keycap colour for all 32 (owner, 2026-12-30)
GAP_MM = 5.0                            # the block gaps after column 3 and column 7 (owner, 2026-12-30)
BLOCKS = [(0, 2, "Page and message keys"), (3, 6, "Entry block"), (7, 7, "Finishing keys")]


def keypad():
    P = 104          # 21 mm grid pitch, ≈ 4.95 px per mm
    MM = P / 21
    G = GAP_MM * MM
    colx = lambda c: X0 + c * P + G * ((c >= 3) + (c >= 7)) - G   # left edge of column c's 21 mm cell
    CAP = 90         # keycap face (MBK caps are 17.45 × 16.45 mm; drawn square for clarity)
    X0, Y0 = 150, 250
    s = Svg(1400, 790)
    s.t(30, 30, "KCMk1 Expansion Module: keyboard layout", size=19, weight="bold", anchor="start")
    s.t(30, 50, "Expansion Module Specification v0.62, §7.1. Seen from the front. 32 Kailh Choc V1 keys in 4 rows of 8 "
        "on a 21 mm grid in three blocks, 5 mm apart, and the encoder over the gap left of RESUME (owner's model, 2026-12-30; keyboard Rev D to come).",
        size=12, anchor="start", fill="#607d8b")

    # Board outline (180 × 112 mm, as Rev C), to scale; its position against the keys is approximate
    bw, bh = 180 * MM, 112 * MM
    bx0 = X0 + 4 * P - bw / 2
    by0 = Y0 + 4 * P + 8 * MM - bh
    s.rect(bx0, by0, bx0 + bw, by0 + bh, fill="#f5f7f8", stroke="#90a4ae", sw=1.4, r=10, dash="8 5")

    for c in range(8):
        cx = colx(c) + P / 2
        s.t(cx, by0 - 34, "Col %d" % c, size=12, weight="bold", fill="#37474f")
        s.t(cx, by0 - 16, "COLUMN_%d" % c, size=10.5, fill="#2e7d32", weight="bold")
    for r in range(4):
        cy = Y0 + r * P + P / 2
        s.t(bx0 - 16, cy - 2, "Row %d" % r, size=12, weight="bold", anchor="end", fill="#37474f")
        s.t(bx0 - 16, cy + 14, "ROW_%d" % r, size=11, anchor="end", fill="#2e7d32", weight="bold")

    for row, col, leg in KEYS:
        n = row * 8 + col + 1
        x = colx(col) + (P - CAP) / 2
        y = Y0 + row * P + (P - CAP) / 2
        bg, fg = CAP_BG, CAP_FG
        s.rect(x, y, x + CAP, y + CAP, fill=bg, stroke="#263238", sw=1.4, r=9)
        size = 30 if len(leg[0]) == 1 else (15 if len(leg[0]) > 5 else 17)
        if len(leg) == 1:
            s.t(x + CAP / 2, y + CAP / 2 + size * 0.36 - 4, leg[0], size=size, weight="bold", fill=fg)
        else:
            s.t(x + CAP / 2, y + CAP / 2 - 9, leg[0], size=15, weight="bold", fill=fg)
            s.t(x + CAP / 2, y + CAP / 2 + 10, leg[1], size=15, weight="bold", fill=fg)
        s.t(x + 6, y + CAP - 7, "SW%d" % n, size=9.5, anchor="start", fill="#b0bec5")
        s.t(x + CAP - 6, y + CAP - 7, "LED%d" % n, size=9.5, anchor="end", fill="#b0bec5")

    # Encoder SW33 midway over the gap between columns 7 and 8 (board x 155.5 mm, owner's model 2026-12-30),
    # at the height of the Rev C model (the panel hole 4.6 mm above the row 0 key holes; design §2.4)
    ex = (colx(6) + colx(7)) / 2 + P / 2
    ey = Y0 + P / 2 - (17.5 / 2 + 4.6 + 3.75) * MM
    s.circle(ex, ey, 7.9 * MM, "#cfd8dc", sw=1.6)
    s.circle(ex, ey, 5 * MM, "#78909c", stroke="#455a64", sw=1.2)
    s.t(ex, ey + 5, "SW33", size=12, weight="bold", fill="#ffffff")
    s.t(ex - 8.5 * MM, ey + 4, "encoder: turn + push", size=11, anchor="end", fill="#455a64")

    # Dimension: 21 mm pitch
    dy = by0 + bh + 26
    def dim(xa, xb, text):
        s.o.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#607d8b" stroke-width="1.2"/>' % (xa, dy, xb, dy))
        for xx in (xa, xb):
            s.o.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#607d8b" stroke-width="1.2"/>' % (xx, dy - 6, xx, dy + 6))
        s.t((xa + xb) / 2, dy + 18, text, size=11, fill="#607d8b", weight="bold")
    dim(colx(0) + P / 2, colx(1) + P / 2, "21 mm")
    dim(colx(2) + P / 2, colx(3) + P / 2, "26 mm")
    dim(colx(6) + P / 2, colx(7) + P / 2, "26 mm")
    s.t(bx0 + bw / 2, dy + 38, "Keyboard PCB 180 × 112 mm (dashed; position approximate). Key centres 11.5 to 168.5 mm across it",
        size=11, fill="#607d8b")
    for c0, c1, name in BLOCKS:
        s.t((colx(c0) + colx(c1) + P) / 2, Y0 + 4 * P + 22, name, size=12, weight="bold", fill="#37474f")

    # Legend and notes
    lx = bx0 + bw + 40
    s.t(lx, by0 + 4, "Blocks", size=14, weight="bold", anchor="start")
    for i, line in enumerate(("One keycap colour; the three blocks", "are set apart by 5 mm gaps: a 26 mm", "pitch across each gap, 21 mm within.")):
        s.t(lx, by0 + 28 + i * 18, line, size=12, anchor="start", fill="#455a64")
    notes = [
        ("Keying", True),
        ("OPS nn PRO: a program. SPEC nn PRO:", False),
        ("a page over it, RESUME back.", False),
        ("ITEM n +value EXEC sets a row;", False),
        ("ITEM n EXEC does its action.", False),
        ("", False),
        ("Matrix", True),
        ("4 × 8, one 1N4148W diode per key,", False),
        ("anode on the row. TCA8418 scanner:", False),
        ("ROW0–3, COL0–7; key code", False),
        ("row × 10 + column + 1 (§7.2).", False),
        ("", False),
        ("Backlight", True),
        ("SK6812MINI-EA per key, reverse", False),
        ("mounted. Chained LED1 (A) to", False),
        ("LED32 (PRO), left to right,", False),
        ("top to bottom: LEDn lights SWn (§7.3).", False),
        ("", False),
        ("Encoder", True),
        ("PEC11R on the keyboard PCB, outside", False),
        ("the matrix (§7.5).", False),
    ]
    yy = by0 + 150
    for text, head in notes:
        if text:
            s.t(lx, yy, text, size=13 if head else 12, weight="bold" if head else "normal",
                anchor="start", fill="#212121" if head else "#455a64")
        yy += 18
    return s.finish()


def render_png(svg_path, png_path, w, h, scale):
    js = """
const { chromium } = require('playwright');
(async () => {
  const b = await chromium.launch();
  const p = await b.newPage({ viewport: { width: %d, height: %d }, deviceScaleFactor: %s });
  await p.goto('file://%s');
  await p.screenshot({ path: '%s' });
  await b.close();
})();""" % (w, h, scale, svg_path, png_path)
    subprocess.run(["node", "-e", js], check=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--png", action="store_true")
    ap.add_argument("--scale", type=float, default=2.0)
    ap.add_argument("--out", default=os.path.dirname(os.path.abspath(__file__)))
    a = ap.parse_args()
    for name, fn in (("Expansion_Block_Diagram", block_diagram), ("Expansion_Keypad_Layout", keypad)):
        svg = fn()
        sp = os.path.join(a.out, name + ".svg")
        open(sp, "w").write(svg)
        if a.png:
            w = int(svg.split('width="')[1].split('"')[0])
            h = int(svg.split('height="')[1].split('"')[0])
            render_png(sp, os.path.join(a.out, name + ".png"), w, h, a.scale)
        print("wrote", sp)


if __name__ == "__main__":
    main()
