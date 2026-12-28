/***************************************************************************************
   Screen_ORB.ino  —  Orbit display (left panel) + Inclination display (right panel)

   ── Architecture (v2 — three-layer redraw) ─────────────────────────────────────────
   Three layers, three different update strategies. Trying to use one strategy for all
   of them is what broke the previous implementation.

     LAYER 1 — Static chrome
       Panel divider, title labels, readout strip labels. Drawn once in
       chromeScreen_ORB, never touched again.

     LAYER 2 — Orbit scene (ellipse/hyperbola, body, atmosphere, Pe/Ap/AN/DN markers,
                            SOI ring, INCL orbit line + body)
       Treated as a single indivisible unit. A "scene signature" is computed each
       frame from the parameters that affect drawing. When the signature changes,
       the entire panel rect is fillRect-ed to black and the whole scene is redrawn
       from scratch. No per-element erase, no cached pixel positions for markers, no
       black-tracing ellipses.

       Quantization is the hysteresis — scene changes fire only when a quantized
       field flips, not on floating-point jitter. (A minimum repaint interval used
       to sit on top of that; the double buffer made it unnecessary.)

       PLAN panel and INCL panel share one signature and repaint together.

     LAYER 3 — Vessel dot (both panels)
       Small filled circle — the one shape where sprite-erase works cleanly.
       fillCircle(TFT_BLACK) on the cached previous position, redraw a short
       3-segment arc of the orbit curve locally to patch the erased line, then
       draw the new dot. Updates every frame independently of Layer 2.

   ── Geometry ───────────────────────────────────────────────────────────────────────
   Left panel — Orbit shape (ORBIT):
     Ellipse CENTRE at (ORB_PCX, ORB_CY). a_px = MAX_R always -- unless a planned orbit
     shares the view (below), when the scene carries its own a_px and centre (sc.a_px,
     sc.cx, sc.cy); every ellipse path reads those, so without a plan they are exactly
     MAX_R and (ORB_PCX, ORB_CY) and the picture is as it always was.
     b_px = MAX_R * sqrt(1-e²).  Body (focus) offset from centre by a*ecc toward Pe.
     Pe always MAX_R from centre (in argOfPe direction).
     Ap always MAX_R from centre (in argOfPe+180 direction).
     Body position: focusX = ORB_PCX + MAX_R*ecc*cos(argOfPe)
                    focusY = ORB_CY  - MAX_R*ecc*sin(argOfPe)
     Body pixel scale: body_px = (bodyR_m / sma_m) * MAX_R

   Escape geometry:
     Body at (ORB_PCX, ORB_CY). Scale = 3x body radius = panel half-extent.
     Switches to SOI view when altSL > 2*bodyR.

   Right panel — Orbital inclination (INCL):
     Edge-on view. Equatorial plane = dashed horizontal at ORB_CY.
     Orbit line through body centre at angle = inclination. Draw order is
     equator -> body disc -> orbit line, so the line runs unbroken in front of
     the body — the same "orbit line on top" rule the planar panel follows.
     AN (TFT_CYAN) at upper-right end (matches planar view where AN is east/right).
     DN (TFT_YELLOW) at lower-left end.
     Vessel (TFT_NEON_GREEN) at sin(argPe+nu)*INC_L along the orbit line.

   Orbit colour:  Green=normal  Yellow=Pe/Ap in atmo or underground  Orange=escape

   ── Planned orbit (1.26.0, Information Display 2) ──────────────────────────────────
   While the orbital autopilot has a plan armed (0xA8: obFlags bit 0, obMode 1..6,
   obDvTotal > 0), the scene adds it (_orbComputePlan), rebuilt from the frame's targets
   as the master's planner builds it. Ap / Pe plans: the post-burn ellipse, sharing the
   focus, dashed in sky (yellow when its Pe is below the orbit-safe height); both
   orbits and the body are fitted to the panel together (_orbFitPlan), keeping the
   header strip free for the PLAN line. INC: the planned plane, dashed edge-on on the
   INCL panel. NODE: the node point only (Simpit has no node direction) -- also flying
   by hand, from Simpit's own node data, which both units receive. A sky ring
   marks the burn point; a hollow ring in the new apsis colour marks the moved apsis.
   PeA, ApA and Inc read "now -> planned". The plan is part of the scene signature, and
   the vessel-dot patch restores it (planned arc under the current one, then rings).
****************************************************************************************/
#include "KCMk1_InfoDisp.h"

// ── Layout ────────────────────────────────────────────────────────────────────────────
static const uint16_t ORB_TITLE_TOP  = TITLE_TOP;
static const uint16_t ORB_SCREEN_H   = SCREEN_H;  // full panel height (rev-2 1024x600)
static const uint16_t ORB_MAX_R      = 170;   // orbit half-extent (pixels)

// rev-2: the two graphical elements each fill half of the 940px-wide content
// area. Divider at x=470. PLAN occupies x=[0,470] (centre 235); INCL occupies
// x=[470,940] (centre 705). Shared vertical centre at y=265, below the header
// strip and above the bottom readout strip (y=448..). The graphics were
// trimmed again to make room for the larger (Roboto_Black_28) readout text at
// the bottom and the larger (Roboto_Black_32) SOI body name up top.
static const int16_t  ORB_PCX = 235;
static const int16_t  ORB_CY  = 265;

// Header strip — protected from scene repaints, which fillRect below it. Holds the
// SOI body name. Laid at y=62..92.
static const int16_t  HDR_Y0   = TITLE_TOP;   // top of header strip
static const int16_t  HDR_Y1   = 92;   // bottom of header strip

// PLAN panel drawing bounds vs. erase bounds:
//   PLAN_Y0/PLAN_Y1      — drawing bounds (markers, dots, visibility checks).
//   PLAN_FILL_Y0         — erase top edge for scene repaint (= HDR_Y0).
//                          Wider than the drawing bounds so atmo/body pixels
//                          that naturally extend up into the header strip get
//                          erased cleanly. The chrome labels are re-drawn
//                          inside the repaint function after the fillRect.
//   PLAN_CLIP_Y0/Y1      — inset for marker LABEL placement so labels don't
//                          drift above the drawing area.
static const int16_t  PLAN_X0  = 6,   PLAN_X1 = 468;
static const int16_t  PLAN_Y0  = HDR_Y1;       // 92 — drawing bound
// 441, the same bound the INCL panel uses, so the two halves stop level. This is not a
// free constant: the PLAN scene repaint fillRects from PLAN_FILL_Y0 down to PLAN_Y1, and
// marker labels are clamped to PLAN_Y1-6 and drawn 9 px above their anchor with a 19 px
// cap, so the lowest label pixel lands at PLAN_Y1+4. It was 478 because the readout strip
// used to start at 485. The strip now starts at 448, so the bound moves with it -- left
// at 478 the repaint wiped the new top row's label on every scene change, which is
// exactly what the harness caught. The ellipse itself only reaches y=435 (ORB_CY + MAX_R),
// so nothing graphical is lost.
static const int16_t  PLAN_Y1  = 441;
static const int16_t  PLAN_FILL_Y0 = HDR_Y0;   // 62 — wide erase bound
static const int16_t  PLAN_CLIP_Y0 = HDR_Y1 + 2;   // 94
static const int16_t  PLAN_CLIP_Y1 = PLAN_Y1 - 2;  // 439

// Readout strip (bottom-left of PLAN panel, Roboto_Black_28, rows 37px apart)
// PLAN readout strip. Four rows now, matching the INCL side -- the top slot at y=448
// was simply empty before, while the right-hand strip already used it for Inc.
//
// SMA and Ecc are promoted from ORBIT ADVANCED, and they are not arbitrary picks: they
// are the PLAN diagram's own two parameters. The ellipse is drawn with a_px = MAX_R
// ALWAYS -- the picture is normalised, so it deliberately cannot show orbit size -- and
// b_px = MAX_R * sqrt(1-e^2), so eccentricity is literally what gives it its shape. SMA
// restores the dimension the normalisation throws away; Ecc names the one it draws.
//
// They replace Alt.SL, which was duplicated on this panel's partner. ORBIT is the mission
// panel's resting state, so its partner is SPACECRAFT in every phase it appears in, and
// that screen carries Alt.SL at the same size. PeA and ApA are duplicated there too and
// stay regardless: they are the magenta and blue LABELS for the two apsis markers, drawn
// in the markers' own colours, and a picture of an orbit with unnamed apsides is worse
// than a repeated number. Alt.SL had no such pairing -- its white label named the green
// vessel dot only by inference.
//
// Same labels and same formats as ORBIT ADVANCED (formatAlt / four decimal places), and
// the same order as that screen's left column, so one quantity does not acquire a second
// name or a second precision by moving one screen over.
static const uint16_t ORB_RDY0 = 448;  // SMA row
static const uint16_t ORB_RDY1 = 485;  // Ecc row
static const uint16_t ORB_RDY2 = 522;  // Pe row
static const uint16_t ORB_RDY3 = 559;  // Ap row

// ── INCL panel layout (right half, x=[470,940]) ───────────────────────────────────────
static const int16_t  INC_CX   = 705;  // panel centre x
// Orbit line half-length. At 90° inclination the line extends bodyCY ± INC_L =
// 265 ± 160 = 105..425, clearing both the header strip (bottom y=92) and the
// 4-row readout strip below (top row = Inc at y=448).
static const uint16_t INC_L    = 160;
static const uint16_t INC_BR   =  24;  // body disc radius (px)

static const int16_t  INCL_X0 = 476, INCL_X1 = 938;
static const int16_t  INCL_Y0 = HDR_Y1;
// INCL panel extends down only to y=441 to leave space for the 4-row readout
// strip below (top row = Inc at y=448). PLAN panel has 3 rows (y=485..559).
static const int16_t  INCL_Y1 = 441;
// The INCL graphic never rises above y=105 near centre, but the enlarged SOI
// body name (Roboto_Black_32) now reaches down to ~y=102 on the right; it is
// re-drawn after every INCL scene repaint (see _orbRepaintIncl) so the fillRect
// can't leave it clipped.
static const int16_t  INCL_FILL_Y0 = INCL_Y0;
static const int16_t  INCL_CLIP_Y0 = HDR_Y1 + 2;
static const int16_t  INCL_CLIP_Y1 = INCL_Y1 - 2;

// Readout strip (bottom-right, Roboto_Black_28, rows 37px apart)
// Order: Inc (4th row, top) / PRD / Arg.Pe / T+Pe or T+Ap
static const uint16_t INC_RDY0 = 448;  // Inc (inclination) row — top
static const uint16_t INC_RDY1 = 485;  // PRD (period) row
static const uint16_t INC_RDY2 = 522;  // Arg.Pe row
static const uint16_t INC_RDY3 = 559;  // T+Pe or T+Ap row
static const uint16_t INC_LABEL_X = 480;
static const uint16_t INC_VALUE_X = 590;

// ── Bodies ────────────────────────────────────────────────────────────────────────────
// Names only. The index is this screen's identity for "the body changed" (scene
// signature, name label). Radius, atmosphere top and SOI come from the shared body table
// (currentBody, Software/Common/body_params.h), so the two cannot disagree; this used to
// be a second copy of those numbers, which had already drifted for Kerbol (no atmosphere
// here, a 600 km one there).
// Body colors are NOT stored here either — see kspBodyColor() / kspAtmoColor() in
// AAA_Screens.ino. ORB and LNCH (Circularization) both use those shared lookups,
// so a body-color tweak only needs to happen in one place.
static const char *const ORB_BODY_NAMES[] = {
    "Kerbol",    // 0
    "Moho",      // 1
    "Eve",       // 2
    "Gilly",     // 3
    "Kerbin",    // 4
    "Mun",       // 5
    "Minmus",    // 6
    "Duna",      // 7
    "Ike",       // 8
    "Dres",      // 9
    "Jool",      // 10
    "Laythe",    // 11
    "Vall",      // 12
    "Tylo",      // 13
    "Bop",       // 14
    "Pol",       // 15
    "Eeloo",     // 16
};
static const uint8_t ORB_BODY_COUNT = sizeof(ORB_BODY_NAMES) / sizeof(ORB_BODY_NAMES[0]);

// ── Tuning constants ──────────────────────────────────────────────────────────────────
// Scene-signature quantization bin sizes (produce hysteresis).
static const float SIG_ARGPE_DEG  = 1.0f;     // 1° bins
static const float SIG_ECC        = 0.01f;    // 0.01 bins
static const float SIG_INCL_DEG   = 0.5f;     // 0.5° bins
static const float SIG_APS_FRAC   = 0.01f;    // 1% of SMA bins

// rev-2: the minimum-interval (2 Hz) scene-repaint throttle was removed. The
// scene now repaints as soon as the quantized signature above changes; the bins
// still provide dead-band hysteresis so float jitter alone won't trigger it.

// Vessel-dot pixel movement threshold before redraw.
static const int VESSEL_PX_THRESH = 2;

// Debug timing output — one line per scene repaint, one line per N vessel updates.
static const uint32_t DBG_VESSEL_EVERY = 20;  // log one vessel timing per 20 updates

// ── Scene signature ───────────────────────────────────────────────────────────────────
// All fields that can affect what gets drawn in a given panel.
// Quantized where continuous so signature equality = "nothing visually different".
struct OrbSceneSig {
    uint8_t  bodyIdx;
    bool     isEscape;
    bool     useSoiView;
    uint16_t orbitCol;
    int16_t  argPe_q;     // argOfPe / SIG_ARGPE_DEG
    int16_t  ecc_q;       // ecc     / SIG_ECC
    int16_t  incl_q;      // incl    / SIG_INCL_DEG
    int16_t  rPe_q;       // (rPe / sma) / SIG_APS_FRAC, clamped
    int16_t  rAp_q;       // (rAp / sma) / SIG_APS_FRAC, clamped  (-1 for escape)
    // Planned orbit: mode (0 = none), burn point, and the planned shape relative to the
    // current one -- the view's scale follows the size ratio, so that is quantized too.
    uint8_t  plan_m;
    int16_t  burn_q;      // burn true anomaly, SIG_ARGPE_DEG bins (-1: unknown)
    int16_t  pEcc_q, pArg_q, pRatio_q, pInc_q;
    uint16_t pCol;

