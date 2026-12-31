#!/usr/bin/env python3
"""
make_drawings.py -- KC-01-2011 Cover, KC-01-2012 Base, KC-01-2013 Back: views from the print
models and the drawing config.

    python3 make_drawings.py            # writes the views PDFs and KC-01-2010.json
    python3 ../../tools/kc_package.py KC-01-2010.json --out ../..

The models (KC-01-201x_*.step) are the masters. This projects their views, finds their holes
and writes every crop, tag, dimension and table of the drawings from the models' coordinates,
so a changed model needs only this script run again.

Each shell is drawn as it faces in the unit: FRONT VIEW looks at the side towards the panel
face (the Cover's face, the Base's top, the Back's mating face), third-angle, Y up.
Hole tables give X and Y as that view shows them, from the model origin at the part's centre.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
import kc_printed as kp                                            # noqa: E402

K1, K2 = 0.5, 0.6          # sheet 1 (all views) and sheet 2 (holes) scales
DATE = "2026-12-25"
NEW = "2026-12-29"     # Cover B, Base B, Back D: the 32-key panel (owner's model of 2026-12-29)
COVER_C = "2026-12-30"  # Cover C: key blocks with 5 mm gaps, encoder moved (owner's model of 2026-12-30 14:27; E-49)

COMMON_NOTE = ("The model {step} is the master for all geometry; dimensions here are for inspection. "
               "General tolerance: the print service's standard for MJF (about ±0.3 mm).")
BLACK = "Material: HP Multi Jet Fusion (MJF) PA12 (nylon 12). Colour: dyed black. Finish: standard (bead blasted)."
COVER_FINISH = ("Material: HP Multi Jet Fusion (MJF) PA12 (nylon 12). Colour: grey, from the print service's range. "
                "Finish: colour vapor smoothed, all faces.")
VIEWS_NOTE = ("Front is the side towards the panel face; views third-angle. Hole positions from the model "
              "origin at the part's centre, X right and Y up as the FRONT VIEW on sheet 2 shows them. "
              "Sheet 1 at 1:2, sheet 2 at 3:5, sheet 3 (sections and features) at 1:1, on A3; isometric view not to scale.")

# Per shell: the view directions (front, right, bottom, iso) in the model's axes.
PARTS = {
    "1": {"name": "Cover", "step": "KC-01-2011_Cover.step", "depth": 42.0,
          "front": "top", "right": "rside", "bottom": "front", "iso": "v:1,1,1:1,0,-1",
          "depth_axis": 2, "depth_sign": 1},
    "2": {"name": "Base", "step": "KC-01-2012_Base.step", "depth": 20.0,
          "front": "top", "right": "rside", "bottom": "front", "iso": "v:1,1,1:1,0,-1",
          "depth_axis": 2, "depth_sign": 1},
    "3": {"name": "Back", "step": "KC-01-2013_Back.step", "depth": 48.0,
          "front": "bottom", "right": "lside", "bottom": "v:0,-1,0:-1,0,0", "iso": "v:-1,1,-1:-1,0,1",
          "depth_axis": 2, "depth_sign": -1},
}


def ends(h, z):
    """The end of hole h nearest the plane Z = z."""
    return h["p0"] if abs(h["p0"][2] - z) < abs(h["p1"][2] - z) else h["p1"]


def reading(page, pts):
    return sorted(pts, key=lambda p: (-round(page.uv(p)[1], 1), round(page.uv(p)[0], 1)))


def tagged(page, letter, pts, size_of, r):
    tags, rows = [], []
    for i, p in enumerate(reading(page, pts), 1):
        u, v = page.uv(p)
        tags.append({"at": list(page(p)), "r": r, "text": f"{letter}{i}"})
        rows.append([f"{letter}{i}", kp.fmt(u), kp.fmt(v), size_of(p)])
    return tags, rows


def sheet1(d, P, m, vpdf, hpdf):
    """All views at 1:2 with the overall sizes."""
    f, r, b, iso = (kp.Page(m[k]) for k in ("front", "right", "bottom", "iso"))
    fw, fh = kp.view_size(m["front"], K1)
    rw, _ = kp.view_size(m["right"], K1)
    f_at = (34, 46)
    r_at = (f_at[0] + fw + 16, f_at[1])
    b_at = (f_at[0], f_at[1] + fh + 14)
    iso_w = 150.0
    iw, ih = kp.view_size(m["iso"], 1.0)
    ik = round(min(iso_w / iw, 140.0 / ih), 3)
    iso_at = (r_at[0] + rw + 30, 60)
    # overall sizes: width along the front view's bottom edge, height at its left, depth on the right view
    x0, y0, x1, y1 = m["front"]["page_box"]
    dims_f = [{"h": [x0, x1, y1], "off": 8, "text": "244.0"},
              {"v": [y0, y1, x0], "off": -8, "text": "245.0"}]
    rx0, ry0, rx1, ry1 = m["right"]["page_box"]
    dims_r = [{"h": [rx0, rx1, ry1], "off": 8, "text": f"{P['depth']:.1f}"}]
    views = [
        kp.view(vpdf, m["front"], K1, f_at, label="FRONT VIEW", dims=dims_f),
        kp.view(vpdf, m["right"], K1, r_at, label="RIGHT VIEW", dims=dims_r),
        kp.view(vpdf, m["bottom"], K1, b_at, label="BOTTOM VIEW"),
        kp.view(hpdf, m["iso"], ik, iso_at, label="ISOMETRIC VIEW", sublabel="Not to scale"),
    ]
    sh = {"scale": K1, "views": views, "notes": True}
    kp.centre(sh)
    return sh


def sheet2(d, P, shape, m, hpdf):
    """The front view at 3:5 with hole tags, hole table and the part's own feature tables."""
    pg = kp.Page(m["front"])
    hs = kp.holes(shape)
    groups, extra_tables, extra_dims, callouts = [], [], [], []
    if d == "1":                                        # Cover
        screws = kp.pick(hs, 3.8, depth=37.0)
        flange = kp.pick(hs, 3.8, depth=5.0)
        enc = kp.pick(hs, 7.5)
        assert (len(screws), len(flange), len(enc)) == (8, 8, 1)
        groups = [
            ("A", [ends(h, 37.0) for h in screws],
             lambda p: "Ø3.80 THRU, CBORE Ø10.0 × 3.0", 1.9),
            ("B", [ends(h, 5.0) for h in flange], lambda p: "Ø3.80 THRU, CBORE Ø10.0 × 3.0", 1.9),
            ("C", [ends(h, 40.0) for h in enc], lambda p: "Ø7.50 THRU (ENCODER)", 3.75),
        ]
        keys = KEY_CENTRES
        ktags = [{"at": list(pg(p)), "r": 0.0, "text": f"K{i}", "size": 1.7}
                 for i, p in enumerate(reading(pg, [(x, y, 40.0) for x, y in keys]), 1)]
        krows = [[f"K{i}", kp.fmt(pg.uv(p)[0]), kp.fmt(pg.uv(p)[1])]
                 for i, p in enumerate(reading(pg, [(x, y, 40.0) for x, y in keys]), 1)]
        kcols = [["TAG", 10, "middle"], ["X", 16, "end"], ["Y", 16, "end"]]
        extra_tables += kp.split_table(krows, (276, 48), kcols, 13, gap=4,
                                       title="KEY HOLES K1–K32: 18.50 × 17.50, R1.50 CORNERS, THRU")
        extra_tables.append({"at": [276, 122], "title": "DISPLAY WINDOW (CENTRE X 0.00, Y 55.50)",
                             "cols": [["FEATURE", 42, "start"], ["SIZE", 28, "middle"], ["DEPTH", 18, "middle"]],
                             "rows": [["Bezel, raised from the face", "174.30 × 106.00", "2.0 high"],
                                      ["Recess in the bezel", "166.30 × 98.00", "2.0 deep"],
                                      ["Opening through the plate", "158.30 × 90.00", "THRU"]],
                             "size": 2.3})
        extra_tables.append({"at": [276, 150], "title": "PANEL",
                             "cols": [["FEATURE", 42, "start"], ["SIZE", 46, "start"]],
                             "rows": [["Face plate", "3.0 thick (Z 37 to 40)"],
                                      ["Encoder pocket (back)", "16.00 × 16.00 × 1.5, R0.50, at C1"],
                                      ["Side flanges", "8.0 thick, X ±100.00 to ±122.00"]],
                             "size": 2.3})
        extra = {"tags": ktags}
    elif d == "2":                                      # Base
        a = kp.pick(hs, 3.8, depth=20.0)
        bb = kp.pick(hs, 3.6, depth=6.0)
        assert (len(a), len(bb)) == (16, 10)
        groups = [("A", [ends(h, 0.0) for h in a], lambda p: "Ø3.80 THRU", 1.9),
                  ("B", [ends(h, 0.0) for h in bb], lambda p: "Ø3.60 THRU", 1.8)]
        extra = {}
    else:                                               # Back
        a = kp.pick(hs, 4.7, depth=10.0)
        bb = kp.pick(hs, 3.8, depth=8.0)
        assert (len(a), len(bb)) == (8, 8)
        groups = [("A", [ends(h, 0.0) for h in a], lambda p: "Ø4.70 × 10.0, INSERT", 2.35),
                  ("B", [ends(h, 0.0) for h in bb], lambda p: "Ø3.80 THRU", 1.9),
                  ("C", [(-75.0, -46.5, 22.0)], lambda p: "Ø25.0, FLATS 24.0, THRU", 12.5),
                  ("D", [(-75.0, -82.5, 22.0)], lambda p: "Ø24.0, FLATS 22.0, THRU", 12.0)]
        extra = {}
    tags, rows = [], []
    for letter, pts, size_of, r in groups:
        t, rw = tagged(pg, letter, pts, size_of, r)
        tags += t
        rows += rw
    tags += extra.get("tags", [])
    per = 20 if d != "1" else 18
    cols = [["TAG", 10, "middle"], ["X", 15, "end"], ["Y", 15, "end"], ["SIZE", 46 if d == "1" else 36, "middle"]]
    tables = kp.split_table(rows, (182, 48), cols, per, gap=4)
    tables += extra_tables
    cuts = [{"a": list(pg(sec["line"][0])), "b": list(pg(sec["line"][1])), "text": sec["key"], "look": sec["look"]}
            for sec in SECTIONS[d]]
    v = kp.view(hpdf, m["front"], K2, (22, 46), label="FRONT VIEW", sublabel="Hole positions; sections on sheet 3",
                tags=tags, datum={"at": list(pg((0.0, 0.0, 0.0))), "len": 12}, cuts=cuts,
                label_y=m["front"]["page_box"][3] + 10)
    sh = {"scale": K2, "views": [v], "tables": tables}
    kp.centre(sh)
    return sh


