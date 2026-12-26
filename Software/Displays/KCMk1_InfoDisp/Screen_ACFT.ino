/***************************************************************************************
   Screen_ACFT.ino  --  Aircraft screen  (EADI style)

   EADI GEOMETRY
   -------------
   The aircraft symbol is FIXED at screen centre (CX, CY), always horizontal.
   The ball moves behind it:
     Ball centre:  BCX = CX - pitchPx*sinR
                   BCY = CY + pitchPx*cosR
   The horizon passes through (BCX, BCY), tilted at roll angle R.
   Horizon line equation:  sinR*x - cosR*y = K
     where K = sinR*CX - cosR*CY - pitchPx  (independent of roll)
   Sky side:    sinR*x - cosR*y > K
   Ground side: sinR*x - cosR*y <= K

   The perpendicular distance from (CX,CY) to the horizon = pitchPx always.
   At lad_p=pitch: rung foot = (CX,CY) exactly at all roll angles.

   PITCH LADDER
   ------------
   Rung at lad_p degrees:
     foot = (BCX + lad_p*SCALE*sinR,  BCY - lad_p*SCALE*cosR)
   Rung line direction = (cosR, sinR)  (parallel to horizon).
   Sky-ward normal = (sinR, -cosR).

   DISC
   ----
   Fixed on screen, centred at (CX, CY), radius R.

   AUTOPILOT TARGETS (Information Display 1, 1.28.0; Expansion_Module_Spec §8.4, E-23)
   -----------------
   While an aircraft mode is engaged, the master sends this unit the aircraft frame, and
   each engaged mode's target is drawn in sky blue, the colour the consoles give a target:
     ALT   under the ALT.SL label (not while the row shows radar altitude)
     IAS   under the IAS label; MACH there too, as "M0.80"
     HDG   a triangle on the heading tape
     V/S   a bracket on the VSI
     ATT   a triangle on the pitch tape
   The engaged modes are in the title bar (updateApFma). Nothing changes otherwise.
****************************************************************************************/
#include "KCMk1_InfoDisp.h"


// ── Geometry ──────────────────────────────────────────────────────────────────────────
// ONE PFD, ONE SET OF NUMBERS. This screen, SPACECRAFT and the shared EADIBall renderer
// all draw the same instrument, so they have to agree pixel for pixel about where the
// disc, the tapes and the value boxes sit. They used to say so three times over, each
// re-deriving the whole layout from its own copy of CX/CY/R -- 84 constants that were
// equal only because nobody had yet edited one of the three. The comments had already
// drifted: seven of them still quoted values from before the disc was enlarged, and two
// layout decisions in this repo were made off those stale numbers and came out wrong.
//
// EADIBall.ino now holds the single definition. The ACFT_* names below are kept, as
// aliases, so this screen's own chrome still reads in its own vocabulary -- but there is
// nothing left here that can disagree with the renderer.
static const int16_t  ACFT_CX        = EADI_CX;
static const int16_t  ACFT_CY        = EADI_CY;
static const int16_t  ACFT_R         = EADI_R;      // sized so the derived panel
                                                    //   (PANEL_X = CX+R+29) lands at x=580,
                                                    //   giving a 360px readout panel that
                                                    //   matches the reticle/launch screens
static const float    ACFT_SCALE     = EADI_SCALE;  // R/30 px/deg

// ── Right panel geometry ───────────────────────────────────────────────────────────────
// Panel left = HDG tape right + 2. HDG tape right = CX + (R*2+54)/2 = 345+233 = 578.
static const int16_t  ACFT_PANEL_X       = ACFT_CX - (ACFT_R*2+54)/2 + (ACFT_R*2+54) + 2; // 580
static const int16_t  ACFT_PANEL_RIGHT   = CONTENT_W;   // 940 — dividers/buttons reach x=939,
                                                        //   abutting the sidebar divider at x=940
static const int16_t  ACFT_PANEL_W       = ACFT_PANEL_RIGHT - ACFT_PANEL_X;  // 360 (= reticle panel)
static const uint8_t  ACFT_PANEL_NR      = 8;

// ── Right panel state ──────────────────────────────────────────────────────────────────
// Cache managed by rowCache[screen_ACFT] / printState[screen_ACFT] slots 0-11.
// No additional state variables needed — printValue handles dirty detection.



// ── Per-frame state ───────────────────────────────────────────────────────────────────

static float    _acftPrevPitch   = -9999.0f;
static float    _acftPrevRoll    = -9999.0f;

static bool     _acftFullRedrawNeeded = true;
static bool     _acftTrimShown        = false;   // TRIM flag is on screen (reset by chrome)


// ── Row 0: the altimeter, and when radar altitude takes it over ───────────────────────
// This screen had no barometric altitude at all. Row 0 was Alt.Rdr full-time, and its
// partner does not cover for it -- NAVIGATION carries Trk, Drift, Brg, Dist, V.Close,
// T+Int and Hdg -- so you could fly a KSP aeroplane on this controller and read your
// clearance over the ridge you were about to hit, but never the altitude you were
// cruising at.
//
// Real practice is the other way round and settles both halves at once. The PFD's
// altitude tape is barometric, always, on every aircraft built since the basic T; radio
// altitude is a separate and strictly conditional readout, appearing on the A320 only
// below 2,500 ft and stepping its resolution up as the ground comes closer (10 ft, then
// 5 ft below 50 ft, then 1 ft below 10 ft). It exists for the last few hundred metres,
// not the cruise.
//
// So row 0 is Alt.SL, handing over to Alt.Rdr below the switch height, with the same
// hysteresis idiom the SPACECRAFT rows use and the same pilot override.
//
// ONE DELIBERATE DEPARTURE. The A320 turns radio altitude amber below 400 ft. Not copied:
// this panel reserves yellow for caution, and a normal landing would paint the row yellow
// every single time -- the always-on alarm that teaches a pilot to ignore the colour.
// It is the same objection that kept V.Vrt out of the alarm tiers on SPACECRAFT row 5.
// The existing radar-altitude alarm tiers stay, because those are a real GPWS-style
// alarm about ground proximity rather than a mode annunciation.
ModeOverride _acftAltRefOverride;
static int8_t _acftChipShown = -1;   // -1 unknown, 0 auto-SL, 1 auto-RDR, 2 held-SL, 3 held-RDR
static int8_t _acftPrevAltRef = -1;   // last label painted on row 0 (-1 = none yet)
// IAS trend state. Up here rather than beside _acftDrawIasTrend because chromeScreen_ACFT
// resets it, and the Arduino builder hoists prototypes but not variables.
static float    _acftTrendPrevIas = -9999.0f;
static uint32_t _acftTrendPrevMs  = 0;
static float    _acftTrendAccel   = 0.0f;   // m/s^2, smoothed
static int8_t   _acftTrendShown   = 0;      // -3..+3, 0 = nothing drawn

static bool _acftAutoRdr() {
    // Hysteresis so the row cannot chatter while levelling off at the switch height.
    static bool rdr = false;
    const float a = state.radarAlt;
    if (rdr) { if (a > ACFT_ALT_RDR_OFF_M) rdr = false; }
    else     { if (a < ACFT_ALT_RDR_ON_M)  rdr = true;  }
    return rdr;
}

// true = show radar altitude.
static bool _acftAltRef() { return modeResolve(_acftAltRefOverride, _acftAutoRdr()); }

// ── Autopilot targets (E-23) ──────────────────────────────────────────────────────────
static inline bool _acftAp() { return (state.hpFlags & 0x01) != 0; }
static inline bool _acftApAtt() { return _acftAp() && state.hpPitchMode == 1; }
static inline bool _acftApVs()  { return _acftAp() && state.hpPitchMode == 3; }
static inline bool _acftApAlt() { return _acftAp() && state.hpPitchMode == 4; }
static inline bool _acftApHdg() { return _acftAp() && state.hpLatMode == 2; }
static String _acftTgtShown[2];   // rows 0 and 2: the target under the label (reset by chrome)


// Vertical speed is coloured on POWERED DESCENT's landing tiers (caution below -5 m/s,
// alarm below -8) only when the aircraft is on an approach: gear down, or below the
// radar-altimeter handover height. In cruise a normal descent runs well past both, and
// an always-on alarm is the one that teaches a pilot to ignore the colour.
static bool _acftLandingTiers() { return state.gear_on || _acftAutoRdr(); }

// Radar altitude with resolution rising as the ground approaches, the way a real radio
// altimeter reads. Metric equivalents of the A320's 10 ft / 5 ft / 1 ft steps.
static String _acftFmtRdr(float m) {
    char buf[16];
    if (m < 10.0f)       snprintf(buf, sizeof(buf), "%.1f m", (double)m);
    else if (m < 100.0f) snprintf(buf, sizeof(buf), "%d m", (int)lroundf(m));
    else                 snprintf(buf, sizeof(buf), "%d m", ((int)lroundf(m / 5.0f)) * 5);
    return String(buf);
}

void acftToggleAltRef() {
    modeToggle(_acftAltRefOverride, _acftAutoRdr());
    _acftChipShown = -1;
}






// Scanline fill, aircraft symbol, and disc clip are shared with SCFT — see EADIBall.ino
// (eadiDrawScanline / eadiDrawAircraftSymbol / eadiClipToDisk).








// ── ADI marker state (ball-side tracking — separate from tape-side state) ─────────────
// When any of these changes meaningfully, the ball must be redrawn so markers can be
// repositioned. Ball markers are drawn as the last layer of the ball (just before the
// aircraft symbol), so they're naturally wiped and re-rendered on any ball redraw.
static float _acftPrevHeadingBall    = -9999.0f;
static float _acftPrevVelHdgBall     = -9999.0f;
static float _acftPrevVelPitchBall   = -9999.0f;
static float _acftPrevMnvrHdgBall    = -9999.0f;
static float _acftPrevMnvrPitchBall  = -9999.0f;
static float _acftPrevTgtHdgBall     = -9999.0f;
static float _acftPrevTgtPitchBall   = -9999.0f;
static bool  _acftPrevMnvrActiveBall = false;
static bool  _acftPrevTgtAvailBall   = false;