    bool operator==(const OrbSceneSig &o) const {
        return bodyIdx == o.bodyIdx && isEscape == o.isEscape
            && useSoiView == o.useSoiView && orbitCol == o.orbitCol
            && argPe_q == o.argPe_q && ecc_q == o.ecc_q
            && incl_q == o.incl_q && rPe_q == o.rPe_q && rAp_q == o.rAp_q
            && plan_m == o.plan_m && burn_q == o.burn_q && pEcc_q == o.pEcc_q
            && pArg_q == o.pArg_q && pRatio_q == o.pRatio_q && pInc_q == o.pInc_q
            && pCol == o.pCol;
    }
    bool operator!=(const OrbSceneSig &o) const { return !(*this == o); }
};

// Full numeric scene state — everything the draw functions need.
// Recomputed each frame from AppState. Stored on a scene repaint so vessel
// updates can reference the same geometry that the scene was drawn with.
struct OrbScene {
    // Derived shape
    float    ecc;
    float    argOfPe_rad;
    float    sma_m;
    float    rPe_m;
    float    bodyR_m;
    float    atmoH_m;
    float    r_pe_px;       // Pe radius in pixels (escape only; ORB_MAX_R for ellipse)
    uint16_t body_px;
    uint16_t atmo_px;
    int16_t  focusX, focusY;
    bool     isEscape;
    bool     useSoiView;
    float    soi_m;
    uint16_t bodyCol;
    uint16_t atmoCol;
    uint16_t orbitCol;
    uint8_t  bodyIdx;
    // INCL geometry
    float    incl_deg;
    int16_t  bodyCY;        // INCL body centre y (matched to planar focusY)
    float    dx, dy;        // INCL orbit line half-extents
    // Ellipse scale and centre. ORB_MAX_R at (ORB_PCX, ORB_CY) unless a planned orbit
    // shares the view, when both are fitted to the panel together (_orbFitPlan).
    float    a_px;
    int16_t  cx, cy;
    // Planned orbit -- the orbital autopilot's armed plan (unit 2 only; see _orbComputePlan)
    bool     hasPlan;       // a plan is armed and drawable on this orbit
    uint8_t  planMode;      // obMode: 1 NODE, 2 Ap, 3 Pe, 4 INC
    bool     planKsp;       // NODE from KSP's own manoeuvre node, no autopilot armed
    bool     burnValid;     // the burn point is known (always but a NODE with no time)
    float    burnNu_rad;    // true anomaly of the burn on the current orbit
    float    burnR_m;       // radius of the burn point
    bool     burnAtAN;      // INC plan: burning at the ascending node (else descending)
    bool     planShape;     // Ap / Pe plan: the post-burn ellipse is drawn
    float    planEcc, planArgPe_rad, planSma_m, planRpe_m, planRap_m;
    float    planA_px, planCx, planCy;
    float    planOtherR_m;  // the apsis the burn moves (opposite the burn point)
    uint16_t planCol;       // sky; yellow when the planned Pe is below the orbit-safe height
    bool     planIncl;      // INC plan: the planned plane is drawn edge-on
    float    planIncl_deg;
    float    pdx, pdy;      // INCL planned line half-extents
};

// ── Forward declarations ──────────────────────────────────────────────────────────────
// Arduino IDE's auto-prototype generator (ctags) runs BEFORE the types above are
// visible, so any function that takes OrbScene / OrbSceneSig by reference will
// have a broken auto-generated prototype. Providing explicit prototypes here
// suppresses the auto-generation. Do not remove.
static void        _orbComputeScene(OrbScene &sc);
static OrbSceneSig _orbSceneSig(const OrbScene &sc);
static void        _orbDrawSOIView(KCM_TFT &tft, const OrbScene &sc);
static void        _orbDrawMarkers(KCM_TFT &tft, const OrbScene &sc);
static void        _orbDrawMarkerDotsOnly(KCM_TFT &tft, const OrbScene &sc);
static void        _orbDrawIncl(KCM_TFT &tft, const OrbScene &sc);
static bool        _orbVesselPxPlan(const OrbScene &sc, float nu_rad,
                                    int16_t &out_x, int16_t &out_y);
static void        _orbPatchArcPlan(KCM_TFT &tft, const OrbScene &sc, float nu_rad);
static void        _orbRepaintPlan(KCM_TFT &tft, const OrbScene &sc);
static void        _orbRepaintIncl(KCM_TFT &tft, const OrbScene &sc);
static void        _orbComputePlan(OrbScene &sc, float nu_rad);
static void        _orbFitPlan(OrbScene &sc);
static void        _orbDrawPlanMarks(KCM_TFT &tft, const OrbScene &sc);
static void        _orbDrawPlanIncl(KCM_TFT &tft, const OrbScene &sc);
static void        _orbPatchPlanArc(KCM_TFT &tft, const OrbScene &sc, int16_t x, int16_t y);
static void        _orbDrawPlanLine(KCM_TFT &tft, const OrbScene &sc, bool force);
static void        _orbDrawEllipse(KCM_TFT &tft, const OrbScene &sc, uint16_t col);
static void        _orbPlanInclDashes(KCM_TFT &tft, const OrbScene &sc, float lo, float hi);

// ── Geometry helpers ──────────────────────────────────────────────────────────────────
static void _orbEllipseShape(float PeA_m, float ApA_m, float bodyR_m,
                              float &sma_m, float &ecc) {
    float rPe = fmaxf(PeA_m + bodyR_m, 1.0f);
    float rAp = fmaxf(ApA_m + bodyR_m, rPe);
    sma_m = (rPe + rAp) * 0.5f;
    ecc   = (rAp - rPe) / (rAp + rPe);
}

static void _orbEscapeShape(float PeA_m, float ecc, float bodyR_m,
                             float &sma_m) {
    float rPe = fmaxf(PeA_m + bodyR_m, 1.0f);
    sma_m = rPe / (ecc - 1.0f);
}

// Body lookup by SOI name. Returns index into ORB_BODY_NAMES or 4 (Kerbin) fallback.
static uint8_t _orbBodyIdx() {
    const char *soi = state.gameSOI.c_str();
    for (uint8_t i = 0; i < ORB_BODY_COUNT; i++) {
        if (strcmp(ORB_BODY_NAMES[i], soi) == 0) return i;
    }
    return 4;
}

// Compute the complete scene state from AppState. Returns by out-parameter so
// drawScreen_ORB can compute once and pass to all draw functions.
static void _orbComputeScene(OrbScene &sc) {
    uint8_t     bodyIdx = _orbBodyIdx();
    const char *name    = ORB_BODY_NAMES[bodyIdx];

    sc.bodyIdx  = bodyIdx;
    sc.bodyR_m  = currentBody.radius;
    sc.atmoH_m  = currentBody.hasAtmo ? currentBody.lowSpace : 0.0f;
    // Kerbol, the root body, has an unbounded SOI (DBL_MAX); 0 here means "no limit".
    sc.soi_m    = (currentBody.soiAlt >= 1.0e30) ? 0.0f : (float)currentBody.soiAlt;
    // Body colors come from the shared lookups in AAA_Screens.ino so ORB and
    // LNCH (Circularization) cannot drift apart.
    sc.bodyCol  = kspBodyColor(name);
    sc.atmoCol  = kspAtmoColor(name);

    float ecc   = fmaxf(0.0f, state.eccentricity);
    bool isEsc  = (ecc >= 1.0f) || (state.apoapsis < 0.0f);
    float PeA_m = fmaxf(0.0f, state.periapsis);
    float ApA_m = fmaxf(0.0f, state.apoapsis);

    if (isEsc) {
        ecc = fmaxf(ecc, 1.001f);
        _orbEscapeShape(PeA_m, ecc, sc.bodyR_m, sc.sma_m);
    } else {
        _orbEllipseShape(PeA_m, ApA_m, sc.bodyR_m, sc.sma_m, ecc);
    }

    sc.ecc         = ecc;
    sc.isEscape    = isEsc;
    sc.argOfPe_rad = state.argOfPe * (PI / 180.0f);
    sc.rPe_m       = fmaxf(PeA_m + sc.bodyR_m, 1.0f);
    sc.incl_deg    = state.inclination;

    // Altitude at current true anomaly — for useSoiView gate.
    float nu_rad = state.trueAnomaly * (PI / 180.0f);
    while (nu_rad >  PI) nu_rad -= 2.0f * PI;
    while (nu_rad < -PI) nu_rad += 2.0f * PI;
    float altSL_m = -1.0f;
    if (isEsc) {
        float asymAng = acosf(-1.0f / ecc);
        if (fabsf(nu_rad) < asymAng - 0.05f) {
            float l_m = sc.rPe_m * (ecc + 1.0f);
            altSL_m   = l_m / (1.0f + ecc * cosf(nu_rad)) - sc.bodyR_m;
        }
    } else {
        float l_m = sc.sma_m * (1.0f - ecc*ecc);
        altSL_m   = l_m / (1.0f + ecc * cosf(nu_rad)) - sc.bodyR_m;
    }

    sc.useSoiView = isEsc && sc.soi_m > 0.0f
                          && altSL_m >= 0.0f && altSL_m > 2.0f * sc.bodyR_m;

    // Planned orbit, then the scale that fits it alongside the current one. Without a
    // plan the view is exactly what it always was: a_px = ORB_MAX_R at (ORB_PCX, ORB_CY).
    sc.a_px = (float)ORB_MAX_R; sc.cx = ORB_PCX; sc.cy = ORB_CY;
    _orbComputePlan(sc, nu_rad);
    if (sc.planShape) _orbFitPlan(sc);

    const float PRE_SCALE_PX = 190.0f;
    sc.r_pe_px = isEsc
                 ? (sc.rPe_m / (3.0f * sc.bodyR_m)) * PRE_SCALE_PX
                 : sc.a_px;

    float bodyCapPx = (sc.bodyR_m / sc.rPe_m) * sc.r_pe_px;
    float body_px_f, atmo_px_f;
    if (isEsc) {
        body_px_f = fmaxf(4.0f, bodyCapPx);
        atmo_px_f = (sc.atmoH_m > 0.0f)
                    ? fmaxf(body_px_f + 4.0f,
                            body_px_f * (sc.bodyR_m + sc.atmoH_m) / sc.bodyR_m)
                    : 0.0f;
    } else {
        float bodyCapPxEll = (sc.bodyR_m / sc.rPe_m) * sc.a_px;
        body_px_f = fmaxf(4.0f,
                          fminf((sc.bodyR_m / sc.sma_m) * sc.a_px, bodyCapPxEll));
        atmo_px_f = (sc.atmoH_m > 0.0f)
                    ? fminf((sc.bodyR_m + sc.atmoH_m) / sc.sma_m * sc.a_px,
                            bodyCapPxEll * (sc.bodyR_m + sc.atmoH_m) / sc.bodyR_m)
                    : 0.0f;
    }
    sc.body_px = (uint16_t)body_px_f;
    sc.atmo_px = (uint16_t)atmo_px_f;

    if (isEsc) {
        sc.focusX = ORB_PCX;
        sc.focusY = ORB_CY;
    } else {
        float f_px = sc.a_px * ecc;
        sc.focusX = sc.cx + (int16_t)(f_px * cosf(sc.argOfPe_rad));
        sc.focusY = sc.cy - (int16_t)(f_px * sinf(sc.argOfPe_rad));
    }
    if (sc.planShape) {
        // The planned ellipse shares the focus; its centre sits a*e back from it, away
        // from its own periapsis.
        sc.planA_px = sc.planSma_m * (sc.a_px / sc.sma_m);
        float pf = sc.planA_px * sc.planEcc;
        sc.planCx = (float)sc.focusX - pf * cosf(sc.planArgPe_rad);
        sc.planCy = (float)sc.focusY + pf * sinf(sc.planArgPe_rad);
    }

    // Orbit colour: yellow when either apsis is below the orbit-safe altitude -- the
    // atmosphere top where there is one, the highest terrain where there is not (the
    // mission ladder's boundary between an orbit and a trajectory, AAA_Globals.ino rule
    // 7). Tested on the RAW apsides: PeA_m / ApA_m are clamped to >= 0 for the geometry,
    // so the old "below sea level" test never fired and an impact trajectory on the Mun
    // drew as a green orbit.
    const float safeH = (sc.atmoH_m > 0.0f) ? sc.atmoH_m : currentBody.minSafe;
    bool peLow = !isEsc && state.periapsis < safeH;
    bool apLow = !isEsc && state.apoapsis  < safeH;
    if      (isEsc)          sc.orbitCol = TFT_ORANGE;
    else if (peLow || apLow) sc.orbitCol = TFT_YELLOW;
    else                     sc.orbitCol = TFT_DARK_GREEN;

    // INCL geometry
    sc.bodyCY = (int16_t)constrain((int)sc.focusY,
                                   (int)(INCL_CLIP_Y0 + INC_L + 2),
                                   (int)(INCL_CLIP_Y1 - INC_L - 2));
    float i_rad = sc.incl_deg * (PI / 180.0f);
    sc.dx = INC_L * cosf(i_rad);
    sc.dy = INC_L * sinf(i_rad);
    if (sc.planIncl) {
        float p_rad = sc.planIncl_deg * (PI / 180.0f);
        sc.pdx = INC_L * cosf(p_rad);
        sc.pdy = INC_L * sinf(p_rad);
    }
}

