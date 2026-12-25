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
DATE = "2026-12-24"

COMMON_NOTE = ("The model {step} is the master for all geometry; dimensions here are for inspection. "
               "General tolerance: the print service's standard for MJF (about ±0.3 mm).")
BLACK = "Material: HP Multi Jet Fusion (MJF) PA12 (nylon 12). Colour: dyed black. Finish: standard (bead blasted)."
COVER_FINISH = ("Material: HP Multi Jet Fusion (MJF) PA12 (nylon 12). Colour: grey, from the print service's range. "
                "Finish: colour vapor smoothed, all faces.")
VIEWS_NOTE = ("Front is the side towards the panel face; views third-angle. Hole positions from the model "
              "origin at the part's centre, X right and Y up as the FRONT VIEW on sheet 2 shows them. "
              "Sheet 1 at 1:2, sheet 2 at 3:5, on A3; isometric view not to scale.")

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
    return {"scale": K1, "views": views, "notes": True}


def sheet2(d, P, shape, m, hpdf):
    """The front view at 3:5 with hole tags, hole table and the part's own feature tables."""
    pg = kp.Page(m["front"])
    hs = kp.holes(shape)
    groups, extra_tables, extra_dims, callouts = [], [], [], []
    if d == "1":                                        # Cover
        screws = kp.pick(hs, 3.8, depth=37.0)
        flange = kp.pick(hs, 3.8, depth=5.0)
        enc = kp.pick(hs, 7.6)
        assert (len(screws), len(flange), len(enc)) == (9, 8, 1)
        groups = [
            ("A", [ends(h, 37.0) for h in screws],
             lambda p: "Ø3.80 THRU, CBORE Ø9.0 × 3.0" if abs(p[0]) + abs(p[1]) < 1 else "Ø3.80 THRU, CBORE Ø10.0 × 3.0", 1.9),
            ("B", [ends(h, 5.0) for h in flange], lambda p: "Ø3.80 THRU, CBORE Ø10.0 × 3.0", 1.9),
            ("C", [ends(h, 40.0) for h in enc], lambda p: "Ø7.60 THRU (ENCODER)", 3.8),
        ]
        keys = KEY_CENTRES
        ktags = [{"at": list(pg(p)), "r": 0.0, "text": f"K{i}", "size": 1.7}
                 for i, p in enumerate(reading(pg, [(x, y, 40.0) for x, y in keys]), 1)]
        krows = [[f"K{i}", kp.fmt(pg.uv(p)[0]), kp.fmt(pg.uv(p)[1])]
                 for i, p in enumerate(reading(pg, [(x, y, 40.0) for x, y in keys]), 1)]
        kcols = [["TAG", 10, "middle"], ["X", 16, "end"], ["Y", 16, "end"]]
        extra_tables += kp.split_table(krows, (276, 48), kcols, 13, gap=4,
                                       title="KEY HOLES K1–K25: 18.50 × 17.50, R1.50 CORNERS, THRU")
        extra_tables.append({"at": [276, 122], "title": "DISPLAY WINDOW (CENTRE X 0.00, Y 55.50)",
                             "cols": [["FEATURE", 42, "start"], ["SIZE", 28, "middle"], ["DEPTH", 18, "middle"]],
                             "rows": [["Bezel, raised from the face", "168.30 × 100.00", "2.0 high"],
                                      ["Recess in the bezel", "160.30 × 92.00", "2.0 deep"],
                                      ["Opening through the plate", "154.30 × 86.00", "THRU"]],
                             "size": 2.3})
        extra_tables.append({"at": [276, 150], "title": "PANEL",
                             "cols": [["FEATURE", 42, "start"], ["SIZE", 46, "start"]],
                             "rows": [["Face plate", "3.0 thick (Z 37 to 40)"],
                                      ["Side flanges", "8.0 thick, X ±100.00 to ±122.00"]],
                             "size": 2.3})
        extra = {"tags": ktags}
    elif d == "2":                                      # Base
        a = kp.pick(hs, 3.8, depth=20.0)
        bb = kp.pick(hs, 3.6, depth=6.0)
        assert (len(a), len(bb)) == (17, 10)
        groups = [("A", [ends(h, 0.0) for h in a], lambda p: "Ø3.80 THRU", 1.9),
                  ("B", [ends(h, 0.0) for h in bb], lambda p: "Ø3.60 THRU", 1.8)]
        extra = {}
    else:                                               # Back
        a = kp.pick(hs, 4.7, depth=10.0)
        bb = kp.pick(hs, 3.8, depth=8.0)
        assert (len(a), len(bb)) == (9, 8)
        groups = [("A", [ends(h, 0.0) for h in a], lambda p: "Ø4.70 × 10.0, INSERT", 2.35),
                  ("B", [ends(h, 0.0) for h in bb], lambda p: "Ø3.80 THRU", 1.9),
                  ("C", [(-75.0, -46.5, 22.0)], lambda p: "Ø25.0, FLATS 24.0, THRU", 12.5),
                  ("D", [(-75.0, -82.5, 22.0)], lambda p: "Ø22.0, FLATS 21.2, THRU", 11.0)]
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
    v = kp.view(hpdf, m["front"], K2, (22, 46), label="FRONT VIEW", sublabel="Hole positions",
                tags=tags, datum={"at": list(pg((0.0, 0.0, 0.0))), "len": 12})
    return {"scale": K2, "views": [v], "tables": tables}