// ── Roll indicator state ──────────────────────────────────────────────────────────────
static int16_t  _acftPrevRollReadout   = -9999;      // last drawn roll readout (integer degrees)
static uint16_t _acftPrevRollReadoutFg = 0;          // last drawn foreground colour

// ── Pitch readout state ───────────────────────────────────────────────────────────────


// Roll readout — geometry is EADI_ROLL_* in EADIBall.ino, which is what actually draws
// it. This screen only chooses the colour.

// Update the roll numeric readout — aircraft applies roll warn/alarm colouring (unlike
// spacecraft). Scaffolding/geometry live in the shared eadiUpdateRollReadout().
static void _acftUpdateRollReadout(KCM_TFT &tft, float roll) {
    float    absRoll = fabsf(roll);
    uint16_t fg = (absRoll > ROLL_ALARM_DEG) ? TFT_WHITE      :
                  (absRoll > ROLL_WARN_DEG)  ? TFT_YELLOW     : TFT_DARK_GREEN;
    uint16_t bg = (absRoll > ROLL_ALARM_DEG) ? TFT_RED        : TFT_BLACK;
    eadiUpdateRollReadout(tft, roll, fg, bg,
                          _acftPrevRollReadout, _acftPrevRollReadoutFg);
}

// ── Pitch tape ────────────────────────────────────────────────────────────────────────
// Shared availability state (also used by heading tape)
// Vertical tape on the left side of the disc. Same scale as the pitch ladder.
// ±30° visible, ticks at every 5° (minor) and 10° (major).
// Current value box centred on disc centre (pitch=0 line).
// Markers: left-pointing triangles on the right edge for vel/tgt/mnvr pitch.

// Only the outer frame and the value box are drawn here (in chromeScreen_ACFT); the
// ticks, labels, markers and suppress zone belong to eadiDrawPitchTape.
static const int16_t  ACFT_PTAPE_W       = EADI_PTAPE_W;       // 36
static const int16_t  ACFT_PTAPE_X       = EADI_PTAPE_X;       // 76
static const int16_t  ACFT_PTAPE_Y       = EADI_PTAPE_Y;       // 94  — top of disc
static const int16_t  ACFT_PTAPE_H       = EADI_PTAPE_H;       // 420 — bottom meets the HDG tape
static const int16_t  ACFT_PTAPE_BOX_W   = EADI_PTAPE_BOX_W;   // 68
static const int16_t  ACFT_PTAPE_BOX_H   = EADI_PTAPE_BOX_H;   // 38
static const int16_t  ACFT_PTAPE_BOX_X   = EADI_PTAPE_BOX_X;   // 44
static const int16_t  ACFT_PTAPE_BOX_Y   = EADI_PTAPE_BOX_Y;   // 281 — centred on pitch = 0

// State
static float   _acftPrevPitch2      = -9999.0f;   // pitch tape (distinct from ball state)
static int16_t _acftPrevPitchBox    = -9999;
static float   _acftPrevVelPitch    = -9999.0f;

// Draw/update the pitch value box — delegated to the shared helper (see EADIBall.ino).
static void _acftUpdatePitchBox(KCM_TFT &tft, float pitch) {
    eadiUpdatePitchBox(tft, pitch, _acftPrevPitchBox);
}

// Draw the full pitch tape. Aircraft markers: surface velocity pitch only — no target or
// maneuver markers. Scaffolding lives in the shared helper.
static void _acftDrawPitchTape(KCM_TFT &tft, float pitch) {
    EadiTapeMarker mk[2] = { { state.srfVelPitch, TFT_NEON_GREEN }, { state.hpAtt, TFT_SKY } };
    eadiDrawPitchTape(tft, pitch, mk, _acftApAtt() ? 2 : 1);   // + the ATT target (E-23)
}

static float _acftPrevAttBug = -9999.0f;   // the ATT target drawn, -9999 = none

// Update pitch tape — redraws when pitch, velocity pitch or the ATT target changes.
static void _acftUpdatePitchTape(KCM_TFT &tft, float pitch) {
    const float bug = _acftApAtt() ? state.hpAtt : -9999.0f;
    bool dirty = fabsf(pitch - _acftPrevPitch2)                        >= 0.2f
              || fabsf(state.srfVelPitch - _acftPrevVelPitch)          >= 0.2f
              || fabsf(bug - _acftPrevAttBug)                          >= 0.2f;

    if (dirty) {
        _acftDrawPitchTape(tft, pitch);
        _acftPrevPitch2   = pitch;
        _acftPrevVelPitch = state.srfVelPitch;
        _acftPrevAttBug   = bug;
    }
    _acftUpdatePitchBox(tft, pitch);
}

// ── Heading tape state ────────────────────────────────────────────────────────────────
static float   _acftPrevHeading    = -9999.0f;
static int16_t _acftPrevHdgBox     = -9999;
static float   _acftPrevVelHdg     = -9999.0f;

// ── Heading tape geometry ─────────────────────────────────────────────────────────────
// As above: frame and box only. Ticks, labels, markers and the suppress zone are
// eadiDrawHeadingTape's.
static const int16_t  ACFT_HDG_TAPE_W    = EADI_HDG_TAPE_W;    // 466 — ±35° visible
static const int16_t  ACFT_HDG_TAPE_X    = EADI_HDG_TAPE_X;    // 112
static const int16_t  ACFT_HDG_TAPE_Y    = EADI_HDG_TAPE_Y;    // 514 — 8 px below the disc
static const int16_t  ACFT_HDG_TAPE_H    = EADI_HDG_TAPE_H;    // 32
static const int16_t  ACFT_HDG_BOX_W     = EADI_HDG_BOX_W;     // 72
static const int16_t  ACFT_HDG_BOX_H     = EADI_HDG_BOX_H;     // 40 — 8 px taller than the tape,
static const int16_t  ACFT_HDG_BOX_X     = EADI_HDG_BOX_X;     //   so its bottom border sits
static const int16_t  ACFT_HDG_BOX_Y     = EADI_HDG_BOX_Y;     //   outside the fill and can't flicker

// Draw/update the heading number box — delegated to the shared helper (see EADIBall.ino).
static void _acftUpdateHdgBox(KCM_TFT &tft, float hdg) {
    eadiUpdateHdgBox(tft, hdg, _acftPrevHdgBox);
}

// Draw the full heading tape. Aircraft markers: surface velocity heading only — no target
// or maneuver markers. Scaffolding lives in the shared helper, which also forces
// _acftPrevHdgBox to -1 (the fill blackens the box interior).
static void _acftDrawHeadingTape(KCM_TFT &tft, float hdg) {
    EadiTapeMarker mk[2] = { { state.srfVelHeading, TFT_NEON_GREEN }, { state.hpHdg, TFT_SKY } };
    eadiDrawHeadingTape(tft, hdg, _acftPrevHdgBox, mk, _acftApHdg() ? 2 : 1);   // + the HDG target (E-23)
}

static float _acftPrevHdgBug = -9999.0f;   // the HDG target drawn, -9999 = none

// Update heading — tape redraws when heading, velocity heading or the HDG target changes.
static void _acftUpdateHeadingTape(KCM_TFT &tft, float hdg) {
    const float bug = _acftApHdg() ? state.hpHdg : -9999.0f;
    bool dirty = fabsf(hdg - _acftPrevHeading)                     >= 0.5f
              || fabsf(state.srfVelHeading - _acftPrevVelHdg)      >= 0.5f
              || fabsf(bug - _acftPrevHdgBug)                      >= 0.5f;

    if (dirty) {
        _acftDrawHeadingTape(tft, hdg);
        _acftPrevHeading = hdg;
        _acftPrevVelHdg  = state.srfVelHeading;
        _acftPrevHdgBug  = bug;
    }
    _acftUpdateHdgBox(tft, hdg);
}




// ── Screen chrome ─────────────────────────────────────────────────────────────────────

// ── VSI, slip ball, AoA arc ───────────────────────────────────────────────────────────

// VSI tape — vertical velocity bar, left strip, zero at ACFT_CY
static const int16_t VSI_X       = 2;
static const int16_t VSI_BAR_W   = 18;
static const int16_t VSI_ZERO_Y  = ACFT_CY;
static const int16_t VSI_TICK_X0 = VSI_X + VSI_BAR_W;
static float   _acftPrevVSI      = -9999.0f;

static const int16_t VSI_LABEL_H  = 62;   // height reserved at bottom for "VSI" label (Roboto_Black_16 rotated)

static void _acftDrawVSIChrome(KCM_TFT &tft) {
    tft.drawLine(VSI_TICK_X0 + 1, TITLE_TOP, VSI_TICK_X0 + 1, SCREEN_H - 1, TFT_GREY);
    tft.drawLine(VSI_X, VSI_ZERO_Y,     VSI_TICK_X0 + 10, VSI_ZERO_Y,     TFT_LIGHT_GREY);
    tft.drawLine(VSI_X, VSI_ZERO_Y + 1, VSI_TICK_X0 + 10, VSI_ZERO_Y + 1, TFT_LIGHT_GREY);
    tft.setFont(Roboto_Black_12);
    for (int16_t v = -30; v <= 30; v += 5) {
        if (v == 0) continue;
        int16_t ty = VSI_ZERO_Y - (int16_t)(v * ACFT_SCALE);
        if (ty < TITLE_TOP + 2 || ty > SCREEN_H - VSI_LABEL_H - 4) continue;
        bool major = (v % 10 == 0);
        tft.drawLine(VSI_TICK_X0, ty, VSI_TICK_X0 + (major ? 10 : 6), ty,
                     major ? TFT_LIGHT_GREY : TFT_GREY);
        if (major) {
            tft.setTextColor(TFT_LIGHT_GREY, TFT_BLACK);  // grey, matching pitch/hdg tapes
            tft.setCursor(VSI_TICK_X0 + 12, ty - 6);
            char lbl[4]; snprintf(lbl, sizeof(lbl), "%d", abs(v));
            tft.print(lbl);
        }
    }
    // "VSI" label — vertical, in bar at bottom, matching Pitch/Hdg label style
    drawVerticalText(tft, VSI_X, SCREEN_H - VSI_LABEL_H, VSI_BAR_W, VSI_LABEL_H,
                     &Roboto_Black_16, "VSI", TFT_WHITE, TFT_BLACK);
}