// ── Planned orbit ─────────────────────────────────────────────────────────────────────
// The orbital autopilot's armed plan (Mission_Autopilot.md §5), drawn over the orbit it
// will change: the post-burn orbit dashed in sky blue, a sky ring on the burn point, and a
// hollow ring where the moved apsis will be. The display reconstructs the plan from the
// 0xA8 frame's targets the same way the master's planner builds it (burn_autopilot.cpp):
//   Ap   burn at Pe; Pe stays, Ap goes to the target.
//   Pe   burn at Ap; Ap stays, Pe goes to the target.
//   INC  burn at the nearer node (in time); the shape stays, the plane tilts to the
//        target -- drawn edge-on on the INCL panel.
//   NODE KSP's own manoeuvre node. Simpit carries its time and size but not its
//        direction, so only the node point is marked.
// Only unit 2 receives 0xA8; unit 1's orbital flags come from the summary frame and its
// targets are never filled, so the plan is mission-unit only.
static float _orbWrap2Pi(float a) {
    while (a <  0.0f)        a += 2.0f * PI;
    while (a >= 2.0f * PI)   a -= 2.0f * PI;
    return a;
}

// Mean anomaly of true anomaly nu on an ellipse of eccentricity e.
static float _orbMeanAnom(float nu, float e) {
    float E = 2.0f * atan2f(sqrtf(1.0f - e) * sinf(nu * 0.5f), sqrtf(1.0f + e) * cosf(nu * 0.5f));
    return E - e * sinf(E);
}

// Time to fly forward from nu0 to nu1 on an orbit of the given period.
static float _orbTimeBetween(float nu0, float nu1, float e, float period) {
    float dM = _orbWrap2Pi(_orbMeanAnom(nu1, e) - _orbMeanAnom(nu0, e));
    return dM / (2.0f * PI) * period;
}

// True anomaly dt seconds after nu0 (Kepler's equation by Newton).
static float _orbNuAfter(float nu0, float e, float period, float dt) {
    float M = _orbWrap2Pi(_orbMeanAnom(nu0, e) + 2.0f * PI * dt / period);
    float E = (e > 0.8f) ? PI : M;
    for (uint8_t i = 0; i < 12; i++)
        E -= (E - e * sinf(E) - M) / (1.0f - e * cosf(E));
    return 2.0f * atan2f(sqrtf(1.0f + e) * sinf(E * 0.5f), sqrtf(1.0f - e) * cosf(E * 0.5f));
}

// The burn at Pe: an Ap plan, or CIRC at Pe (1.30.0)
static bool _orbPlanAtPe(uint8_t mode) { return mode == 2 || (mode == 5 && state.obSub == 2); }

static void _orbComputePlan(OrbScene &sc, float nu_rad) {
    sc.hasPlan = sc.burnValid = sc.planShape = sc.planIncl = sc.planKsp = false;
    sc.planMode = 0;
    if (sc.isEscape || sc.useSoiView) return;
    bool apPlan = false;
#if INFO_DISP_IS_MISSION_UNIT
    apPlan = (state.obFlags & 0x01)                      // armed (PLANNED .. BURN)
          && state.obMode >= 1 && state.obMode <= 6         // 1.30.0: CIRC (5), MATCH (6)
          && state.obDvTotal > 0.0f;                     // the master sends no plan as 0
#endif
    if (!apPlan) {
        // Flying by hand, a KSP manoeuvre node is still marked: Simpit sends its time and
        // Δv to both units, so the panel draws it whenever there is one (the owner's rule
        // for the phase-screen graphics). Only its point -- Simpit has no direction.
        if (state.mnvrDeltaV > 0.01f && state.mnvrTime > 0.0f && state.orbitalPeriod > 0.0f) {
            sc.hasPlan    = true;
            sc.planMode   = 1;
            sc.planKsp    = true;
            sc.burnNu_rad = _orbNuAfter(nu_rad, sc.ecc, state.orbitalPeriod, state.mnvrTime);
            sc.burnValid  = true;
            sc.burnR_m    = sc.sma_m * (1.0f - sc.ecc * sc.ecc) / (1.0f + sc.ecc * cosf(sc.burnNu_rad));
        }
        return;
    }
    sc.hasPlan  = true;
    sc.planMode = state.obMode;

    const float e   = sc.ecc;
    const float rPe = sc.rPe_m;
    const float rAp = 2.0f * sc.sma_m - rPe;
    const float l_m = sc.sma_m * (1.0f - e * e);

    switch (sc.planMode) {
        case 1:   // NODE: where the vessel will be at the node time
            if (state.orbitalPeriod > 0.0f && state.mnvrTime > 0.0f) {
                sc.burnNu_rad = _orbNuAfter(nu_rad, e, state.orbitalPeriod, state.mnvrTime);
                sc.burnValid  = true;
            }
            break;
        case 2: sc.burnNu_rad = 0.0f; sc.burnValid = true; break;   // at Pe
        case 5: sc.burnNu_rad = state.obSub == 2 ? 0.0f : PI; sc.burnValid = true; break;   // CIRC at Pe or Ap
        case 6: break;   // MATCH: the shape stays; the node is the target's, which this unit has not
        case 3: sc.burnNu_rad = PI;   sc.burnValid = true; break;   // at Ap
        case 4: {
            // The nearer node in time, as the master picks it. AN is where the orbit
            // crosses the equator northbound: true anomaly -argPe (planar angle 0).
            float nuAN = -sc.argOfPe_rad, nuDN = PI - sc.argOfPe_rad;
            bool atAN = true;
            if (state.orbitalPeriod > 0.0f)
                atAN = _orbTimeBetween(nu_rad, nuAN, e, state.orbitalPeriod)
                    <= _orbTimeBetween(nu_rad, nuDN, e, state.orbitalPeriod);
            sc.burnNu_rad = atAN ? nuAN : nuDN;
            sc.burnAtAN   = atAN;
            sc.burnValid  = true;
            sc.planIncl     = true;
            sc.planIncl_deg = state.obTargetInc;
            break;
        }
    }
    if (sc.burnValid) sc.burnR_m = l_m / (1.0f + e * cosf(sc.burnNu_rad));

    if (sc.planMode == 2 || sc.planMode == 3 || sc.planMode == 5) {
        bool  atPe = _orbPlanAtPe(sc.planMode);
        float rB = atPe ? rPe : rAp;
        float rO = sc.planMode == 5 ? rB : sc.bodyR_m + (atPe ? state.obTargetAp : state.obTargetPe);   // CIRC: the circle
        if (rO > 1.0f) {
            float phiB = sc.argOfPe_rad + (atPe ? 0.0f : PI);
            sc.planShape     = true;
            sc.planOtherR_m  = rO;
            sc.planRpe_m     = fminf(rB, rO);
            sc.planRap_m     = fmaxf(rB, rO);
            sc.planSma_m     = 0.5f * (rB + rO);
            sc.planEcc       = (sc.planRap_m - sc.planRpe_m) / (sc.planRap_m + sc.planRpe_m);
            // The burn point stays an apsis; which one depends on the target's side of it.
            sc.planArgPe_rad = (rB <= rO) ? phiB : phiB + PI;
            // The current orbit's own rule (_orbComputeScene): an apsis under the
            // atmosphere top, or the highest terrain where there is none, is a trajectory
            // and reads yellow. It also keeps a plan into the air visible against the
            // light atmosphere disc, which sky blue would vanish into.
            const float safeH = (sc.atmoH_m > 0.0f) ? sc.atmoH_m : currentBody.minSafe;
            sc.planCol = (sc.planRpe_m - sc.bodyR_m < safeH) ? TFT_YELLOW : TFT_SKY;
        }
    }
}

// Fit the current and planned orbits (and the body) into the panel together. Works in
// metres about the focus with y up; the bounding box of a rotated ellipse is analytic.
static const float ORB_FIT_HW = 205.0f;   // half-extents the fitted pair may use (px)
static const float ORB_FIT_HH = 170.0f;
static void _orbFitPlan(OrbScene &sc) {
    float rr = sc.bodyR_m + sc.atmoH_m;
    float x0 = -rr, x1 = rr, y0 = -rr, y1 = rr;
    auto grow = [&](float a, float e, float th) {
        float b = a * sqrtf(fmaxf(0.0f, 1.0f - e * e));
        float c = cosf(th), s = sinf(th);
        float ccx = -a * e * c, ccy = -a * e * s;          // centre, from the focus
        float hx = sqrtf(a * a * c * c + b * b * s * s);
        float hy = sqrtf(a * a * s * s + b * b * c * c);
        x0 = fminf(x0, ccx - hx); x1 = fmaxf(x1, ccx + hx);
        y0 = fminf(y0, ccy - hy); y1 = fmaxf(y1, ccy + hy);
    };
    grow(sc.sma_m,     sc.ecc,     sc.argOfPe_rad);
    grow(sc.planSma_m, sc.planEcc, sc.planArgPe_rad);
    float k = fminf(ORB_FIT_HW / fmaxf(0.5f * (x1 - x0), 1.0f),
                    ORB_FIT_HH / fmaxf(0.5f * (y1 - y0), 1.0f));
    // Never larger than the unplanned view draws the bigger orbit.
    k = fminf(k, (float)ORB_MAX_R / fmaxf(sc.sma_m, sc.planSma_m));
    float fx = (float)ORB_PCX - 0.5f * (x0 + x1) * k;      // focus on screen
    float fy = (float)ORB_CY  + 0.5f * (y0 + y1) * k;
    sc.a_px = sc.sma_m * k;
    float f_px = sc.a_px * sc.ecc;
    sc.cx = (int16_t)lroundf(fx - f_px * cosf(sc.argOfPe_rad));
    sc.cy = (int16_t)lroundf(fy + f_px * sinf(sc.argOfPe_rad));
}

// Build the quantized signature for change-detection.
static OrbSceneSig _orbSceneSig(const OrbScene &sc) {
    OrbSceneSig sig;
    sig.bodyIdx    = sc.bodyIdx;
    sig.isEscape   = sc.isEscape;
    sig.useSoiView = sc.useSoiView;
    sig.orbitCol   = sc.orbitCol;

    // argOfPe: wrap to [0, 360) then quantize
    float argDeg = state.argOfPe;
    while (argDeg <   0.0f) argDeg += 360.0f;
    while (argDeg >= 360.0f) argDeg -= 360.0f;
    sig.argPe_q = (int16_t)(argDeg / SIG_ARGPE_DEG);

    sig.ecc_q  = (int16_t)(sc.ecc      / SIG_ECC);
    sig.incl_q = (int16_t)(sc.incl_deg / SIG_INCL_DEG);

    // Apsides as fraction of SMA — handles huge SOI range (Moho → Jool) uniformly.
    // Quantize the fraction, not the absolute distance.
    if (sc.sma_m > 1.0f) {
        sig.rPe_q = (int16_t)((sc.rPe_m / sc.sma_m) / SIG_APS_FRAC);
        if (sc.isEscape) {
            sig.rAp_q = -1;
        } else {
            float rAp_m = 2.0f * sc.sma_m - sc.rPe_m;
            sig.rAp_q = (int16_t)((rAp_m / sc.sma_m) / SIG_APS_FRAC);
        }
    } else {
        sig.rPe_q = 0; sig.rAp_q = 0;
    }

    sig.plan_m = sc.hasPlan ? sc.planMode : 0;
    sig.burn_q = sig.pEcc_q = sig.pArg_q = sig.pRatio_q = sig.pInc_q = 0;
    sig.pCol   = sc.planShape ? sc.planCol : 0;
    if (sc.hasPlan) {
        sig.burn_q = sc.burnValid ? (int16_t)(_orbWrap2Pi(sc.burnNu_rad) * (180.0f / PI) / SIG_ARGPE_DEG) : -1;
        if (sc.planShape) {
            sig.pEcc_q   = (int16_t)(sc.planEcc / SIG_ECC);
            sig.pArg_q   = (int16_t)(_orbWrap2Pi(sc.planArgPe_rad) * (180.0f / PI) / SIG_ARGPE_DEG);
            sig.pRatio_q = (int16_t)constrain(sc.planSma_m / fmaxf(sc.sma_m, 1.0f) / SIG_APS_FRAC, 0.0f, 30000.0f);
        }
        if (sc.planIncl) sig.pInc_q = (int16_t)(sc.planIncl_deg / SIG_INCL_DEG);
    }
    return sig;
}

// ── PLAN panel draw — ellipse or hyperbola, focus-centred ─────────────────────────────
static void _orbDrawHyperbola(KCM_TFT &tft,
                               int16_t focusX, int16_t focusY,
                               float ecc, float argOfPe_rad,
                               float r_pe_px, uint16_t col) {
    float l       = r_pe_px * (ecc + 1.0f);
    float asymAng = acosf(-1.0f / ecc);
    float cosA    = cosf(argOfPe_rad), sinA = sinf(argOfPe_rad);

    // Sweep outward until arc endpoints exit panel bounds.
    float thetaMax = asymAng - 0.01f;
    for (uint16_t i = 1; i < 10000; i++) {
        float t = (float)i / 10000.0f * asymAng;
        float r = l / (1.0f + ecc * cosf(t));
        if (r <= 0.0f) break;
        bool hit = false;
        for (int8_t sign = -1; sign <= 1; sign += 2) {
            float phi = sign * t + argOfPe_rad;
            float sx  = focusX + r * cosf(phi);
            float sy  = focusY - r * sinf(phi);
            if (sx < PLAN_X0 || sx > PLAN_X1 || sy < PLAN_CLIP_Y0 || sy > PLAN_CLIP_Y1)
                { hit = true; break; }
        }
        if (hit) { thetaMax = (float)(i - 1) / 10000.0f * asymAng; break; }
    }
    if (thetaMax < 0.05f) thetaMax = 0.05f;

    const uint8_t STEPS = 120;
    float prevSX = 0, prevSY = 0;
    bool started = false;
    for (uint8_t i = 0; i <= STEPS; i++) {
        float theta = -thetaMax + (float)i / STEPS * 2.0f * thetaMax;
        float r = l / (1.0f + ecc * cosf(theta));
        if (r <= 0.0f || r > 500.0f) { started = false; continue; }
        float px = r * cosf(theta);
        float py = r * sinf(theta);
        float rx = px * cosA - py * sinA;
        float ry = px * sinA + py * cosA;
        float sx = focusX + rx;
        float sy = focusY - ry;
        if (started)
            tft.drawLine((int16_t)prevSX, (int16_t)prevSY,
                         (int16_t)sx,     (int16_t)sy, col);
        prevSX = sx; prevSY = sy;
        started = true;
    }

    // Asymptotes clipped to panel bounds
    for (uint8_t side = 0; side < 2; side++) {
        float aAng = (side == 0) ? asymAng : -asymAng;
        float dx0 = cosf(aAng);
        float dy0 = sinf(aAng);
        float dx  = dx0 * cosA - dy0 * sinA;
        float dys = -(dx0 * sinA + dy0 * cosA);
        float t_max = 300.0f;
        if (fabsf(dx)  > 1e-4f) t_max = fminf(t_max, dx  > 0 ? (PLAN_X1-focusX)/dx  : (PLAN_X0-focusX)/dx);
        if (fabsf(dys) > 1e-4f) t_max = fminf(t_max, dys > 0 ? (PLAN_Y1-focusY)/dys : (PLAN_Y0-focusY)/dys);
        t_max = fmaxf(0.0f, t_max);
        for (uint8_t seg = 0; seg < 6; seg++) {
            float t0 = (float)seg / 6.0f * t_max;
            float t1 = fminf((float)(seg + 0.4f) / 6.0f * t_max, t_max);
            tft.drawLine(
                (int16_t)(focusX + t0*dx), (int16_t)(focusY + t0*dys),
                (int16_t)(focusX + t1*dx), (int16_t)(focusY + t1*dys),
                TFT_DARK_GREY);
        }
    }
}