K3 = 1.0                   # sheet 3 (sections) scale

# Per shell: two sections (cut = (axis, value, keep side)), the view each is seen in, the
# direction it is viewed in on the sheet 2 front view, and its sizes and callouts (model points).
SECTIONS = {
    "1": [
        {"key": "A", "cut": (1, -7.75, 1), "view": "front", "line": ((-122.0, -7.75, 40.0), (122.0, -7.75, 40.0)), "look": [0, -1],
         "dims": [("h", (-105, -7.75, 40), (-95, -7.75, 40), -6, "10.0"), ("h", (-122, -7.75, 0), (-105, -7.75, 0), 6, "17.0"),
                  ("v", (-122, -7.75, 0), (-122, -7.75, 8), -6, "8.0"), ("v", (122, -7.75, 0), (122, -7.75, 40), 8, "40.0"),
                  ("v", (122, -7.75, 0), (122, -7.75, 42), 18, "42.0"), ("v", (-50, -7.75, 0), (-50, -7.75, 37), 0, "37.0"),
                  ("h", (57.5, -7.75, 37), (73.5, -7.75, 37), 10, "16.0")],
         "callouts": [((-70, -7.75, 38.5), [8, -10], "FACE PLATE 3.0"),
                      ((65.5, -7.75, 39.2), [24, -22], ["ENCODER HOLE C1 Ø7.5 THROUGH 1.5 OF PLATE;",
                                                          "POCKET 16.0 × 16.0 × 1.5 DEEP BEHIND, R0.5 CORNERS"])]},
        {"key": "B", "cut": (0, 0.0, 1), "view": "v:-1,0,0:0,-1,0", "line": ((0.0, 122.5, 40.0), (0.0, -122.5, 40.0)), "look": [1, 0],
         "dims": [("h", (0, 122.5, 40), (0, 112.5, 40), -6, "10.0"), ("v", (0, -122.5, 0), (0, -122.5, 40), 8, "40.0"),
                  ("h", (0, -112.5, 0), (0, -122.5, 0), 6, "10.0")],
         "callouts": [((0, 106.5, 41), [6, -14], "BEZEL 2.0 HIGH, 4.0 WIDE"),
                      ((0, 102.5, 40), [40, -10], ["RECESS 2.0 DEEP,", "LIP 4.0 ROUND THE OPENING"]),
                      ((0, -45, 38.5), [8, -10], "KEY PLATE 3.0")]},
    ],
    "2": [
        {"key": "A", "cut": (1, -106.5, 1), "view": "front", "line": ((-122.0, -106.5, 0.0), (122.0, -106.5, 0.0)), "look": [0, -1],
         "dims": [("h", (-122, -106.5, 0), (-95, -106.5, 0), -6, "27.0"), ("v", (122, -106.5, -20), (122, -106.5, 0), 8, "20.0"),
                  ("h", (-7.5, -106.5, 0), (7.5, -106.5, 0), -6, "15.0"), ("h", (78.5, -106.5, 0), (95, -106.5, 0), -6, "16.5")],
         "callouts": [((81, -106.5, -3), [-8, 10], "TAB 6.0 THICK")]},
        {"key": "B", "cut": (0, 0.0, 1), "view": "v:-1,0,0:0,-1,0", "line": ((0.0, 122.5, 0.0), (0.0, -122.5, 0.0)), "look": [1, 0],
         "dims": [("h", (0, 122.5, 0), (0, 112.5, 0), -6, "10.0"), ("h", (0, -7, 0), (0, -22, 0), -6, "15.0"),
                  ("h", (0, -99, -6), (0, -112.5, -6), 6, "13.5")],
         "callouts": [((0, -9, -3), [14, -12], "CENTRE PLATE 6.0 THICK"), ((0, -105, -3), [10, -12], "TAB 6.0 THICK")]},
        {"key": "C", "cut": (0, -88.6, 1), "view": "v:-1,0,0:0,-1,0", "line": ((-88.6, 122.5, 0.0), (-88.6, -122.5, 0.0)), "look": [1, 0],
         "dims": [("h", (-88.6, 112.5, -6), (-88.6, 99.31, -6), 6, "13.19"), ("h", (-88.6, 16.31, -6), (-88.6, -22, -6), 6, "38.31"),
                  ("h", (-88.6, 106.81, 0), (-88.6, 0, 0), -12, "106.81"), ("h", (-88.6, 8.81, 0), (-88.6, 0, 0), -6, "8.81"),
                  ("v", (-88.6, -122.5, -20), (-88.6, -122.5, 0), 8, "20.0")],
         "callouts": [((-88.6, 102, -3), [10, -27], "UPPER TAB 6.0 THICK, HOLE B1"),
                      ((-88.6, 13.5, -3), [24, -27], "CENTRE PLATE WING, HOLE B3")]},
    ],
    "3": [
        {"key": "A", "cut": (1, 0.0, 1), "view": "v:0,-1,0:-1,0,0", "line": ((122.0, 0.0, 0.0), (-122.0, 0.0, 0.0)), "look": [0, -1],
         "dims": [("h", (105, 0, 48), (95, 0, 48), 6, "10.0"), ("v", (-122, 0, 0), (-122, 0, 8), 6, "8.0"),
                  ("v", (-105, 0, 0), (-105, 0, 48), 14, "48.0"), ("h", (122, 0, 0), (105, 0, 0), -6, "17.0")],
         "callouts": [((-50, 0, 45), [8, 10], "BACK WALL 6.0"),
                      ((100, 0, 5), [-30, 14], "INSERT HOLE Ø4.7 × 10.0")]},
        {"key": "B", "cut": (0, -75.0, -1), "view": "v:1,0,0:0,-1,0", "line": ((-75.0, 122.5, 0.0), (-75.0, -122.5, 0.0)), "look": [1, 0],
         "dims": [("v", (-75, -122.5, 0), (-75, -122.5, 28), 8, "28.0"), ("v", (-75, 122.5, 0), (-75, 122.5, 48), -8, "48.0")],
         "callouts": [((-75, -105, 25), [10, 10], "CONNECTOR WALL 6.0 (Z 22 TO 28)"),
                      ((-75, -46.5, 25), [6, 12], "C1"), ((-75, -82.5, 25), [6, 12], "D1")]},
    ],
}

