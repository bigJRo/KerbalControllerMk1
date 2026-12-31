#!/usr/bin/env python3
"""
make_drawings.py -- KC-01-2000 KerbSKY Final Assembly: views from the models and the config.

    python3 make_drawings.py            # writes KC-01-2000_*.pdf (views) and KC-01-2000.json
    python3 ../../tools/kc_package.py KC-01-2000.json --out ../..

Sources:
  KerbSKY Complete STP.zip the owner's Fusion assembly (2026-12-30 14:27): the stands and their screws,
                           and KerbSKY Main (boards, display, hardware, connectors and the three
                           shells) in the unit frame (X right, Y up the panel, Z out of the panel
                           face; the Base's top face at Z = 0). Only KerbSKY Main's parts are used.
  ../KC-01-2010/*.step     the released shells (KC-01-2011/2012/2013 Rev C, B, D), taken from this
                           model and placed where it has them.
  ../KC-01-2020/*.step     the released stand, two per unit; the stand screws (91772A158, 6-32 x
                           1-3/4 in) seat in the Cover's flange counterbores (Z = 5), placed as in
                           the owner's model.

The first run unpacks the owner's model and caches each top-level part, without solids under
3 mm (SMD parts that no view shows), in .cache/ (not in git). Views use the polygon hidden-line
algorithm (kc_step_views poly=...), as the exact one takes too long on the boards.
"""
import json
import math
import os
import sys
import tempfile
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
import kc_printed as kp                                            # noqa: E402
import kc_step_views as sv                                         # noqa: E402

from OCP.BRep import BRep_Builder                                  # noqa: E402
from OCP.BRepBndLib import BRepBndLib                              # noqa: E402
from OCP.BRepBuilderAPI import BRepBuilderAPI_Transform            # noqa: E402
from OCP.BRepTools import BRepTools                                # noqa: E402
from OCP.Bnd import Bnd_Box                                        # noqa: E402
from OCP.TopAbs import TopAbs_SOLID                                # noqa: E402
from OCP.TopExp import TopExp_Explorer                             # noqa: E402
from OCP.TopoDS import TopoDS_Compound, TopoDS_Shape               # noqa: E402
from OCP.gp import gp_Trsf, gp_Vec                                 # noqa: E402

ZIP = "KerbSKY Complete STP.zip"
CACHE = os.path.join(HERE, ".cache")
POLY = 0.05                                     # mesh deflection for the hidden-line views, mm
B = BRep_Builder()
S15, C15 = math.sin(math.radians(15)), math.cos(math.radians(15))

# ----------------------------------------------------------------------------- parts list
ITEMS = [
    # (pn, name, desc, qty)
    ("KC-01-2011", "KerbSKY Cover", "Printed front shell, MJF PA12, grey, colour vapor smoothed; to KC-01-2011 Rev C", 1),
    ("KC-01-2012", "KerbSKY Base", "Printed internal frame, MJF PA12, dyed black; to KC-01-2012 Rev B", 1),
    ("KC-01-2013", "KerbSKY Back", "Printed back shell, MJF PA12, dyed black, eight heat-set inserts fitted by the print service; to KC-01-2013 Rev D", 1),
    ("KC-01-2020", "KerbSKY Stand", "Printed stand, MJF PA12, natural grey, four heat-set inserts fitted by the print service; to KC-01-2020 Rev A", 2),
    ("KC-01-2710", "KerbSKY Keyboard Complete", "Keyboard CCA with its 32 key switches, keycaps and the encoder knob, to its own drawing package (Rev D); knob fitted in step 5", 1),
    ("KC-01-2702", "7in TFT KerbSKY Unit", "Assembled main CCA (JLCPCB), to its drawings KC-01-2701 to KC-01-2704", 1),
    ("TEENSY41_NE_PINS", "Teensy 4.1 (With Headers)", "Teensy USB Board, Version 4.1, without Ethernet chip, with pins (PJRC); plugs into H1 and H2 of item 6", 1),
    ("ER-TFT070A2-6-5633", "ER-TFT070A2-6", "7 inch 1024x600 IPS TFT display with capacitive touch, pin header 8080, 5 V (BuyDisplay); its 2 x 20 header plugs into H3 of item 6", 1),
    ("94868A181", "Standoff - M3 - 30mm", "Female threaded hex standoff, M3 x 0.5 mm thread, 30 mm long (McMaster)", 6),
    ("94868A011", "Standoff - M3 - 19mm", "Female threaded hex standoff, M3 x 0.5 mm thread, 19 mm long (McMaster)", 4),
    ("92871A303", "Spacer - M3 - 11mm", "Round unthreaded spacer for M3 screws, 4.6 mm OD, 3.3 mm ID, 11 mm long (McMaster)", 4),
    ("92000A120", "Screw - M3 - 10mm", "Passivated 18-8 stainless steel pan head Phillips screw, M3 x 0.5 mm thread, 10 mm long", 16),
    ("92000A127", "Screw - M3 - 18mm", "Passivated 18-8 stainless steel pan head Phillips screw, M3 x 0.5 mm thread, 18 mm long", 4),
    ("91772A161", "Screw - 6-32 - 2-1/2in", "Passivated 18-8 stainless steel pan head Phillips screw, 6-32 thread, 2-1/2\" long", 8),
    ("91772A158", "Screw - 6-32 - 1-3/4in", "Passivated 18-8 stainless steel pan head Phillips screw, 6-32 thread, 1-3/4\" long", 8),
    ("4215", "Panel Mount - RJ45 Extension", "RJ-45 Ethernet round panel mount extension cable, 30 cm, socket to plug; Adafruit; in the Back's hole C", 1),
    ("4218", "Panel Mount - USB-C Extension", "USB Type-C round panel mount extension cable, socket to plug; Adafruit; in the Back's hole D", 1),
    ("B0GJ6C4DTS", "Ribbon Cable - IDC 34-pin - 10cm", "2.54 mm IDC ribbon cable, 2 x 17, female-female, straight (plugs on the same side), 10 cm (Amazon): CN1 of item 5 to CN2 of item 6", 1),
    ("757818460778", "Adapter - USB-C to Micro-B", "KUXIYAN USB-C socket to Micro-B plug adapter: item 17's USB-C plug into the Teensy's Micro-USB", 1),
]
N = {pn: i for i, (pn, *_rest) in enumerate(ITEMS, 1)}      # part number -> item number
KB_SCREWS = 112          # the six M3 x 10 screws (item 12) on the keyboard, kept apart from the ten under the Base
LABEL = {KB_SCREWS: 12}