// Draw ellipse segments i0..i1-1 of a STEPS-step trace centred at (cx, cy), semi-major
// axis a_px, rotated by argOfPe. Indices wrap, so a patch can straddle t = 0. dashed
// draws two segments in four -- the planned orbit; the patch path calls this with the
// same grid so its dashes land on the same pixels as the repaint's.
// 120 steps = ~8 px chords at 150 px radius. Visually smooth without being
// wasteful. 90 steps showed visible waviness on the curvy side; 180 was
// smooth but added ~15 ms per repaint.
static const uint16_t ORB_ELL_STEPS = 120;
static void _orbEllipseSegs(KCM_TFT &tft, float ecc, float argOfPe_rad, float a_px,
                            float cx, float cy, int16_t i0, int16_t i1, uint16_t col,
                            bool dashed) {
    float b_px = a_px * sqrtf(fmaxf(0.0f, 1.0f - ecc*ecc));
    float cosA = cosf(argOfPe_rad), sinA = sinf(argOfPe_rad);
    auto pt = [&](int16_t i, float &sx, float &sy) {
        while (i < 0) i += ORB_ELL_STEPS;
        while (i >= (int16_t)ORB_ELL_STEPS) i -= ORB_ELL_STEPS;
        float t  = (float)i / ORB_ELL_STEPS * 2.0f * PI;
        float px = a_px * cosf(t);
        float py = b_px * sinf(t);
        sx = cx + (px * cosA - py * sinA);
        sy = cy - (px * sinA + py * cosA);
    };
    float ax, ay, bx, by;
    pt(i0, ax, ay);
    for (int16_t i = i0; i < i1; i++) {
        pt(i + 1, bx, by);
        int16_t w = i; while (w < 0) w += ORB_ELL_STEPS;
        if (!dashed || (w % 4) < 2)
            tft.drawLine((int16_t)ax, (int16_t)ay, (int16_t)bx, (int16_t)by, col);
        ax = bx; ay = by;
    }
}

static void _orbDrawEllipse(KCM_TFT &tft, const OrbScene &sc, uint16_t col) {
    _orbEllipseSegs(tft, sc.ecc, sc.argOfPe_rad, sc.a_px, (float)sc.cx, (float)sc.cy,
                    0, ORB_ELL_STEPS, col, false);
}

// Draw SOI view — body at panel centre, SOI ring dashed, orbit arc, Pe marker.
// No vessel dot here — Layer 3 handles that uniformly.
static void _orbDrawSOIView(KCM_TFT &tft, const OrbScene &sc) {
    const float SOI_PX = 172.0f;
    const int16_t FX = ORB_PCX, FY = ORB_CY;

    float scale   = SOI_PX / sc.soi_m;
    float body_px = sc.bodyR_m * scale;
    float atmo_px = (sc.atmoH_m > 0.0f)
                    ? fmaxf(body_px + 2.0f, (sc.bodyR_m + sc.atmoH_m) * scale)
                    : 0.0f;
    float r_pe_px = sc.rPe_m * scale;

    // SOI boundary — dashed circle
    for (uint16_t deg = 0; deg < 360; deg += 8)
        tft.drawLine(
            FX + (int16_t)(SOI_PX * cosf(deg * PI/180.0f)),
            FY - (int16_t)(SOI_PX * sinf(deg * PI/180.0f)),
            FX + (int16_t)(SOI_PX * cosf((deg+4) * PI/180.0f)),
            FY - (int16_t)(SOI_PX * sinf((deg+4) * PI/180.0f)),
            TFT_GREY);

    // Atmosphere disc
    if (atmo_px > body_px && sc.atmoCol != 0)
        tft.fillCircle(FX, FY, (uint16_t)atmo_px, sc.atmoCol);

    // Orbit arc at SOI scale
    _orbDrawHyperbola(tft, FX, FY, sc.ecc, sc.argOfPe_rad, r_pe_px, TFT_ORANGE);

    // Body disc
    tft.fillCircle(FX, FY, (uint16_t)fmaxf(3.0f, body_px), sc.bodyCol);

    // Pe marker at SOI-scaled position
    float cosA = cosf(sc.argOfPe_rad), sinA = sinf(sc.argOfPe_rad);
    int16_t pe_x = FX + (int16_t)(r_pe_px * cosA);
    int16_t pe_y = FY - (int16_t)(r_pe_px * sinA);
    if (pe_x >= PLAN_X0 && pe_x <= PLAN_X1 && pe_y >= PLAN_CLIP_Y0 && pe_y <= PLAN_CLIP_Y1) {
        tft.fillCircle(pe_x, pe_y, 3, TFT_MAGENTA);
        int16_t lx = (int16_t)constrain((int)(pe_x + 20.0f * cosA),
                                        (int)PLAN_X0, (int)(PLAN_X1 - 8));
        int16_t ly = (int16_t)constrain((int)(pe_y - 20.0f * sinA),
                                        (int)PLAN_CLIP_Y0, (int)(PLAN_CLIP_Y1 - 4));
        tft.setFont(Roboto_Black_16);
        tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
        tft.setCursor(lx - 10, ly - 9); tft.print("Pe");
    }
}

// Draw Pe / Ap / AN / DN markers on the planar orbit.
// No cached pixel positions stored — scene repaint always covers the full panel.
// Marker DOT bounds use PLAN_Y0/Y1 (panel interior, 92..441). Marker LABEL
// bounds use PLAN_CLIP_Y0/Y1 (slightly inset, 94..439) so label text doesn't
// print too close to panel edges. Dots can be at the very top of the panel
// (e.g. Pe at argOfPe=90° lives at y=83 which is above PLAN_CLIP_Y0=94 but
// within the panel drawing area because PLAN extends up into the header strip
// y=62..92 for graphic content — only chrome text is excluded there).
static void _orbDrawMarkers(KCM_TFT &tft, const OrbScene &sc) {
    const int8_t  DOT_R   = 4;
    // Dot visibility bounds — loose (panel interior plus header strip for top).
    const int16_t DOT_Y_MIN = HDR_Y0;       // 62 — dots can be at very top
    const int16_t DOT_Y_MAX = PLAN_Y1 - 2;  // 439
    // Label placement bounds. LY_MIN reaches up into the (empty, PLAN-side)
    // header strip so a Pe/Ap dot near the panel top still gets its label placed
    // outboard (above the dot) rather than clamped down on top of it.
    const int16_t LX_MIN = PLAN_X0,  LX_MAX = PLAN_X1 - 8;
    // With a plan the strip carries the PLAN line, so labels stay below it.
    // (The text is set 9 px above ly, hence the +11.)
    const int16_t LY_MIN = sc.hasPlan ? HDR_Y1 + 11 : HDR_Y0 + 2,  LY_MAX = PLAN_CLIP_Y1 - 4;
    const float   OFFSET = 24.0f;
    // A plan that moves an apsis outward rings the new position on the same ray as the
    // apsis dot, where its label would sit; the label moves out past the ring.
    float peOff = OFFSET, apOff = OFFSET;
    if (sc.planShape) {
        float k = sc.a_px / sc.sma_m;
        if (_orbPlanAtPe(sc.planMode)) apOff += fmaxf(0.0f, sc.planOtherR_m * k - sc.a_px * (1.0f + sc.ecc));
        else                  peOff += fmaxf(0.0f, sc.planOtherR_m * k - sc.a_px * (1.0f - sc.ecc));
    }

    float cosA = cosf(sc.argOfPe_rad), sinA = sinf(sc.argOfPe_rad);

    // ── AN / DN — only when inclined and not escape ──────────────────────────────────
    if (!sc.isEscape && sc.incl_deg > 0.5f) {
        float f_px_eq = sc.a_px * sc.ecc;
        int16_t fX_eq = sc.cx + (int16_t)(f_px_eq * cosA);
        int16_t fY_eq = sc.cy  - (int16_t)(f_px_eq * sinA);
        float l = sc.a_px * (1.0f - sc.ecc*sc.ecc);

        int16_t pe_sx = sc.cx + (int16_t)(sc.a_px * cosA);
        int16_t pe_sy = sc.cy  - (int16_t)(sc.a_px * sinA);
        int16_t ap_sx = sc.cx - (int16_t)(sc.a_px * cosA);
        int16_t ap_sy = sc.cy  + (int16_t)(sc.a_px * sinA);

        auto nearMarker = [](int16_t ax, int16_t ay, int16_t bx, int16_t by) -> bool {
            int dx = ax-bx, dy = ay-by;
            return (dx*dx + dy*dy) < 144;
        };

        // AN on east side of focus along equatorial line
        float r_an = l / (1.0f + sc.ecc * cosf(sc.argOfPe_rad));
        int16_t an_x = fX_eq + (int16_t)(r_an);
        int16_t an_y = fY_eq;
        if (an_x >= PLAN_X0 && an_x <= PLAN_X1 && an_y >= DOT_Y_MIN && an_y <= DOT_Y_MAX) {
            tft.fillCircle(an_x, an_y, DOT_R, TFT_CYAN);
            if (!nearMarker(an_x, an_y, pe_sx, pe_sy) &&
                !nearMarker(an_x, an_y, ap_sx, ap_sy)) {
                int16_t lx = (int16_t)constrain(an_x + 12, (int)LX_MIN, (int)LX_MAX);
                int16_t ly = (int16_t)constrain(an_y - 16, (int)LY_MIN, (int)LY_MAX);
                tft.setFont(Roboto_Black_16);
                tft.setTextColor(TFT_CYAN, TFT_BLACK);
                tft.setCursor(lx, ly); tft.print("AN");
            }
        }

        // DN on west side of focus
        float denom_dn = 1.0f - sc.ecc * cosf(sc.argOfPe_rad);
        if (denom_dn > 0.01f) {
            float r_dn = l / denom_dn;
            int16_t dn_x = fX_eq - (int16_t)(r_dn);
            int16_t dn_y = fY_eq;
            if (dn_x >= PLAN_X0 && dn_x <= PLAN_X1 && dn_y >= DOT_Y_MIN && dn_y <= DOT_Y_MAX) {
                tft.fillCircle(dn_x, dn_y, DOT_R, TFT_YELLOW);
                if (!nearMarker(dn_x, dn_y, pe_sx, pe_sy) &&
                    !nearMarker(dn_x, dn_y, ap_sx, ap_sy)) {
                    int16_t lx = (int16_t)constrain(dn_x - 32, (int)LX_MIN, (int)LX_MAX);
                    int16_t ly = (int16_t)constrain(dn_y - 16, (int)LY_MIN, (int)LY_MAX);
                    tft.setFont(Roboto_Black_16);
                    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
                    tft.setCursor(lx, ly); tft.print("DN");
                }
            }
        }
    }

    // ── Pe ────────────────────────────────────────────────────────────────────────────
    float pe_r   = sc.isEscape ? sc.r_pe_px : sc.a_px;
    int16_t pe_x = sc.cx + (int16_t)(pe_r * cosA);
    int16_t pe_y = sc.cy  - (int16_t)(pe_r * sinA);

    // Hide Pe only when it's inside the physical body (impact trajectory).
    // Compare in METRES, not pixels — the pixel form confused body and atmo
    // at certain eccentricities because body_px includes a scale term that
    // grows when rPe is near bodyR, making rPe_px ≤ body_px even for Pe
    // above the surface but inside the atmosphere. Using rPe_m > bodyR_m is
    // physically rigorous: Pe is visible iff the periapsis is above the
    // ground. (Atmosphere is just visual context — Pe inside atmo is still
    // a valid orbit.)
    bool  showPe = sc.isEscape || (sc.rPe_m > sc.bodyR_m);

    if (showPe && pe_x >= PLAN_X0 && pe_x <= PLAN_X1 &&
                  pe_y >= DOT_Y_MIN && pe_y <= DOT_Y_MAX) {
        tft.fillCircle(pe_x, pe_y, DOT_R, TFT_MAGENTA);
        int16_t lx = (int16_t)constrain((int)(pe_x + peOff * cosA),
                                        (int)LX_MIN, (int)LX_MAX);
        int16_t ly = (int16_t)constrain((int)(pe_y - peOff * sinA),
                                        (int)LY_MIN, (int)LY_MAX);
        tft.setFont(Roboto_Black_16);
        tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
        tft.setCursor(lx - 10, ly - 9); tft.print("Pe");
    }

    // ── Ap ────────────────────────────────────────────────────────────────────────────
    if (!sc.isEscape) {
        int16_t ap_x = sc.cx - (int16_t)(sc.a_px * cosA);
        int16_t ap_y = sc.cy  + (int16_t)(sc.a_px * sinA);
        if (ap_x >= PLAN_X0 && ap_x <= PLAN_X1 &&
            ap_y >= DOT_Y_MIN && ap_y <= DOT_Y_MAX) {
            tft.fillCircle(ap_x, ap_y, DOT_R, TFT_BLUE);
            int16_t lx = (int16_t)constrain((int)(ap_x - apOff * cosA),
                                            (int)LX_MIN, (int)LX_MAX);
            int16_t ly = (int16_t)constrain((int)(ap_y + apOff * sinA),
                                            (int)LY_MIN, (int)LY_MAX);
            tft.setFont(Roboto_Black_16);
            tft.setTextColor(TFT_BLUE, TFT_BLACK);
            tft.setCursor(lx - 10, ly - 9); tft.print("Ap");
        }
    }
}

