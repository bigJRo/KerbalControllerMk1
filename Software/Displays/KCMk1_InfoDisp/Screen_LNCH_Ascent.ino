/***************************************************************************************
   Screen_LNCH_Ascent.ino -- Ascent phase of the LNCH screen.

   LEFT PANEL: the trajectory profile, in Screen_LNCH_AscentProfile.ino (1.25.0): altitude
   scale, profile of altitude against downrange with the path flown and the coast to
   apoapsis, STAGE overlay, FPA dial, V.VRT / V.ORB boxes, heading tape, atmosphere bar.
   This file keeps the hooks the dispatcher calls and the helpers the profile shares.

   RIGHT PANEL: seven readouts, every one a value the left panel has no picture of:
   T+Ap, THRTL, Q, MACH, G, STG.BRN, dV.STG.

   Phase membership (LNCH screen has three phases):
     - PRE-LAUNCH (Screen_LNCH_PreLaunch.ino)  — auto, when sit_PreLaunch is set
     - ASCENT     (this file)                   — powered ascent
     - CIRC       (Screen_LNCH_Circ.ino)       — from the coast onward
   Top-level dispatcher Screen_LNCH.ino selects which of these to draw.

   Public-to-the-sketch entry points (called by the LNCH dispatcher):
     - _lnchAsResetState()              — clear the readout column's change-detection state
     - _lnchAsDrawLeftPanelChrome(tft)  — left panel chrome (the profile repaints whole)
     - _lnchAsDrawRightPanelChrome(tft) — labels + dividers for the readout column
     - _lnchAsDrawLeftPanelValues(tft)  — per-frame left panel (the profile)
     - _lnchAsDrawRightPanelValues(tft) — per-frame readout values
****************************************************************************************/

// Readout column: seven rows (declared here because the PrintState array and the label
// table size themselves from it before the row geometry further down).
static const uint8_t LNCH_AS2_NROWS = 7;

// Heading tape (drawn by the profile panel): the due-east launch-azimuth bug, and the
// surface speed below which the ground-track marker is hidden.
static const float   LNCH_AS_HDG_LAUNCH_AZ  = 90.0f;
static const float   LNCH_AS_HDG_VEL_MIN_MS = 20.0f;

// Stage dV at or below this reads as spent: the profile's STAGE overlay.
static const float   LNCH_AS_STAGE_EMPTY_MS = 0.5f;

// ── Readout column change-detection state ─────────────────────────────────────────────
// Cache sentinel: no value drawn yet. Written -(1 << 30) because shifting a negative
// value (LNCH_AS_NONE) is undefined before C++20.
static const int32_t LNCH_AS_NONE = -(1 << 30);
static int32_t _lnchAsPrevTimeToAp   = LNCH_AS_NONE;  // seconds
static int16_t _lnchAsPrevThrottle   = -1;        // percent (0-100)
static int32_t _lnchAsPrevQ          = LNCH_AS_NONE;  // tenths of a kPa
static int32_t _lnchAsPrevMach       = -9999;     // hundredths, -9999 = "---"
static int32_t _lnchAsPrevG          = LNCH_AS_NONE;  // tenths of a g
static int32_t _lnchAsPrevTBurn      = LNCH_AS_NONE;  // seconds
static int32_t _lnchAsPrevDVStg      = LNCH_AS_NONE;  // m/s (as tenths? or int)
// Track colors too (threshold changes don't alter the numeric value but still require redraw)
static uint16_t _lnchAsPrevTimeToApFg= 0xFFFF;
static uint16_t _lnchAsPrevThrFg     = 0xFFFF; static uint16_t _lnchAsPrevThrBg  = 0xFFFF;
static uint16_t _lnchAsPrevQFg       = 0xFFFF; static uint16_t _lnchAsPrevQBg    = 0xFFFF;
static uint16_t _lnchAsPrevGFg       = 0xFFFF; static uint16_t _lnchAsPrevGBg    = 0xFFFF;
static uint16_t _lnchAsPrevTBurnFg   = 0xFFFF; static uint16_t _lnchAsPrevTBurnBg = 0xFFFF;
static uint16_t _lnchAsPrevDVStgFg   = 0xFFFF; static uint16_t _lnchAsPrevDVStgBg = 0xFFFF;