# ----------------------------------------------------------------------------- geometry
def trsf(dx=0.0, dy=0.0, dz=0.0):
    t = gp_Trsf()
    t.SetTranslation(gp_Vec(dx, dy, dz))
    return t


def moved(s, t):
    return BRepBuilderAPI_Transform(s, t, True).Shape()


def compound(shapes):
    c = TopoDS_Compound()
    B.MakeCompound(c)
    for s in shapes:
        B.Add(c, s)
    return c


def bbox(s):
    b = Bnd_Box()
    BRepBndLib.AddOptimal_s(s, b, False, False)
    a, c = b.CornerMin(), b.CornerMax()
    return (a.X(), a.Y(), a.Z(), c.X(), c.Y(), c.Z())


def centre(s):
    b = bbox(s)
    return ((b[0] + b[3]) / 2, (b[1] + b[4]) / 2, (b[2] + b[5]) / 2)


# unit frame -> desk frame (the stand's frame: Z up, Y back, the foot's underside at Z = -20):
# the unit's bottom edge (Y = -122.5) on the stands' front faces, its back face (Z = -28) on them
W = gp_Trsf()
W.SetValues(1, 0, 0, 0, 0, S15, -C15, S15 * 122.5 - C15 * 28, 0, C15, S15, C15 * 122.5 + S15 * 28)
STAND_X = (105.5, -121.5)                       # desk X of each stand's X = 0 face


def extract():
    """Cache the owner's top-level parts: .cache/NN.brep (located, small solids dropped) and
    .cache/parts.json [[instance, part], ...]."""
    idx = os.path.join(CACHE, "parts.json")
    if os.path.exists(idx):
        return json.load(open(idx))
    from OCP.STEPCAFControl import STEPCAFControl_Reader
    from OCP.TDocStd import TDocStd_Document
    from OCP.TCollection import TCollection_ExtendedString
    from OCP.XCAFDoc import XCAFDoc_DocumentTool
    from OCP.TDF import TDF_Label
    from OCP.collections import Sequence_TDF_Label
    from OCP.TDataStd import TDataStd_Name
    os.makedirs(CACHE, exist_ok=True)
    tmp = tempfile.mkdtemp()
    with zipfile.ZipFile(os.path.join(HERE, ZIP)) as z:
        step = z.extract(z.namelist()[0], tmp)
    doc = TDocStd_Document(TCollection_ExtendedString("XmlOcaf"))
    r = STEPCAFControl_Reader()
    r.SetNameMode(True)
    r.ReadFile(step)
    r.Transfer(doc)
    st = XCAFDoc_DocumentTool.ShapeTool_s(doc.Main())

    def name(lab):
        a = TDataStd_Name()
        return a.Get().ToExtString() if lab.FindAttribute(TDataStd_Name.GetID_s(), a) else "?"
    roots = Sequence_TDF_Label()
    st.GetFreeShapes(roots)
    kids = Sequence_TDF_Label()
    st.GetComponents_s(roots.Value(1), kids)
    for i in range(1, kids.Length() + 1):              # the parts of KerbSKY Main, in its own (unit) frame
        main = TDF_Label()
        st.GetReferredShape_s(kids.Value(i), main)
        if name(main) == "KerbSKY Main":
            kids = Sequence_TDF_Label()
            st.GetComponents_s(main, kids)
            break
    else:
        sys.exit("no KerbSKY Main in " + ZIP)
    out = []
    for i in range(1, kids.Length() + 1):
        k = kids.Value(i)
        ref = TDF_Label()
        st.GetReferredShape_s(k, ref)
        s = st.GetShape_s(k)
        keep = []
        ex = TopExp_Explorer(s, TopAbs_SOLID)
        while ex.More():
            b = Bnd_Box()
            BRepBndLib.Add_s(ex.Current(), b, False)
            a, c = b.CornerMin(), b.CornerMax()
            if max(c.X() - a.X(), c.Y() - a.Y(), c.Z() - a.Z()) >= 3.0:
                keep.append(ex.Current())
            ex.Next()
        BRepTools.Write_s(compound(keep), os.path.join(CACHE, f"{i:02d}.brep"))
        BRepTools.Write_s(_loc_only(s), os.path.join(CACHE, f"{i:02d}.loc.brep"))
        out.append([name(k), name(ref)])
    os.remove(step)
    json.dump(out, open(idx, "w"), indent=0)
    return out


