#!/usr/bin/env python3
"""
kc_step_views.py -- project a STEP model into drawing views, in place of a Fusion drawing export.

Each view is a hidden-line projection of the model (exact geometry, OpenCascade HLR): visible
edges and silhouettes only, as a Fusion drawing shows them. The views are drawn at their own
scale on PDF pages, and kc_package.py crops them exactly as it crops a Fusion export (src
boxes in page mm, top-down; k 1.0 when the view is drawn at the sheet's scale).

    python3 kc_step_views.py MODEL.step SPEC.json OUT.pdf

SPEC:
  {"line": 0.18,                       # stroke width on the page, mm
   "poly": false,                      # mesh-based HLR (fast; for vendor parts with threads,
                                       # which the exact algorithm takes minutes over)
   "mesh": 0.02,                       # mesh deflection for "poly", model mm
   "pages": [{"size": [420, 297],      # page size, mm
              "views": [{"name": "front",
                         "dir": [0, 0, 1],    # towards the viewer (model axes)
                         "xdir": [1, 0, 0],   # model direction drawn to the right
                         "scale": 0.3333,     # drawing scale of the view
                         "at": [20, 20],      # page mm (top-down) of the view's top-left corner
                         "smooth": false,     # also draw smooth (tangent) edges, thin
                         "hidden": false}]}]} # also draw hidden edges, dashed

Prints every view's box on its page (page mm, top-down, 2 mm margin): the src crop to use in
the package config. The model origin and orientation are as in the STEP file.
"""
import json
import math
import sys

from OCP.BRepAdaptor import BRepAdaptor_Curve
from OCP.GCPnts import GCPnts_QuasiUniformDeflection
from OCP.HLRAlgo import HLRAlgo_Projector
from OCP.BRepMesh import BRepMesh_IncrementalMesh
from OCP.HLRBRep import HLRBRep_Algo, HLRBRep_HLRToShape, HLRBRep_PolyAlgo, HLRBRep_PolyHLRToShape
from OCP.STEPControl import STEPControl_Reader
from OCP.TopAbs import TopAbs_EDGE
from OCP.TopExp import TopExp_Explorer
from OCP.TopoDS import TopoDS
from OCP.gp import gp_Ax2, gp_Dir, gp_Pnt

PT = 72 / 25.4
MARGIN = 2.0


def load(path):
    r = STEPControl_Reader()
    if r.ReadFile(path) != 1:
        sys.exit(f"cannot read {path}")
    r.TransferRoots()
    return r.OneShape()


def polylines(shape, defl):
    out = []
    if shape is None or shape.IsNull():
        return out
    ex = TopExp_Explorer(shape, TopAbs_EDGE)
    while ex.More():
        c = BRepAdaptor_Curve(TopoDS.Edge_s(ex.Current()))
        d = GCPnts_QuasiUniformDeflection(c, defl)
        if d.IsDone() and d.NbPoints() > 1:
            out.append([(d.Value(i).X(), d.Value(i).Y()) for i in range(1, d.NbPoints() + 1)])
        ex.Next()
    return out


def project(shape, v, poly=False):
    proj = HLRAlgo_Projector(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(*v["dir"]), gp_Dir(*v["xdir"])))
    if poly:
        algo = HLRBRep_PolyAlgo()
        algo.Load(shape)
        algo.Projector(proj)
        algo.Update()
        h = HLRBRep_PolyHLRToShape()
        h.Update(algo)
    else:
        algo = HLRBRep_Algo()
        algo.Add(shape)
        algo.Projector(proj)
        algo.Update()
        algo.Hide()
        h = HLRBRep_HLRToShape(algo)
    defl = 0.05 / max(v["scale"], 0.05)          # about 0.05 mm on the page
    lines = {"visible": polylines(h.VCompound(), defl) + polylines(h.OutLineVCompound(), defl)}
    if v.get("smooth"):
        lines["smooth"] = polylines(h.Rg1LineVCompound(), defl)
    if v.get("hidden"):
        lines["hidden"] = polylines(h.HCompound(), defl) + polylines(h.OutLineHCompound(), defl)
    return lines


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    shape = load(sys.argv[1])
    spec = json.load(open(sys.argv[2], encoding="utf-8"))
    lw = spec.get("line", 0.18)
    poly = spec.get("poly", False)
    if poly:
        BRepMesh_IncrementalMesh(shape, spec.get("mesh", 0.02), False, 0.2, True)
    pages = []
    for pn, pg in enumerate(spec["pages"], 1):
        W, H = pg.get("size", [420, 297])
        W, H = math.ceil(W * PT) / PT, math.ceil(H * PT) / PT   # whole points (see kc_step2d.py)
        ops = []
        for v in pg["views"]:
            lines = project(shape, v, poly)
            pts = [p for pl in lines["visible"] for p in pl]
            if not pts:
                print(f"page {pn} {v['name']}: nothing visible")
                continue
            x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts)
            y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts)
            k = v["scale"]
            ax, ay = v["at"]

            def P(x, y):
                return (ax + (x - x0) * k) * PT, (H - (ay + (y1 - y) * k)) * PT
            for kind, width, dash in (("visible", lw, ""), ("smooth", lw * 0.5, ""), ("hidden", lw * 0.6, "[1.5 1] 0 d")):
                if not lines.get(kind):
                    continue
                ops.append(f"q {width * PT:.3f} w 1 J 1 j {dash or '[] 0 d'} 0 0 0 RG")
                for pl in lines[kind]:
                    seg = [P(*p) for p in pl]
                    ops.append(f"{seg[0][0]:.3f} {seg[0][1]:.3f} m " + " ".join(f"{a:.3f} {b:.3f} l" for a, b in seg[1:]) + " S")
                ops.append("Q")
            w, h = (x1 - x0) * k, (y1 - y0) * k
            box = [round(ax - MARGIN, 2), round(ay - MARGIN, 2), round(ax + w + MARGIN, 2), round(ay + h + MARGIN, 2)]
            print(f"page {pn} {v['name']}: src {box}  ({w:.2f} x {h:.2f} mm on the page, "
                  f"{sum(len(l) for l in lines.values())} edges)")
        pages.append((W * PT, H * PT, "\n".join(ops).encode()))
    # a plain PDF, one content stream per page
    objs = [b"<< /Type /Catalog /Pages 2 0 R >>", None]
    kids = []
    for w, h, content in pages:
        n = len(objs) + 1
        kids.append(n)
        objs.append(b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.3f %.3f] /Contents %d 0 R /Resources << >> >>"
                    % (w, h, n + 1))
        objs.append(b"<< /Length %d >>\nstream\n" % len(content) + content + b"\nendstream")
    objs[1] = b"<< /Type /Pages /Kids [%s] /Count %d >>" % (b" ".join(b"%d 0 R" % k for k in kids), len(kids))
    pdf = bytearray(b"%PDF-1.4\n")
    offs = []
    for i, o in enumerate(objs, 1):
        offs.append(len(pdf))
        pdf += b"%d 0 obj\n" % i + o + b"\nendobj\n"
    xref = len(pdf)
    pdf += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1)
    pdf += b"".join(b"%010d 00000 n \n" % o for o in offs)
    pdf += b"trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, xref)
    open(sys.argv[3], "wb").write(pdf)
    print(f"wrote {sys.argv[3]} ({len(pages)} pages)")


if __name__ == "__main__":
    main()