FEATURES = {
    "1": [["Walls", "10.0 all round; cavity 190.0 × 225.0 (X ±95.00, Y ±112.50), 37.0 deep (Z 0 to 37)"],
          ["Face plate", "3.0 (Z 37 to 40)"],
          ["Side flanges", "8.0 thick, 17.0 wide (X ±105.00 to ±122.00), Z 0 to 8"],
          ["Key holes", "32, 18.50 × 17.50, 4 × 8 on a 21.00 grid with 5.0 gaps: X −78.50 to −36.50 | −10.50 to 52.50 | 78.50; Y −29.00 to −92.00"],
          ["Encoder", "Hole C1 Ø7.50 at X 65.50, Y −7.75, through 1.5 of plate; pocket 16.00 × 16.00 × 1.5 behind on C1 (Z 37 to 38.5), R0.5"],
          ["Display bezel", "174.30 × 106.00, 2.0 high (4.0 wide round the recess), corners R2.0"],
          ["Display recess, opening", "Recess 166.30 × 98.00 × 2.0 deep; opening 158.30 × 90.00 (4.0 lip); centre X 0.00, Y 55.50"],
          ["Corners", "Outer vertical edges and flange corners R5.0; cavity corners R2.0; bezel R2.0; key holes R1.5"]],
    "2": [["Outline", "244.0 × 245.0 × 20.0; outer corners R5.0"],
          ["Walls", "Sides 27.0 (X ±95.00 to ±122.00); ends 10.0 (Y ±112.50 to ±122.50)"],
          ["Openings", "190.0 × 225.0 below Z −6; at the top face two, 190.0 wide: Y −7.00 to 112.50 and −112.50 to −22.00"],
          ["Centre plate", "6.0 thick (Z −6 to 0), Y −22.00 to −7.00; wings to Y 16.31 at X −95.00 to −78.50 and 75.79 to 95.00; B3 to B7"],
          ["Upper tabs", "6.0 thick, Y 99.31 to 112.50; left X −95.00 to −81.10, right X 75.79 to 95.00; holes B1, B2 (section C–C)"],
          ["Lower tabs", "6.0 thick, Y −112.50 to −99.00: centre 15.0 wide (X ±7.50), corners X ±78.50 to ±95.00; holes B8 to B10; R2.0 fillets"]],
    "3": [["Flange", "244.0 × 245.0, 8.0 thick (Z 0 to 8)"],
          ["Shell", "210.0 × 245.0 (X ±105.00) to Z 48.0; walls 10.0, cavity 190.0 × 225.0, 42.0 deep; back wall 6.0"],
          ["Connector step (outside)", "Recessed to Z 28.0 over X 45.00 to 105.00, Y −122.50 to −22.50"],
          ["Connector step (inside)", "Floor at Z 22.0 over X 35.00 to 95.00, Y −112.50 to −12.50; wall 6.0"],
          ["Corners", "Outer vertical edges and flange corners R5.0; cavity corners R2.0"]],
}


