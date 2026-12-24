#!/usr/bin/env python3
"""
kc_step_views.py -- project a part (STEP) into orthographic views on one 1:1 PDF page, as a
view source for kc_package.py (the part drawings of printed parts have no Fusion drawing).

    python3 kc_step_views.py PART.step OUT.pdf VIEW[@X,Y] [VIEW[@X,Y] ...] [--hidden]
                             [--solid N] [--json OUT.json]

VIEW is one of top, bottom, front, back, right, left, iso. @X,Y places the view's model origin
at page position X, Y (mm, top-down); without it the views go left to right. Each view is drawn
by OpenCascade's exact hidden-line removal: visible edges and outlines solid, hidden edges dashed
(--hidden). Smooth (tangent) edges are left out, as a drawing does. --solid N picks one solid of
a file that holds several (a part exported with its inserts); by default the largest.

The page is the views' extent plus MARGIN. It prints, and with --json writes, each view's
mapping from model to page: page_x = ox + u, page_y = oy - v, where (u, v) are the view's
horizontal and vertical model coordinates:

    top     u = X,  v = Y          bottom  u = -X, v = Y
    front   u = X,  v = Z          back    u = -X, v = Z
    right   u = Y,  v = Z          left    u = -Y, v = Z

so kc_package.py's dims, callouts and tags can be placed from model coordinates.
"""
import json
import math
import sys

from OCP.BRepAdaptor import BRepAdaptor_Curve
from OCP.BRepBndLib import BRepBndLib
from OCP.Bnd import Bnd_Box
from OCP.GCPnts import GCPnts_QuasiUniformDeflection
from OCP.GProp import GProp_GProps
from OCP.BRepGProp import BRepGProp
from OCP.HLRAlgo import HLRAlgo_Projector
from OCP.HLRBRep import HLRBRep_Algo, HLRBRep_HLRToShape
from OCP.STEPControl import STEPControl_Reader
from OCP.TopAbs import TopAbs_EDGE, TopAbs_SOLID
from OCP.TopExp import TopExp_Explorer
from OCP.TopoDS import TopoDS
from OCP.gp import gp_Ax2, gp_Dir, gp_Pnt

PT = 72 / 25.4
MARGIN = 10.0
GAP = 25.0

# view: (direction towards the viewer, horizontal axis of the view)
VIEWS = {
    "top": ((0, 0, 1), (1, 0, 0)),
    "bottom": ((0, 0, -1), (-1, 0, 0)),
    "front": ((0, -1, 0), (1, 0, 0)),
    "back": ((0, 1, 0), (-1, 0, 0)),
    "right": ((1, 0, 0), (0, 1, 0)),
    "left": ((-1, 0, 0), (0, -1, 0)),
    "iso": ((1, -1, 1), (1, 1, 0)),
}


def load(path, pick=None):
    r = STEPControl_Reader()
    if r.ReadFile(path) != 1:
        sys.exit("cannot read " + path)
    r.TransferRoots()
    shape = r.OneShape()
    solids = []
    ex = TopExp_Explorer(shape, TopAbs_SOLID)
    while ex.More():
        so = TopoDS.Solid(ex.Current())
        g = GProp_GProps()
        BRepGProp.VolumeProperties_s(so, g)
        solids.append((g.Mass(), so))
        ex.Next()
    if not solids:
        return shape
    if pick is not None:
        return solids[pick][1]
    return max(solids, key=lambda t: t[0])[1]


def polylines(compound, defl=0.02):
    out = []
    if compound is None or compound.IsNull():
        return out
    ex = TopExp_Explorer(compound, TopAbs_EDGE)
    while ex.More():
        e = TopoDS.Edge(ex.Current())
        try:
            c = BRepAdaptor_Curve(e)
            d = GCPnts_QuasiUniformDeflection(c, defl)
            if d.IsDone() and d.NbPoints() > 1:
                out.append([(d.Value(i).X(), d.Value(i).Y()) for i in range(1, d.NbPoints() + 1)])
        except Exception:
            pass
        ex.Next()
    return out