// Restore just the 4 marker DOTS (no labels) at their current positions.
// Called after the arc-patch in the vessel-update path. When the vessel passes
// through a marker dot, the patch paints orbit-colour through the dot; this
// helper re-paints the dot on top. Labels are NOT touched because the patch
// can't reach them (labels are 14 px offset from dots, patch extends ~7 px
// from old dot) and we want to avoid the black-background-rectangle of text
// drawing stomping orbit-line pixels.
static void _orbDrawMarkerDotsOnly(KCM_TFT &tft, const OrbScene &sc) {
    const int8_t DOT_R = 4;
    // Match the loose bounds used by _orbDrawMarkers for the dots — the tight
    // PLAN_CLIP_Y0 was for labels, not dots. Using it here suppressed Pe/Ap
    // dots when argOfPe ≈ 90° put them near the panel top edge.
    const int16_t DOT_Y_MIN = HDR_Y0;
    const int16_t DOT_Y_MAX = PLAN_Y1 - 2;
    float cosA = cosf(sc.argOfPe_rad), sinA = sinf(sc.argOfPe_rad);

    // AN / DN dots (when inclined, not escape)
    if (!sc.isEscape && sc.incl_deg > 0.5f) {
        float f_px_eq = sc.a_px * sc.ecc;
        int16_t fX_eq = sc.cx + (int16_t)(f_px_eq * cosA);
        int16_t fY_eq = sc.cy  - (int16_t)(f_px_eq * sinA);
        float l = sc.a_px * (1.0f - sc.ecc*sc.ecc);

        float r_an = l / (1.0f + sc.ecc * cosf(sc.argOfPe_rad));
        int16_t an_x = fX_eq + (int16_t)(r_an);
        int16_t an_y = fY_eq;
        if (an_x >= PLAN_X0 && an_x <= PLAN_X1 &&
            an_y >= DOT_Y_MIN && an_y <= DOT_Y_MAX)
            tft.fillCircle(an_x, an_y, DOT_R, TFT_CYAN);

        float denom_dn = 1.0f - sc.ecc * cosf(sc.argOfPe_rad);
        if (denom_dn > 0.01f) {
            float r_dn = l / denom_dn;
            int16_t dn_x = fX_eq - (int16_t)(r_dn);
            int16_t dn_y = fY_eq;
            if (dn_x >= PLAN_X0 && dn_x <= PLAN_X1 &&
                dn_y >= DOT_Y_MIN && dn_y <= DOT_Y_MAX)
                tft.fillCircle(dn_x, dn_y, DOT_R, TFT_YELLOW);
        }
    }

    // Pe dot. Same visibility rule as _orbDrawMarkers — show iff Pe is above
    // the body surface (rPe_m > bodyR_m) or trajectory is escape.
    float pe_r   = sc.isEscape ? sc.r_pe_px : sc.a_px;
    int16_t pe_x = sc.cx + (int16_t)(pe_r * cosA);
    int16_t pe_y = sc.cy  - (int16_t)(pe_r * sinA);
    bool  showPe = sc.isEscape || (sc.rPe_m > sc.bodyR_m);
    if (showPe && pe_x >= PLAN_X0 && pe_x <= PLAN_X1 &&
                  pe_y >= DOT_Y_MIN && pe_y <= DOT_Y_MAX)
        tft.fillCircle(pe_x, pe_y, DOT_R, TFT_MAGENTA);

    // Ap dot
    if (!sc.isEscape) {
        int16_t ap_x = sc.cx - (int16_t)(sc.a_px * cosA);
        int16_t ap_y = sc.cy  + (int16_t)(sc.a_px * sinA);
        if (ap_x >= PLAN_X0 && ap_x <= PLAN_X1 &&
            ap_y >= DOT_Y_MIN && ap_y <= DOT_Y_MAX)
            tft.fillCircle(ap_x, ap_y, DOT_R, TFT_BLUE);
    }
}

// ── INCL panel draw — tilted orbit line, body, Pe/Ap markers ─────────────────────────
// No vessel dot here — Layer 3 handles that uniformly.
static void _orbDrawIncl(KCM_TFT &tft, const OrbScene &sc) {
    int16_t n_x = (int16_t)(INC_CX + sc.dx), n_y = (int16_t)(sc.bodyCY - sc.dy);
    int16_t s_x = (int16_t)(INC_CX - sc.dx), s_y = (int16_t)(sc.bodyCY + sc.dy);

    // Dashed equatorial line
    for (int16_t x = INCL_X0; x < INCL_X1; x += 10)
        tft.drawLine(x, sc.bodyCY, min((int16_t)(x + 6), INCL_X1), sc.bodyCY, TFT_GREY);

    // Planned plane (INC plan), under the current orbit line.
    _orbDrawPlanIncl(tft, sc);

    // Body disc, then the orbit line over it. Same draw order as the PLAN panel:
    // the orbit line is the readout and the body is context, so the line stays
    // unbroken across the disc instead of being cut into two stubs by it.
    tft.fillCircle(INC_CX, sc.bodyCY, INC_BR, sc.bodyCol);

    // Orbit line (2px thick) — drawn last so it is in front of the body
    tft.drawLine(s_x, s_y,     n_x, n_y,     sc.orbitCol);
    tft.drawLine(s_x, s_y + 1, n_x, n_y + 1, sc.orbitCol);

    // N / S labels
    tft.setFont(Roboto_Black_16);
    tft.setTextColor(TFT_LIGHT_GREY, TFT_BLACK);
    tft.setCursor(INC_CX - 5, sc.bodyCY - INC_BR - 20); tft.print("N");
    tft.setCursor(INC_CX - 5, sc.bodyCY + INC_BR + 3);  tft.print("S");

    // AN label on WEST side of body disc (only when inclined)
    if (sc.incl_deg > 0.5f) {
        tft.setFont(Roboto_Black_16);
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.setCursor(INC_CX - INC_BR - 28, sc.bodyCY - 8); tft.print("AN");
    }

    // Note: numeric inclination value was here; moved to the readout strip
    // (top row, "Inc: NN.N°" at INC_RDY0) so the inclination value updates
    // at the text cadence rather than requiring a scene repaint.

    // Pe on orbit line — suppressed if projects within body disc
    float argPe_rad = sc.argOfPe_rad;
    float t_pe = sinf(argPe_rad);
    int16_t pe_x = (int16_t)(INC_CX + t_pe * sc.dx);
    int16_t pe_y = (int16_t)(sc.bodyCY - t_pe * sc.dy);
    float pe_dist2 = (t_pe * sc.dx) * (t_pe * sc.dx) + (t_pe * sc.dy) * (t_pe * sc.dy);
    if (pe_dist2 > (float)((INC_BR+4)*(INC_BR+4)) &&
        pe_x >= INCL_X0 && pe_x <= INCL_X1 && pe_y >= INCL_CLIP_Y0 && pe_y <= INCL_CLIP_Y1) {
        tft.fillCircle(pe_x, pe_y, 4, TFT_MAGENTA);
        tft.setFont(Roboto_Black_16);
        tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
        int16_t lx = (pe_x >= INC_CX)
            ? (int16_t)constrain(pe_x + 12, INCL_X0+2, INCL_X1-22)
            : (int16_t)constrain(pe_x - 32, INCL_X0+2, INCL_X1-22);
        tft.setCursor(lx, (int16_t)constrain(pe_y - 18, INCL_CLIP_Y0+2, INCL_CLIP_Y1-14));
        tft.print("Pe");
    }

    // Ap on orbit line
    if (!sc.isEscape) {
        float t_ap = -t_pe;
        int16_t ap_x = (int16_t)(INC_CX + t_ap * sc.dx);
        int16_t ap_y = (int16_t)(sc.bodyCY - t_ap * sc.dy);
        float ap_dist2 = (t_ap * sc.dx) * (t_ap * sc.dx) + (t_ap * sc.dy) * (t_ap * sc.dy);
        if (ap_dist2 > (float)((INC_BR+4)*(INC_BR+4)) &&
            ap_x >= INCL_X0 && ap_x <= INCL_X1 && ap_y >= INCL_CLIP_Y0 && ap_y <= INCL_CLIP_Y1) {
            tft.fillCircle(ap_x, ap_y, 4, TFT_BLUE);
            tft.setFont(Roboto_Black_16);
            tft.setTextColor(TFT_BLUE, TFT_BLACK);
            int16_t lx = (ap_x >= INC_CX)
                ? (int16_t)constrain(ap_x + 12, INCL_X0+2, INCL_X1-22)
                : (int16_t)constrain(ap_x - 32, INCL_X0+2, INCL_X1-22);
            tft.setCursor(lx, (int16_t)constrain(ap_y - 18, INCL_CLIP_Y0+2, INCL_CLIP_Y1-14));
            tft.print("Ap");
        }
    }
}

// ── Layer 3 — Vessel dot with arc-patch erase (D1) ────────────────────────────────────
// Computes vessel pixel position on the PLAN panel. Returns false if vessel is
// hidden (inside body, past asymptote, or off panel).
static bool _orbVesselPxPlan(const OrbScene &sc, float nu_rad,
                              int16_t &out_x, int16_t &out_y) {
    float r_px;
    if (sc.isEscape) {
        float asymAng = acosf(-1.0f / sc.ecc);
        if (fabsf(nu_rad) >= asymAng - 0.05f) return false;
        float l = sc.r_pe_px * (sc.ecc + 1.0f);
        r_px = l / (1.0f + sc.ecc * cosf(nu_rad));
    } else {
        float a = sc.a_px;
        r_px = a * (1.0f - sc.ecc*sc.ecc) / (1.0f + sc.ecc * cosf(nu_rad));
    }
    if (r_px <= (float)sc.body_px + 1.0f) return false;

    float phi = nu_rad + sc.argOfPe_rad;
    int16_t sx = sc.focusX + (int16_t)(r_px * cosf(phi));
    int16_t sy = sc.focusY - (int16_t)(r_px * sinf(phi));
    if (sx < PLAN_X0 || sx > PLAN_X1 || sy < PLAN_CLIP_Y0 || sy > PLAN_CLIP_Y1) return false;

    out_x = sx; out_y = sy;
    return true;
}

// Nearest trace-grid index to true anomaly nu: nu -> eccentric anomaly E (the trace's
// parameter), tan(E/2) = sqrt((1-e)/(1+e)) tan(nu/2), then snapped to the step grid.
static int16_t _orbEllipseIdx(float e, float nu_rad) {
    float nu = nu_rad;
    while (nu >  PI) nu -= 2.0f * PI;
    while (nu < -PI) nu += 2.0f * PI;
    float E = (e < 1e-6f) ? nu
            : 2.0f * atan2f(sqrtf(1.0f - e) * sinf(nu * 0.5f), sqrtf(1.0f + e) * cosf(nu * 0.5f));
    float step = 2.0f * PI / ORB_ELL_STEPS;
    return (int16_t)(_orbWrap2Pi(E) / step + 0.5f);
}

// Steps either side of the old dot a patch must cover. Three at the unplanned scale
// (a chord is ~9 px at a_px = 170); more when a planned orbit has shrunk this one, so the
// patch still spans the 12 px erase.
static int16_t _orbPatchHalfSteps(float a_px) {
    float chord = fmaxf(a_px, 1.0f) * 2.0f * PI / ORB_ELL_STEPS;
    return (int16_t)constrain((int)(14.0f / chord) + 1, 3, 40);
}