def _loc_only(s):
    """A vertex carrying the instance's placement, to place a released part where this one is."""
    from OCP.BRepBuilderAPI import BRepBuilderAPI_MakeVertex
    from OCP.gp import gp_Pnt
    v = BRepBuilderAPI_MakeVertex(gp_Pnt(0, 0, 0)).Shape()
    return v.Located(s.Location())


def read(path):
    s = TopoDS_Shape()
    BRepTools.Read_s(s, path, B)
    return s


def build():
    """{item number: [shape, ...]} in the unit frame, the stands and their screws included."""
    parts = extract()
    sh = {}
    shells = []
    a161 = None
    for i, (inst, part) in enumerate(parts, 1):
        if part == "Configuration 1":                       # the owner's shells: use the released ones
            shells.append(read(os.path.join(CACHE, f"{i:02d}.loc.brep")).Location().Transformation())
            continue
        pn = {"KerbSKY Keyboard Complete": "KC-01-2710", "KerbSKY Main Board": "KC-01-2702",
              "Teensy 4.1 (With Headers)": "TEENSY41_NE_PINS", "ER-TFT070A2-6": "ER-TFT070A2-6-5633",
              "Panel Mount - Ethernet": "4215", "Panel Mount - USB-C Connector": "4218"}.get(part, part)
        s = read(os.path.join(CACHE, f"{i:02d}.brep"))
        if pn == "91772A161":                               # the stand screws are made from it
            a161 = a161 or (s, bbox(s))
        it = N[pn]
        if pn == "92000A120" and bbox(s)[2] > 0:           # above the Base: the keyboard's screws
            it = KB_SCREWS
        sh.setdefault(it, []).append(s)
    d10 = os.path.join(HERE, "..", "KC-01-2010")
    released = {1: "KC-01-2011_Cover.step", 2: "KC-01-2012_Base.step", 3: "KC-01-2013_Back.step"}
    for item, f in released.items():
        s = kp.load(os.path.join(d10, f))
        for t in shells:                                    # the owner's placement whose box fits
            b = bbox(moved(s, t))
            if {1: b[2] > -0.5, 2: abs(b[5]) < 0.5 and b[2] < -19, 3: b[5] < -19}[item]:
                sh[item] = [moved(s, t)]
                break
    winv = W.Inverted()
    stand = kp.load(os.path.join(HERE, "..", "KC-01-2020", "KC-01-2020_Stand.step"))
    sh[4] = [moved(moved(stand, trsf(dx=x)), winv) for x in STAND_X]
    sh[15] = [moved(stand_screw(*a161), trsf(x, y, 0)) for x in (113.5, -113.5) for y in (-106.5, -16.0, 16.0, 106.5)]
    return sh


def stand_screw(s, b):
    """91772A158 (6-32 x 1-3/4 in) from the owner's 91772A161 (the same screw, 2-1/2 in): moved to
    X = Y = 0 with its head seated at Z = 5 (the Cover flange's counterbore floor), the shank cut
    44.45 mm under the head."""
    from OCP.BRepAlgoAPI import BRepAlgoAPI_Cut
    from OCP.BRepPrimAPI import BRepPrimAPI_MakeBox
    from OCP.gp import gp_Pnt
    seat = b[5] - 2.79                              # pan head 2.79 high
    s = moved(s, trsf(-(b[0] + b[3]) / 2, -(b[1] + b[4]) / 2, 5.0 - seat))
    cut = BRepPrimAPI_MakeBox(gp_Pnt(-10, -10, 5.0 - 44.45 - 100), gp_Pnt(10, 10, 5.0 - 44.45)).Shape()
    return BRepAlgoAPI_Cut(s, cut).Shape()


def assembled(sh, items, explode=None, desk=False):
    """One compound of the given items; explode: {item: (dx, dy, dz)} in the unit frame."""
    explode = explode or {}
    out = []
    for it in items:
        for s in sh[it]:
            if it in explode:
                s = moved(s, trsf(*explode[it]))
            out.append(s)
    c = compound(out)
    return moved(c, W) if desk else c


def at_item(sh, it, k=0, explode=None, desk=False, frac=(0.5, 0.5, 0.5)):
    """A point on item it (instance k), exploded, in the unit or desk frame."""
    s = sh[it][k]
    if explode and it in explode:
        s = moved(s, trsf(*explode[it]))
    if desk:
        s = moved(s, W)
    b = bbox(s)
    return tuple(b[j] + (b[j + 3] - b[j]) * frac[j] for j in range(3))


# step views, unit frame, Y up the sheet: from the front, right and above; from the back, right
# and above (n towards the viewer, h horizontal = Y x n)
def look(nx, ny, nz):
    return "v:%g,%g,%g:%g,0,%g" % (nx, ny, nz, nz, -nx)