static float _acftPrevVsBug = -9999.0f;   // the V/S target drawn, -9999 = none

static void _acftUpdateVSI(KCM_TFT &tft, float vVrt) {
    const float bug = _acftApVs() ? state.hpVs : -9999.0f;
    if (fabsf(vVrt - _acftPrevVSI) < 0.1f && fabsf(bug - _acftPrevVsBug) < 0.1f) return;
    _acftPrevVSI = vVrt;
    _acftPrevVsBug = bug;
    float clamped = constrain(vVrt, -30.0f, 30.0f);
    int16_t fillH = (int16_t)fabsf(clamped * ACFT_SCALE);
    // Clear bar area — stop VSI_LABEL_H px short of bottom to preserve "VSI" label
    int16_t barTop = TITLE_TOP;
    int16_t barH   = SCREEN_H - TITLE_TOP - VSI_LABEL_H;
    tft.fillRect(VSI_X, barTop, VSI_BAR_W, barH, TFT_BLACK);
    if (fillH > 0) {
        uint16_t col = !_acftLandingTiers()        ? TFT_DARK_GREEN :
                       (vVrt < LNDG_VVRT_ALARM_MS) ? TFT_RED :
                       (vVrt < LNDG_VVRT_WARN_MS)  ? TFT_YELLOW : TFT_DARK_GREEN;
        int16_t fillY = (clamped > 0.0f) ? VSI_ZERO_Y - fillH : VSI_ZERO_Y + 2;
        // Clamp fill to bar area (don't paint over label)
        int16_t fillBot = fillY + fillH;
        int16_t barBot  = SCREEN_H - VSI_LABEL_H;
        if (fillBot > barBot) fillH = barBot - fillY;
        if (fillH > 0) tft.fillRect(VSI_X, fillY, VSI_BAR_W, fillH, col);
    }
    tft.drawLine(VSI_X, VSI_ZERO_Y,     VSI_TICK_X0 + 10, VSI_ZERO_Y,     TFT_LIGHT_GREY);
    tft.drawLine(VSI_X, VSI_ZERO_Y + 1, VSI_TICK_X0 + 10, VSI_ZERO_Y + 1, TFT_LIGHT_GREY);
    // The V/S target (E-23): a sky bracket across the bar, pinned at the bar's ends.
    if (bug > -9000.0f) {
        const int16_t by = VSI_ZERO_Y - (int16_t)(constrain(bug, -30.0f, 30.0f) * ACFT_SCALE);
        const int16_t y  = constrain(by, (int16_t)(TITLE_TOP + 3), (int16_t)(SCREEN_H - VSI_LABEL_H - 4));
        tft.drawRect(VSI_X, y - 3, VSI_BAR_W, 7, TFT_SKY);
        tft.drawRect(VSI_X + 1, y - 2, VSI_BAR_W - 2, 5, TFT_SKY);
    }
}

// Slip ball — short strip pinned to the bottom of the screen, same x/width as the
// heading tape and the same HEIGHT as the heading tape. Centred on ACFT_CX.
static const int16_t SLIP_X       = ACFT_HDG_TAPE_X;
static const int16_t SLIP_W       = ACFT_HDG_TAPE_W;
static const int16_t SLIP_H       = ACFT_HDG_TAPE_H;                     // 32 — matches HDG tape
static const int16_t SLIP_Y       = SCREEN_H - 1 - SLIP_H;               // 567 — bottom border on row 598
                                                                         //   (row 599 is lost to overscan)
static const int16_t SLIP_BALL_R  = SLIP_H * 2 / 5;                      // 12 → 25px dia ≈ 80% of height
static const int16_t SLIP_CY      = SLIP_Y + SLIP_H / 2;
static const float   SLIP_SCALE   = (float)(SLIP_W / 2 - SLIP_BALL_R - 4) / 20.0f;
static int16_t _acftPrevSlipX     = 9999;

static void _acftDrawSlipChrome(KCM_TFT &tft) {
    tft.drawRect(SLIP_X, SLIP_Y, SLIP_W, SLIP_H, TFT_GREY);

    int16_t m5  = (int16_t)(SLIP_WARN_DEG  * SLIP_SCALE);
    int16_t m10 = (int16_t)(10.0f          * SLIP_SCALE);
    int16_t m15 = (int16_t)(SLIP_ALARM_DEG * SLIP_SCALE);

    // Range reference ticks at ±5, ±10, ±15 — drawn in the light-grey label colour
    // (matching the numeric labels), inset 1px from the top/bottom borders.
    const int16_t TLEN = 7;   // 80% of the previous 9px height
    int16_t topY0 = SLIP_Y + 1,              topY1 = SLIP_Y + 1 + TLEN;
    int16_t botY1 = SLIP_Y + SLIP_H - 2,     botY0 = botY1 - TLEN;
    const int markDx[] = { -m15, -m10, -m5, m5, m10, m15 };  // int: unary minus promotes
    for (uint8_t i = 0; i < 6; i++) {
        int16_t mx = ACFT_CX + markDx[i];
        tft.drawLine(mx, topY0, mx, topY1, TFT_LIGHT_GREY);
        tft.drawLine(mx, botY0, mx, botY1, TFT_LIGHT_GREY);
    }

    // Signed numeric labels centred above each tick, in the clear space above the
    // strip. All drawn in the standard light-grey label colour (not the tick colour).
    tft.setFont(Roboto_Black_12);
    const char *markTxt[] = { "-15", "-10", "-5", "+5", "+10", "+15" };
    int16_t lblY = SLIP_Y - 16;
    tft.setTextColor(TFT_LIGHT_GREY, TFT_BLACK);
    for (uint8_t i = 0; i < 6; i++) {
        int16_t mx = ACFT_CX + markDx[i];
        int16_t w  = getFontStringWidth(&Roboto_Black_12, markTxt[i]);
        tft.setCursor(mx - w / 2, lblY);
        tft.print(markTxt[i]);
    }

    // "SLIP" label — right-justified in the space left of the strip, matching the
    // Pitch/Hdg label style
    textRight(tft, &Roboto_Black_24,
               VSI_TICK_X0 + 2, SLIP_Y, SLIP_X - VSI_TICK_X0 - 2, SLIP_H,
               "SLIP", TFT_WHITE, TFT_BLACK);
}

static void _acftUpdateSlipBall(KCM_TFT &tft, float slip) {
    float sc = constrain(slip, -20.0f, 20.0f);
    int16_t ballX = ACFT_CX + (int16_t)(sc * SLIP_SCALE);
    ballX = constrain(ballX, SLIP_X + SLIP_BALL_R + 2, SLIP_X + SLIP_W - SLIP_BALL_R - 2);
    if (_acftPrevSlipX != 9999 && abs(ballX - _acftPrevSlipX) <= 1) return;
    if (_acftPrevSlipX != 9999)
        tft.fillCircle(_acftPrevSlipX, SLIP_CY, SLIP_BALL_R + 1, TFT_BLACK);
    _acftDrawSlipChrome(tft);
    float absSlip = fabsf(slip);
    uint16_t col = (absSlip > SLIP_ALARM_DEG) ? TFT_RED :
                   (absSlip > SLIP_WARN_DEG)  ? TFT_YELLOW : TFT_DARK_GREEN;
    tft.fillCircle(ballX, SLIP_CY, SLIP_BALL_R, col);
    tft.drawCircle(ballX, SLIP_CY, SLIP_BALL_R, TFT_LIGHT_GREY);
    _acftPrevSlipX = ballX;
}

// ── AoA arc indicator ────────────────────────────────────────────────────────────────
// Solid arc on the left bezel. Zero AoA = 9 o'clock (180°).
// Arc angle = AOA_ZERO_DEG + aoa (see _acftUpdateAoAArc), so POSITIVE AoA (nose above
// velocity) INCREASES the screen angle from 180° toward 205°.
// Arc spans AOA_ANG_LO..AOA_ANG_HI in screen-angle degrees.
// Safe range: stays clear of bank=±60 roll ticks (which live at 210° and 330°).
// Drawn as solid colour bands using fillTriangle pairs — no float drift, no gaps.
static const int16_t  AOA_R_INNER  = ACFT_R + 4;    // 210 — just outside the bezel (R+2)
static const int16_t  AOA_R_OUTER  = ACFT_R + 18;   // 224 — 14 px band
static const float    AOA_ZERO_DEG = 180.0f;         // 9 o'clock
static const int16_t  AOA_ANG_LO   = 155;            // low screen angle  (= AoA -25°)
static const int16_t  AOA_ANG_HI   = 205;            // high screen angle (= AoA +25°)
// AoA thresholds in arc-angle space (1:1 scale: 1° AoA = 1° arc)
// Positive AoA → arc angle increases from 180°
// warn zone:  arc 190°..200°  (AoA +10°..+20°)
// alarm zone: arc 200°..205°  (AoA +20°..+25°)
// (negative AoA occupies 180°..155° symmetrically)