// Patch the orbit line locally around true anomaly nu_rad.
// Used after erasing the old vessel dot to restore the orbit line underneath.
//
// Critical: the patch MUST retrace the same pixel path as _orbDrawEllipse
// so no orbit-colour stragglers are left behind. `_orbDrawEllipse` uses the
// parametric form `a*cos(t), b*sin(t)` (t = eccentric anomaly) with 120 fixed
// steps around the full 2π range; each drawLine produces a specific pixel
// set that differs slightly from any other parameterization's trace of the
// same geometric ellipse.
//
// So: for the ellipse case, we convert nu → E (eccentric anomaly), snap to
// the nearest ellipse step boundaries, and re-issue drawLines between those
// exact boundary points. This is pixel-identical to the original ellipse
// trace.
//
// For hyperbolic/SOI cases, there's no such periodic step structure — the
// hyperbola/SOI drawings are small and any mismatch is tolerable. Fall back
// to the focal-polar form for those.
static void _orbPatchArcPlan(KCM_TFT &tft, const OrbScene &sc, float nu_rad) {
    // ── Ellipse case: retrace ellipse's exact parametric vertices ────────────────────
    if (!sc.useSoiView && !sc.isEscape) {
        // Patch ±3 steps of the repaint's own trace grid around the old dot -- the same
        // vertices _orbDrawEllipse drew, so no orbit-colour stragglers are left behind.
        int16_t c = _orbEllipseIdx(sc.ecc, nu_rad);
        int16_t h = _orbPatchHalfSteps(sc.a_px);
        _orbEllipseSegs(tft, sc.ecc, sc.argOfPe_rad, sc.a_px, (float)sc.cx, (float)sc.cy,
                        c - h, c + h, sc.orbitCol, false);
        return;
    }

    // ── Hyperbola / SOI-view case: focal-polar form, adaptive DELTA ──────────────────
    float scale_m_to_px = 0.0f;
    int16_t fx, fy;
    if (sc.useSoiView) {
        const float SOI_PX = 172.0f;
        scale_m_to_px = SOI_PX / sc.soi_m;
        fx = ORB_PCX; fy = ORB_CY;
    } else {
        fx = sc.focusX; fy = sc.focusY;
    }

    // Compute local r_px at nu_rad to choose DELTA adaptively.
    float r_px_local;
    if (sc.useSoiView) {
        float l_m = sc.rPe_m * (sc.ecc + 1.0f);
        float denom = 1.0f + sc.ecc * cosf(nu_rad);
        float r_m  = (fabsf(denom) > 0.01f) ? l_m / denom : sc.rPe_m;
        r_px_local = r_m * scale_m_to_px;
    } else {  // isEscape
        float l_px  = sc.r_pe_px * (sc.ecc + 1.0f);
        float denom = 1.0f + sc.ecc * cosf(nu_rad);
        r_px_local = (fabsf(denom) > 0.01f) ? l_px / denom : sc.r_pe_px;
    }
    if (r_px_local < 10.0f) r_px_local = 10.0f;

    const float TARGET_HALF_ARC_PX = 10.0f;
    float DELTA = TARGET_HALF_ARC_PX / r_px_local;
    if (DELTA < 0.05f) DELTA = 0.05f;
    if (DELTA > 0.30f) DELTA = 0.30f;

    auto pointAt = [&](float t, float &out_sx, float &out_sy) -> bool {
        float r_px;
        if (sc.useSoiView) {
            float asymAng = acosf(-1.0f / sc.ecc);
            if (fabsf(t) >= asymAng - 0.05f) return false;
            float l_m = sc.rPe_m * (sc.ecc + 1.0f);
            float r_m = l_m / (1.0f + sc.ecc * cosf(t));
            if (r_m <= 0.0f) return false;
            r_px = r_m * scale_m_to_px;
        } else {  // isEscape
            float asymAng = acosf(-1.0f / sc.ecc);
            if (fabsf(t) >= asymAng - 0.05f) return false;
            float l_px = sc.r_pe_px * (sc.ecc + 1.0f);
            r_px = l_px / (1.0f + sc.ecc * cosf(t));
            if (r_px <= 0.0f) return false;
        }
        float phi = t + sc.argOfPe_rad;
        out_sx = fx + r_px * cosf(phi);
        out_sy = fy - r_px * sinf(phi);
        return true;
    };

    const uint8_t SEGS = 3;
    float prev_sx = 0, prev_sy = 0;
    bool  started = false;
    for (uint8_t i = 0; i <= SEGS; i++) {
        float t = nu_rad - DELTA + (float)i * (2.0f * DELTA / SEGS);
        float sx, sy;
        if (!pointAt(t, sx, sy)) { started = false; continue; }
        if (started)
            tft.drawLine((int16_t)prev_sx, (int16_t)prev_sy,
                         (int16_t)sx,     (int16_t)sy,
                         sc.orbitCol);
        prev_sx = sx; prev_sy = sy;
        started = true;
    }
}


// ── Planned orbit drawing ─────────────────────────────────────────────────────────────
// Rings: sky on the burn point; a hollow ring, in the colour of the apsis it becomes,
// where the moved apsis will be. A KSP node is labelled, since nothing else names it.
static void _orbDrawPlanMarks(KCM_TFT &tft, const OrbScene &sc) {
    if (!sc.hasPlan || sc.useSoiView || sc.isEscape) return;
    const float k = sc.a_px / fmaxf(sc.sma_m, 1.0f);
    auto at = [&](float phi, float r_m, int16_t &x, int16_t &y) -> bool {
        x = sc.focusX + (int16_t)(r_m * k * cosf(phi));
        y = sc.focusY - (int16_t)(r_m * k * sinf(phi));
        // Ring centres stay where a 9 px ring is inside the repaint's fill (to ORB_RDY0)
        // and clear of the PLAN line.
        return x >= PLAN_X0 && x <= PLAN_X1 && y >= HDR_Y1 + 10 && y <= (int16_t)ORB_RDY0 - 10;
    };
    int16_t x, y;
    if (sc.planShape) {
        bool  atPe = _orbPlanAtPe(sc.planMode);
        float rB   = atPe ? sc.rPe_m : 2.0f * sc.sma_m - sc.rPe_m;
        float phiO = sc.argOfPe_rad + (atPe ? PI : 0.0f);
        uint16_t col = (sc.planOtherR_m >= rB) ? TFT_BLUE : TFT_MAGENTA;
        if (at(phiO, sc.planOtherR_m, x, y)) {
            tft.drawCircle(x, y, 5, col);
            tft.drawCircle(x, y, 6, col);
        }
    }
    if (sc.burnValid) {
        float phiB = sc.burnNu_rad + sc.argOfPe_rad;
        if (at(phiB, sc.burnR_m, x, y)) {
            tft.drawCircle(x, y, 8, TFT_SKY);
            tft.drawCircle(x, y, 9, TFT_SKY);
            if (sc.planMode == 1) {
                // Outboard of the ring, beside it on the side the ray leaves -- or, when
                // the node sits by Pe or Ap, whose labels take the outboard spot, inboard
                // toward the body.
                const int16_t LW = 44;
                float c = cosf(phiB), sn = sinf(phiB);
                float cA = cosf(sc.argOfPe_rad), sA = sinf(sc.argOfPe_rad);
                int16_t pex = sc.cx + (int16_t)(sc.a_px * cA), pey = sc.cy - (int16_t)(sc.a_px * sA);
                int16_t apx = sc.cx - (int16_t)(sc.a_px * cA), apy = sc.cy + (int16_t)(sc.a_px * sA);
                auto near = [&](int16_t ax, int16_t ay) { int dx = ax - x, dy = ay - y; return dx * dx + dy * dy < 40 * 40; };
                int16_t lx, ly;
                if (near(pex, pey) || near(apx, apy)) {
                    lx = x - (int16_t)(34.0f * c) - LW / 2;
                    ly = y + (int16_t)(34.0f * sn) - 9;
                } else {
                    lx = (c >= 0.0f) ? x + 14 : x - 14 - LW;
                    ly = y - 9 - (int16_t)(18.0f * sn);
                }
                lx = (int16_t)constrain((int)lx, (int)PLAN_X0 + 2, (int)PLAN_X1 - LW - 2);
                // Kept a full text cell above PLAN_Y1: the repaint's fill stops there.
                ly = (int16_t)constrain((int)ly, (int)HDR_Y1 + 2, (int)PLAN_Y1 - 24);
                tft.setFont(Roboto_Black_16);
                tft.setTextColor(TFT_SKY, TFT_BLACK);
                tft.setCursor(lx, ly); tft.print("NODE");
            }
        }
    }
}

// Re-lay the planned orbit's dashes under an erased vessel dot at (x, y), when the dot
// was close enough to the planned ellipse to have cut it.
static void _orbPatchPlanArc(KCM_TFT &tft, const OrbScene &sc, int16_t x, int16_t y) {
    if (!sc.planShape || sc.useSoiView || sc.isEscape) return;
    float dx = (float)(x - sc.focusX), dy = (float)(sc.focusY - y);
    float nu = atan2f(dy, dx) - sc.planArgPe_rad;
    float e  = sc.planEcc;
    float r  = sc.planA_px * (1.0f - e * e) / (1.0f + e * cosf(nu));
    if (fabsf(sqrtf(dx * dx + dy * dy) - r) > 14.0f) return;
    int16_t c = _orbEllipseIdx(e, nu);
    int16_t h = _orbPatchHalfSteps(sc.planA_px);
    _orbEllipseSegs(tft, e, sc.planArgPe_rad, sc.planA_px, sc.planCx, sc.planCy,
                    c - h, c + h, sc.planCol, true);
}

// The planned plane on the INCL panel: a dashed 2-px line at the target inclination,
// kept off the body disc so draw order against the disc never matters. lo..hi limits
// it to a stretch along the line (signed px from the body centre) for a dot patch.
static void _orbPlanInclDashes(KCM_TFT &tft, const OrbScene &sc, float lo, float hi) {
    if (!sc.planIncl) return;
    const float ux = sc.pdx / INC_L, uy = sc.pdy / INC_L;
    for (int8_t side = -1; side <= 1; side += 2) {
        for (float d = INC_BR + 4.0f; d < (float)INC_L; d += 14.0f) {
            float a = side * d, b = side * fminf(d + 8.0f, (float)INC_L);
            float s0 = fmaxf(fminf(a, b), lo), s1 = fminf(fmaxf(a, b), hi);
            if (s1 <= s0) continue;
            int16_t x0 = INC_CX + (int16_t)(s0 * ux), y0 = sc.bodyCY - (int16_t)(s0 * uy);
            int16_t x1 = INC_CX + (int16_t)(s1 * ux), y1 = sc.bodyCY - (int16_t)(s1 * uy);
            tft.drawLine(x0, y0,     x1, y1,     TFT_SKY);
            tft.drawLine(x0, y0 + 1, x1, y1 + 1, TFT_SKY);
        }
    }
}
static void _orbDrawPlanIncl(KCM_TFT &tft, const OrbScene &sc) {
    _orbPlanInclDashes(tft, sc, -(float)INC_L, (float)INC_L);
}

// PLAN line, in the header strip over the orbit: what the burn does and where, its size,
// and the time to ignition (Δv remaining once it is burning). A plan's view keeps its
// graphics below the strip (_orbFitPlan), so the line has it to itself. Cached on its
// text; force after a repaint, which clears the strip.
static char _orbPlanLineLast[72] = "";
static void _orbDrawPlanLine(KCM_TFT &tft, const OrbScene &sc, bool force) {
    if (!sc.hasPlan) { _orbPlanLineLast[0] = '\0'; return; }   // the repaint that drops a plan clears the strip
    char left[28], right[44];
    const float rAp = 2.0f * sc.sma_m - sc.rPe_m;
    switch (sc.planMode) {
        case 1:  snprintf(left, sizeof(left), "KSP NODE"); break;
        case 2:  snprintf(left, sizeof(left), "%s Ap AT Pe",
                          (sc.bodyR_m + state.obTargetAp >= rAp) ? "RAISE" : "LOWER"); break;
        case 3:  snprintf(left, sizeof(left), "%s Pe AT Ap",
                          (sc.bodyR_m + state.obTargetPe >= sc.rPe_m) ? "RAISE" : "LOWER"); break;
        case 5:  snprintf(left, sizeof(left), "CIRCULARISE AT %s", state.obSub == 2 ? "Pe" : "Ap"); break;
        case 6:  snprintf(left, sizeof(left), "MATCH PLANE AT %s", state.obSub == 2 ? "DN" : "AN"); break;
        default: snprintf(left, sizeof(left), "PLANE AT %s", sc.burnAtAN ? "AN" : "DN"); break;
    }
    bool exec = !sc.planKsp && (state.obFlags & 0x02) != 0;
    long dv = lroundf(sc.planKsp ? state.mnvrDeltaV : exec ? state.obDvRemaining : state.obDvTotal);
    float tIgn = sc.planKsp ? state.mnvrTime - 0.5f * state.mnvrDuration : state.obTIgnition;
    if (exec) {
        snprintf(right, sizeof(right), "\x94V REM %ld m/s", dv);
    } else {
        char t[20];
        if (tIgn > 0.0f) formatTimeCompactBuf(tIgn, t, sizeof(t));
        else snprintf(t, sizeof(t), "NOW");
        snprintf(right, sizeof(right), "\x94V %ld m/s   IGN %s", dv, t);
    }
    char key[sizeof(_orbPlanLineLast)];
    snprintf(key, sizeof(key), "%s|%s", left, right);
    if (!force && strcmp(key, _orbPlanLineLast) == 0) return;
    strcpy(_orbPlanLineLast, key);
    tft.fillRect(PLAN_X0, HDR_Y0 + 1, PLAN_X1 - PLAN_X0, HDR_Y1 - HDR_Y0 - 2, TFT_BLACK);
    tft.setFont(Roboto_Black_20);
    tft.setTextColor(TFT_SKY, TFT_BLACK);
    tft.setCursor(PLAN_X0 + 4, HDR_Y0 + 4);
    tft.print(left);
    tft.setCursor(PLAN_X1 - 6 - getFontStringWidth(&Roboto_Black_20, right), HDR_Y0 + 4);
    tft.print(right);
}

// ── Per-frame state ───────────────────────────────────────────────────────────────────
// Readout strip caching uses the shared rowCache[screen_ORB]/printState[screen_ORB]
// (slots 0..7; 6 = Inc on INCL, 7 = Ecc) — see the orbPut helper in drawScreen_ORB.

// Vessel dot cache (both panels).
static bool    _planDotValid = false;
static int16_t _planDotX     = 0;
static int16_t _planDotY     = 0;
static bool    _inclDotValid = false;
static int16_t _inclDotX     = 0;
static int16_t _inclDotY     = 0;

// Scene cache + signature for change detection.
static bool        _sceneValid = false;
static OrbScene    _lastScene;
static OrbSceneSig _lastSig;

// Body name cache — tracks last-drawn bodyIdx so the name is only redrawn when
// the SOI actually changes. The name lives in the header strip (above the
// scene repaint region), so scene repaints don't disturb it.
static int16_t     _lastBodyIdxDrawn = -1;

// Last-drawn T+Pe/T+Ap label: 0=Pe, 1=Ap, -1=never drawn.
static int8_t      _lastTLabel = -1;

// Diagnostics
static uint32_t    _vesselUpdateCount = 0;

// Readout slots currently showing "now -> planned" (bit per slot; see orbPutPlan).
static uint8_t     _orbPlanRows = 0;

// Draw (or refresh) the SOI body name in the header strip.
// Called from chromeScreen_ORB (initial draw) and from drawScreen_ORB when
// bodyIdx changes. Position: right-justified in a box over the INCL panel
// header area. Uses textRight which clears its own background — this gives
// a clean redraw when the body actually changes.
static void _orbDrawBodyName(KCM_TFT &tft, uint8_t bodyIdx) {
    // Roboto_Black_32 (cap 38): right-justified, top at y=63 so the name spans
    // y=63..101 — it reaches ~9px below the header strip into the INCL panel's
    // (empty) top-right corner. _orbRepaintIncl re-draws it after its fillRect so
    // a scene repaint can't leave the lower slice clipped.
    // Clear the name bbox first — names are right-justified and vary in width
    // (Eve → Minmus), so without this a shorter name would leave the left tail
    // of the previous (longer) name as a ghost.
    tft.fillRect(740, 62, 190, 40, TFT_BLACK);
    textRight(tft, &Roboto_Black_32,
              476, 63, 460, 38,
              String(ORB_BODY_NAMES[bodyIdx]),
              TFT_LIGHT_GREY, TFT_BLACK);
    _lastBodyIdxDrawn = (int16_t)bodyIdx;
}