FRONT_ISO = look(0.55, 0.42, 0.75)
SIDE_ISO = look(0.72, 0.36, 0.6)                # more from the side: explodes along Z spread across the sheet
BACK_ISO = look(0.55, 0.42, -0.75)
LOW_ISO = look(0.55, -0.42, 0.75)               # from the front, right and below


# ----------------------------------------------------------------------------- sheets
REUSE = os.environ.get("KC_REUSE") == "1"     # keep the view PDFs (layout work only)


def render_views(shape, pdf, specs):
    """kp.render with POLY, or with KC_REUSE=1 the page map saved by the last render."""
    mp = os.path.join(CACHE, pdf + ".json")
    if REUSE and os.path.exists(mp):
        return json.load(open(mp))
    res = kp.render(shape, os.path.join(HERE, pdf), specs, hidden=False, poly=POLY)
    os.makedirs(CACHE, exist_ok=True)
    json.dump(res, open(mp, "w"))
    return res


def render_one(shape, name, view):
    pdf = f"KC-01-2000_{name}.pdf"
    return pdf, render_views(shape, pdf, [(name, view, None)])["views"][name]


def balloon(pg, p, d, text, k):
    """Balloon for item text at model point p, its centre d = (dx, dy) sheet mm away."""
    x, y = pg(p)
    return {"at": [x, y], "c": [round(x + d[0] / k, 2), round(y + d[1] / k, 2)], "text": str(text),
            "r": round(3.4 / k, 3), "size": round(4.2 / k, 3)}