static PrintState _lnchAsPs[LNCH_AS2_NROWS];   // PrintState tracking, one per readout row

// ── Flight path angle ─────────────────────────────────────────────────────────────────
// FPA is computed from surface velocity components:
//     FPA = arctan2(V.Vrt, V.Hrz)  where V.Hrz = sqrt(V.Srf² - V.Vrt²)
//
// Conventions:
//     FPA =  0° → horizontal (prograde / right)
//     FPA = +90° → straight up
//     FPA = -90° → straight down
//
// Special cases:
//     On pad / stationary (|V.Srf| < 0.1) → arrow straight up (90°), no motion
//     V.Vrt > V.Srf (numerical error) → clamp to ±90°

// Compute FPA in degrees from state.
// Returns +90° when stationary (pre-launch) so the arrow defaults to "pointing up".
static float _lnchAsComputeFPA() {
    float vs = state.surfaceVel;
    float vv = state.verticalVel;

    if (vs < 0.1f) return 90.0f;   // stationary: arrow straight up

    // V.Hrz² = V.Srf² - V.Vrt²  (can go slightly negative from rounding)
    float vHrzSq = vs * vs - vv * vv;
    if (vHrzSq < 0.0f) {
        // Vertical component dominates — arrow is ±90° aligned with V.Vrt sign
        return (vv >= 0.0f) ? 90.0f : -90.0f;
    }
    float vHrz = sqrtf(vHrzSq);
    if (vHrz < 0.01f) return (vv >= 0.0f) ? 90.0f : -90.0f;
    return atan2f(vv, vHrz) / DEG_TO_RAD;  // radians → degrees
}

// Compute the target FPA for the current altitude — the "where should I be
// pointing" value for an optimal gravity turn. Starts at +90° (vertical) on
// the pad, smoothly decreases to 0° (horizontal) at target orbit altitude.
//
// Curve: target_FPA = 90 × (1 − √(alt / target_alt))
// Steeper pitch-over at low altitude, flatter near orbit. Matches the shape
// of a typical Kerbin gravity turn — most of the tilt happens in the first
// third of the ascent.
//
// Below 1500 m altitude: hold at 90° (vehicle is still clearing the pad and
// shouldn't tilt yet — matches real rocket launch profiles).
static float _lnchAsComputeTargetFPA() {
    float alt = state.altitude;
    if (alt < 1500.0f) return 90.0f;

    float targetOrbit = max(currentBody.minSafe, currentBody.lowSpace + 20000.0f);
    if (targetOrbit <= 0.0f) return 0.0f;

    float frac = alt / targetOrbit;
    if (frac >= 1.0f) return 0.0f;   // already at/above target, aim horizontal

    return 90.0f * (1.0f - sqrtf(frac));
}


// Which velocity is the meaningful one. Surface speed low down; orbital once the
// vessel is leaving the air, where that is the number an ascent is flown on. Altitude
// is the right axis for this question, with hysteresis so the value does not flicker
// at the boundary.
//
// This was once the same formula as the ASCENT/CIRCULARISATION phase switch. It no
// longer is -- that switch keys off the engine, since altitude could not tell a
// spaceplane still burning from one coasting -- and the two are independent decisions:
// which velocity to show, and which phase of the arc this is.
//
// It picks the label and value of the profile panel's V.ORB / V.SRF box.
static bool _lnchAsShowOrbitalVelocity() {
    float bodyRad  = (currentBody.radius > 0.0f) ? currentBody.radius : DEFAULT_BODY_RADIUS_M;
    bool  ascending = (state.verticalVel >= 0.0f);
    float switchAlt = ascending ? (bodyRad * ORB_SWITCH_ALT_FRAC_ASC)
                                : (bodyRad * ORB_SWITCH_ALT_FRAC_DESC);
    return (state.altitude > switchAlt);
}


// Dynamic pressure, from air density and surface speed: q = 0.5 * rho * v^2, in pascals. Shown in kPa, which keeps a Kerbin ascent's
// 10-15 kPa peak to three characters instead of five.
//
// This is the number the atmosphere bar cannot show. Density falls monotonically from the
// pad; q rises to a peak around 5-8 km and then falls, and that peak is the one
// structural event of an ascent.
static float _lnchAsDynPressureKPa() {
    const float v = state.surfaceVel;
    return 0.5f * state.airDensity * v * v / 1000.0f;
}