def sheet3(d, m, spdf):
    views = []
    y = 54.0
    for sec in SECTIONS[d]:
        mm = m["sec" + sec["key"]]
        pg = kp.Page(mm)
        dims, cos = [], []
        for kind, a, b, off, text in sec["dims"]:
            pa, pb = pg(a), pg(b)
            dims.append({"h": [pa[0], pb[0], pa[1]], "off": off, "text": text} if kind == "h"
                        else {"v": [pa[1], pb[1], pa[0]], "off": off, "text": text})
        for at, to, text in sec["callouts"]:
            cos.append({"at": list(pg(at)), "to": to, "text": text})
        w, h = kp.view_size(mm, K3)
        views.append(kp.view(spdf, mm, K3, (40, y), label=f"SECTION {sec['key']}–{sec['key']}", dims=dims, callouts=cos))
        y += h + 30
    table = {"at": [20, 214], "title": "FEATURES (X, Y AS THE SHEET 2 FRONT VIEW SHOWS THEM)",
             "cols": [["FEATURE", 44, "start"], ["SIZE", 150, "start"]], "rows": FEATURES[d], "size": 2.3}
    sh = {"scale": K3, "views": views, "tables": [table]}
    kp.centre(sh, area=(18.0, 40.0, 402.0, 208.0), move_tables=False)
    return sh