// ── Scene redraw — full panel clear + redraw from scratch ─────────────────────────────
static void _orbRepaintPlan(KCM_TFT &tft, const OrbScene &sc) {
    uint32_t t0 = micros();
    // Erase bound extends up into the header strip (y=62..92) so atmo/body
    // pixels that naturally draw above y=92 (e.g. argOfPe near 90°) get
    // cleared. No chrome text lives here anymore (ORBIT/INCL labels removed)
    // so we can wipe freely.
    // ... and down to the readout strip's top (ORB_RDY0), so a plan's burn ring at the
    // panel's bottom edge, which reaches a few px past PLAN_Y1, is cleared too.
    tft.fillRect(PLAN_X0, PLAN_FILL_Y0,
                 (uint16_t)(PLAN_X1 - PLAN_X0),
                 (uint16_t)(ORB_RDY0 - PLAN_FILL_Y0), TFT_BLACK);
    uint32_t t1 = micros();

    if (sc.useSoiView) {
        _orbDrawSOIView(tft, sc);
    } else {
        // Draw order: atmo → body → orbit line → markers.
        // Orbit line drawn AFTER atmo and body so a sub-atmospheric Pe (impact
        // trajectory, orbit inside atmosphere) remains visible as a line
        // crossing through/over the atmosphere and body. The orbit line is
        // the key readout; it must be on top of the body graphics.
        if (sc.atmo_px > sc.body_px && sc.atmoCol != 0)
            tft.fillCircle(sc.focusX, sc.focusY, sc.atmo_px, sc.atmoCol);
        tft.fillCircle(sc.focusX, sc.focusY, sc.body_px, sc.bodyCol);
        if (sc.isEscape) {
            _orbDrawHyperbola(tft, sc.focusX, sc.focusY,
                              sc.ecc, sc.argOfPe_rad, sc.r_pe_px, sc.orbitCol);
        } else {
            // The planned orbit goes under the current one: where they touch at the burn
            // point the solid line (what the vessel is on now) stays on top.
            if (sc.planShape)
                _orbEllipseSegs(tft, sc.planEcc, sc.planArgPe_rad, sc.planA_px,
                                sc.planCx, sc.planCy, 0, ORB_ELL_STEPS, sc.planCol, true);
            _orbDrawEllipse(tft, sc, sc.orbitCol);
        }
        _orbDrawMarkers(tft, sc);
        _orbDrawPlanMarks(tft, sc);
    }
    uint32_t t2 = micros();

    if (debugMode) {
        Serial.print(F("[ORB] PLAN repaint  fill="));
        Serial.print(t1 - t0);
        Serial.print(F("us  draw="));
        Serial.print(t2 - t1);
        Serial.print(F("us  total="));
        Serial.print(t2 - t0);
        Serial.print(F("us  soi="));
        Serial.print(sc.useSoiView ? 1 : 0);
        Serial.print(F("  esc="));
        Serial.println(sc.isEscape ? 1 : 0);
    }

    // Scene repaint erases the vessel dot along with everything else.
    _planDotValid = false;
}

static void _orbRepaintIncl(KCM_TFT &tft, const OrbScene &sc) {
    uint32_t t0 = micros();
    // INCL fillRect covers the graphics area (y=92..441). The enlarged SOI body
    // name (Roboto_Black_32) reaches ~9px below the header strip into this
    // region's top-right corner, so the fillRect clips its lower slice — we
    // re-draw the name below, after the graphic, to restore it every repaint.
    tft.fillRect(INCL_X0, INCL_FILL_Y0,
                 (uint16_t)(INCL_X1 - INCL_X0),
                 (uint16_t)(INCL_Y1 - INCL_FILL_Y0), TFT_BLACK);
    uint32_t t1 = micros();

    _orbDrawIncl(tft, sc);
    _orbDrawBodyName(tft, sc.bodyIdx);   // restore name slice erased by the fillRect
    uint32_t t2 = micros();

    if (debugMode) {
        Serial.print(F("[ORB] INCL repaint  fill="));
        Serial.print(t1 - t0);
        Serial.print(F("us  draw="));
        Serial.print(t2 - t1);
        Serial.print(F("us  total="));
        Serial.println(t2 - t0);
    }

    _inclDotValid = false;
}

// ── Public entry points ───────────────────────────────────────────────────────────────
static void chromeScreen_ORB(KCM_TFT &tft) {
    // Invalidate all caches on screen entry — force scene repaint and dot redraw
    // on the first updateScreen call.
    _sceneValid        = false;
    _planDotValid      = false;
    _inclDotValid      = false;
    _vesselUpdateCount = 0;
    _lastBodyIdxDrawn  = -1;
    _lastTLabel        = -1;
    _orbPlanRows       = 0;
    _orbPlanLineLast[0] = '\0';
    for (uint8_t i = 0; i < 8; i++) { printState[screen_ORB][i] = PrintState{}; rowCache[screen_ORB][i].value = String("\x01"); }

    // Panel divider — centred at x=470 (half of the 940px content area)
    tft.drawLine(CONTENT_W / 2, ORB_TITLE_TOP, CONTENT_W / 2, ORB_SCREEN_H, TFT_GREY);
    tft.drawLine(CONTENT_W / 2 + 1, ORB_TITLE_TOP, CONTENT_W / 2 + 1, ORB_SCREEN_H, TFT_GREY);

    // Panel labels "ORBIT" and "INCL" are intentionally absent — the screen
    // title already says "ORBIT" and the left/right functional split is clear
    // from the readouts and graphics. Removing them also eliminates the body-
    // disc overlap problem at extreme argOfPe values.

    // Body name — right-justified over INCL panel, in the header strip.
    // Drawn once in chrome, refreshed only when bodyIdx changes. The body
    // graphic is at x=679..731 (INC_CX ± INC_BR) and never rises above y=102,
    // so this name in the header strip (y=67..91) is never overlapped.
    _orbDrawBodyName(tft, _orbBodyIdx());

    // Readout strip labels. Four rows a side now. All use Roboto_Black_28.
    // SMA / Ecc / PRD / Arg.Pe / T+Pe-T+Ap / Inc labels take the panel-wide label grey;
    // Pe and Ap use their dot colours (magenta / blue) as mnemonic colour coding.
    tft.setFont(Roboto_Black_28);
    tft.setTextColor(KDC_LABEL_COLOR, TFT_BLACK);
    tft.setCursor(6,   ORB_RDY0); tft.print("SMA");
    tft.setCursor(6,   ORB_RDY1); tft.print("ECC");
    tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
    tft.setCursor(6,   ORB_RDY2); tft.print("PeA");
    tft.setTextColor(TFT_BLUE, TFT_BLACK);
    tft.setCursor(6,   ORB_RDY3); tft.print("ApA");

    // INCL readout labels — Inc (top), PRD, Arg.Pe. T+Pe/T+Ap is dynamic.
    tft.setTextColor(KDC_LABEL_COLOR, TFT_BLACK);
    tft.setCursor(INC_LABEL_X, INC_RDY0); tft.print("INC");
    tft.setCursor(INC_LABEL_X, INC_RDY1); tft.print("PERIOD");
    tft.setCursor(INC_LABEL_X, INC_RDY2); tft.print("ARG.Pe");
    // T+Pe / T+Ap label is drawn on demand from drawScreen_ORB via _lastTLabel cache
}