// The left panel is the trajectory profile (Screen_LNCH_AscentProfile.ino), which
// repaints whole every frame.
static void _lnchAsDrawLeftPanelChrome(KCM_TFT &tft) {
    lnchProfileChrome(tft);   // 1.25.0: the trajectory profile (Screen_LNCH_AscentProfile.ino)
}


static void _lnchAsDrawLeftPanelValues(KCM_TFT &tft) {
    lnchProfileDraw(tft);     // 1.25.0: the trajectory profile (Screen_LNCH_AscentProfile.ino)
}


// Ascent/Circ velocity readouts use the shared fmtMs() (thousands-separated at
// >=1000, 1 decimal below) for cross-screen consistency. fmtMs is never wider
// than the old 1-decimal form here (it drops the decimal and adds a comma at
// >=1000), so it stays within the tight ~140 px value region for "ΔV.STG".

// Reset all ascent-phase change-detection state + PrintState. Called at chrome
// time to force a full redraw.
static void _lnchAsResetState() {
    _lnchAsPrevTimeToAp   = LNCH_AS_NONE;
    _lnchAsPrevThrottle   = -1;
    _lnchAsPrevQ          = LNCH_AS_NONE;
    _lnchAsPrevMach       = -9999;
    _lnchAsPrevG          = LNCH_AS_NONE;
    _lnchAsPrevTBurn      = LNCH_AS_NONE;
    _lnchAsPrevDVStg      = LNCH_AS_NONE;
    _lnchAsPrevTimeToApFg = 0xFFFF;
    _lnchAsPrevThrFg      = 0xFFFF; _lnchAsPrevThrBg  = 0xFFFF;
    _lnchAsPrevQFg        = 0xFFFF; _lnchAsPrevQBg    = 0xFFFF;
    _lnchAsPrevGFg        = 0xFFFF; _lnchAsPrevGBg    = 0xFFFF;
    _lnchAsPrevTBurnFg    = 0xFFFF; _lnchAsPrevTBurnBg = 0xFFFF;
    _lnchAsPrevDVStgFg    = 0xFFFF; _lnchAsPrevDVStgBg = 0xFFFF;
    for (uint8_t i = 0; i < LNCH_AS2_NROWS; i++) {
        _lnchAsPs[i].prevWidth  = 0;
        _lnchAsPs[i].prevBg     = 0x0001;  // sentinel
        _lnchAsPs[i].prevHeight = 0;
    }
    // Also invalidate the global printState[screen_LNCH][*] slots — these are
    // shared with the orbital phase's drawValue() calls. Stale state from a
    // prior orbital-mode chrome (which uses Roboto_Black_40) can otherwise
    // cause the first ascent-mode draw to paint an incorrect-height region.
    for (uint8_t i = 0; i < ROW_COUNT; i++) {
        printState[screen_LNCH][i].prevWidth  = 0;
        printState[screen_LNCH][i].prevBg     = 0x0001;
        printState[screen_LNCH][i].prevHeight = 0;
    }
}


// Row labels. The unit ("m/s") is included in labels for velocity rows to make
// the row purpose unambiguous. Other units follow KSP convention (formatAlt for
// altitudes, formatTime for time-based values, formatPerc for throttle).
// Row 3 ("V.Srf" / "V.Orb") is label-swapped by the update function based on
// altitude — at high altitude the value switches from surface velocity to
// orbital velocity.
// Stg.Brn, not T.Brn: it is Simpit's BURNTIME_MESSAGE -- seconds of thrust left in the
// stage, not a countdown of any particular burn. The old label read like a time-to.
// The circularisation phase uses the same name for the same field.
static const char *_lnchAsLabels[LNCH_AS2_NROWS] = {
    "T+Ap", "THRTL", "Q", "MACH", "G", "STG.BRN", "\xCE\x94V.STG"
};

