#!/usr/bin/env python3
"""
KC-01-1015 DC Input Bezel -- a printed adapter that mounts the Tensility 10-06256 DC jack
(5.5 x 2.5 mm, 10 A, M11 x 1.0, for panels 1.5-4.5 mm) in one of the back panel's
Ø22.70 mm holes in 6.00 mm acrylic (KC-01-1014 note 3). The acrylic is too thick for the
jack on its own.

Two printed parts:
  -1  Bezel     A Ø30 flange outside, a threaded sleeve through the panel, a Ø16.5 bore for
                the plug, and a 3 mm web at the inner end with the jack's double-D hole. The jack
                goes in from outside, down the bore, and its own nut tightens on the web from
                inside the enclosure, where a 13 mm spanner reaches it.
  -2  Ring nut  Clamps the bezel to the panel from inside; finger-tight.

Coordinates: z along the panel normal, z = 0 at the bezel's outer face, +z into the box.

    python3 dc_input_bezel.py           # checks the fit, writes STEP and STL beside itself
Needs build123d and bd_warehouse (pip install build123d bd_warehouse).
"""
import math, os
from build123d import (Box, Cylinder, Cone, Pos, Rot, Align, Location, Compound, Axis,
                       chamfer, export_step, export_stl, Vector)
from bd_warehouse.thread import IsoThread

# ── Panel and jack (KC-01-1014; Tensility 10-06256 / 54-00402 spec sheet) ────────────
PANEL_T      = 6.00    # back panel, acrylic
PANEL_HOLE   = 22.70   # existing hole: Ø22.70 ...
PANEL_FLATS  = 21.20   # ... with two flats 21.2 apart (design review 2, Review2/mechanical.md)
JACK_D_HOLE  = 10.9    # recommended cut-out: Ø10.9 ...
JACK_D_FLAT  = 9.8     # ... with two flats 9.8 apart (a double-D; the jack's M11 thread has two flats)
JACK_PANEL   = (1.5, 4.5)   # panel thickness the jack accepts
HOLE_CLR     = 0.20    # added to the hole's diameter and across-flats, for printing

# ── Bezel ────────────────────────────────────────────────────────────────────────────
FLANGE_D     = 30.0
FLANGE_T     = 2.0
PROUD        = 7.0     # sleeve beyond the panel's inner face (owner, 2026-12-06: 2 mm more thread; was 5.0)
WEB_T        = 3.0     # what the jack clamps (inside JACK_PANEL)
BORE_D       = 16.5    # clears the jack's front moulding (about 13.5) and a plug body
MOUTH_CHAMF  = 1.0
EDGE_CHAMF   = 0.6

# ── Thread: ISO 60° profile at a printable pitch ─────────────────────────────────────
PITCH        = 2.0
MAJOR_D      = 22.30   # passes the Ø22.70 hole with 0.2 mm a side
SLEEVE_FLATS = 21.00   # flats on the sleeve, through the hole's flats with 0.1 a side; they
                       # also key the bezel so a twisting plug cannot turn it. The ring nut
                       # threads onto the arcs that are left (about 78 % of the thread).
NUT_CLR      = 0.30    # radial clearance: the nut's thread is cut 2 x NUT_CLR larger
NUT_D        = 30.0
NUT_T        = 4.5
NUT_FLUTES   = 12

SLEEVE_Z0    = FLANGE_T                              # 2.0
SLEEVE_END   = FLANGE_T + PANEL_T + PROUD            # 15.0
WEB_Z0       = SLEEVE_END - WEB_T                    # 12.0
PANEL_IN     = FLANGE_T + PANEL_T                    # 8.0, the panel's inner face