def place_balloons(sh, items, ex, desk, view, pg, k, shape, fixed=None, dist=22.0, vdict=None, avoid=()):
    """One balloon per item, on an instance the viewer can see: rays from the viewer find the
    visible points of each instance (centre and eight points towards its corners); the one
    farthest from the view's centre is used, the balloon put out from the centre by dist sheet mm
    (or along fixed[item] = (dx, dy)), and turned in 15° steps clear of the balloons placed."""
    from OCP.BRepBuilderAPI import BRepBuilderAPI_MakeVertex
    from OCP.BRepExtrema import BRepExtrema_DistShapeShape
    from OCP.IntCurvesFace import IntCurvesFace_ShapeIntersector
    from OCP.gp import gp_Dir, gp_Lin, gp_Pnt
    fixed = fixed or {}
    n, hh, vv = sv.frame(view)
    if vdict:                                   # source mm -> sheet mm of the view
        sx0, sy0 = vdict["src"][:2]
        ax, ay = vdict["at"]
    AREA = (22.0, 42.0, 405.0, 278.0)
    avoid = list(avoid) + [(220.0, 226.0, 420.0, 300.0)]        # the title block
    hit = IntCurvesFace_ShapeIntersector()
    hit.Load(shape, 1e-3)
    mx, my = pg(centre(shape))

    def placed(it, s):
        s = moved(s, trsf(*ex[it])) if it in ex else s
        return moved(s, W) if desk else s

    def first_hit(p):
        hit.Perform(gp_Lin(gp_Pnt(*[p[j] + n[j] * 3000 for j in range(3)]), gp_Dir(-n[0], -n[1], -n[2])), -1e9, 1e9)
        if not hit.IsDone() or hit.NbPnt() == 0:
            return None
        return hit.Pnt(min(range(1, hit.NbPnt() + 1), key=lambda i: hit.WParameter(i))).Coord()

    out, centres, leaders = [], [], []

    def crosses(a, b, c, d):
        def o(p, q, r):
            return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])
        return o(a, b, c) * o(a, b, d) < 0 and o(c, d, a) * o(c, d, b) < 0

    def near_seg(p, a, b, r):
        ux, uy = b[0] - a[0], b[1] - a[1]
        t = max(0.0, min(1.0, ((p[0] - a[0]) * ux + (p[1] - a[1]) * uy) / ((ux * ux + uy * uy) or 1.0)))
        return math.hypot(p[0] - a[0] - t * ux, p[1] - a[1] - t * uy) < r

    def leader_clear(tp, c):
        return (all(not crosses(tp, c, a, b) for a, b in leaders)
                and all(not near_seg(e, tp, c, 4.5) for e in centres)
                and all(not near_seg(c, a, b, 4.5) for a, b in leaders))
    for it in items:
        best = None
        for s in sh[it]:
            s = placed(it, s)
            b = bbox(s)
            for f in [(a, c, e) for a in (0.03, 0.5, 0.97) for c in (0.03, 0.5, 0.97) for e in (0.03, 0.5, 0.97)]:
                p = tuple(b[j] + (b[j + 3] - b[j]) * f[j] for j in range(3))
                q = first_hit(p)
                if q is None:
                    continue
                d = BRepExtrema_DistShapeShape(BRepBuilderAPI_MakeVertex(gp_Pnt(*q)).Shape(), s)
                if not d.IsDone() or d.Value() > 0.3:
                    continue
                x, y = pg(q)
                if it in fixed:                 # the point farthest along the set direction
                    score = x * fixed[it][0] + y * fixed[it][1]
                else:
                    score = math.hypot(x - mx, y - my)
                if best is None or score > best[0]:
                    best = (score, q, x, y)
        if best is None:
            print("  no visible point for item", it)
            continue
        _s, q, x, y = best
        dx, dy = fixed.get(it, (x - mx, y - my))
        ang0 = math.atan2(dy, dx)
        L0 = math.hypot(*fixed[it]) if it in fixed else dist

        def empty(ddx, ddy):
            """No geometry under the balloon circle (rays at its centre and round its rim)."""
            for a_, rr in [(0, 0)] + [(j * math.pi / 4, 4.0) for j in range(8)]:
                ex_, ey_ = (ddx + rr * math.cos(a_)) / k, (ddy + rr * math.sin(a_)) / k   # source mm
                p = tuple(q[j] + ex_ * hh[j] - ey_ * vv[j] for j in range(3))   # page y runs down
                if first_hit(p) is not None:
                    return False
            return True

        def on_sheet(ddx, ddy):
            if not vdict:
                return True
            cx_, cy_ = ax + (x - sx0) * k + ddx, ay + (y - sy0) * k + ddy
            if not (AREA[0] + 4 <= cx_ <= AREA[2] - 4 and AREA[1] + 4 <= cy_ <= AREA[3] - 4):
                return False
            if any(r[0] - 4 <= cx_ <= r[2] + 4 and r[1] - 4 <= cy_ <= r[3] + 4 for r in avoid):
                return False
            for t in (0.2, 0.4, 0.6, 0.8):              # the leader clear of labels and tables too
                px_, py_ = cx_ - (1 - t) * ddx, cy_ - (1 - t) * ddy
                if any(r[0] <= px_ <= r[2] and r[1] <= py_ <= r[3] for r in avoid):
                    return False
            return True
        mine = [placed(it, s) for s in sh[it]]

        def leader_free(ddx, ddy):
            """The leader crosses no other part: rays along it hit nothing, or only this item."""
            for i in range(2, 20):
                f = i / 20
                p = tuple(q[j] + f * ddx / k * hh[j] - f * ddy / k * vv[j] for j in range(3))
                h = first_hit(p)
                if h is None:
                    continue
                v_ = BRepBuilderAPI_MakeVertex(gp_Pnt(*h)).Shape()
                if all(BRepExtrema_DistShapeShape(v_, m_).Value() > 0.5 for m_ in mine):
                    return False
            return True
        found = None
        if it in fixed:                         # set by hand: no search
            found = (L0, ang0, (x * k + fixed[it][0], y * k + fixed[it][1]))
        for strict in (() if found else (True, False)):
            for L in (L0, L0 * 1.4, L0 * 1.9, L0 * 2.5):
                for t in range(24):
                    ang = ang0 + math.radians(15) * ((t + 1) // 2) * (1 if t % 2 else -1)
                    ddx, ddy = L * math.cos(ang), L * math.sin(ang)
                    c = (x * k + ddx, y * k + ddy)
                    if (all(math.hypot(c[0] - e[0], c[1] - e[1]) > 9.0 for e in centres)
                            and leader_clear((x * k, y * k), c) and on_sheet(ddx, ddy) and empty(ddx, ddy)
                            and (not strict or leader_free(ddx, ddy))):
                        found = (L, ang, c)
                        break
                if found:
                    break
            if found:
                break
        if not found:
            print("  balloon for item", it, "has no clear place; left at the default")
            found = (L0, ang0, (x * k + L0 * math.cos(ang0), y * k + L0 * math.sin(ang0)))
        L, ang, c = found
        centres.append(c)
        leaders.append(((x * k, y * k), c))
        out.append(balloon(pg, q, (L * math.cos(ang), L * math.sin(ang)), LABEL.get(it, it), k))
    return out


def explode_paths(sh, ex, desk, view, pg, shape, items, host=None, small=70.0):
    """Dashed assembly paths for the exploded instances of items (those under small mm): along the
    explode axis through the instance's centre, from its exploded end to where it seats (moved
    with its host's explode, host = {item: host item}), left out where parts hide them."""
    from OCP.IntCurvesFace import IntCurvesFace_ShapeIntersector
    from OCP.gp import gp_Dir, gp_Lin, gp_Pnt
    host = host or {}
    n, _h, _v = sv.frame(view)
    hit = IntCurvesFace_ShapeIntersector()
    hit.Load(shape, 1e-3)
    wt = W if desk else None

    def to_view(p):
        if wt is None:
            return p
        return gp_Pnt(*p).Transformed(wt).Coord()

    def seen(p):
        hit.Perform(gp_Lin(gp_Pnt(*[p[j] + n[j] * 3000 for j in range(3)]), gp_Dir(-n[0], -n[1], -n[2])), -1e9, 1e9)
        if not hit.IsDone():
            return True
        return all(hit.WParameter(i) > 3000 - 0.25 for i in range(1, hit.NbPnt() + 1))
    out = []
    for it in items:
        if it not in ex or it not in sh:
            continue
        e = ex[it][2] - (ex[host[it]][2] if it in host and host[it] in ex else 0.0)
        if abs(e) < 1:
            continue
        for s0 in sh[it]:
            b = bbox(s0)
            if max(b[3] - b[0], b[4] - b[1], b[5] - b[2]) > small:
                continue
            cx, cy = (b[0] + b[3]) / 2, (b[1] + b[4]) / 2
            z_seat = b[2] if e > 0 else b[5]              # the end that seats
            base = ex[it][2] - e                          # host's explode
            za, zb = z_seat + base + e, z_seat + base     # exploded end, seated end
            steps = max(2, int(abs(za - zb) / 0.5))
            run = []
            for i in range(steps + 1):
                z = za + (zb - za) * i / steps
                p = to_view((cx + ex[it][0], cy + ex[it][1], z))
                if seen(p):
                    run.append(pg(p))
                else:
                    if len(run) > 1:
                        out.append(run)
                    run = []
            if len(run) > 1:
                out.append(run)
    return [[[round(x, 2), round(y, 2)] for x, y in r] for r in out if math.hypot(r[-1][0] - r[0][0], r[-1][1] - r[0][1]) > 1.5]


def step_table(at, items, title):
    items = [(LABEL.get(i, i), q) for i, q in items]
    rows = [[str(i), str(ITEMS[i - 1][3]) if q is None else str(q), ITEMS[i - 1][0], ITEMS[i - 1][1]]
            for i, q in items]
    return {"at": at, "title": title, "size": 2.3,
            "cols": [["ITEM", 10, "middle"], ["QTY", 9, "middle"], ["PART NUMBER", 30, "start"], ["PART NAME", 52, "start"]],
            "rows": rows}


def text_block(x, y, lines, size=2.5):
    return [{"at": [x, y + i * size * 1.5], "text": t, "size": size, "anchor": "start", "weight": "normal"}
            for i, t in enumerate(lines)]


def sheet_overall(sh):
    allitems = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, KB_SCREWS, 13, 14, 15, 16, 17]
    desk = assembled(sh, allitems, desk=True)
    pdf = "KC-01-2000_Overall.pdf"
    res = render_views(desk, pdf, [("front", "front", None), ("right", "right", None), ("iso", "iso:-1,-1,0.8", None)])
    m = res["views"]
    K = 0.5
    f, r, i = kp.Page(m["front"]), kp.Page(m["right"]), kp.Page(m["iso"])
    bb = bbox(desk)
    xl, xr, yf, yb, zb, zt = bb[0], bb[3], bb[1], bb[4], -20.0, bb[5]
    fdims = [{"h": [f((xl, 0, zb))[0], f((xr, 0, zb))[0], f((0, 0, zb))[1]], "off": 10, "text": f"{xr - xl:.1f}"},
             {"v": [f((0, 0, zb))[1], f((0, 0, zt))[1], f((xl, 0, 0))[0]], "off": -10, "text": f"{zt - zb:.1f}"}]
    rdims = [{"h": [r((0, yf, zb))[0], r((0, yb, zb))[0], r((0, 0, zb))[1]], "off": 10, "text": f"{yb - yf:.1f}"},
             {"h": [r((0, 0, zb))[0], r((0, 140, zb))[0], r((0, 0, zb))[1]], "off": 18, "text": "140.0"}]
    # the panel's 15° lean, called out on the side view at the panel face's top edge
    rco = [{"at": list(r(face_pt(244 / 2, 1))), "to": [-14, -10], "text": "PANEL FACE 15° FROM VERTICAL"}]
    Ki = 0.36
    views = [
        kp.view(pdf, m["front"], K, (34, 52), label="FRONT VIEW", sublabel="1:2", dims=fdims),
        kp.view(pdf, m["right"], K, (182, 52), label="RIGHT VIEW", sublabel="1:2", dims=rdims, callouts=rco),
        kp.view(pdf, m["iso"], Ki, (285, 72), label="ISOMETRIC VIEW", sublabel="Not to scale"),
    ]
    # balloons on the iso view for the outside parts
    views[2]["balloons"] = place_balloons(sh, [1, 4, 5], {}, True, "iso:-1,-1,0.8", kp.Page(m["iso"]),
                                          Ki, desk, dist=16.0, vdict=views[2], avoid=[(180.0, 40.0, 285.0, 230.0)])
    return {"scale": None, "views": views}