// Draw static chrome for the ascent-phase right panel: a border separating
// Draw static chrome for the ascent-phase right panel. One printDispChrome
// call per row draws the label + clears the cell interior. Label font is
// Roboto_Black_20 (matches SCFT right-panel standard); value font in the
// update functions is Roboto_Black_24. 52 px row height holds the 24-tall
// value comfortably.
//
// The vertical divider between panels sits at x=RPANEL_X-2..-1 (in the 2-px
// gap between the left graphics area and the right text area), matching the
// SCFT screen layout. Because it's outside the RPANEL_X..RPANEL_X+W-1 rect
// painted by printDispChrome's row borders, it isn't overwritten and can be
// drawn in any order.
// ── rev-2 Ascent right-panel geometry ──────────────────────────────────────
// Phase 2 redesign: the numeric readout column is right-aligned to the content
// edge (flush against the sidebar), widened to 400 px, and stretched to fill the
// full height below the title bar, with larger fonts than the letterboxed
// original. Ascent-only — the Circularization right panel keeps the shared
// LNCH_AS_* geometry until its own redesign pass.
static const int16_t LNCH_AS2_RPANEL_W = 360;
static const int16_t LNCH_AS2_RPANEL_X = CONTENT_W - LNCH_AS2_RPANEL_W;             // 580
static const int16_t LNCH_AS2_RPANEL_Y = LNCH_AS_PANEL_Y;                            // 63
static const int16_t LNCH_AS2_ROW_H    = (SCREEN_H - LNCH_AS_PANEL_Y) / LNCH_AS2_NROWS;  // 76
static const int16_t LNCH_AS2_RPANEL_H = LNCH_AS2_ROW_H * LNCH_AS2_NROWS;                 // 532
static const tFont  *LNCH_AS2_LBL_FONT = &Roboto_Black_28;
static const tFont  *LNCH_AS2_VAL_FONT = &Roboto_Black_36;
static inline int16_t _lnchAs2RowY(uint8_t row) {
    return LNCH_AS2_RPANEL_Y + row * LNCH_AS2_ROW_H;
}

// ── Shared LNCH right-panel readout plumbing ───────────────────────────────
// Both LNCH phases (Ascent + Circularization) render an identical 8-row numeric
// readout panel: same LNCH_AS2_* geometry, same Black_28 labels / Black_36
// values, same vertical divider, same 2-px horizontal group dividers. Only the
// row LABELS and the set of group-divider rows differ between the phases. These
// shared helpers hold the single implementation; each phase's public entry
// points delegate to them, passing their own label array, PrintState array, and
// divider-row list.
//
// Defined here in Screen_LNCH_Ascent.ino, which the Arduino build concatenates
// BEFORE Screen_LNCH_Circ.ino (alphabetical order), so these file-scope statics
// are visible to the Circularization phase's code as well.

// Shared right-panel chrome: vertical divider, one label cell per row, and the
// horizontal group dividers named in divRows. Font is LNCH_AS2_LBL_FONT
// (Roboto_Black_28) — identical in both phases.
static void _lnchAs2DrawPanelChrome(KCM_TFT &tft, const char *const *labels,
                                    const uint8_t *divRows, uint8_t divCount) {
    // Vertical divider in the 2-px gap before the right panel
    tft.drawLine(LNCH_AS2_RPANEL_X - 2, LNCH_AS2_RPANEL_Y,
                 LNCH_AS2_RPANEL_X - 2, LNCH_AS2_RPANEL_Y + LNCH_AS2_RPANEL_H - 1,
                 TFT_GREY);
    tft.drawLine(LNCH_AS2_RPANEL_X - 1, LNCH_AS2_RPANEL_Y,
                 LNCH_AS2_RPANEL_X - 1, LNCH_AS2_RPANEL_Y + LNCH_AS2_RPANEL_H - 1,
                 TFT_GREY);

    for (uint8_t i = 0; i < LNCH_AS2_NROWS; i++) {
        printDispChrome(tft, LNCH_AS2_LBL_FONT,
                        LNCH_AS2_RPANEL_X, _lnchAs2RowY(i),
                        LNCH_AS2_RPANEL_W, LNCH_AS2_ROW_H,
                        labels[i], COL_LABEL, TFT_BLACK, COL_NO_BDR);
    }

    // Horizontal group dividers — 2 px in TFT_GREY. Each divider sits in the
    // 2-px gap between row groups (at y=dy-1 and y=dy). These rows sit OUTSIDE
    // both adjacent rows' fillRect clear regions (printValue / printDispChrome
    // clear y0+1..y0+h-2 inclusive), so the divider can't be nibbled when a
    // value cell changes background colour (e.g. alarm state toggle).
    for (uint8_t i = 0; i < divCount; i++) {
        int16_t dy = _lnchAs2RowY(divRows[i]);
        tft.drawLine(LNCH_AS2_RPANEL_X, dy - 1,
                     LNCH_AS2_RPANEL_X + LNCH_AS2_RPANEL_W - 1, dy - 1,
                     TFT_GREY);
        tft.drawLine(LNCH_AS2_RPANEL_X, dy,
                     LNCH_AS2_RPANEL_X + LNCH_AS2_RPANEL_W - 1, dy,
                     TFT_GREY);
    }
}

