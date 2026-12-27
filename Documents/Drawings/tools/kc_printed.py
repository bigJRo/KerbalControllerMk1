#!/usr/bin/env python3
"""
kc_printed.py -- helpers for the part drawings of printed parts, whose master is a STEP model.

A source folder's make_drawings.py uses these to project the model's views (kc_step_views.py),
find its holes, and write the kc_package.py config: view crops, hole tags, hole tables and
dimensions, all placed from model coordinates. kc_package.py then builds the drawing as usual.

    holes(shape)                  round holes (internal cylinders), one entry per hole
    pick(holes, d, axis, ...)     the holes of one size and direction
    Page(map)                     model point -> views-page mm, for one projected view
    view(...)                     a kc_package view entry cropped round a projected view
    tag_rows(...)                 hole tags for a view and the rows of its hole table
    split_table(...)              a long hole table set out in side-by-side columns
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kc_step_views as sv                                       # noqa: E402

from OCP.BRepAdaptor import BRepAdaptor_Surface                  # noqa: E402
from OCP.GeomAbs import GeomAbs_Cylinder                         # noqa: E402
from OCP.TopAbs import TopAbs_FACE, TopAbs_REVERSED              # noqa: E402
from OCP.TopExp import TopExp_Explorer                           # noqa: E402
from OCP.TopoDS import TopoDS                                    # noqa: E402

load = sv.load
export = sv.export
render = sv.render


def holes(shape):
    """Every internal cylindrical face of a full turn (or two halves of one) as a hole:
    {"d", "axis" (unit, from p0 to p1), "p0", "p1", "depth"}. Coaxial faces of one diameter
    are merged. Faces of part of a turn (fillets, slots) are left out."""
    raw = []
    ex = TopExp_Explorer(shape, TopAbs_FACE)
    while ex.More():
        f = TopoDS.Face(ex.Current())
        a = BRepAdaptor_Surface(f)
        if a.GetType() == GeomAbs_Cylinder:
            c = a.Cylinder()
            inner = (f.Orientation() == TopAbs_REVERSED) != (not c.Direct())
            turn = a.LastUParameter() - a.FirstUParameter()
            if inner:
                ax, l = c.Axis().Direction(), c.Axis().Location()
                d = (ax.X(), ax.Y(), ax.Z())
                v0, v1 = a.FirstVParameter(), a.LastVParameter()
                p0 = tuple(l.Coord()[i] + d[i] * v0 for i in range(3))
                p1 = tuple(l.Coord()[i] + d[i] * v1 for i in range(3))
                raw.append([round(2 * c.Radius(), 3), d, p0, p1, turn])
        ex.Next()
    out = []
    for dia, d, p0, p1, turn in raw:
        for h in out:                       # same hole: same diameter, parallel, coaxial
            if abs(h["d"] - dia) > 1e-3 or abs(abs(sum(a * b for a, b in zip(h["axis"], d))) - 1) > 1e-6:
                continue
            w = [p0[i] - h["p0"][i] for i in range(3)]
            t = sum(a * b for a, b in zip(w, h["axis"]))
            if math.dist(w, [t * a for a in h["axis"]]) < 1e-3:
                ts = sorted([0, h["depth"], t, sum((p1[i] - h["p0"][i]) * h["axis"][i] for i in range(3))])
                base = h["p0"]
                h["p0"] = tuple(base[i] + h["axis"][i] * ts[0] for i in range(3))
                h["p1"] = tuple(base[i] + h["axis"][i] * ts[-1] for i in range(3))
                h["depth"] = ts[-1] - ts[0]
                h["turn"] += turn
                break
        else:
            out.append({"d": dia, "axis": d, "p0": p0, "p1": p1, "depth": math.dist(p0, p1), "turn": turn})
    return [h for h in out if h["turn"] > 2 * math.pi - 1e-3]


def pick(hs, d, axis=(0, 0, 1), depth=None, where=None):
    """Holes of diameter d along axis (either sense), optionally of a depth and passing a test
    where(h). Sorted in reading order of their mid-points: top to bottom (+Y first), then left
    to right."""
    sel = [h for h in hs if abs(h["d"] - d) < 1e-2
           and abs(abs(sum(a * b for a, b in zip(h["axis"], axis))) - 1) < 1e-3
           and (depth is None or abs(h["depth"] - depth) < 1e-2)
           and (where is None or where(h))]
    return sel


def mid(h):
    return tuple((a + b) / 2 for a, b in zip(h["p0"], h["p1"]))


class Page:
    """Model point -> views-page mm for one projected view (an entry of render()'s "views")."""

    def __init__(self, m):
        self.m = m

    def __call__(self, p):
        u, v = sv.uv(self.m["view"], p)
        return round(self.m["ox"] + u, 3), round(self.m["oy"] - v, 3)

    def uv(self, p):
        return sv.uv(self.m["view"], p)


def view(pdf, m, k, at, pad=3.0, label=None, sublabel=None, **extra):
    """A kc_package view: the projected view cropped with pad mm round it, drawn at k, its
    crop's top-left at sheet position at."""
    x0, y0, x1, y1 = m["page_box"]
    v = {"pdf": pdf, "page": 1, "src": [round(x0 - pad, 2), round(y0 - pad, 2), round(x1 + pad, 2), round(y1 + pad, 2)],
         "k": k, "at": [round(at[0], 2), round(at[1], 2)]}
    if label:
        v["label"] = label
    if sublabel:
        v["sublabel"] = sublabel
    v.update(extra)
    return v


def view_size(m, k, pad=3.0):
    x0, y0, x1, y1 = m["page_box"]
    return (x1 - x0 + 2 * pad) * k, (y1 - y0 + 2 * pad) * k


def fmt(x):
    x = 0.0 if abs(x) < 0.005 else x
    return f"{x:.2f}"


def tag_rows(page, groups, order="reading"):
    """groups: [(letter, [model points], size text)]. Returns (tags, rows): tags for the view
    (at the points' page positions) and hole-table rows [tag, X, Y, size] with X and Y as the
    view shows them (u right, v up, from the model origin). Each group is numbered in reading
    order: top row first, left to right."""
    tags, rows = [], []
    for letter, pts, size_text, r in groups:
        pts = sorted(pts, key=lambda p: (-round(page.uv(p)[1], 1), round(page.uv(p)[0], 1)))
        for i, p in enumerate(pts, 1):
            t = f"{letter}{i}"
            u, v = page.uv(p)
            tags.append({"at": list(page(p)), "r": r, "text": t})
            rows.append([t, fmt(u), fmt(v), size_text])
    return tags, rows


def split_table(rows, at, cols, per_col, gap=4.0, size=2.3, title="HOLE TABLE"):
    """A hole table as side-by-side tables of per_col rows each; only the first has the title."""
    out = []
    x, y = at
    w = sum(c[1] for c in cols)
    for i in range(0, len(rows), per_col):
        t = {"at": [round(x, 2), y], "cols": cols, "rows": rows[i:i + per_col], "size": size}
        if i == 0 and title:
            t["title"] = title
        out.append(t)
        x += w + gap
    return out


HOLE_COLS = [["TAG", 10, "middle"], ["X", 16, "end"], ["Y", 16, "end"], ["SIZE", 30, "middle"]]


# --------------------------------------------------------------------------- sheet layout

AREA = (18.0, 44.0, 402.0, 226.0)       # free drawing area of an A3 KC sheet: below the revision
                                        # block, above the notes and title block


def _view_box(v):
    """Rough sheet extent of a view with its dims, callouts, cuts and label."""
    x0, y0, x1, y1 = v["src"]
    k = v["k"]
    X, Y = v["at"]
    bx0, by0, bx1, by1 = X, Y, X + (x1 - x0) * k, Y + (y1 - y0) * k

    def to_sheet(px, py):
        return X + (px - x0) * k, Y + (py - y0) * k
    for dm in v.get("dims", []):
        off = dm.get("off", -6)
        if "h" in dm:
            _, yy = to_sheet(0, dm["h"][2])
            by0, by1 = min(by0, yy + off - 4), max(by1, yy + off + 4)
        else:
            xx, _ = to_sheet(dm["v"][2], 0)
            bx0, bx1 = min(bx0, xx + off - 4), max(bx1, xx + off + 4)
    for co in v.get("callouts", []):
        px, py = to_sheet(*co["at"])
        dx, dy = co["to"]
        lines = co["text"] if isinstance(co["text"], list) else [co["text"]]
        w = max(len(t) for t in lines) * co.get("size", 2.5) * 0.52
        ex, ey = px + dx, py + dy
        bx0, bx1 = min(bx0, ex - (w if dx < 0 else 0)), max(bx1, ex + (w if dx >= 0 else 0))
        by0, by1 = min(by0, ey - 3), max(by1, ey + 3.3 * len(lines))
    if v.get("cuts"):
        bx0, by0, bx1, by1 = bx0 - 12, by0 - 12, bx1 + 12, by1 + 12
    if v.get("label"):
        ly = (to_sheet(x0, v["label_y"])[1] if "label_y" in v else by1) + 5
        by1 = max(by1, ly + (4.5 if v.get("sublabel") else 1.0))
    return bx0, by0, bx1, by1


def _table_box(t):
    w = sum(c[1] for c in t["cols"])
    h = 5.2 + len(t["rows"]) * t.get("size", 2.3) * 1.9
    x, y = t["at"]
    return x, y - (5 if t.get("title") else 0), x + w, y + h


def centre(sheet, area=AREA, move_tables=True):
    """Move a sheet's views, tables and free texts together so that their joint extent is
    centred in the free drawing area. Returns the shift (dx, dy)."""
    boxes = [_view_box(v) for v in sheet["views"]]
    if move_tables:
        boxes += [_table_box(t) for t in sheet.get("tables", [])]
    x0 = min(b[0] for b in boxes)
    y0 = min(b[1] for b in boxes)
    x1 = max(b[2] for b in boxes)
    y1 = max(b[3] for b in boxes)
    dx = round((area[0] + area[2]) / 2 - (x0 + x1) / 2, 2)
    dy = round((area[1] + area[3]) / 2 - (y0 + y1) / 2, 2)
    for v in sheet["views"]:
        v["at"] = [round(v["at"][0] + dx, 2), round(v["at"][1] + dy, 2)]
    for t in sheet.get("tables", []) if move_tables else []:
        t["at"] = [round(t["at"][0] + dx, 2), round(t["at"][1] + dy, 2)]
    for t in sheet.get("texts", []):
        t["at"] = [round(t["at"][0] + dx, 2), round(t["at"][1] + dy, 2)]
    if x1 - x0 > area[2] - area[0] or y1 - y0 > area[3] - area[1]:
        print(f"warning: sheet content {x1 - x0:.0f} x {y1 - y0:.0f} mm is larger than the free area")
    return dx, dy