def face_pt(x, top):
    """Desk-frame point on the Cover's face (unit Z = 40) at its top or bottom edge."""
    y = 122.5 if top else -122.5
    pl, pn = y + 122.5, 40.0 + 28.0
    return (0.0, S15 * pl - C15 * pn, C15 * pl + S15 * pn)


STEPS = [
    {"title": "STEP 1: STANDOFFS ON THE BASE",
     "items": [(2, None), (9, None), (10, None), (12, 10)],
     "show": [2, 9, 10, 12], "explode": {9: (0, 0, 55), 10: (0, 0, 55), 12: (0, 0, -45)}, "view": LOW_ISO,
     "detail": {"name": "Step1_Back", "items": [2, 9, 10, 12], "explode": {12: (0, 0, -45)},
                "view": look(0.62, 0.3, -0.72), "label": "VIEW FROM THE BACK",
                "sublabel": "M3 x 10 screws (12) through the tabs into the standoffs", "balloons": [12]},
     "text": ["Fit the six 30 mm standoffs (9) on the Base's lower tabs (B5 to B10) and the four",
              "19 mm standoffs (10) on its upper tabs (B1 to B4), each with an M3 x 10 screw (12) from",
              "the back. Hand tight: the tabs are printed PA12."]},
    {"title": "STEP 2: KEYBOARD",
     "items": [(5, None), (KB_SCREWS, 6), (18, None)],
     "show": [2, 9, 10, 12, 5, KB_SCREWS], "explode": {5: (0, 0, 50), KB_SCREWS: (0, 0, 100)}, "view": SIDE_ISO,
     "text": ["Take the encoder knob off the keyboard (5) if it is fitted: it goes on after the Cover (step 5).",
              "Plug the ribbon cable (18) into the keyboard's CN1, then fix the keyboard on the six 30 mm",
              "standoffs with six M3 x 10 screws (12)."]},
    {"title": "STEP 3: MAIN CCA AND DISPLAY",
     "items": [(7, None), (6, None), (8, None), (11, None), (13, None)],
     "show": [2, 9, 10, 12, 5, KB_SCREWS, 7, 6, 8, 11, 13],
     "explode": {7: (0, 0, 35), 6: (0, 0, 35), 11: (0, 0, 75), 8: (0, 0, 110), 13: (0, 0, 165)}, "view": SIDE_ISO,
     "host": {11: 6},
     "detail": {"name": "Step3_Teensy", "items": [6, 7], "explode": {7: (0, 0, -50)},
                "view": look(0.8, 0.3, -0.52), "label": "VIEW FROM THE BACK",
                "sublabel": "Teensy (7) into H1 and H2 of the main CCA (6)"},
     "text": ["Plug the Teensy (7) into H1 and H2 on the back of the main CCA (6): view from the back.",
              "Set the CCA on the four 19 mm standoffs and plug the ribbon cable (18) into its CN2.",
              "Plug the display (8) into H3, an 11 mm spacer (11) under each of its corners, and fix",
              "display, spacers and CCA to the standoffs with four M3 x 18 screws (13)."]},
    {"title": "STEP 4: BACK CONNECTORS",
     "items": [(3, None), (16, None), (17, None), (19, None)],
     "show": [3, 16, 17], "explode": {16: (0, 0, -60), 17: (0, 0, -60)}, "view": look(0.75, 0.3, -0.6),
     "balloon_dir": {16: (24.0, -6.0), 17: (16.0, 15.0)},
     "text": ["Fit the RJ45 panel mount (16) in the Back's hole C and the USB-C panel mount (17) in hole D,",
              "flanges outside, nuts inside. Plug the RJ45 panel mount's lead into the main CCA's CN1, and",
              "the USB-C panel mount's lead through the adapter (19) into the Teensy's Micro-USB, when the",
              "Back is offered up in step 5."]},
    {"title": "STEP 5: CLOSE THE ENCLOSURE",
     "items": [(1, None), (14, None)],
     "show": [1, 2, 9, 10, 12, 5, KB_SCREWS, 7, 6, 8, 11, 13, 3, 16, 17, 14],
     "explode": {1: (0, 0, 80), 14: (0, 0, 175), 3: (0, 0, -80), 16: (0, 0, -80), 17: (0, 0, -80)}, "view": SIDE_ISO,
     "text": ["Set the Cover (1) over the Base assembly, the keycaps through the key holes and the encoder",
              "shaft through its hole. Offer up the Back (3) with the cables connected (step 4). Fix with",
              "eight 6-32 x 2-1/2 in screws (14) through the Cover and the Base into the Back's inserts.",
              "Fit the encoder knob."]},
    {"title": "STEP 6: STANDS",
     "items": [(4, None), (15, None)],
     "show": "all", "explode": {}, "view": "iso:1,-1,0.8", "desk": True,
     "text": ["Fix the two stands (4) to the back of the enclosure, each with four 6-32 x 1-3/4 in screws (15)",
              "through the Cover's flange, the Base and the Back's flange into the stand's inserts."]},
]