static void _lnchAsDrawRightPanelChrome(KCM_TFT &tft) {
    // Groups: row 0 trajectory, row 1 the throttle setting, rows 2-4 air data
    // (Q / Mach / G rise and fall together through the ascent), rows 5-6 what is
    // left in the stage → dividers above rows 1, 2 and 5.
    static const uint8_t divRows[] = { 1, 2, 5 };
    _lnchAs2DrawPanelChrome(tft, _lnchAsLabels, divRows, sizeof(divRows));
}

// Shared: draw a value in a readout row using library printValue. The value is
// right-aligned in the cell; the label (already drawn by chrome) is used only
// for paramW calculation so the value region doesn't overlap the label. Font is
// LNCH_AS2_VAL_FONT (Roboto_Black_36) — identical in both LNCH phases.
static void _lnchAs2DrawRowValue(KCM_TFT &tft, uint8_t row, const String &val,
                                 uint16_t fg, uint16_t bg,
                                 const char *const *labels, PrintState *ps) {
    printValue(tft, LNCH_AS2_VAL_FONT,
               LNCH_AS2_RPANEL_X, _lnchAs2RowY(row),
               LNCH_AS2_RPANEL_W, LNCH_AS2_ROW_H,
               labels[row], val,
               fg, bg, TFT_BLACK,
               ps[row]);
}

// ── Shared LNCH row updaters ───────────────────────────────────────────────
// T+Ap and Stg.Brn use byte-identical threshold + formatter + suppress logic wherever
// they appear; only the target row index, label array, PrintState array, and
// change-detection caches differ, so those are passed as parameters.
//
// Alt and ApA had shared updaters here too. Both are gone: the circularisation phase
// replaced its readout column with the apsis tape, and on ascent both rows were dropped
// in favour of markers on the left panel's altitude scale, so neither had a caller left.
//
// NOTE: Throttle and ΔV.Stg are deliberately NOT shared — they genuinely differ between
// the phases (Ascent flags a zero-throttle alarm while Circ treats coasting as normal;
// Ascent change-detects ΔV.Stg at tenths precision while Circ uses whole m/s). See
// their per-phase definitions.

static void _lnchAs2UpdateTimeToAp(KCM_TFT &tft, uint8_t row,
                                   const char *const *labels, PrintState *ps,
                                   int32_t &prevT, uint16_t &prevFg) {
    float ttAp = state.timeToAp;
    int32_t iTtAp = (int32_t)roundf(ttAp);

    bool suppress = (state.apoapsis <= 0.0f) ||
                    (state.situation & sit_PreLaunch) ||
                    (state.situation & sit_Landed);

    uint16_t fg;
    String val;
    if (suppress) {
        val = "---";
        fg = TFT_DARK_GREY;
        iTtAp = -(1 << 29);
    } else {
        if      (ttAp < 0)                   fg = TFT_RED;
        else if (ttAp < LNCH_TOAPO_WARN_S)   fg = TFT_YELLOW;
        else                                 fg = TFT_DARK_GREEN;
        val = formatTimeCompact(ttAp);
    }

    if (iTtAp == prevT && fg == prevFg) return;

    _lnchAs2DrawRowValue(tft, row, val, fg, TFT_BLACK, labels, ps);
    prevT  = iTtAp;
    prevFg = fg;
}

