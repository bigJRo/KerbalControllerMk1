#!/usr/bin/env python3
"""
kc_step_views.py -- project a part (STEP) into orthographic views on one 1:1 PDF page, as a
view source for kc_package.py (the part drawings of printed parts have no Fusion drawing).

    python3 kc_step_views.py PART.step OUT.pdf VIEW[@X,Y] [VIEW[@X,Y] ...] [--hidden]
                             [--solid N] [--json OUT.json] [--export SOLID.step]

VIEW is one of top, bottom, front, back, right, left, rside, lside, iso, iso:DX,DY,DZ (an
isometric-style view from that direction, model Z up), or v:NX,NY,NZ:HX,HY,HZ (towards the
viewer N, horizontal H). frame() and uv() give any view's axes, for placing dims and tags.
render() also draws section views (a cutting plane per view, cut faces shaded). @X,Y places the view's model origin
at page position X, Y (mm, top-down); without it the views go left to right. Each view is drawn
by OpenCascade's exact hidden-line removal: visible edges and outlines solid, hidden edges dashed
(--hidden). Smooth (tangent) edges are left out, as a drawing does. --solid N picks one solid of
a file that holds several (a part exported with its inserts); by default the largest.
--export writes that solid alone as a STEP file (the print model, without the inserts).

The page is the views' extent plus MARGIN. It prints, and with --json writes, each view's
mapping from model to page: page_x = ox + u, page_y = oy - v, where (u, v) are the view's
horizontal and vertical model coordinates:

    top     u = X,  v = Y          bottom  u = -X, v = Y
    front   u = X,  v = Z          back    u = -X, v = Z
    right   u = Y,  v = Z          left    u = -Y, v = Z
    rside   u = -Z, v = Y          lside   u = Z,  v = Y   (side views beside a top view,
                                                        third-angle)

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
    "rside": ((1, 0, 0), (0, 0, -1)),
    "lside": ((-1, 0, 0), (0, 0, 1)),
    "iso": ((1, -1, 1), None),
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


def frame(view):
    """(n, h, v): unit vectors towards the viewer, along the view's horizontal and its vertical.
    view: a name of VIEWS, "iso:DX,DY,DZ" or "v:NX,NY,NZ:HX,HY,HZ" (any direction and horizontal)."""
    if view.startswith("iso:"):
        n, x = tuple(float(t) for t in view[4:].split(",")), None
    elif view.startswith("v:"):
        a, b = view[2:].split(":")
        n, x = tuple(float(t) for t in a.split(",")), tuple(float(t) for t in b.split(","))
    else:
        n, x = VIEWS[view]
    nn = math.sqrt(sum(a * a for a in n))
    n = tuple(a / nn for a in n)
    if x is None:                           # horizontal: Z x n, so model Z points up the sheet
        x = (-n[1], n[0], 0.0)
    xl = math.sqrt(sum(a * a for a in x))
    x = tuple(a / xl for a in x)
    v = (n[1] * x[2] - n[2] * x[1], n[2] * x[0] - n[0] * x[2], n[0] * x[1] - n[1] * x[0])
    return n, x, v


def uv(view, p):
    """A model point's (u, v) in a view."""
    _, h, v = frame(view)
    return sum(a * b for a, b in zip(p, h)), sum(a * b for a, b in zip(p, v))