// Precomputed integer-degree cos/sin table for the arc range (155..206 inclusive)
static const uint8_t  AOA_STEPS     = (uint8_t)(AOA_ANG_HI - AOA_ANG_LO + 2); // 52 entries
static int16_t _aoaIX[AOA_STEPS];   // inner x at each degree
static int16_t _aoaIY[AOA_STEPS];   // inner y
static int16_t _aoaOX[AOA_STEPS];   // outer x
static int16_t _aoaOY[AOA_STEPS];   // outer y
static bool    _aoaTableReady = false;

static void _aoaBuildTable() {
    if (_aoaTableReady) return;
    for (uint8_t i = 0; i < AOA_STEPS; i++) {
        float rad = (AOA_ANG_LO + (int16_t)i) * DEG_TO_RAD;
        float ca = cosf(rad), sa = sinf(rad);
        _aoaIX[i] = (int16_t)(ACFT_CX + AOA_R_INNER * ca);
        _aoaIY[i] = (int16_t)(ACFT_CY + AOA_R_INNER * sa);
        _aoaOX[i] = (int16_t)(ACFT_CX + AOA_R_OUTER * ca);
        _aoaOY[i] = (int16_t)(ACFT_CY + AOA_R_OUTER * sa);
    }
    _aoaTableReady = true;
}

// Fill a solid arc segment [degLo..degHi] with colour col.
// Uses fillTriangle pairs on precomputed integer-degree vertices — no gaps, no drift.
static void _aoaFillSegment(KCM_TFT &tft, int16_t degLo, int16_t degHi, uint16_t col) {
    for (int16_t d = degLo; d < degHi; d++) {
        uint8_t i = (uint8_t)(d - AOA_ANG_LO);
        tft.fillTriangle(_aoaIX[i], _aoaIY[i], _aoaOX[i], _aoaOY[i],
                         _aoaOX[i+1], _aoaOY[i+1], col);
        tft.fillTriangle(_aoaIX[i], _aoaIY[i], _aoaIX[i+1], _aoaIY[i+1],
                         _aoaOX[i+1], _aoaOY[i+1], col);
    }
}

// Draw the full arc background (chrome). Call once on screen entry.
// Orientation: 155° = lower arc (7 o'clock) = NEGATIVE AoA
//              180° = exact left  (9 o'clock) = zero AoA
//              205° = upper arc (11 o'clock)  = HIGH POSITIVE AoA
// So warn/alarm zones must be at the HIGH end of the angle range.
static void _acftDrawAoAChrome(KCM_TFT &tft) {
    _aoaBuildTable();
    // Zone boundaries derived from config thresholds — stays in sync with text field colours
    int16_t warnAng  = (int16_t)(AOA_ZERO_DEG + AOA_WARN_DEG);   // 180+10 = 190
    int16_t alarmAng = (int16_t)(AOA_ZERO_DEG + AOA_ALARM_DEG);  // 180+20 = 200
    // Grey base covers full arc, coloured zones painted on top
    _aoaFillSegment(tft, AOA_ANG_LO,  AOA_ANG_HI, TFT_DARK_GREY);
    _aoaFillSegment(tft, warnAng,      alarmAng,    TFT_YELLOW);
    _aoaFillSegment(tft, alarmAng,     AOA_ANG_HI,  TFT_RED);
    // Zero tick — white radial at 180°, drawn last
    uint8_t zi = (uint8_t)(180 - AOA_ANG_LO);
    tft.drawLine(_aoaIX[zi], _aoaIY[zi], _aoaOX[zi], _aoaOY[zi], TFT_WHITE);

    // "AOA" label centred just below the arc's lower end. The arc spans 155..205°
    // at radius R+18, so its lowest point is at y = CY + (R+18)*sin(25°) ≈ CY+92.
    // Place the label ~4px below that, in the clear slot between the pitch tape
    // (right edge 118) and the ball's left rim.
    textCenter(tft, &Roboto_Black_20,
               ACFT_CX - ACFT_R - 25, ACFT_CY + 100, 50, 26,
               "AOA", TFT_WHITE, TFT_BLACK);
}

// Pointer state — tracked in integer degrees to avoid float drift
static int16_t _acftPrevAoADeg = INT16_MIN;

// Restore background colour at a ±1° band around arcDeg
static void _aoaErasePointer(KCM_TFT &tft, int16_t arcDeg) {
    int16_t lo = max((int16_t)AOA_ANG_LO, (int16_t)(arcDeg - 1));
    int16_t hi = min((int16_t)(AOA_ANG_HI - 1), (int16_t)(arcDeg + 1));
    for (int16_t d = lo; d < hi; d++) {
        // Positive AoA = higher screen angle (d > 180). Only positive side has warn/alarm.
        int16_t aoaDeg = d - (int16_t)AOA_ZERO_DEG;
        uint16_t col = (aoaDeg >= (int16_t)AOA_ALARM_DEG) ? TFT_RED :
                       (aoaDeg >= (int16_t)AOA_WARN_DEG)  ? TFT_YELLOW : TFT_DARK_GREY;
        _aoaFillSegment(tft, d, d + 1, col);
    }
    // Restore zero tick if erased
    if (arcDeg >= 179 && arcDeg <= 181) {
        uint8_t zi = (uint8_t)(180 - AOA_ANG_LO);
        tft.drawLine(_aoaIX[zi], _aoaIY[zi], _aoaOX[zi], _aoaOY[zi], TFT_WHITE);
    }
}

// Draw pointer — 1° wide (≈3px at outer edge), bold white fill
static void _aoaDrawPointer(KCM_TFT &tft, int16_t arcDeg) {
    int16_t lo = max((int16_t)AOA_ANG_LO,       arcDeg);
    int16_t hi = min((int16_t)(AOA_ANG_HI - 1), (int16_t)(arcDeg + 1));
    _aoaFillSegment(tft, lo, hi, TFT_WHITE);
}

static void _acftUpdateAoAArc(KCM_TFT &tft, float aoa) {
    _aoaBuildTable();
    // Positive AoA → higher screen angle (toward 205° = 11 o'clock = upper arc)
    float arcF = AOA_ZERO_DEG + constrain(aoa, (float)(AOA_ANG_LO - 180), (float)(AOA_ANG_HI - 180));
    int16_t arcDeg = (int16_t)roundf(arcF);
    arcDeg = (int16_t)constrain((int32_t)arcDeg, (int32_t)AOA_ANG_LO, (int32_t)(AOA_ANG_HI - 1));

    if (arcDeg == _acftPrevAoADeg) return;

    // Erase old pointer
    if (_acftPrevAoADeg != INT16_MIN)
        _aoaErasePointer(tft, _acftPrevAoADeg);

    // Draw new pointer
    _aoaDrawPointer(tft, arcDeg);
    _acftPrevAoADeg = arcDeg;
}




// ── Screen update ─────────────────────────────────────────────────────────────────────