static void _lnchAs2UpdateTBurn(KCM_TFT &tft, uint8_t row,
                                const char *const *labels, PrintState *ps,
                                int32_t &prevTB, uint16_t &prevFg, uint16_t &prevBg) {
    float tb = state.stageBurnTime;
    int32_t iTb = (int32_t)roundf(tb);

    uint16_t fg, bg;
    thresholdColor(tb,
                   LNCH_BURNTIME_ALARM_S, TFT_WHITE,  TFT_RED,
                   LNCH_BURNTIME_WARN_S,  TFT_YELLOW, TFT_BLACK,
                        TFT_DARK_GREEN, TFT_BLACK, fg, bg);
    propNeutral(fg, bg);

    if (iTb == prevTB && fg == prevFg && bg == prevBg) return;

    _lnchAs2DrawRowValue(tft, row, formatTimeCompact(tb), fg, bg, labels, ps);
    prevTB  = iTb;
    prevFg  = fg;
    prevBg  = bg;
}

// Per-phase wrapper: draws an Ascent readout value using the Ascent label and
// PrintState arrays. Kept so the non-shared updaters (V.Srf/V.Vrt/Thrtl/ΔV.Stg)
// call sites are unchanged.
static void _lnchAsDrawRowValue(KCM_TFT &tft, uint8_t row, const String &val,
                                 uint16_t fg, uint16_t bg) {
    _lnchAs2DrawRowValue(tft, row, val, fg, bg, _lnchAsLabels, _lnchAsPs);
}

// Update each row. Each checks its own change detection and returns early if
// unchanged. Order: Alt, ApA, T+Ap, V.Srf, V.Vrt, Throttle, T.Burn, ΔV.Stg.

// ── Readout column updaters ───────────────────────────────────────────────────────────
// Rows 0-4 of this column used to be Alt.SL, ApA, T+Ap, V.Srf and V.Vrt. Four of those
// five are on the left panel (altitude and apoapsis on its scale, V.SRF and V.VRT in boxes); only T+Ap
// had no picture, and it stays. Q, Mach and G take the freed rows -- none of the three
// was anywhere on this screen, and all three are already in the telemetry.

// Row 0 — T+Ap. Shared with the circularisation phase.
static void _lnchAsUpdateTimeToAp(KCM_TFT &tft) {
    _lnchAs2UpdateTimeToAp(tft, 0, _lnchAsLabels, _lnchAsPs,
                           _lnchAsPrevTimeToAp, _lnchAsPrevTimeToApFg);
}

// Row 1 — throttle. White-on-red at zero: on an ascent a closed throttle is an event,
// not a resting state (the circularisation phase treats coasting as normal instead).
static void _lnchAsUpdateThrottle(KCM_TFT &tft) {
    uint8_t thrPct = (uint8_t)constrain(state.throttle * 100.0f, 0.0f, 100.0f);

    uint16_t fg, bg;
    if (thrPct == 0) { fg = TFT_WHITE;      bg = TFT_RED;   }
    else             { fg = TFT_DARK_GREEN; bg = TFT_BLACK; }

    if ((int16_t)thrPct == _lnchAsPrevThrottle &&
        fg == _lnchAsPrevThrFg && bg == _lnchAsPrevThrBg) return;

    _lnchAsDrawRowValue(tft, 1, formatPerc(thrPct), fg, bg);
    _lnchAsPrevThrottle = thrPct;
    _lnchAsPrevThrFg = fg; _lnchAsPrevThrBg = bg;
}

// Row 2 — dynamic pressure. Yellow approaching the structural band, white-on-red past
// it: max Q is the one moment of an ascent where the airframe, not the trajectory, is
// the limit, and nothing else on either panel annunciates it.
static void _lnchAsUpdateQ(KCM_TFT &tft) {
    const float q = _lnchAsDynPressureKPa();
    const int32_t iQ = (int32_t)lroundf(q * 10.0f);          // tenths of a kPa

    const bool haveAir = (state.inAtmo && state.airDensity > 0.0f);

    uint16_t fg, bg;
    char buf[16];
    if (!haveAir) {
        strcpy(buf, "---");
        fg = TFT_DARK_GREY; bg = TFT_BLACK;
    } else {
        snprintf(buf, sizeof(buf), "%.1f kPa", q);
        if      (q >= LNCH_Q_ALARM_KPA) { fg = TFT_WHITE;      bg = TFT_RED;   }
        else if (q >= LNCH_Q_WARN_KPA)  { fg = TFT_YELLOW;     bg = TFT_BLACK; }
        else                            { fg = TFT_DARK_GREEN; bg = TFT_BLACK; }
    }

    // Colours settled before the change test: deciding them from the thresholds and then
    // overriding for the placeholder meant an out-of-atmosphere frame compared a green
    // threshold colour against a stored grey one and repainted every single frame.
    if (iQ == _lnchAsPrevQ && fg == _lnchAsPrevQFg && bg == _lnchAsPrevQBg) return;

    _lnchAsDrawRowValue(tft, 2, String(buf), fg, bg);
    _lnchAsPrevQ = iQ; _lnchAsPrevQFg = fg; _lnchAsPrevQBg = bg;
}