def project(shape, view, hidden, poly=None):
    """Hidden-line projection. poly: a mesh deflection (mm) to use the faster polygon algorithm,
    for large assemblies; None for the exact one."""
    n, x, _ = frame(view)
    if poly:
        from OCP.BRepMesh import BRepMesh_IncrementalMesh
        from OCP.HLRBRep import HLRBRep_PolyAlgo, HLRBRep_PolyHLRToShape
        BRepMesh_IncrementalMesh(shape, poly, False, 0.3, True)
        pa = HLRBRep_PolyAlgo(shape)
        pa.Projector(HLRAlgo_Projector(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(*n), gp_Dir(*x))))
        pa.Update()
        h = HLRBRep_PolyHLRToShape()
        h.Update(pa)
        vis = polylines(h.VCompound()) + polylines(h.OutLineVCompound()) + polylines(h.Rg1LineVCompound())
        hid = (polylines(h.HCompound()) + polylines(h.OutLineHCompound())) if hidden else []
        return vis, hid
    algo = HLRBRep_Algo()
    algo.Add(shape)
    algo.Projector(HLRAlgo_Projector(gp_Ax2(gp_Pnt(0, 0, 0), gp_Dir(*n), gp_Dir(*x))))
    algo.Update()
    algo.Hide()
    h = HLRBRep_HLRToShape(algo)
    # sharp edges, silhouettes, and smooth (tangent) edges such as fillet boundaries
    vis = polylines(h.VCompound()) + polylines(h.OutLineVCompound()) + polylines(h.Rg1LineVCompound())
    hid = (polylines(h.HCompound()) + polylines(h.OutLineHCompound())) if hidden else []
    return vis, hid


def export(shape, path):
    """Write one solid as a STEP file (the print model, without the inserts)."""
    from OCP.STEPControl import STEPControl_Writer, STEPControl_AsIs
    w = STEPControl_Writer()
    w.Transfer(shape, STEPControl_AsIs)
    w.Write(path)


def section(shape, cut):
    """The part cut by a plane: cut = (axis 0/1/2, value, keep +1 or -1), keeping the side where
    the coordinate is >= value (+1) or <= value (-1). Returns (solid, cut faces)."""
    from OCP.BRepAlgoAPI import BRepAlgoAPI_Cut
    from OCP.BRepPrimAPI import BRepPrimAPI_MakeBox
    from OCP.BRepAdaptor import BRepAdaptor_Surface
    from OCP.GeomAbs import GeomAbs_Plane
    from OCP.TopAbs import TopAbs_FACE
    ax, val, keep = cut
    big = 1e4
    lo = [-big] * 3
    size = [2 * big] * 3
    if keep > 0:                            # remove the side below the plane
        size[ax] = big + val
    else:                                   # remove the side above it
        lo[ax] = val
        size[ax] = big
    box = BRepPrimAPI_MakeBox(gp_Pnt(*lo), size[0], size[1], size[2]).Shape()
    cs = BRepAlgoAPI_Cut(shape, box).Shape()
    faces = []
    ex = TopExp_Explorer(cs, TopAbs_FACE)
    while ex.More():
        f = TopoDS.Face(ex.Current())
        a = BRepAdaptor_Surface(f)
        if a.GetType() == GeomAbs_Plane:
            pl = a.Plane()
            d = pl.Axis().Direction().Coord()
            if abs(abs(d[ax]) - 1) < 1e-6 and abs(pl.Location().Coord()[ax] - val) < 1e-6:
                faces.append(f)
            elif abs(abs(d[ax]) - 1) < 1e-6:
                bb = Bnd_Box()
                BRepBndLib.Add_s(f, bb)
                if abs(bb.CornerMin().Coord()[ax] - val) < 1e-6 and abs(bb.CornerMax().Coord()[ax] - val) < 1e-6:
                    faces.append(f)
        ex.Next()
    return cs, faces


def face_loops(face, view, defl=0.02):
    """A face's wires as closed (u, v) loops in a view, for filling."""
    from OCP.BRepTools import BRepTools_WireExplorer
    from OCP.TopAbs import TopAbs_WIRE
    loops = []
    we = TopExp_Explorer(face, TopAbs_WIRE)
    while we.More():
        w = TopoDS.Wire(we.Current())
        pts = []
        e = BRepTools_WireExplorer(w, face)
        while e.More():
            edge = e.Current()
            c = BRepAdaptor_Curve(edge)
            d = GCPnts_QuasiUniformDeflection(c, defl)
            seg = [d.Value(i).Coord() for i in range(1, d.NbPoints() + 1)] if d.IsDone() else []
            if edge.Orientation() == 1:     # TopAbs_REVERSED: walk the edge backwards
                seg.reverse()
            pts += seg
            e.Next()
        if len(pts) > 2:
            loops.append([uv(view, p) for p in pts])
        we.Next()
    return loops


HATCH = 2.0                 # section hatch spacing, mm (ISO 128-50)
HATCH_W = 0.18              # hatch line width, mm (thin line)