def key_centres(shape):
    """Centres of the 32 key holes: the inner wires of the face (Z 40) that are 18.5 × 17.5."""
    from OCP.BRepAdaptor import BRepAdaptor_Surface
    from OCP.BRepBndLib import BRepBndLib
    from OCP.BRepTools import BRepTools
    from OCP.Bnd import Bnd_Box
    from OCP.GeomAbs import GeomAbs_Plane
    from OCP.TopAbs import TopAbs_FACE, TopAbs_WIRE
    from OCP.TopExp import TopExp_Explorer
    from OCP.TopoDS import TopoDS

    def box(s):
        b = Bnd_Box()
        BRepBndLib.Add_s(s, b, True)
        a, c = b.CornerMin(), b.CornerMax()
        return a.X(), a.Y(), a.Z(), c.X(), c.Y(), c.Z()
    out = []
    ex = TopExp_Explorer(shape, TopAbs_FACE)
    while ex.More():
        f = TopoDS.Face(ex.Current())
        s = BRepAdaptor_Surface(f)
        bf = box(f)
        if s.GetType() == GeomAbs_Plane and abs(bf[2] - 40) < 1e-3 and abs(bf[5] - 40) < 1e-3:
            ow = BRepTools.OuterWire_s(f)
            we = TopExp_Explorer(f, TopAbs_WIRE)
            while we.More():
                w = we.Current()
                if not w.IsSame(ow):
                    x0, y0, _, x1, y1, _ = box(w)
                    if abs(x1 - x0 - 18.5) < 0.05 and abs(y1 - y0 - 17.5) < 0.05:
                        out.append((round((x0 + x1) / 2, 3), round((y0 + y1) / 2, 3)))
                we.Next()
        ex.Next()
    return out