def project(shape, view, hidden):
    n, x = VIEWS[view]
    nn = math.sqrt(sum(a * a for a in n))
    n = tuple(a / nn for a in n)
    if view == "iso":                       # horizontal axis perpendicular to the view direction
        x = (n[1] * 0 - n[2] * 1, n[2] * 1 - n[0] * 0, 0)
        x = (1 / math.sqrt(2), 1 / math.sqrt(2), 0)
    algo = HLRBRep_Algo()
    algo.Add(shape)
    algo.Projector(HLRAlgo_Projector(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(*n), gp_Dir(*x))))
    algo.Update()
    algo.Hide()
    h = HLRBRep_HLRToShape(algo)
    vis = polylines(h.VCompound()) + polylines(h.OutLineVCompound())
    hid = (polylines(h.HCompound()) + polylines(h.OutLineHCompound())) if hidden else []
    return vis, hid


def main():
    args = [a for a in sys.argv[1:]]
    hidden = "--hidden" in args
    jout = None
    pick = None
    if "--json" in args:
        i = args.index("--json"); jout = args[i + 1]; del args[i:i + 2]
    if "--solid" in args:
        i = args.index("--solid"); pick = int(args[i + 1]); del args[i:i + 2]
    args = [a for a in args if a != "--hidden"]
    src, out, views = args[0], args[1], args[2:]
    shape = load(src, pick)
    drawn = []
    for spec in views:
        name, _, at = spec.partition("@")
        vis, hid = project(shape, name, hidden)
        pts = [p for pl in vis + hid for p in pl]
        u0, u1 = min(p[0] for p in pts), max(p[0] for p in pts)
        v0, v1 = min(p[1] for p in pts), max(p[1] for p in pts)
        drawn.append([name, at, vis, hid, (u0, v0, u1, v1)])
    # layout: given positions, else left to right on one row
    x = MARGIN
    top = MARGIN + max(d[4][3] - d[4][1] for d in drawn)
    for d in drawn:
        u0, v0, u1, v1 = d[4]
        if d[1]:
            ox, oy = (float(t) for t in d[1].split(","))
        else:
            ox, oy = x - u0, MARGIN + v1
            x += (u1 - u0) + GAP
        d.append((ox, oy))
    W = max(d[5][0] + d[4][2] for d in drawn) + MARGIN
    H = max(d[5][1] - d[4][1] for d in drawn) + MARGIN
    W, H = math.ceil(W * PT) / PT, math.ceil(H * PT) / PT

    ops = []

    def emit(pls, ox, oy, width, dash, grey):
        ops.append(b"%.3f %.3f %.3f RG %.3f w %s 0 d 1 J 1 j" % (grey, grey, grey, width * PT, dash))
        for pl in pls:
            u, v = pl[0]
            ops.append(b"%.3f %.3f m" % ((ox + u) * PT, (H - oy + v) * PT))
            for u, v in pl[1:]:
                ops.append(b"%.3f %.3f l" % ((ox + u) * PT, (H - oy + v) * PT))
            ops.append(b"S")
    maps = {}
    for name, at, vis, hid, bb, (ox, oy) in drawn:
        emit(hid, ox, oy, 0.25, b"[%.2f %.2f]" % (2.0 * PT, 1.0 * PT), 0.35)
        emit(vis, ox, oy, 0.5, b"[]", 0.0)
        maps[name] = {"ox": round(ox, 3), "oy": round(oy, 3),
                      "page_box": [round(ox + bb[0], 2), round(oy - bb[3], 2), round(ox + bb[2], 2), round(oy - bb[1], 2)]}
    content = b"\n".join(ops)
    objs = [b"<< /Type /Catalog /Pages 2 0 R >>",
            b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
            b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 %.0f %.0f] /Contents 4 0 R >>" % (W * PT, H * PT),
            b"<< /Length %d >>\nstream\n" % len(content) + content + b"\nendstream"]
    pdf = bytearray(b"%PDF-1.4\n")
    offs = []
    for i, o in enumerate(objs, 1):
        offs.append(len(pdf))
        pdf += b"%d 0 obj\n" % i + o + b"\nendobj\n"
    xref = len(pdf)
    pdf += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1)
    pdf += b"".join(b"%010d 00000 n \n" % o for o in offs)
    pdf += b"trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, xref)
    open(out, "wb").write(pdf)
    res = {"page_mm": [round(W, 3), round(H, 3)], "views": maps}
    print(json.dumps(res, indent=1))
    if jout:
        json.dump(res, open(jout, "w"), indent=1)


if __name__ == "__main__":
    main()