static void chromeScreen_ACFT(KCM_TFT &tft) {
    _acftTrimShown = false;
    _acftTgtShown[0] = _acftTgtShown[1] = String("\x01");
    _acftPrevAttBug = _acftPrevHdgBug = _acftPrevVsBug = -9999.0f;
    _acftChipShown  = -1;
    _acftPrevAltRef = -1;
    _acftTrendPrevIas = -9999.0f;
    _acftTrendAccel = 0.0f;
    _acftTrendShown = 0;
    eadiBallResetState();
    _acftFullRedrawNeeded      = true;
    eadiResetRollIndicator();
    _acftPrevRollReadout       = -9999;
    _acftPrevRollReadoutFg     = 0;
    _acftPrevPitch2            = -9999.0f;
    _acftPrevPitchBox          = -9999;
    _acftPrevVelPitch          = -9999.0f;
    _acftPrevHeading           = -9999.0f;
    _acftPrevHdgBox            = -9999;
    _acftPrevVelHdg            = -9999.0f;
    // Panel values reset via rowCache invalidation (row cache cleared on screen switch)
    // Ball delta-fill state (chord table, dirty bitmaps, prev horizon) reset above.
    _acftPrevPitch        = -9999.0f;
    _acftPrevRoll         = -9999.0f;
    _acftPrevVSI          = -9999.0f;
    _acftPrevSlipX        = 9999;
    _acftPrevAoADeg       = INT16_MIN;

    // Ball-side marker trackers (distinct from tape-side; see _acftDrawAdiMarker)
    _acftPrevHeadingBall       = -9999.0f;
    _acftPrevVelHdgBall        = -9999.0f;
    _acftPrevVelPitchBall      = -9999.0f;
    _acftPrevMnvrHdgBall       = -9999.0f;
    _acftPrevMnvrPitchBall     = -9999.0f;
    _acftPrevTgtHdgBall        = -9999.0f;
    _acftPrevTgtPitchBall      = -9999.0f;
    _acftPrevMnvrActiveBall    = false;
    _acftPrevTgtAvailBall      = false;

    // Bezel ring
    tft.drawCircle(ACFT_CX, ACFT_CY, ACFT_R,     TFT_LIGHT_GREY);
    tft.drawCircle(ACFT_CX, ACFT_CY, ACFT_R + 1, TFT_WHITE);
    tft.drawCircle(ACFT_CX, ACFT_CY, ACFT_R + 2, TFT_DARK_GREY);

    // Bank scale tick marks outside the disc circumference (upper arc)
    static const int16_t ticks[] = {-60,-45,-30,-20,-10,0,10,20,30,45,60};
    for (uint8_t i = 0; i < 11; i++) eadiDrawBankTick(tft, ticks[i]);

    // Labels at ±30° and ±60° — drawn at R+28 along the tick radial (Roboto_Black_16)
    static const int16_t labelTicks[] = {-60, -30, 30, 60};
    for (uint8_t i = 0; i < 4; i++) eadiDrawBankLabel(tft, labelTicks[i]);

    // Heading box border
    tft.drawRect(ACFT_HDG_BOX_X, ACFT_HDG_BOX_Y, ACFT_HDG_BOX_W, ACFT_HDG_BOX_H, TFT_LIGHT_GREY);

    // Pitch tape chrome — value box border and three-sided tape border (top, right, bottom)
    tft.drawRect(ACFT_PTAPE_BOX_X, ACFT_PTAPE_BOX_Y, ACFT_PTAPE_BOX_W, ACFT_PTAPE_BOX_H, TFT_LIGHT_GREY);
    // Top, right, bottom lines — right and bottom drawn 1px inward to align with HDG tape borders
    tft.drawLine(ACFT_PTAPE_X - 1,                  ACFT_PTAPE_Y - 1,
                 ACFT_PTAPE_X + ACFT_PTAPE_W - 1,    ACFT_PTAPE_Y - 1, TFT_LIGHT_GREY);
    tft.drawLine(ACFT_PTAPE_X + ACFT_PTAPE_W - 1,    ACFT_PTAPE_Y - 1,
                 ACFT_PTAPE_X + ACFT_PTAPE_W - 1,    ACFT_PTAPE_Y + ACFT_PTAPE_H - 1, TFT_GREY);
    tft.drawLine(ACFT_PTAPE_X - 1,                  ACFT_PTAPE_Y + ACFT_PTAPE_H - 1,
                 ACFT_PTAPE_X + ACFT_PTAPE_W - 1,    ACFT_PTAPE_Y + ACFT_PTAPE_H - 1, TFT_LIGHT_GREY);

    // "PITCH" right-justified to right edge of pitch value box (box widened left
    // so the larger _24 label — 75px — fits without clipping the pitch value box)
    textRight(tft, &Roboto_Black_24,
              ACFT_PTAPE_BOX_X - 24, ACFT_PTAPE_Y - 32,
              ACFT_PTAPE_BOX_W + 24, 30,
              "PITCH", TFT_WHITE, TFT_BLACK);

    // Heading tape border — top (light grey) and two sides (darker), open at bottom
    tft.drawLine(ACFT_HDG_TAPE_X - 1, ACFT_HDG_TAPE_Y - 1,
                 ACFT_HDG_TAPE_X + ACFT_HDG_TAPE_W, ACFT_HDG_TAPE_Y - 1, TFT_LIGHT_GREY);
    tft.drawLine(ACFT_HDG_TAPE_X - 1, ACFT_HDG_TAPE_Y - 1,
                 ACFT_HDG_TAPE_X - 1, ACFT_HDG_TAPE_Y + ACFT_HDG_TAPE_H, TFT_GREY);
    tft.drawLine(ACFT_HDG_TAPE_X + ACFT_HDG_TAPE_W, ACFT_HDG_TAPE_Y - 1,
                 ACFT_HDG_TAPE_X + ACFT_HDG_TAPE_W, ACFT_HDG_TAPE_Y + ACFT_HDG_TAPE_H, TFT_GREY);

    // "HDG" right-justified to same right edge as "PITCH" label
    textRight(tft, &Roboto_Black_24,
              ACFT_PTAPE_BOX_X, ACFT_HDG_BOX_Y + ACFT_HDG_BOX_H / 2 - 15,
              ACFT_PTAPE_BOX_W, 30,
              "HDG", TFT_WHITE, TFT_BLACK);

    // ── VSI tape chrome ───────────────────────────────────────────────────────────────
    _acftDrawVSIChrome(tft);

    // ── Slip ball chrome ──────────────────────────────────────────────────────────────
    _acftDrawSlipChrome(tft);

    // ── AoA arc chrome ────────────────────────────────────────────────────────────────
    _acftDrawAoAChrome(tft);

    // ── Right panel chrome ─────────────────────────────────────────────────────────────
    // Vertical divider (2px) between ADI and panel
    tft.drawLine(ACFT_PANEL_X - 2, TITLE_TOP, ACFT_PANEL_X - 2, SCREEN_H - 1, TFT_GREY);
    tft.drawLine(ACFT_PANEL_X - 1, TITLE_TOP, ACFT_PANEL_X - 1, SCREEN_H - 1, TFT_GREY);

    static const tFont *PF = &Roboto_Black_28;   // label font — matches reticle/launch panels

    // Rows 0-3: single-width labels
    printDispChrome(tft, PF, ACFT_PANEL_X, rowYFor(0, ACFT_PANEL_NR), ACFT_PANEL_W, rowHFor(ACFT_PANEL_NR),
                    _acftAltRef() ? "ALT.RDR" : "ALT.SL", COL_LABEL, COL_BACK, COL_NO_BDR);
    _acftPrevAltRef = (int8_t)_acftAltRef();   // record what chrome just painted
    printDispChrome(tft, PF, ACFT_PANEL_X, rowYFor(1, ACFT_PANEL_NR), ACFT_PANEL_W, rowHFor(ACFT_PANEL_NR), "V.SRF",   COL_LABEL, COL_BACK, COL_NO_BDR);
    printDispChrome(tft, PF, ACFT_PANEL_X, rowYFor(2, ACFT_PANEL_NR), ACFT_PANEL_W, rowHFor(ACFT_PANEL_NR), "IAS",     COL_LABEL, COL_BACK, COL_NO_BDR);
    printDispChrome(tft, PF, ACFT_PANEL_X, rowYFor(3, ACFT_PANEL_NR), ACFT_PANEL_W, rowHFor(ACFT_PANEL_NR), "V.VRT",   COL_LABEL, COL_BACK, COL_NO_BDR);

    // Row 4: Ma | G split.
    // "MA", not "MACH" as ASCENT and RE-ENTRY use, and this is measured rather than
    // careless: these split cells are 180 px, "MACH" is 101 px at the value font and the
    // widest Mach reading is 95, which overflows by 26. Dropping a decimal does not save
    // it either. The abbreviation is forced by the cell, and it is the one place in the
    // sketch where a quantity carries a second name.
    {
        uint16_t hw = ACFT_PANEL_W / 2;
        uint16_t y  = rowYFor(4, ACFT_PANEL_NR), h = rowHFor(ACFT_PANEL_NR);
        printDispChrome(tft, PF, ACFT_PANEL_X,      y, hw, h, "MA", COL_LABEL, COL_BACK, COL_NO_BDR);
        printDispChrome(tft, PF, ACFT_PANEL_X + hw, y, hw, h, "G",  COL_LABEL, COL_BACK, COL_NO_BDR);
        tft.drawLine(ACFT_PANEL_X + hw,     y, ACFT_PANEL_X + hw,     y + h - 1, TFT_GREY);
        tft.drawLine(ACFT_PANEL_X + hw + 1, y, ACFT_PANEL_X + hw + 1, y + h - 1, TFT_GREY);
    }

    // Row 5: AoA | Slip split. "SLIP" in full, matching the slip-ball label on the same
    // screen -- the panel row used to say "SL" while the ball said "SLIP", one quantity
    // with two names three inches apart. It fits: the value is already whole degrees, so
    // the widest case "+180deg" is 96 px against a 74 px label in a 174 px usable cell.
    {
        uint16_t hw = ACFT_PANEL_W / 2;
        uint16_t y  = rowYFor(5, ACFT_PANEL_NR), h = rowHFor(ACFT_PANEL_NR);
        printDispChrome(tft, PF, ACFT_PANEL_X,      y, hw, h, "AOA",  COL_LABEL, COL_BACK, COL_NO_BDR);
        printDispChrome(tft, PF, ACFT_PANEL_X + hw, y, hw, h, "SLIP", COL_LABEL, COL_BACK, COL_NO_BDR);
        tft.drawLine(ACFT_PANEL_X + hw,     y, ACFT_PANEL_X + hw,     y + h - 1, TFT_GREY);
        tft.drawLine(ACFT_PANEL_X + hw + 1, y, ACFT_PANEL_X + hw + 1, y + h - 1, TFT_GREY);
    }

    // Row 6: Gear | Airbrk — buttons draw own labels, just draw the split divider.
    {
        uint16_t hw = ACFT_PANEL_W / 2;
        uint16_t y6 = TITLE_TOP + 6 * rowHFor(ACFT_PANEL_NR);
        uint16_t y7 = TITLE_TOP + 7 * rowHFor(ACFT_PANEL_NR);
        tft.drawLine(ACFT_PANEL_X + hw,     y6, ACFT_PANEL_X + hw,     y7 - 1, TFT_GREY);
        tft.drawLine(ACFT_PANEL_X + hw + 1, y6, ACFT_PANEL_X + hw + 1, y7 - 1, TFT_GREY);
    }

    // Row 7: Brakes | SAS split divider (buttons drawn in update)
    {
        uint16_t hw = ACFT_PANEL_W / 2;
        tft.drawLine(ACFT_PANEL_X + hw,     TITLE_TOP + 7 * rowHFor(ACFT_PANEL_NR),
                     ACFT_PANEL_X + hw,     SCREEN_H - 1, TFT_GREY);
        tft.drawLine(ACFT_PANEL_X + hw + 1, TITLE_TOP + 7 * rowHFor(ACFT_PANEL_NR),
                     ACFT_PANEL_X + hw + 1, SCREEN_H - 1, TFT_GREY);
    }
}