KEY_CENTRES = []


def main():
    global KEY_CENTRES
    cfg = {
        "base": "KC-01-201",
        "name": "KerbSKY Enclosure",
        "title": "KerbSKY Enclosure",
        "subtitle": "Kerbal Controller Mk1 · KerbSKY",
        "rev": "A",
        "board_version": "Shell",
        "version_label": "Unit",
        "date": DATE,
        "status": "RELEASED",
        "created_by": "J. Rostoker",
        "approved_by": "J. Kerman",
        "package_docs": "123",
        "package_list": [["KC-01-2000", "ASSY", "Assembly Drawing"], ["KC-01-2011", "PART", "Part Control Drawing"],
                         ["KC-01-2012", "PART", "Part Control Drawing"], ["KC-01-2013", "PART", "Part Control Drawing"],
                         ["KC-01-2020", "PART", "Part Control Drawing"]],      # the KerbSKY mechanical drawings (owner, 2026-12-25)
        "doc_types": {d: ["PART", "Part Control Drawing", ""] for d in "123"},
        "doc_title": {d: "KerbSKY " + PARTS[d]["name"] for d in "123"},
        "doc_name": {d: "KerbSKY " + PARTS[d]["name"] for d in "123"},
        "revisions": [["A", "Initial release (drawn from the STEP model)", DATE, "J. Kerman"]],
        "doc_rev": {"1": "C", "2": "B", "3": "D"},
        "doc_date": {"1": COVER_C, "2": NEW, "3": NEW},
        "doc_revisions": {"1": [["A", "Initial release (drawn from the STEP model)", DATE, "J. Kerman"],
                                ["B", "32 key holes; encoder moved, pocket behind; larger window; no centre boss", NEW, "J. Kerman"],
                                ["C", "Key holes in three blocks, 5 mm gaps; encoder hole and pocket 8 mm left", COVER_C, "J. Kerman"]],
                          "2": [["A", "Initial release (drawn from the STEP model)", DATE, "J. Kerman"],
                                ["B", "Centre bar now a 6.0 plate; tabs moved for the wider keyboard; no centre hole", NEW, "J. Kerman"]],
                          "3": [["A", "Initial release (drawn from the STEP model)", DATE, "J. Kerman"],
                                ["B", "Hole D flats 21.2 to 21.5 apart, for the USB-C panel mount", DATE, "J. Kerman"],
                                ["C", "Hole D Ø22.0 to Ø24.0, flats 21.5 to 22.0 apart", "2026-12-26", "J. Kerman"],
                                ["D", "Centre boss and insert A5 removed: eight inserts", NEW, "J. Kerman"]]},
        "view_docs": {},
    }
    for d, P in PARTS.items():
        shape = kp.load(os.path.join(HERE, P["step"]))
        if d == "1":
            KEY_CENTRES = key_centres(shape)
            assert len(KEY_CENTRES) == 32, KEY_CENTRES
        base = P["step"][:10]
        vpdf, hpdf = f"{base}_Views.pdf", f"{base}_Holes.pdf"
        # views PDF: front, right and bottom with hidden lines; holes PDF: front and iso without
        m1 = kp.render(shape, os.path.join(HERE, vpdf),
                       [(k, P[k], None) for k in ("front", "right", "bottom")], hidden=True)["views"]
        m2 = kp.render(shape, os.path.join(HERE, hpdf), [("front", P["front"], None), ("iso", P["iso"], None)],
                       hidden=False)["views"]
        m1["iso"] = m2["iso"]
        spdf = f"{base}_Sections.pdf"
        m3 = kp.render(shape, os.path.join(HERE, spdf),
                       [("sec" + sec["key"], sec["view"], None, sec["cut"]) for sec in SECTIONS[d]])["views"]
        notes = [COMMON_NOTE.format(step=P["step"]), COVER_FINISH if d == "1" else BLACK]
        if d == "3":
            notes.append("Inserts: eight McMaster 93365A132 brass heat-set inserts for 6-32 screws (Ø5.5 × 6.35 mm), "
                         "fitted by the print service, one in each hole A1 to A8: square to the mating face, flush to "
                         "0.2 mm below it. They take the eight enclosure screws (KC-01-2000).")
            notes.append("C and D are the rear connector holes: C the USB-C panel mount (Adafruit 4218), D the RJ45 "
                         "coupler (PENGLIN PL173), each through the 6.0 mm wall with two flats parallel to Y.")
        elif d == "1":
            notes.append("A: the eight enclosure screws, heads in the counterbores; B: the stand screws. Key holes and "
                         "display window per the tables; the encoder hole C takes the encoder shaft (no nut), its body "
                         "in the pocket behind.")
        else:
            notes.append("A: the eight enclosure screws and the eight stand screws pass through; B: the board standoff "
                         "screws, through the 6.0 mm tabs, heads from the back.")
        notes.append(VIEWS_NOTE)
        notes = [f"{i}. {n}" for i, n in enumerate(notes, 1)]
        cfg["view_docs"][d] = {"pdf": vpdf, "line_scale": 1.0, "notes": notes, "parts": [],
                               "sheets": [sheet1(d, P, m1, vpdf, hpdf), sheet2(d, P, shape, m2, hpdf), sheet3(d, m3, spdf)]}
        print(P["name"], "done")
    json.dump(cfg, open(os.path.join(HERE, "KC-01-2010.json"), "w"), indent=1, ensure_ascii=False)


if __name__ == "__main__":
    main()