def key_centres(shape):
    """Centres of the 25 key holes: the inner wires of the face (Z 40) that are 18.5 × 17.5."""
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
        "name": "Expansion Enclosure",
        "title": "Expansion Enclosure",
        "subtitle": "Kerbal Controller Mk1 · Expansion module",
        "rev": "-",
        "board_version": "Shell",
        "version_label": "Unit",
        "date": DATE,
        "status": "DRAFT",
        "created_by": "J. Rostoker",
        "approved_by": "J. Kerman",
        "package_docs": "123",
        "doc_types": {d: ["PART", "Part Control Drawing", ""] for d in "123"},
        "doc_title": {d: PARTS[d]["name"] for d in "123"},
        "doc_name": {d: PARTS[d]["name"] for d in "123"},
        "revisions": [["-", "Initial release (drawn from the STEP model)", DATE, "J. Kerman"]],
        "view_docs": {},
    }
    for d, P in PARTS.items():
        shape = kp.load(os.path.join(HERE, P["step"]))
        if d == "1":
            KEY_CENTRES = key_centres(shape)
            assert len(KEY_CENTRES) == 25, KEY_CENTRES
        base = P["step"][:10]
        vpdf, hpdf = f"{base}_Views.pdf", f"{base}_Holes.pdf"
        # views PDF: front, right and bottom with hidden lines; holes PDF: front and iso without
        m1 = kp.render(shape, os.path.join(HERE, vpdf),
                       [(k, P[k], None) for k in ("front", "right", "bottom")], hidden=True)["views"]
        m2 = kp.render(shape, os.path.join(HERE, hpdf), [("front", P["front"], None), ("iso", P["iso"], None)],
                       hidden=False)["views"]
        m1["iso"] = m2["iso"]
        notes = [COMMON_NOTE.format(step=P["step"]), COVER_FINISH if d == "1" else BLACK]
        if d == "3":
            notes.append("Inserts: nine McMaster 93365A132 brass heat-set inserts for 6-32 screws (Ø5.5 × 6.35 mm), "
                         "fitted by the print service, one in each hole A1 to A9: square to the mating face, flush to "
                         "0.2 mm below it. They take the nine enclosure screws (KC-01-2000).")
            notes.append("C and D are the rear connector holes: C the USB-C panel mount (Adafruit 4218), D the RJ45 "
                         "coupler (PENGLIN PL173), each through the 6.0 mm wall with two flats parallel to Y.")
        elif d == "1":
            notes.append("A: the nine enclosure screws, heads in the counterbores; B: the stand screws. Key holes and "
                         "display window per the tables; the encoder hole C takes the encoder shaft (no nut).")
        else:
            notes.append("A: the nine enclosure screws and the eight stand screws pass through; B: the board standoff "
                         "screws, through the 6.0 mm tabs, heads from the back.")
        notes.append(VIEWS_NOTE)
        notes = [f"{i}. {n}" for i, n in enumerate(notes, 1)]
        cfg["view_docs"][d] = {"pdf": vpdf, "line_scale": 1.0, "notes": notes, "parts": [],
                               "sheets": [sheet1(d, P, m1, vpdf, hpdf), sheet2(d, P, shape, m2, hpdf)]}
        print(P["name"], "done")
    json.dump(cfg, open(os.path.join(HERE, "KC-01-2010.json"), "w"), indent=1, ensure_ascii=False)


if __name__ == "__main__":
    main()