def stand_explode(sh, dist_stand, dist_screw):
    """Desk-frame explode of the stands (away from the unit, along the leg's face normal) and their
    screws (out of the front): in the unit frame that is along Z."""
    return {4: (0, 0, -dist_stand), 15: (0, 0, dist_screw)}


def sheet_step(sh, n, st):
    allitems = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, KB_SCREWS, 13, 14, 15, 16, 17]
    show = allitems if st["show"] == "all" else st["show"]
    ex = dict(st["explode"])
    if st.get("desk"):
        ex.update(stand_explode(sh, 50, 90))
    shape = assembled(sh, show, ex, desk=st.get("desk", False))
    pdf, m = render_one(shape, f"Step{n}", st["view"])
    pg = kp.Page(m)
    w, h = kp.view_size(m, 1.0)
    # left of the title block down to the frame, or wider and above the title block
    k = round(min(max(min(178 / w, 205 / h), min(240 / w, 160 / h)), 0.9), 3)
    vw, vh = w * k, h * k
    at = (30 + (190 - vw) / 2 if vw < 190 else 30, 50)
    lab = (at[0] + vw / 2, at[1] + vh + 5)
    v = kp.view(pdf, m, k, at, label=st["title"].split(": ")[0], sublabel=st["title"].split(": ")[1].capitalize())
    avoid = [(lab[0] - 22, lab[1] - 5, lab[0] + 22, lab[1] + 8), (284.0, 40.0, 405.0, 226.0)]
    v["balloons"] = place_balloons(sh, [it for it, _q in st["items"] if it in sh and it in show], ex,
                                   st.get("desk", False), st["view"], pg, k, shape, st.get("balloon_dir", {}),
                                   vdict=v, avoid=avoid)
    v["paths"] = explode_paths(sh, ex, st.get("desk", False), st["view"], pg, shape,
                               [it for it in show if it in ex], st.get("host"))
    views = [v]
    tables = [step_table([288, 56], st["items"], "ITEMS FITTED")]
    ty = 62 + 5.2 + len(st["items"]) * 2.3 * 1.9 + 8
    texts = text_block(288, ty, st["text"])
    dt = st.get("detail")
    if dt:                                  # a second view, right of the main one, under the text
        dshape = assembled(sh, dt["items"], dt["explode"])
        dpdf, dm = render_one(dshape, dt["name"], dt["view"])
        dw, dh = kp.view_size(dm, 1.0)
        top = ty + len(st["text"]) * 2.5 * 1.5 + 10
        box = (112.0, 214.0 - top - 12)
        dk = round(min(box[0] / dw, box[1] / dh), 3)
        dat = (288 + (box[0] - dw * dk) / 2, top + 6)
        dv = kp.view(dpdf, dm, dk, dat, label=dt["label"], sublabel=dt["sublabel"])
        dpg = kp.Page(dm)
        dv["balloons"] = place_balloons(sh, dt.get("balloons", dt["items"]), dt["explode"], False, dt["view"], dpg, dk, dshape,
                                        dist=12.0, vdict=dv, avoid=[(22.0, 40.0, 286.0, 280.0), (286.0, 40.0, 410.0, top),
                                               (dat[0] - 4, dat[1] + dh * dk - 2, dat[0] + box[0], dat[1] + dh * dk + 12)])
        dv["paths"] = explode_paths(sh, dt["explode"], False, dt["view"], dpg, dshape, dt["items"])
        views.append(dv)
    return {"scale": None, "views": views, "tables": tables, "texts": texts}