// ── IAS trend ─────────────────────────────────────────────────────────────────────────
// Garmin's trend vector is a magenta line up or down the speed tape whose end marks the
// airspeed predicted six seconds out at the current acceleration; it is a large part of
// why a glass PFD feels ahead of the aircraft. Its LENGTH is meaningful because it is
// commensurate with the tape's own scale -- it literally reaches the speed you will have.
//
// We have no speed tape, so any length would be an invented scale, and in the ~40 px this
// row can spare only about three lengths are actually distinguishable. A continuously
// scaled arrow would therefore degrade to three states while implying precision it does
// not have. So the three states are made honest instead: a stack of one to three
// chevrons, up or down, thresholded on the six-second predicted change.
//
// Drawn OUTSIDE printValue's fill rect. printValue repaints the value region on every
// change, which would erase anything inside it -- the same hazard the panels already
// guard against by redrawing their row dividers last.
static const float   ACFT_TREND_S      = 6.0f;    // prediction horizon, as Garmin's
static const float   ACFT_TREND_1_MS   = 2.0f;    // one chevron above this predicted delta
static const float   ACFT_TREND_2_MS   = 6.0f;    // two
static const float   ACFT_TREND_3_MS   = 12.0f;   // three
static const int16_t ACFT_TREND_W      = 13;      // chevron half-width
static const int16_t ACFT_TREND_H      = 7;       // chevron height (apex to base)
static const int16_t ACFT_TREND_THICK  = 3;       // stroke weight, in stacked scanlines
static const int16_t ACFT_TREND_STEP   = 10;      // vertical pitch of the stack
static const int16_t ACFT_TREND_X      = ACFT_PANEL_X + 92;   // clear of the "IAS" label
static const int16_t ACFT_TREND_BOX_W  = 2 * ACFT_TREND_W + 6;
static const int16_t ACFT_TREND_BOX_H  = 3 * ACFT_TREND_STEP + ACFT_TREND_H +
                                         ACFT_TREND_THICK + 4;
// Magenta, not green. The chevrons are the one thing in this row that is a PREDICTION
// rather than a measurement, and magenta is what a glass cockpit reserves for computed
// guidance (flight director bars, the magenta course line on a moving map) as against the
// green of live state. Colouring them like the IAS value they sit beside implied they
// were part of it. Keep this distinct from TFT_VIOLET, which is the target-marker colour
// on SCFT/ACFT/ROVR -- these are unrelated channels that must not read as one.
static const uint16_t ACFT_TREND_COL   = TFT_MAGENTA;

static void _acftDrawIasTrend(KCM_TFT &tft, float ias) {
    const uint32_t now = millis();
    if (_acftTrendPrevIas < -9000.0f) { _acftTrendPrevIas = ias; _acftTrendPrevMs = now; return; }
    const float dt = (float)(uint32_t)(now - _acftTrendPrevMs) / 1000.0f;
    if (dt >= 0.10f) {
        if (dt <= 2.0f) {
            const float a = (ias - _acftTrendPrevIas) / dt;
            const float k = dt / (0.8f + dt);         // ~0.8 s smoothing
            _acftTrendAccel += k * (a - _acftTrendAccel);
        }
        _acftTrendPrevIas = ias;
        _acftTrendPrevMs  = now;
    }

    const float d = _acftTrendAccel * ACFT_TREND_S;
    const float ad = fabsf(d);
    int8_t want = 0;
    if      (ad >= ACFT_TREND_3_MS) want = 3;
    else if (ad >= ACFT_TREND_2_MS) want = 2;
    else if (ad >= ACFT_TREND_1_MS) want = 1;
    if (d < 0.0f) want = (int8_t)-want;
    if (want == _acftTrendShown) return;
    _acftTrendShown = want;

    const int16_t y0 = rowYFor(2, ACFT_PANEL_NR) +
                       (rowHFor(ACFT_PANEL_NR) - ACFT_TREND_BOX_H) / 2;
    tft.fillRect(ACFT_TREND_X - ACFT_TREND_W - 3, y0, ACFT_TREND_BOX_W, ACFT_TREND_BOX_H, TFT_BLACK);
    if (want == 0) return;

    const bool up = (want > 0);
    const int8_t n = up ? want : (int8_t)-want;
    for (int8_t i = 0; i < n; i++) {
        // Stack from the pointing end back, so one chevron always sits in the same place.
        // The stroke is laid down as ACFT_TREND_THICK scanlines BELOW the nominal line, so
        // the down-stack has to start that much higher or the thickest chevron's base
        // would spill out of the erase box and survive the next repaint.
        const int16_t ty = up ? (y0 + 2 + i * ACFT_TREND_STEP)
                              : (y0 + ACFT_TREND_BOX_H - 2 - ACFT_TREND_H
                                    - (ACFT_TREND_THICK - 1) - i * ACFT_TREND_STEP);
        const int16_t apexY = up ? ty : (int16_t)(ty + ACFT_TREND_H);
        const int16_t baseY = up ? (int16_t)(ty + ACFT_TREND_H) : ty;
        for (int16_t o = 0; o < ACFT_TREND_THICK; o++) {
            tft.drawLine(ACFT_TREND_X - ACFT_TREND_W, baseY + o,
                         ACFT_TREND_X,                apexY + o, ACFT_TREND_COL);
            tft.drawLine(ACFT_TREND_X,                apexY + o,
                         ACFT_TREND_X + ACFT_TREND_W, baseY + o, ACFT_TREND_COL);
        }
    }
}


// ── Right panel update ─────────────────────────────────────────────────────────────────
// Row order: Alt.SL/Alt.Rdr(0), V.Srf(1), IAS(2), V.Vrt(3), Ma|G(4), AoA|Slip(5), Gear|Airbrk(6), Brakes|SAS(7)
// Cache slots: 0=Alt, 1=V.Srf, 2=IAS, 3=V.Vrt, 4=Ma, 5=G, 6=AoA, 7=Slip,
//              8=Gear, 9=Airbrk, 10=Brakes, 11=SAS
// A target under a row's label, in sky blue (E-23). It stays inside the label's own width
// at the value font, the part of the row printValue never clears, so the value's
// redraws cannot touch it; the font steps down to fit.
static void _acftDrawTarget(KCM_TFT &tft, uint8_t i, uint8_t row, const char *label, const String &t) {
    if (t == _acftTgtShown[i]) return;
    _acftTgtShown[i] = t;
    const int16_t w = getFontStringWidth(&Roboto_Black_36, label);
    const int16_t x = ACFT_PANEL_X + TEXT_BORDER, h = 18;
    const int16_t y = rowYFor(row, ACFT_PANEL_NR) + rowHFor(ACFT_PANEL_NR) - h - 3;
    tft.fillRect(x, y, w, h, TFT_BLACK);
    if (!t.length()) return;
    const tFont *f = &Roboto_Black_16;
    if (getFontStringWidth(f, t.c_str()) > w) f = &Roboto_Black_12;
    textLeft(tft, f, x - TEXT_BORDER, y, w + TEXT_BORDER, h, t, TFT_SKY, TFT_BLACK);
}

static void _acftUpdateTargets(KCM_TFT &tft) {
    char b[20];
    // Row 0: the ALT target, while the row is the sea-level altimeter.
    String alt;
    if (_acftApAlt() && !_acftAltRef()) alt = formatAlt(state.hpAlt);
    _acftDrawTarget(tft, 0, 0, _acftAltRef() ? "ALT.RDR" : "ALT.SL", alt);
    // Row 2: the IAS or MACH target.
    String spd;
    if (_acftAp() && state.hpThrMode == 1) { snprintf(b, sizeof(b), "%.0f m/s", state.hpIas); spd = b; }
    else if (_acftAp() && state.hpThrMode == 2) { snprintf(b, sizeof(b), "M%.2f", state.hpMach); spd = b; }
    _acftDrawTarget(tft, 1, 2, "IAS", spd);
}