static void drawScreen_ORB(KCM_TFT &tft) {
    uint32_t frameStart = debugMode ? micros() : 0;

    // ── Compute current scene + signature ────────────────────────────────────────────
    OrbScene    sc;
    _orbComputeScene(sc);
    OrbSceneSig sig = _orbSceneSig(sc);

    // ── Scene-change gating ──────────────────────────────────────────────────────────
    // Throttle removed (rev-2): repaint as soon as the quantized signature
    // changes — no minimum-interval / 2 Hz cap. The signature bins still give
    // dead-band hysteresis against floating-point jitter, so the scene only
    // repaints when something visually different actually happens (which under
    // the global double buffer means the repaint lands on the hidden page).
    bool sceneNeedsRepaint = (!_sceneValid) || (sig != _lastSig);

    // ── Layer 2: scene repaint ───────────────────────────────────────────────────────
    if (sceneNeedsRepaint) {
        // Split PLAN and INCL — both always repaint together for now since the
        // signature lumps both panels. Could be split later if profiling shows
        // INCL is cheap to repaint and benefits from more frequent updates.
        _orbRepaintPlan(tft, sc);
        _orbRepaintIncl(tft, sc);
        _lastScene        = sc;
        _lastSig          = sig;
        _sceneValid       = true;
    }
    _orbDrawPlanLine(tft, sc, sceneNeedsRepaint);

    // Body name — drawn once in chrome, then refreshed only when the SOI body
    // changes. Lives in the protected header strip (y=62..92), so scene
    // repaints never disturb it.
    if ((int16_t)sc.bodyIdx != _lastBodyIdxDrawn) {
        _orbDrawBodyName(tft, sc.bodyIdx);
    }

    // ── Layer 3: vessel dot on PLAN panel ────────────────────────────────────────────
    // The cached scene is the one on screen (a repaint just refreshed it), so the
    // vessel is placed against exactly what is drawn.
    const OrbScene &drawSc = _lastScene;

    float nu_rad = state.trueAnomaly * (PI / 180.0f);
    while (nu_rad >  PI) nu_rad -= 2.0f * PI;
    while (nu_rad < -PI) nu_rad += 2.0f * PI;

    uint32_t vt0 = 0, vt1 = 0, vt2 = 0, vt3 = 0;

    int16_t vx = 0, vy = 0;
    bool vesselVisiblePlan = _orbVesselPxPlan(drawSc, nu_rad, vx, vy);

    // Trigger redraw when: no dot currently drawn (covers hidden→visible AND first frame),
    // OR the vessel is hidden (so a dot that is up must be erased), OR the new position
    // differs from the drawn position by VESSEL_PX_THRESH in either axis.
    //
    // The !vesselVisiblePlan term is load-bearing, not belt-and-braces.
    // _orbVesselPxPlan() returns false on four paths -- past the asymptote, inside the
    // body, off the panel in x, off it in y -- and on every one of them it leaves vx and
    // vy untouched. The previous test read them anyway. Besides being undefined, it
    // decided whether a dot that had just passed behind the body got erased: if the
    // indeterminate values happened to land within VESSEL_PX_THRESH of the cached
    // position the block was skipped, and the stale dot sat on the orbit until something
    // else moved. Visibility is now its own trigger and the positions are only read when
    // they mean something. Hidden→hidden costs one no-op pass, since the branch below
    // clears _planDotValid.
    bool vesselMovedPlan = !_planDotValid
                        || !vesselVisiblePlan
                        || abs((int)vx - (int)_planDotX) >= VESSEL_PX_THRESH
                        || abs((int)vy - (int)_planDotY) >= VESSEL_PX_THRESH;

    if (vesselMovedPlan) {
        if (debugMode) vt0 = micros();

        // Erase old dot (if any), then restore markers and orbit line around
        // the erase region.
        if (_planDotValid) {
            tft.fillCircle(_planDotX, _planDotY, 6, TFT_BLACK);
            if (debugMode) vt1 = micros();

            // Order:
            //  1. Erase (above) — blacks out the 5-px-radius old-dot region.
            //     If the dot was on a marker label, the label pixels are
            //     erased; if on a marker dot, the dot pixels are erased.
            //  2. Redraw full markers (dot + label). If a label was partially
            //     erased, it's restored. The label's text-background rect may
            //     stomp orbit-line pixels where the label overlaps the orbit,
            //     but only inside the label's bbox.
            //  3. Arc patch. Paints orbit-colour over ~14 px of arc around
            //     the old dot, restoring the orbit line continuity across the
            //     erase region INCLUDING any black pixels the label's
            //     background rect just placed over the line.
            //  4. Dots-only marker restore. The patch in step 3 may have
            //     painted orbit-colour through a marker dot (if the vessel
            //     passed through the dot). Re-paint just the dots (no labels,
            //     to avoid re-triggering step 3's label-bbox issue). Dots are
            //     small and localised — this is cheap.
            float oldNu = atan2f((float)(drawSc.focusY - _planDotY),
                                  (float)(_planDotX - drawSc.focusX))
                        - drawSc.argOfPe_rad;
            // A plan can shrink the current orbit to near the body's own size (a transfer
            // to the Mun draws LKO a few px outside Kerbin), so the erase may bite the
            // atmosphere and body discs: put them back first, as the repaint drew them.
            if (!drawSc.useSoiView && !drawSc.isEscape) {
                int dxf = _planDotX - drawSc.focusX, dyf = _planDotY - drawSc.focusY;
                int rr  = (int)max(drawSc.body_px, drawSc.atmo_px) + 7;
                if (dxf * dxf + dyf * dyf < rr * rr) {
                    if (drawSc.atmo_px > drawSc.body_px && drawSc.atmoCol != 0)
                        tft.fillCircle(drawSc.focusX, drawSc.focusY, drawSc.atmo_px, drawSc.atmoCol);
                    tft.fillCircle(drawSc.focusX, drawSc.focusY, drawSc.body_px, drawSc.bodyCol);
                }
            }
            if (!drawSc.useSoiView) _orbDrawMarkers(tft, drawSc);
            _orbPatchPlanArc(tft, drawSc, _planDotX, _planDotY);   // planned orbit under ...
            _orbPatchArcPlan(tft, drawSc, oldNu);                   // ... the current one
            if (!drawSc.useSoiView) _orbDrawMarkerDotsOnly(tft, drawSc);
            _orbDrawPlanMarks(tft, drawSc);
            if (debugMode) vt2 = micros();
        } else {
            if (debugMode) { vt1 = vt0; vt2 = vt0; }
        }

        // Draw new dot
        if (vesselVisiblePlan) {
            tft.fillCircle(vx, vy, 5, TFT_NEON_GREEN);
            _planDotX     = vx;
            _planDotY     = vy;
            _planDotValid = true;
        } else {
            _planDotValid = false;
        }
        if (debugMode) vt3 = micros();
    }

    // ── Layer 3: vessel dot on INCL panel ────────────────────────────────────────────
    // INCL vessel is at t_v = sin(argPe + nu) along the tilted line.
    float u_rad = drawSc.argOfPe_rad + nu_rad;
    float t_v   = sinf(u_rad);
    int16_t ivx = (int16_t)(INC_CX + t_v * drawSc.dx);
    int16_t ivy = (int16_t)(drawSc.bodyCY - t_v * drawSc.dy);
    bool inclVisible = (ivx >= INCL_X0 && ivx <= INCL_X1 &&
                        ivy >= INCL_CLIP_Y0 && ivy <= INCL_CLIP_Y1);

    bool inclMoved = !_inclDotValid
                  || abs((int)ivx - (int)_inclDotX) >= VESSEL_PX_THRESH
                  || abs((int)ivy - (int)_inclDotY) >= VESSEL_PX_THRESH;

    if (inclMoved) {
        if (_inclDotValid) {
            // Erase old dot — on a 2-px-thick straight line, simplest is to
            // redraw the two parallel line segments locally across a small box
            // around the old dot. Full-line redraw is cheap for straight lines.
            tft.fillCircle(_inclDotX, _inclDotY, 6, TFT_BLACK);

            // Redraw the body disc if the patch area overlapped it — cheap safety.
            // Done before the line patch so the repair rebuilds the scene in the
            // same order _orbDrawIncl draws it (body first, line over it); patching
            // the line first and the disc second would punch a hole in the line.
            int dxb = _inclDotX - INC_CX, dyb = _inclDotY - drawSc.bodyCY;
            if (dxb*dxb + dyb*dyb < (INC_BR + 10) * (INC_BR + 10))
                tft.fillCircle(INC_CX, drawSc.bodyCY, INC_BR, drawSc.bodyCol);

            // Re-draw the local piece of the tilted 2-px line.
            // Project the old dot onto the line parameter to find the local span.
            // Simpler approach: redraw a small segment from (dot-6px) to (dot+6px)
            // along the line direction. This always restores the 2-px line.
            // The planned plane's dashes near the old dot, under the current line.
            if (drawSc.planIncl) {
                float along = ((float)(_inclDotX - INC_CX) * drawSc.pdx
                             - (float)(_inclDotY - drawSc.bodyCY) * drawSc.pdy) / INC_L;
                _orbPlanInclDashes(tft, drawSc, along - 10.0f, along + 10.0f);
            }

            float lineLen = sqrtf(drawSc.dx*drawSc.dx + drawSc.dy*drawSc.dy);
            if (lineLen > 1e-3f) {
                float ux =  drawSc.dx / lineLen;
                float uy = -drawSc.dy / lineLen;
                int16_t a_x = _inclDotX - (int16_t)(8.0f * ux);
                int16_t a_y = _inclDotY - (int16_t)(8.0f * uy);
                int16_t b_x = _inclDotX + (int16_t)(8.0f * ux);
                int16_t b_y = _inclDotY + (int16_t)(8.0f * uy);
                tft.drawLine(a_x, a_y,     b_x, b_y,     drawSc.orbitCol);
                tft.drawLine(a_x, a_y + 1, b_x, b_y + 1, drawSc.orbitCol);
            }
        }
        if (inclVisible) {
            tft.fillCircle(ivx, ivy, 5, TFT_NEON_GREEN);
            _inclDotX     = ivx;
            _inclDotY     = ivy;
            _inclDotValid = true;
        } else {
            _inclDotValid = false;
        }
    }

    // Periodic vessel-update timing print
    if (debugMode && (vesselMovedPlan || inclMoved)) {
        _vesselUpdateCount++;
        if (_vesselUpdateCount % DBG_VESSEL_EVERY == 0) {
            Serial.print(F("[ORB] vessel #"));
            Serial.print(_vesselUpdateCount);
            if (vesselMovedPlan && _planDotValid) {
                Serial.print(F("  plan erase="));
                Serial.print(vt1 - vt0);
                Serial.print(F("us  patch="));
                Serial.print(vt2 - vt1);
                Serial.print(F("us  draw="));
                Serial.print(vt3 - vt2);
                Serial.print(F("us"));
            }
            Serial.println();
        }
    }

    // ── Readout values — cached to prevent per-frame redraw flicker ──────────────────
    // printValue with PrintState is flicker-free when the string changes width,
    // but when called every frame on an unchanged string the character-cell
    // erase flickers the glyphs visibly. Compare strings before calling.
    const tFont *F = &Roboto_Black_28;
    const uint16_t RH = 37;

    // Cache-checked readout draw backed by the shared rowCache[screen_ORB] (value-only
    // compare; dark green on black). Geometry is explicit per readout.
    // Values arrive as C strings in stack buffers; the cache compare allocates nothing
    // and a String is built only for the value about to be drawn.
    auto orbPut = [&](uint8_t slot, int16_t x, int16_t y, int16_t w, const char *v) {
        RowCache &rc = rowCache[screen_ORB][slot];
        if (rc.value == v) return;
        String s(v);
        printValue(tft, F, x, y, w, RH, "", s, TFT_DARK_GREEN, TFT_BLACK, TFT_BLACK,
                   printState[screen_ORB][slot]);
        rc.value = s;
    };
    char vb[48];

    // A value the plan changes reads "now  -> planned", the arrow and planned value in the
    // plan's sky blue. Drawn whole whenever its text changes (it is not a printValue
    // field, whose geometry is fixed); leaving the plan wipes it and hands the slot back
    // to orbPut with a fresh PrintState.
    auto orbPutPlan = [&](uint8_t slot, int16_t x, int16_t y, int16_t w,
                          const char *now, const char *plan, uint16_t pcol) {
        RowCache &rc  = rowCache[screen_ORB][slot];
        uint8_t   bit = (uint8_t)(1u << slot);
        if (!plan) {
            if (_orbPlanRows & bit) {
                tft.fillRect(x + 1, y + 1, w - 2, RH - 2, TFT_BLACK);
                printState[screen_ORB][slot] = PrintState{};
                rc.value = String("\x01");
                _orbPlanRows &= (uint8_t)~bit;
            }
            orbPut(slot, x, y, w, now);
            return;
        }
        char key[64], tail[32];
        snprintf(tail, sizeof(tail), "\x86 %s", plan);
        snprintf(key, sizeof(key), "%s|%s|%u", now, tail, (unsigned)pcol);
        if ((_orbPlanRows & bit) && rc.value == key) return;
        tft.fillRect(x + 1, y + 1, w - 2, RH - 2, TFT_BLACK);
        int16_t xr = x + w - TEXT_BORDER;
        int16_t wt = getFontStringWidth(F, tail);
        int16_t wn = getFontStringWidth(F, now);
        tft.setFont(*F);
        tft.setTextColor(TFT_DARK_GREEN, TFT_BLACK);
        tft.setCursor(xr - wt - 12 - wn, y); tft.print(now);
        tft.setTextColor(pcol, TFT_BLACK);
        tft.setCursor(xr - wt, y);           tft.print(tail);
        rc.value = String(key);
        printState[screen_ORB][slot] = PrintState{};
        _orbPlanRows |= bit;
    };
    // Planned apsis altitude when the plan moves it by more than the readout would hide.
    auto planAlt = [&](float nowAlt, float planR, char *out, size_t n) -> const char * {
        float a = planR - drawSc.bodyR_m;
        if (fabsf(a - nowAlt) < fmaxf(100.0f, 0.002f * fabsf(nowAlt))) return nullptr;
        formatAltBuf(a, out, n);
        return out;
    };
    char pb[32];

    float PeA_m  = fmaxf(0.0f, state.periapsis);
    float ApA_m  = fmaxf(0.0f, state.apoapsis);
    // timeToPe / timeToAp are used raw (not fmaxf-clamped) in the row-5 block
    // below, because a negative value there means "passed / unavailable" and
    // needs to be distinguishable from a small positive value.

    // Rows 0 and 7 — SMA and Ecc, exactly as ORBIT ADVANCED renders them. On an escape trajectory the
    // semi-major axis is negative and the eccentricity is at or above 1; both are still
    // the real elements, and formatAlt() carries the sign, so neither is special-cased.
    formatAltBuf(state.semiMajorAxis, vb, sizeof(vb));
    orbPut(0, 110, ORB_RDY0, 360, vb);
    {
        char ebuf[16];
        dtostrf(state.eccentricity, 1, 4, ebuf);
        orbPut(7, 110, ORB_RDY1, 360, ebuf);
    }
    // Row 1 — Pe
    // Hide when Pe is inside the body (impact trajectory, periapsis below
    // surface). Uses the same physical-altitude rule as the marker visibility
    // check: show iff rPe_m > bodyR_m, which is equivalent to state.periapsis
    // > 0 (the value here PeA_m is already state.periapsis clamped to ≥ 0).
    {
        bool  peHid  = !drawSc.isEscape && (drawSc.rPe_m <= drawSc.bodyR_m);
        const char *pp = drawSc.planShape ? planAlt(state.periapsis, drawSc.planRpe_m, pb, sizeof(pb)) : nullptr;
        if (peHid) snprintf(vb, sizeof(vb), "---"); else formatAltBuf(PeA_m, vb, sizeof(vb));
        orbPutPlan(1, 110, ORB_RDY2, 360, vb, pp, drawSc.planCol);
    }
    // Row 2 — Ap
    if (drawSc.isEscape) orbPutPlan(2, 110, ORB_RDY3, 360, "\x80", nullptr, 0);
    else {
        const char *pp = drawSc.planShape ? planAlt(state.apoapsis, drawSc.planRap_m, pb, sizeof(pb)) : nullptr;
        formatAltBuf(ApA_m, vb, sizeof(vb));
        orbPutPlan(2, 110, ORB_RDY3, 360, vb, pp, drawSc.planCol);
    }
    // Row 3 — PRD (orbital period)
    if (drawSc.isEscape)                 orbPut(3, INC_VALUE_X, INC_RDY1, 348, "\x80");
    else if (state.orbitalPeriod > 0.0f) { formatTimeCompactBuf(state.orbitalPeriod, vb, sizeof(vb)); orbPut(3, INC_VALUE_X, INC_RDY1, 348, vb); }
    else                                 orbPut(3, INC_VALUE_X, INC_RDY1, 348, "---");
    // Row 4 — Arg.Pe
    {
        char buf[10]; dtostrf(state.argOfPe, 1, 1, buf);
        snprintf(vb, sizeof(vb), "%s\xb0", buf);
        orbPut(4, INC_VALUE_X, INC_RDY2, 348, vb);
    }
    // Row 5 — T+Pe / T+Ap (dynamic label + value)
    // Pick whichever is next in time, i.e. whichever positive value is smaller.
    // If one is ≤ 0 (already passed or unavailable), use the other. If both
    // are ≤ 0, show "---". For escape orbits Ap doesn't exist, so always show
    // T+Pe regardless of its value.
    {
        // Use the RAW values here, not the fmaxf-clamped ones, so we can
        // distinguish "passed/unavailable" (≤0) from "future" (>0).
        float rawPe = state.timeToPe;
        float rawAp = state.timeToAp;

        bool showPe;
        if (drawSc.isEscape) {
            showPe = true;  // no Ap on escape
        } else if (rawPe > 0.0f && rawAp > 0.0f) {
            showPe = (rawPe <= rawAp);  // both valid — pick nearest
        } else if (rawPe > 0.0f) {
            showPe = true;   // only Pe valid
        } else if (rawAp > 0.0f) {
            showPe = false;  // only Ap valid
        } else {
            showPe = true;   // neither valid — default to Pe, will show "---"
        }

        int8_t nowLabel = showPe ? 0 : 1;
        if (nowLabel != _lastTLabel) {
            // Label flipped — redraw label. fillRect only fires on the flip,
            // not every frame, so no flicker.
            tft.fillRect(INC_LABEL_X, INC_RDY3, 100, RH, TFT_BLACK);
            tft.setFont(*F);
            tft.setTextColor(KDC_LABEL_COLOR, TFT_BLACK);
            tft.setCursor(INC_LABEL_X, INC_RDY3);
            tft.print(showPe ? "T+Pe" : "T+Ap");
            _lastTLabel = nowLabel;
        }
        float t = showPe ? rawPe : rawAp;
        if (t > 0.0f) { formatTimeCompactBuf(t, vb, sizeof(vb)); orbPut(5, INC_VALUE_X, INC_RDY3, 348, vb); }
        else          orbPut(5, INC_VALUE_X, INC_RDY3, 348, "---");
    }

    // Row 6 (INCL top) — Inc (inclination, degrees)
    // Label "INC" is grey chrome (drawn in chromeScreen_ORB). Value is the
    // inclination in degrees to 1 decimal place, dark-green like the other
    // readouts.
    {
        char buf[10]; dtostrf(drawSc.incl_deg, 1, 1, buf);
        snprintf(vb, sizeof(vb), "%s\xb0", buf);
        const char *pp = nullptr;
        if (drawSc.planIncl) {
            dtostrf(drawSc.planIncl_deg, 1, 1, buf);
            snprintf(pb, sizeof(pb), "%s\xb0", buf);
            pp = pb;
        }
        orbPutPlan(6, INC_VALUE_X, INC_RDY0, 348, vb, pp, TFT_SKY);
    }

    // Optional: total frame timing (very lightweight — only prints on scene repaint)
    if (debugMode && sceneNeedsRepaint) {
        uint32_t frameEnd = micros();
        Serial.print(F("[ORB] frame total="));
        Serial.print(frameEnd - frameStart);
        Serial.println(F("us"));
    }
}