def bezel():
    ext = IsoThread(major_diameter=MAJOR_D, pitch=PITCH, length=SLEEVE_END - SLEEVE_Z0 - 0.5,
                    external=True, end_finishes=("fade", "fade"))
    core_d = ext.root_radius * 2 + 0.02               # overlap the thread's root slightly
    flange = Cylinder(FLANGE_D / 2, FLANGE_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
    flange = chamfer(flange.edges().sort_by(Axis.Z)[0], EDGE_CHAMF)
    sleeve = Pos(0, 0, SLEEVE_Z0) * Cylinder(core_d / 2, SLEEVE_END - SLEEVE_Z0,
                                             align=(Align.CENTER, Align.CENTER, Align.MIN))
    part = flange + sleeve + Pos(0, 0, SLEEVE_Z0 + 0.5) * ext
    for sy in (-1, 1):                                # the flats, along the whole sleeve
        part -= Pos(0, sy * (SLEEVE_FLATS / 2 + 5), SLEEVE_Z0) * Box(
            40, 10, SLEEVE_END - SLEEVE_Z0 + 1, align=(Align.CENTER, Align.CENTER, Align.MIN))
    # Plug bore from the front to the web, with a chamfered mouth.
    part -= Cylinder(BORE_D / 2, WEB_Z0, align=(Align.CENTER, Align.CENTER, Align.MIN))
    part -= Cone(BORE_D / 2 + MOUTH_CHAMF, BORE_D / 2, MOUTH_CHAMF,
                 align=(Align.CENTER, Align.CENTER, Align.MIN))
    # Jack hole through the web: a double-D, a circle with two flats (on +y and -y, parallel
    # to the sleeve's flats), so the jack cannot turn when a plug is twisted in it.
    d, af = JACK_D_HOLE + HOLE_CLR, JACK_D_FLAT + HOLE_CLR
    hole = Pos(0, 0, WEB_Z0 - 1) * Cylinder(d / 2, WEB_T + 2, align=(Align.CENTER, Align.CENTER, Align.MIN))
    for sy in (-1, 1):
        hole -= Pos(0, sy * (af / 2 + d / 2), WEB_Z0 - 1) * Box(d + 2, d, WEB_T + 2,
                                                              align=(Align.CENTER, Align.CENTER, Align.MIN))
    return part - hole


def ring_nut():
    inner = IsoThread(major_diameter=MAJOR_D + 2 * NUT_CLR, pitch=PITCH, length=NUT_T,
                      external=False, end_finishes=("chamfer", "chamfer"))
    body = Cylinder(NUT_D / 2, NUT_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
    body -= Cylinder(inner.root_radius, NUT_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
    for i in range(NUT_FLUTES):                       # finger grip
        a = 2 * math.pi * i / NUT_FLUTES
        body -= Pos((NUT_D / 2 + 1.2) * math.cos(a), (NUT_D / 2 + 1.2) * math.sin(a), 0) * \
            Cylinder(2.2, NUT_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
    return body + inner


def fit_check(b, nut):
    """Assert the design rules; return the nut rotation (deg) that mates at the panel."""
    assert JACK_PANEL[0] <= WEB_T <= JACK_PANEL[1], "web is outside the jack's panel range"
    assert MAJOR_D < PANEL_HOLE and SLEEVE_FLATS < PANEL_FLATS, "the sleeve will not pass the panel hole"
    assert b.is_valid and nut.is_valid
    panel = Pos(0, 0, FLANGE_T) * Box(50, 50, PANEL_T, align=(Align.CENTER, Align.CENTER, Align.MIN))
    hole = Cylinder(PANEL_HOLE / 2, 30)
    for sy in (-1, 1):
        hole -= Pos(0, sy * (PANEL_FLATS / 2 + 5), 0) * Box(40, 10, 40)
    panel -= hole
    assert (b & panel).volume < 1e-6, "bezel interferes with the panel"
    # The jack hole: double-D, Ø(10.9 + clearance) across the round sides, (9.8 + clearance)
    # across the flats, measured by probing the web.
    z = WEB_Z0 + WEB_T / 2
    def edge(dx, dy):
        r = 0.0
        while r < 10 and not b.is_inside(Vector(dx * r, dy * r, z)):
            r += 0.005
        return r
    across_round = edge(1, 0) + edge(-1, 0)
    across_flats = edge(0, 1) + edge(0, -1)
    print("jack hole: %.2f across the round sides, %.2f across the flats" % (across_round, across_flats))
    assert abs(across_round - (JACK_D_HOLE + HOLE_CLR)) < 0.02, "jack hole diameter"
    assert abs(across_flats - (JACK_D_FLAT + HOLE_CLR)) < 0.02, "jack hole flats"
    # A threaded pair at a fixed height mates only over part of a turn: expect zero overlap
    # at some rotations and a real overlap at others (which also proves both threads exist).
    seen = []
    for deg in range(0, 360, 10):
        n = Pos(0, 0, PANEL_IN) * Rot(0, 0, deg) * nut
        seen.append(((b & n).volume, deg))
    lo, hi = min(seen), max(seen)
    print("nut at the panel: overlap %.3f mm^3 at %d deg, %.1f mm^3 at %d deg"
          % (lo[0], lo[1], hi[0], hi[1]))
    assert lo[0] < 0.01 and hi[0] > 1.0, "threads do not mate"
    return lo[1]


if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    b, nut = bezel(), ring_nut()
    print("bezel %.0f mm^3, ring nut %.0f mm^3 (valid %s, %s)"
          % (b.volume, nut.volume, b.is_valid, nut.is_valid))
    rot = fit_check(b, nut)
    print("stack: flange z 0-%.1f, panel %.1f-%.1f, ring nut %.1f-%.1f, sleeve end %.1f, "
          "web %.1f-%.1f; jack face %.1f mm in from the outer face"
          % (FLANGE_T, FLANGE_T, PANEL_IN, PANEL_IN, PANEL_IN + NUT_T, SLEEVE_END,
             WEB_Z0, SLEEVE_END, WEB_Z0))
    for name, part in (("KC-01-1015-1_Bezel", b), ("KC-01-1015-2_Ring_Nut", nut)):
        export_step(part, os.path.join(here, name + ".step"))
        export_stl(part, os.path.join(here, name + ".stl"), tolerance=0.01, angular_tolerance=0.1)
    nut_in_place = Pos(0, 0, PANEL_IN) * Rot(0, 0, rot) * nut
    export_step(Compound([b, nut_in_place]), os.path.join(here, "KC-01-1015_Assembly.step"))