static void _acftUpdatePanel(KCM_TFT &tft) {
    static const tFont  *VF = &Roboto_Black_36;   // value font — matches reticle/launch panels
    static const uint8_t SC = (uint8_t)screen_ACFT;
    uint16_t fw = ACFT_PANEL_W;
    uint16_t hw = ACFT_PANEL_W / 2;
    uint16_t fg, bg;
    char buf[20];

    auto acftVal = [&](uint8_t row, uint8_t slot, const char *label,
                       const String &val, uint16_t fgc, uint16_t bgc) {
        drawPanelValue(tft, SC, slot, row, ACFT_PANEL_X, fw, label, val, fgc, bgc, VF, ACFT_PANEL_NR, true);
    };

    // Row 0 — Alt.Rdr
    {
        const bool rdr = _acftAltRef();
        // The label follows the switch height, so like SPACECRAFT's row 5 it repaints its
        // own chrome rather than waiting for a screen re-entry, and clears its cache slot
        // because printDispChrome fills over the value.
        if ((int8_t)rdr != _acftPrevAltRef) {
            printDispChrome(tft, &Roboto_Black_28, ACFT_PANEL_X,
                            rowYFor(0, ACFT_PANEL_NR), ACFT_PANEL_W,
                            rowHFor(ACFT_PANEL_NR), rdr ? "ALT.RDR" : "ALT.SL",
                            COL_LABEL, COL_BACK, COL_NO_BDR);
            rowCache[SC][0] = RowCache();
            printState[SC][0] = PrintState();
            _acftPrevAltRef = (int8_t)rdr;
            _acftTgtShown[0] = String("\x01");     // the chrome fill took the target too
        }
        if (rdr) {
            fg = (state.radarAlt < ALT_RDR_ALARM_M) ? TFT_WHITE  :
                 (state.radarAlt < ALT_RDR_WARN_M)  ? TFT_YELLOW : TFT_DARK_GREEN;
            bg = (state.radarAlt < ALT_RDR_ALARM_M) ? TFT_RED    : TFT_BLACK;
            acftVal(0, 0, "ALT.RDR", _acftFmtRdr(state.radarAlt), fg, bg);
        } else {
            acftVal(0, 0, "ALT.SL", formatAlt(state.altitude), TFT_DARK_GREEN, TFT_BLACK);
        }
    }

    // Row 1 — V.Srf (surfaceVel is a magnitude, always >= 0)
    {
        acftVal(1, 1, "V.SRF", fmtMs(state.surfaceVel), TFT_DARK_GREEN, TFT_BLACK);
    }

    // Row 2 — IAS, with a trend indicator.
    //
    // NO SPEED-BASED STALL WARNING HERE, deliberately. This row used to branch on
    // STALL_SPEED_MS, which was 0.0f in AAA_Config.ino, so the threshold arm had never
    // once executed and the row was permanently dark green -- dead code implying a
    // feature the panel did not have. A real PFD gets low-speed awareness either from
    // V-speeds (the white/green/yellow/red bands, red at Vne) or from angle of attack.
    // KSP and Simpit give us no V-speeds at any price, so the banded version is not
    // available; AoA is, we already compute it, and it is the physically correct stall
    // predictor regardless of speed -- which is why AoA-based awareness is what modern
    // light-aircraft PFDs actually fit. The AoA arc and the AoA row below are therefore
    // the single stall channel, and colouring IAS from the same signal would just put
    // one warning on the screen twice. Do not re-add a speed threshold without a real
    // per-airframe stall speed to put in it.
    {
        float ias = state.IAS;
        acftVal(2, 2, "IAS", fmtMs(ias), TFT_DARK_GREEN, TFT_BLACK);
        _acftDrawIasTrend(tft, ias);
    }

    // Row 3 — V.Vrt — colours match VSI bar thresholds
    {
        float vv = state.verticalVel;
        if      (!_acftLandingTiers())     { fg = TFT_DARK_GREEN; bg = TFT_BLACK; }   // cruise: reported, not alarmed
        else if (vv < LNDG_VVRT_ALARM_MS) { fg = TFT_WHITE;     bg = TFT_RED;   }
        else if (vv < LNDG_VVRT_WARN_MS)  { fg = TFT_YELLOW;    bg = TFT_BLACK; }
        else                               { fg = TFT_DARK_GREEN; bg = TFT_BLACK; }
        acftVal(3, 3, "V.VRT", fmtMs(vv), fg, bg);
    }

    // Row 4 — Ma | G split
    {
        uint16_t y4 = rowYFor(4, ACFT_PANEL_NR), h4 = rowHFor(ACFT_PANEL_NR);
        float m = state.machNumber;
        snprintf(buf, sizeof(buf), "%.2f", m);
        bool transonic = (m >= MACH_TRANSONIC_LO && m <= MACH_TRANSONIC_HI);
        uint16_t mfg = transonic ? TFT_YELLOW : TFT_DARK_GREEN;
        {
            String ms = buf; RowCache &mc = rowCache[SC][4];
            if (mc.value != ms || mc.fg != mfg) {
                printValue(tft, VF, ACFT_PANEL_X, y4, hw, h4,
                           "MA", ms, mfg, TFT_BLACK, COL_BACK, printState[SC][4]);
                mc.value = ms; mc.fg = mfg; mc.bg = TFT_BLACK;
            }
        }
        float g = state.gForce;
        snprintf(buf, sizeof(buf), "%.2f", g);
        fg = (g > G_ALARM_POS || g < G_ALARM_NEG) ? TFT_WHITE  :
             (g > G_WARN_POS  || g < G_WARN_NEG)  ? TFT_YELLOW : TFT_DARK_GREEN;
        bg = (g > G_ALARM_POS || g < G_ALARM_NEG) ? TFT_RED    : TFT_BLACK;
        {
            String gs = buf; RowCache &gc = rowCache[SC][5];
            if (gc.value != gs || gc.fg != fg || gc.bg != bg) {
                printValue(tft, VF, ACFT_PANEL_X + hw, y4, hw, h4,
                           "G", gs, fg, bg, COL_BACK, printState[SC][5]);
                gc.value = gs; gc.fg = fg; gc.bg = bg;
            }
        }
    }

    // Row 5 — AoA | Slip split
    {
        uint16_t y5 = rowYFor(5, ACFT_PANEL_NR), h5 = rowHFor(ACFT_PANEL_NR);

        // AoA (slot 6) — warn/alarm only on positive AoA (stall risk), matching the arc indicator
        float aoa = (state.surfaceVel > 0.5f) ? (state.pitch - state.srfVelPitch) : 0.0f;
        if (state.surfaceVel < 0.5f)          { fg = TFT_DARK_GREY; bg = TFT_BLACK; }
        else if (aoa >= AOA_ALARM_DEG)        { fg = TFT_WHITE;     bg = TFT_RED;   }
        else if (aoa >= AOA_WARN_DEG)         { fg = TFT_YELLOW;    bg = TFT_BLACK; }
        else                                  { fg = TFT_DARK_GREEN; bg = TFT_BLACK; }
        snprintf(buf, sizeof(buf), "%+.0f\xB0", aoa);
        {
            String av = (state.surfaceVel < 0.5f) ? String("---") : String(buf);
            RowCache &ac = rowCache[SC][6];
            if (ac.value != av || ac.fg != fg || ac.bg != bg) {
                printValue(tft, VF, ACFT_PANEL_X, y5, hw, h5,
                           "AOA", av, fg, bg, COL_BACK, printState[SC][6]);
                ac.value = av; ac.fg = fg; ac.bg = bg;
            }
        }

        // Slip (slot 7), re-derived here so the panel is self-contained.
        float slip = (state.surfaceVel > 0.5f) ? eadiHdgDelta(state.heading, state.srfVelHeading) : 0.0f;
        float absSlip = fabsf(slip);
        if (state.surfaceVel < 0.5f)           { fg = TFT_DARK_GREY; bg = TFT_BLACK; }
        else if (absSlip >= SLIP_ALARM_DEG)    { fg = TFT_WHITE;     bg = TFT_RED;   }
        else if (absSlip >= SLIP_WARN_DEG)     { fg = TFT_YELLOW;    bg = TFT_BLACK; }
        else                                   { fg = TFT_DARK_GREEN; bg = TFT_BLACK; }
        snprintf(buf, sizeof(buf), "%+.0f\xB0", slip);
        {
            String sv = (state.surfaceVel < 0.5f) ? String("---") : String(buf);
            RowCache &sc2 = rowCache[SC][7];
            if (sc2.value != sv || sc2.fg != fg || sc2.bg != bg) {
                printValue(tft, VF, ACFT_PANEL_X + hw, y5, hw, h5,
                           "SLIP", sv, fg, bg, COL_BACK, printState[SC][7]);
                sc2.value = sv; sc2.fg = fg; sc2.bg = bg;
            }
        }
    }

    // Row 6 — Gear | Airbrk split buttons.
    // Buttons tile on the raw row grid (no ROW_PAD) so they abut row 7 seamlessly:
    // row 6 spans [6*rowH .. 7*rowH] and row 7 spans [7*rowH .. SCREEN_H].
    {
        uint16_t y6 = TITLE_TOP + 6 * rowHFor(ACFT_PANEL_NR);
        uint16_t h6 = (TITLE_TOP + 7 * rowHFor(ACFT_PANEL_NR)) - y6 + 1;  // shares bottom border with row 7 top
        bool gearGroundState = (state.situation == sit_Landed  ||
                                state.situation == sit_Splashed ||
                                state.situation == sit_PreLaunch);
        // Gear (slot 8) — label always "GEAR", state expressed through colour
        {
            const char *gv = state.gear_on ? "DOWN" : "UP";  // cache key only
            uint16_t gfg, gbg;
            if (gearGroundState) {
                gfg = TFT_WHITE;
                gbg = state.gear_on ? TFT_DARK_GREEN : TFT_RED;
            } else if (state.gear_on) {
                gfg = TFT_WHITE;
                gbg = (state.surfaceVel > GEAR_MAX_SPEED_MS) ? TFT_YELLOW : TFT_DARK_GREEN;
            } else { gfg = TFT_DARK_GREY; gbg = TFT_OFF_BLACK; }
            RowCache &gc = rowCache[SC][8]; String gs = gv;
            if (gc.value != gs || gc.fg != gfg || gc.bg != gbg) {
                ButtonLabel btn = { "GEAR", gfg, gfg, gbg, gbg, TFT_GREY, TFT_GREY };
                drawButton(tft, ACFT_PANEL_X - 2, y6, hw + 2, h6, btn, &Roboto_Black_28, false);
                gc.value = gs; gc.fg = gfg; gc.bg = gbg;
            }
        }
        // Airbrake (slot 9) — custom action group airbrakeCag(): base 38 (Function Control B5
        // AIR BRAKE) offset by the master's control group, as the button is; see
        // Documents/Developer/Module_UI_Reference.md §4. Cyan when deployed, grey when stowed.
        {
            uint16_t afg, abg;
            if (state.airbrake_on) { afg = TFT_DARK_GREY; abg = TFT_CYAN; }
            else                   { afg = TFT_DARK_GREY; abg = TFT_OFF_BLACK; }
            RowCache &ac = rowCache[SC][9]; String as = state.airbrake_on ? "OUT" : "IN";  // cache key
            if (ac.value != as || ac.fg != afg || ac.bg != abg) {
                ButtonLabel btn = { "AIRBRK", afg, afg, abg, abg, TFT_GREY, TFT_GREY };
                drawButton(tft, ACFT_PANEL_X + hw, y6, hw, h6, btn, &Roboto_Black_28, false);
                ac.value = as; ac.fg = afg; ac.bg = abg;
            }
        }
    }

    // Row 7 — Brakes | SAS buttons
    {
        uint16_t ry  = TITLE_TOP + 7 * rowHFor(ACFT_PANEL_NR);
        uint16_t rh  = SCREEN_H - ry - 1;   // bottom border on row 598 (599 is lost to overscan)
        uint16_t sasX = ACFT_PANEL_X + hw;
        uint16_t sasW = ACFT_PANEL_RIGHT - sasX;

        // Brakes (slot 10) — context-aware
        {
            bool gearGroundState = (state.situation == sit_Landed  ||
                                    state.situation == sit_Splashed ||
                                    state.situation == sit_PreLaunch);
            const char *bv = state.brakes_on ? "ON" : "OFF";
            uint16_t bfg, bbg;
            if (state.brakes_on)       { bfg = TFT_WHITE;     bbg = TFT_DARK_GREEN; }
            else if (gearGroundState)  { bfg = TFT_WHITE;     bbg = TFT_RED;        }
            else                       { bfg = TFT_DARK_GREY; bbg = TFT_OFF_BLACK;  }
            RowCache &bc = rowCache[SC][10]; String bs = bv;
            if (bc.value != bs || bc.fg != bfg || bc.bg != bbg) {
                ButtonLabel btn = { "BRAKES", bfg, bfg, bbg, bbg, TFT_GREY, TFT_GREY };
                drawButton(tft, ACFT_PANEL_X - 2, ry, hw + 2, rh, btn, &Roboto_Black_28, false);
                bc.value = bs; bc.fg = bfg; bc.bg = bbg;
            }
        }

        // SAS (slot 11) — SCFT generic colour scheme
        {
            const char *v; uint16_t sfg, sbg;
            sasNavballLabel(state.sasMode, v, sfg, sbg);
            RowCache &rc = rowCache[SC][11];
            if (rc.value != v || rc.fg != sfg || rc.bg != sbg) {
                ButtonLabel btn = { v, sfg, sfg, sbg, sbg, TFT_GREY, TFT_GREY };
                drawButton(tft, sasX, ry, sasW, rh, btn, &Roboto_Black_28, false);
                rc.value = v; rc.fg = sfg; rc.bg = sbg;
            }
        }
    }

    // Redraw horizontal dividers last — printValue fillRects erase them
    // Between V.Vrt(3)/Ma|G(4), Ma|G(4)/AoA|Slip(5), AoA|Slip(5)/Gear(6)
    static const uint8_t divRows[] = { 4, 5, 6 };
    for (uint8_t i = 0; i < 3; i++) {
        uint16_t dy = TITLE_TOP + divRows[i] * rowHFor(ACFT_PANEL_NR);
        tft.drawLine(ACFT_PANEL_X, dy,     ACFT_PANEL_RIGHT - 1, dy,     TFT_GREY);
        tft.drawLine(ACFT_PANEL_X, dy + 1, ACFT_PANEL_RIGHT - 1, dy + 1, TFT_GREY);
    }
    // Ma|G split divider (row 4)
    {
        uint16_t y4 = rowYFor(4, ACFT_PANEL_NR);
        tft.drawLine(ACFT_PANEL_X + hw,     y4, ACFT_PANEL_X + hw,     y4 + rowHFor(ACFT_PANEL_NR) - 1, TFT_GREY);
        tft.drawLine(ACFT_PANEL_X + hw + 1, y4, ACFT_PANEL_X + hw + 1, y4 + rowHFor(ACFT_PANEL_NR) - 1, TFT_GREY);
    }
    // AoA|Slip split divider (row 5)
    {
        uint16_t y5 = rowYFor(5, ACFT_PANEL_NR);
        tft.drawLine(ACFT_PANEL_X + hw,     y5, ACFT_PANEL_X + hw,     y5 + rowHFor(ACFT_PANEL_NR) - 1, TFT_GREY);
        tft.drawLine(ACFT_PANEL_X + hw + 1, y5, ACFT_PANEL_X + hw + 1, y5 + rowHFor(ACFT_PANEL_NR) - 1, TFT_GREY);
    }
}