// Row 3 — Mach. Dashed outside an atmosphere, where it means nothing.
static void _lnchAsUpdateMach(KCM_TFT &tft) {
    const bool inAir = state.inAtmo;
    const int32_t iM = inAir ? (int32_t)lroundf(state.machNumber * 100.0f) : -9999;
    if (iM == _lnchAsPrevMach) return;

    char buf[12];
    if (!inAir) strcpy(buf, "---");
    else        snprintf(buf, sizeof(buf), "%.2f", state.machNumber);
    _lnchAsDrawRowValue(tft, 3, String(buf),
                        inAir ? TFT_DARK_GREEN : TFT_DARK_GREY, TFT_BLACK);
    _lnchAsPrevMach = iM;
}

// Row 4 — load factor. Yellow then white-on-red on the crew limits the Annunciator
// already uses, so the two panels cannot disagree about what a high-G ascent is.
static void _lnchAsUpdateG(KCM_TFT &tft) {
    const float g = state.gForce;
    const int32_t iG = (int32_t)lroundf(g * 10.0f);

    uint16_t fg, bg;
    if      (g >= LNCH_G_ALARM) { fg = TFT_WHITE;      bg = TFT_RED;   }
    else if (g >= LNCH_G_WARN)  { fg = TFT_YELLOW;     bg = TFT_BLACK; }
    else                        { fg = TFT_DARK_GREEN; bg = TFT_BLACK; }

    if (iG == _lnchAsPrevG && fg == _lnchAsPrevGFg && bg == _lnchAsPrevGBg) return;

    char buf[12];
    snprintf(buf, sizeof(buf), "%.1f", g);
    _lnchAsDrawRowValue(tft, 4, String(buf), fg, bg);
    _lnchAsPrevG = iG; _lnchAsPrevGFg = fg; _lnchAsPrevGBg = bg;
}

// Row 5 — stage endurance. Shared with the circularisation phase.
static void _lnchAsUpdateTBurn(KCM_TFT &tft) {
    _lnchAs2UpdateTBurn(tft, 5, _lnchAsLabels, _lnchAsPs,
                        _lnchAsPrevTBurn, _lnchAsPrevTBurnFg, _lnchAsPrevTBurnBg);
}

// Row 6 — stage delta-V.
static void _lnchAsUpdateDVStg(KCM_TFT &tft) {
    float dv = state.stageDeltaV;
    int32_t iDv = (int32_t)roundf(dv);

    uint16_t fg, bg;
    thresholdColor(dv,
                   DV_STG_ALARM_MS, TFT_WHITE,  TFT_RED,
                   DV_STG_WARN_MS,  TFT_YELLOW, TFT_BLACK,
                   TFT_DARK_GREEN, TFT_BLACK, fg, bg);
    propNeutral(fg, bg);

    if (iDv == _lnchAsPrevDVStg &&
        fg == _lnchAsPrevDVStgFg && bg == _lnchAsPrevDVStgBg) return;

    _lnchAsDrawRowValue(tft, 6, fmtMs(dv), fg, bg);
    _lnchAsPrevDVStg = iDv;
    _lnchAsPrevDVStgFg = fg; _lnchAsPrevDVStgBg = bg;
}

static void _lnchAsDrawRightPanelValues(KCM_TFT &tft) {
    _lnchAsUpdateTimeToAp(tft);
    _lnchAsUpdateThrottle(tft);
    _lnchAsUpdateQ(tft);
    _lnchAsUpdateMach(tft);
    _lnchAsUpdateG(tft);
    _lnchAsUpdateTBurn(tft);
    _lnchAsUpdateDVStg(tft);
}

