#!/usr/bin/env python3
"""
make_drawings.py -- KC-01-2020 Stand: views from the print model and the drawing config.

    python3 make_drawings.py            # writes KC-01-2020_Views.pdf and KC-01-2020.json
    python3 ../../tools/kc_package.py KC-01-2020.json --out ../..

The model (KC-01-2020_Stand.step) is the master. This projects its views, finds the four
insert holes and writes every crop, tag, dimension and table of the drawing from the model's
coordinates, so a changed model needs only this script run again.
"""
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
import kc_printed as kp                                            # noqa: E402

STEP = "KC-01-2020_Stand.step"
VIEWS = "KC-01-2020_Views.pdf"
LEG = (0.0, math.sin(math.radians(15)), math.cos(math.radians(15)))     # up the leg's front face
NORMAL = (0.0, -LEG[2], LEG[1])                                         # out of the front face
AUX = "iso:%.6f,%.6f,%.6f" % NORMAL                                     # view A: square to the face
K = 0.5


def main():
    shape = kp.load(os.path.join(HERE, STEP))
    res = kp.render(shape, os.path.join(HERE, VIEWS), [
        ("side", "right", None),            # the L profile: u = Y, v = Z
        ("a", AUX, None),                   # view A: u = X, v = up the leg
        ("iso", "iso:1,-1,0.8", None),
    ], hidden=True)
    m = res["views"]
    side, a = kp.Page(m["side"]), kp.Page(m["a"])

    ins = kp.pick(kp.holes(shape), 4.7, axis=NORMAL)
    assert len(ins) == 4, ins
    mouths = sorted((h["p0"] if h["p0"][1] < h["p1"][1] else h["p1"] for h in ins), key=lambda p: p[2])
    along = [sum(p[i] * LEG[i] for i in range(3)) for p in mouths]       # from the foot's top face
    depth = {round(sum(p[i] * LEG[i] for i in range(3)), 1): h["depth"] for h, p in
             ((h, h["p0"] if h["p0"][1] < h["p1"][1] else h["p1"]) for h in ins)}

    # ---- sheet layout (sheet mm)
    sw, sh_ = kp.view_size(m["side"], K)
    aw, ah = kp.view_size(m["a"], K)
    a_at = (40, 48)
    side_at = (a_at[0] + aw + 45, 48)
    iso_k = 0.40
    iso_at = (side_at[0] + sw + 55, 82)

    # ---- view A: insert holes, true positions along the leg
    tags = [{"at": list(a(p)), "r": 2.35, "text": f"A{i}"} for i, p in enumerate(mouths, 1)]   # A1 nearest the foot
    rows = []
    for i, (p, t) in enumerate(zip(mouths, along), 1):
        d = depth[round(t, 1)]
        rows.append([f"A{i}", kp.fmt(p[0]), kp.fmt(t), f"Ø4.70 × {d:.1f} deep"])
    foot = (8.0, 0.0, 0.0)                  # the foot's top face, at the leg's front face
    x_left = a(( 0.0, 0.0, 0.0))[0]
    a_dims = []
    prev = foot
    for i, p in enumerate(mouths):
        y1, y2 = a(prev)[1], a(p)[1]
        a_dims.append({"v": [y2, y1, x_left], "off": -7, "text": f"{along[i] - (along[i - 1] if i else 0):.1f}"})
        prev = p
    top_end = (0.0, LEG[1] * 245.0, LEG[2] * 245.0)
    a_dims.append({"v": [a(top_end)[1], a(foot)[1], a((16.0, 0, 0))[0]], "off": 9, "text": "245.0"})
    a_dims.append({"h": [a((0, 0, 0))[0], a((16.0, 0, 0))[0], a(top_end)[1]], "off": -6, "text": "16.0"})
    a_dims.append({"h": [a((0, 0, 0))[0], a(mouths[-1])[0], a(top_end)[1]], "off": -15, "text": "8.0"})

    # ---- side view: overall sizes
    p0, p1 = side((0, 0, -20.0)), side((0, 140.0, -20.0))
    top = side((0, 65.0, 236.2))
    s_dims = [
        {"h": [p0[0], p1[0], p0[1]], "off": 16, "text": "140.0"},
        {"v": [top[1], p1[1], p1[0]], "off": 10, "text": "256.2"},
        {"v": [side((0, 140.0, 0))[1], p1[1], p1[0]], "off": 4, "text": "20.0"},
    ]
    s_callouts = [
        {"at": list(side((0, 51.98 - 24 * math.cos(math.radians(45)), 24 - 24 * math.sin(math.radians(45))))),
         "to": [22, -18], "text": "R24.0"},
        {"at": list(side((0, 30.0, 120.0))), "to": [16, -10], "text": ["LEG 20.0 THICK,", "15° FROM VERTICAL"]},
        {"at": list(side((0, 81.6, 231.6))), "to": [10, -8], "text": "R2.0 TYP, PROFILE CORNERS"},
    ]

    views = [
        kp.view(VIEWS, m["a"], K, a_at, label="VIEW A", sublabel="Square to the leg's front face",
                tags=tags, dims=a_dims, label_y=m["a"]["page_box"][3] + 8),
        kp.view(VIEWS, m["side"], K, side_at, label="SIDE VIEW", dims=s_dims, callouts=s_callouts),
        kp.view(VIEWS, m["iso"], iso_k, iso_at, label="ISOMETRIC VIEW", sublabel="Not to scale"),
    ]
    table = {"at": [side_at[0] + sw + 45, 52], "title": "INSERT HOLES (VIEW A)",
             "cols": [["TAG", 10, "middle"], ["X", 14, "end"], ["ALONG LEG", 20, "end"], ["SIZE", 34, "middle"]],
             "rows": rows, "size": 2.3}

    sheet = {"scale": K, "views": views, "notes": True, "tables": [table]}
    kp.centre(sheet)
    notes = [
        "1. The model KC-01-2020_Stand.step is the master for all geometry; dimensions here are for inspection. "
        "General tolerance: the print service's standard for MJF (about ±0.3 mm).",
        "2. Material: HP Multi Jet Fusion (MJF) PA12 (nylon 12). Colour: natural grey (not dyed). Finish: standard (bead blasted).",
        "3. Inserts: four McMaster 93365A132 brass heat-set inserts for 6-32 screws (Ø5.5 × 6.35 mm), fitted by the "
        "print service, one in each hole A1 to A4: square to the leg's front face, flush to 0.2 mm below it.",
        "4. Holes A1 to A4: Ø4.70 for the inserts, square to the leg's front face; Y in the table is along that face "
        "from the foot's top face. A1 is 36.0 deep (it runs into the foot), A2 to A4 20.0.",
        "5. Two per unit, identical (KC-01-2000). Sheet at 1:2 on A3; isometric view not to scale.",
    ]
    cfg = {
        "base": "KC-01-202",
        "name": "KerbSKY Stand",
        "title": "KerbSKY Stand",
        "subtitle": "Kerbal Controller Mk1 · KerbSKY",
        "rev": "A",
        "board_version": "Stand",
        "version_label": "Unit",
        "date": "2026-12-25",
        "status": "RELEASED",
        "created_by": "J. Rostoker",
        "approved_by": "J. Kerman",
        "package_docs": "0",
        "package_list": [["KC-01-2000", "ASSY", "Assembly Drawing"], ["KC-01-2011", "PART", "Part Control Drawing"],
                         ["KC-01-2012", "PART", "Part Control Drawing"], ["KC-01-2013", "PART", "Part Control Drawing"],
                         ["KC-01-2020", "PART", "Part Control Drawing"]],      # the KerbSKY mechanical drawings (owner, 2026-12-25)
        "doc_types": {"0": ["PART", "Part Control Drawing", ""]},
        "doc_title": {"0": "KerbSKY Stand"},
        "doc_name": {"0": "KerbSKY Stand"},
        "revisions": [["A", "Initial release (drawn from the STEP model)", "2026-12-25", "J. Kerman"]],
        "view_docs": {"0": {"pdf": VIEWS, "line_scale": 1.0, "notes": notes, "parts": [],
                            "sheets": [sheet]}},
    }
    json.dump(cfg, open(os.path.join(HERE, "KC-01-2020.json"), "w"), indent=1, ensure_ascii=False)
    print("views page", res["page_mm"], "holes along the leg", [round(t, 2) for t in along])


if __name__ == "__main__":
    main()