def render(shape, out, specs, hidden=False, poly=None):
    """specs: [(key, view, (ox, oy) or None[, cut])]. A cut (see section()) draws a section
    view: the part beyond the plane, its cut faces hatched (ISO 128-50), no hidden lines. Writes the page;
    returns {"page_mm", "views": {key: {"view", "ox", "oy", "page_box"}}}."""
    drawn = []
    for spec in specs:
        key, view, at = spec[:3]
        cut = spec[3] if len(spec) > 3 else None
        fills = []
        if cut:
            cs, faces = section(shape, cut)
            vis, hid = project(cs, view, False)
            fills = [face_loops(f, view) for f in faces]
        else:
            vis, hid = project(shape, view, hidden, poly)
        pts = [p for pl in vis + hid for p in pl]
        u0, u1 = min(p[0] for p in pts), max(p[0] for p in pts)
        v0, v1 = min(p[1] for p in pts), max(p[1] for p in pts)
        drawn.append([key, view, at, vis, hid, (u0, v0, u1, v1), fills])
    x = MARGIN                              # layout: given positions, else left to right on one row
    for d in drawn:
        u0, v0, u1, v1 = d[5]
        if d[2]:
            ox, oy = d[2]
        else:
            ox, oy = x - u0, MARGIN + v1
            x += (u1 - u0) + GAP
        d.append((ox, oy))
    W = max(d[7][0] + d[5][2] for d in drawn) + MARGIN
    H = max(d[7][1] - d[5][1] for d in drawn) + MARGIN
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
    for key, view, at, vis, hid, bb, fills, (ox, oy) in drawn:
        for loops in fills:                 # cut faces: ISO 128-50 hatching, thin lines at 45°,
            ops.append(b"q")                # clipped to the face (even-odd keeps holes open)
            xs, ys = [], []
            for lp in loops:
                pts = [((ox + u) * PT, (H - oy + v) * PT) for u, v in lp]
                xs += [p[0] for p in pts]
                ys += [p[1] for p in pts]
                ops.append(b"%.3f %.3f m" % pts[0])
                ops += [b"%.3f %.3f l" % p for p in pts[1:]]
                ops.append(b"h")
            ops.append(b"W* n 0 0 0 RG %.3f w [] 0 d" % (HATCH_W * PT))
            step = HATCH * PT * math.sqrt(2.0)          # line spacing HATCH mm, measured square
            x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
            c = math.floor((x0 - y1) / step) * step
            while c <= x1 - y0:             # line y = x - c
                ops.append(b"%.3f %.3f m %.3f %.3f l S" % (x0, x0 - c, x1, x1 - c))
                c += step
            ops.append(b"Q")
        emit(hid, ox, oy, 0.25, b"[%.2f %.2f]" % (2.0 * PT, 1.0 * PT), 0.35)
        emit(vis, ox, oy, 0.5, b"[]", 0.0)
        maps[key] = {"view": view, "ox": round(ox, 3), "oy": round(oy, 3),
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
    return {"page_mm": [round(W, 3), round(H, 3)], "views": maps}


def main():
    args = [a for a in sys.argv[1:]]
    hidden = "--hidden" in args
    jout = pick = step_out = None
    if "--json" in args:
        i = args.index("--json"); jout = args[i + 1]; del args[i:i + 2]
    if "--solid" in args:
        i = args.index("--solid"); pick = int(args[i + 1]); del args[i:i + 2]
    if "--export" in args:
        i = args.index("--export"); step_out = args[i + 1]; del args[i:i + 2]
    args = [a for a in args if a != "--hidden"]
    src, out, views = args[0], args[1], args[2:]
    shape = load(src, pick)
    if step_out:
        export(shape, step_out)
    specs = []
    for spec in views:
        name, _, at = spec.partition("@")
        specs.append((name, name, tuple(float(t) for t in at.split(",")) if at else None))
    res = render(shape, out, specs, hidden)
    print(json.dumps(res, indent=1))
    if jout:
        json.dump(res, open(jout, "w"), indent=1)


if __name__ == "__main__":
    main()