// "TRIM" annunciation (cyan) in the graphical area's bottom-right corner: right-aligned to
// the heading-tape right edge, bottom just above the heading-tape top. Redrawn each frame
// while trim is enabled; erased once when it clears.
// ── Altitude datum chip ───────────────────────────────────────────────────────────────
// SL or RDR, mirrored from TRIM. Same helper, colour rule and hit box as SPACECRAFT's
// velocity-reference chip -- see drawRefChip in AAA_Screens.ino.
static void _acftUpdateRefChip(KCM_TFT &tft) {
    const bool rdr  = _acftAltRef();
    const bool held = _acftAltRefOverride.manual;
    const int8_t want = (int8_t)((held ? 2 : 0) + (rdr ? 1 : 0));
    if (want == _acftChipShown) return;
    _acftChipShown = want;
    drawRefChip(tft, rdr ? "RDR" : "SL", held);
}

// Drawn on the edges only: the frame copy carries the flag between them.
static void _acftDrawTrim(KCM_TFT &tft) {
    if (state.trimEnabled == _acftTrimShown) return;
    int16_t tw = getFontStringWidth(&Roboto_Black_24, "TRIM");
    int16_t x  = (ACFT_HDG_TAPE_X + ACFT_HDG_TAPE_W) - tw - 8;
    int16_t y  = ACFT_HDG_TAPE_Y - (int16_t)Roboto_Black_24.cap_height - 2 - 8;
    if (state.trimEnabled) {
        tft.setFont(Roboto_Black_24);
        tft.setTextColor(TFT_CYAN, TFT_BLACK);
        tft.setCursor(x, y);
        tft.print("TRIM");
    } else {
        tft.fillRect(x - 2, y - 2, tw + 4, (int16_t)Roboto_Black_24.cap_height + 6, TFT_BLACK);
    }
    _acftTrimShown = state.trimEnabled;
}

static void drawScreen_ACFT(KCM_TFT &tft) {
    uint32_t _t0 = micros();

    bool mnvrActive = (state.mnvrTime > 0.0f);
    bool tgtAvail   = state.targetAvailable;

    // Attitude dirty — pitch/roll as before, plus heading (which now affects ball
    // because ADI markers project relative to it).
    bool ballDirty = _acftFullRedrawNeeded                                         ||
                     fabsf(state.pitch - _acftPrevPitch)                   >= 0.2f ||
                     fabsf(state.roll  - _acftPrevRoll)                    >= 0.2f ||
                     fabsf(eadiHdgDelta(state.heading, _acftPrevHeadingBall)) >= 0.5f;

    // Marker dirty — any visible marker's world position changed, or a marker's
    // availability toggled (target acquired/lost, maneuver set/cleared).
    if (!ballDirty) {
        ballDirty = fabsf(eadiHdgDelta(state.srfVelHeading, _acftPrevVelHdgBall)) >= 0.5f ||
                    fabsf(state.srfVelPitch - _acftPrevVelPitchBall)               >= 0.5f ||
                    mnvrActive != _acftPrevMnvrActiveBall                                  ||
                    tgtAvail   != _acftPrevTgtAvailBall;
    }
    if (!ballDirty && mnvrActive) {
        ballDirty = fabsf(eadiHdgDelta(state.mnvrHeading, _acftPrevMnvrHdgBall)) >= 0.5f ||
                    fabsf(state.mnvrPitch - _acftPrevMnvrPitchBall)               >= 0.5f;
    }
    if (!ballDirty && tgtAvail) {
        ballDirty = fabsf(eadiHdgDelta(state.tgtHeading, _acftPrevTgtHdgBall)) >= 0.5f ||
                    fabsf(state.tgtPitch - _acftPrevTgtPitchBall)               >= 0.5f;
    }

    if (ballDirty) {
        bool full = _acftFullRedrawNeeded;
        uint32_t t0 = micros();
        eadiDrawBall(tft, full, state.srfVelHeading, state.srfVelPitch, false);  // atmospheric: no orbital markers
        // Snapshot ball-dirty trackers for next frame's dirty check.
        _acftPrevPitch = state.pitch;
        _acftPrevRoll  = state.roll;
        _acftPrevHeadingBall    = state.heading;
        _acftPrevVelHdgBall     = state.srfVelHeading;
        _acftPrevVelPitchBall   = state.srfVelPitch;
        _acftPrevMnvrHdgBall    = state.mnvrHeading;
        _acftPrevMnvrPitchBall  = state.mnvrPitch;
        _acftPrevTgtHdgBall     = state.tgtHeading;
        _acftPrevTgtPitchBall   = state.tgtPitch;
        _acftPrevMnvrActiveBall = (state.mnvrTime > 0.0f);
        _acftPrevTgtAvailBall   = state.targetAvailable;
        _acftFullRedrawNeeded = false;
        if (debugMode) {
            uint32_t dt = micros() - t0;
            Serial.print(full ? "ACFT_FULL total=" : "ACFT_DELTA total=");
            Serial.print((float)dt / 1000.0f, 2);
            Serial.print("ms  pitch="); Serial.print(state.pitch, 1);
            Serial.print("  roll=");    Serial.println(state.roll, 1);
        }
    }

    // Compute AoA and slip — suppress below 0.5 m/s
    float aoa = 0.0f, slip = 0.0f;
    if (state.surfaceVel > 0.5f) {
        aoa  = state.pitch - state.srfVelPitch;
        slip = eadiHdgDelta(state.heading, state.srfVelHeading);
    }

    eadiUpdateRollIndicator(tft, state.roll);
    _acftUpdateRollReadout(tft, state.roll);
    _acftUpdatePitchTape(tft, state.pitch);
    _acftUpdateHeadingTape(tft, state.heading);
    _acftUpdateVSI(tft, state.verticalVel);
    _acftUpdateSlipBall(tft, slip);
    _acftUpdateAoAArc(tft, aoa);
    _acftUpdatePanel(tft);
    _acftUpdateTargets(tft);   // the aircraft autopilot's targets (E-23)

    _acftUpdateRefChip(tft);
    _acftDrawTrim(tft);

    if (debugMode) {
        uint32_t _dt = micros() - _t0;
        Serial.print("ACFT frame=");
        Serial.print((float)_dt / 1000.0f, 2);
        Serial.print("ms  hdg=");  Serial.print(state.heading, 1);
        Serial.print("  vvrt=");   Serial.print(state.verticalVel, 1);
        Serial.print("  slip=");   Serial.print(slip, 2);
        Serial.print("  aoa=");    Serial.println(aoa, 2);
    }
}