def main():
    sh = build()
    for it in range(1, 18):
        assert it in sh, it
    counts = {it: len(v) for it, v in sh.items() if it != KB_SCREWS}
    counts[12] += len(sh[KB_SCREWS])
    expect = {it: ITEMS[it - 1][3] for it in counts}
    assert counts == expect, (counts, expect)
    sheets = [sheet_overall(sh),
              {"scale": None, "views": [], "parts_list": {"items": [1, 19]}, "notes": True}]
    for n, st in enumerate(STEPS, 1):
        sheets.append(sheet_step(sh, n, st))
        print("step", n, "done", flush=True)
    notes = [
        "1. KerbSKY (the expansion module) final assembly, drawn from the owner's Fusion model (KerbSKY Complete, "
        "2026-12-30 14:27) with the released shells and stands. Sheet 1: the unit on its stands; sheet 2: parts list "
        "and notes; sheets 3 to 8: assembly steps 1 to 6 in order, each listing the items it fits.",
        "2. Items 1 to 6 are made to their own drawing packages; the heat-set inserts in items 3 and 4 are fitted "
        "by the print service (their part drawings).",
        "3. Screws into the printed parts and their inserts: hand tight, snug; do not over-tighten into PA12.",
        "4. The ribbon cable, the panel mounts' leads and the adapter (items 18 and 19) are not modelled; route them clear of the standoffs and the display's header.",
        "5. Not to scale, on A3.",
    ]
    cfg = {
        "base": "KC-01-200",
        "name": "KerbSKY Final Assembly",
        "title": "KerbSKY Final Assembly",
        "subtitle": "Kerbal Controller Mk1 · KerbSKY",
        "rev": "D",
        "board_version": "KerbSKY",
        "version_label": "Unit",
        "date": "2026-12-30",
        "status": "RELEASED",
        "created_by": "J. Rostoker",
        "approved_by": "J. Kerman",
        "package_docs": "0",
        "package_list": [["KC-01-2000", "ASSY", "Assembly Drawing"], ["KC-01-2011", "PART", "Part Control Drawing"],
                         ["KC-01-2012", "PART", "Part Control Drawing"], ["KC-01-2013", "PART", "Part Control Drawing"],
                         ["KC-01-2020", "PART", "Part Control Drawing"]],
        "doc_types": {"0": ["ASSY", "Assembly Drawing"]},
        "doc_title": {"0": "KerbSKY Final Assembly"},
        "doc_name": {"0": "KerbSKY Final Assembly"},
        "revisions": [["A", "Initial release (drawn from the models)", "2026-12-25", "J. Kerman"],
                      ["B", "Item 3 to KC-01-2013 Rev C (hole D Ø24.0, flats 22.0)", "2026-12-26", "J. Kerman"],
                      ["C", "32-key panel: items 1 to 3, 5 and 6 to new revisions; 30 mm standoffs; 8 shell screws", "2026-12-29", "J. Kerman"],
                      ["D", "Keys in three blocks (E-49): item 1 to KC-01-2011 Rev C, item 5 to KC-01-2710 Rev D", "2026-12-30", "J. Kerman"]],
        "view_docs": {"0": {"pdf": "KC-01-2000_Overall.pdf", "line_scale": 1.0, "notes": notes,
                            "parts": [{"qty": q, "pn": pn, "name": nm, "desc": ds} for pn, nm, ds, q in ITEMS],
                            "sheets": sheets}},
    }
    json.dump(cfg, open(os.path.join(HERE, "KC-01-2000.json"), "w"), indent=1, ensure_ascii=False)
    print("done")


if __name__ == "__main__":
    main()
