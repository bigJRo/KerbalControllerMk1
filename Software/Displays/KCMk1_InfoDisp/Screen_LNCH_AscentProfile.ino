/***************************************************************************************
   Screen_LNCH_AscentProfile.ino -- the ASCENT left panel as a trajectory profile (1.25.0).

   The November expansion concept, option B revised (Expansion_Module_Spec 8.4), drawn
   from the panel's own telemetry and carrying the ascent autopilot's marks while it is
   armed. It replaces the vertical altitude ladder, V.VRT / V.ORB bars, vertical
   atmosphere gauge and STAGE button; the right-hand readout column is unchanged.

     Altitude scale   left edge: the profile's own altitude axis, with the vessel (green)
                      and apoapsis (amber, hollow) marked on it.
     Profile          altitude against downrange. The path flown (solid green, ending
                      in a dot); the PREDICTED path ahead (dashed grey: the current
                      throttle on the current stage, the engine cut marked MECO at the
                      target apoapsis or STAGE OUT where the stage runs dry first, the
                      coast to an amber ring at the apex); the
                      IDEAL TURN (thin sky blue: the autopilot's pitch program flown from
                      the pad); the top of the atmosphere (sky, dashed), the apoapsis
                      line (amber). Armed: the ascent autopilot's target apoapsis (green,
                      dashed), and the prediction follows its pitch program and target.
                      See ASCENT SIMULATION below for the model and its limits.
     STAGE overlay    across the profile when the stage's dV is spent (0.5 m/s or less),
                      today's rule; clears when you stage.
     FPA dial         flight-path angle with today's yellow gravity-turn guide; armed,
                      a sky-blue bug at the autopilot's commanded pitch.
     V.VRT / V.ORB    boxed values (V.SRF low down, as before).
     HDG tape         70 deg of tape around the heading, the yellow launch-azimuth bug
                      and the green ground-track triangle; armed, a sky-blue bug at the
                      commanded heading, and the target and launch direction below.
     Atmosphere bar   horizontal, ground to the edge of the atmosphere, with the vessel's
                      altitude marked and its fraction of the way out.

   Downrange is integrated from horizontal surface speed (Simpit sends no position),
   by lnchProfileService() from loop() on every screen, so the path is complete when
   ASCENT comes up. It resets on the ground and on a vessel change. The history keeps
   LP_N points and halves itself when full, so a whole ascent always fits.

   The panel is repainted whole every frame, like RE-ENTRY and DE-ORBIT: the hardware
   double buffer copies the front page to the back, so a full repaint simply overwrites.
****************************************************************************************/
#include "KCMk1_InfoDisp.h"

// ── Layout (content coordinates; the readout column starts at LNCH_AS2_RPANEL_X) ──
static const int16_t LP_LEFT_W = LNCH_AS2_RPANEL_X - 2;       // 578: up to the divider
static const int16_t LP_SC_X   = 48;                          // altitude axis line
static const int16_t LP_PX0 = 72, LP_PX1 = 440;               // profile box x
static const int16_t LP_PY0 = 74, LP_PY1 = 496;               // profile box y (ground at PY1)
static const int16_t LP_CX  = 452;                            // right sub-column left edge
static const int16_t LP_FPA_CX = 462, LP_FPA_CY = 162, LP_FPA_R = 64;
static const int16_t LP_HDG_X0 = 452, LP_HDG_X1 = 570, LP_HDG_Y = 420;
static const float   LP_HDG_SPAN = 20.0f;                     // degrees each side of the heading
static const int16_t LP_AB_X0 = 60, LP_AB_X1 = 547, LP_AB_Y = 516, LP_AB_H = 30;   // atmosphere bar
static const uint16_t LP_PLOT_BG = 0x0841;                    // ~#080808
static const uint16_t LP_GRID    = 0x31A6;
static const uint16_t LP_AMBER   = TFT_YELLOW;                // apoapsis (as on the old ladder)

// ── Downrange and the path flown ──
static const uint8_t LP_N = 120;
static float    _lpDr[LP_N], _lpAlt[LP_N];
static uint8_t  _lpCount = 0;
static float    _lpDownrange = 0.0f;
static uint32_t _lpLastMs = 0, _lpLastPtMs = 0;
// Captured at liftoff for the ideal turn: the stage's average acceleration at full
// throttle, the body's rotation speed under the pad (the orbital speed while still on
// it), and the pad's altitude. _lpLiftA 0 = not captured (then the current values stand in).
static float    _lpLiftA = 0.0f, _lpLiftOff = 0.0f, _lpLiftH = 0.0f;
static float    _lpPadOff = 0.0f, _lpPadA = 0.0f;   // last seen on the ground

void lnchProfileClear() { _lpCount = 0; _lpDownrange = 0.0f; _lpLastMs = 0; _lpLastPtMs = 0; _lpLiftA = 0.0f; }

void lnchProfilePush(float downrange, float alt) {
  if (_lpCount == LP_N) {                       // full: keep every other point
    uint8_t j = 0;
    for (uint8_t i = 0; i < LP_N; i += 2) { _lpDr[j] = _lpDr[i]; _lpAlt[j] = _lpAlt[i]; j++; }
    _lpCount = j;
  }
  _lpDr[_lpCount] = downrange; _lpAlt[_lpCount] = alt; _lpCount++;
  _lpDownrange = downrange;
}

static inline float _lpHorizSpeed() {
  return sqrtf(fmaxf(0.0f, state.surfaceVel * state.surfaceVel - state.verticalVel * state.verticalVel));
}

void lnchProfileService() {
  const uint32_t now = millis();
  if (!flightScene || (state.situation & (sit_PreLaunch | sit_Landed | sit_Splashed))) {
    lnchProfileClear(); _lpLastMs = now;
    _lpPadOff = state.orbitalVel;                     // the ground's own orbital speed
    _lpPadA   = (state.stageDeltaV > 0.0f && state.stageBurnTime > 0.0f) ? state.stageDeltaV / state.stageBurnTime : 0.0f;
    return;
  }
  if (_lpCount == 0 && _lpLiftA == 0.0f && _lpPadA > 0.0f) {   // liftoff
    _lpLiftA = _lpPadA; _lpLiftOff = _lpPadOff; _lpLiftH = state.altitude;
  }
  float dt = _lpLastMs ? (now - _lpLastMs) / 1000.0f : 0.0f;
  _lpLastMs = now;
  if (dt > 1.0f) dt = 0.0f;                     // a pause or a gap: do not integrate across it
  _lpDownrange += _lpHorizSpeed() * dt;
  if (_lpCount == 0 || now - _lpLastPtMs >= 2000) {
    lnchProfilePush(_lpDownrange, state.altitude);
    _lpLastPtMs = now;
  }
}

// ── Scales ──
static float _lpNice(float need, float &step) {
  static const float S[] = { 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000, 500000 };
  step = S[9];
  for (uint8_t i = 0; i < 10; i++) if (S[i] * 5.0f >= need) { step = S[i]; break; }
  return fmaxf(ceilf(need / step) * step, step);
}

static float _lpAtmTop() { return (currentBody.hasAtmo && currentBody.lowSpace > 0.0f) ? currentBody.lowSpace : 0.0f; }

/***************************************************************************************
   ASCENT SIMULATION -- the predicted path and the ideal turn
   Both come from one integrator: altitude and downrange in the plane of flight, gravity
   mu / r^2, the centrifugal term of the ORBITAL horizontal speed (surface speed plus the
   ground's own rotation speed, `off`), and thrust `a` for as long as there is dV for it,
   steered either prograde (a gravity turn, flown by hand) or by the ascent autopilot's
   pitch program (90 deg to the turn start, then 87 deg easing to 0 by the turn-end
   altitude, shaped by `loft`: Ascent_Autopilot.md 3-4). The engine is cut when the
   apoapsis reaches the target, then the coast runs to the apex. No drag: Simpit gives
   the density but not the vessel's drag, so in the lower atmosphere the real path sags
   below these and the gap closes higher up. Steps of 0.25 s powered, 0.5 s coasting.
****************************************************************************************/
static const uint8_t LP_SIM_N = 64;
static float   _lpPredX[LP_SIM_N], _lpPredH[LP_SIM_N];
static uint8_t _lpPredN = 0;
static int8_t  _lpPredMeco = -1;      // index of the engine cut on the predicted path, -1 none
static bool    _lpPredApex = false;   // the prediction reached its apex (else the ground)
static bool    _lpPredOut  = false;   // its engine cut is the stage running dry, not the target
static float   _lpIdealX[LP_SIM_N], _lpIdealH[LP_SIM_N];
static uint8_t _lpIdealN = 0;
static float   _lpIdealKey = -1.0f;   // inputs the ideal curve was last worked out for

// The ascent autopilot's target apoapsis, or the parking orbit it would default to.
static float _lpTargetAp() {
  if (state.apArmed && state.apTargetAlt > 0.0f) return state.apTargetAlt;
  if (currentBody.hasAtmo && currentBody.lowSpace > 0.0f) return currentBody.lowSpace + 10000.0f;
  return currentBody.minSafe + fmaxf(8000.0f, currentBody.minSafe * 0.5f);
}
static float _lpTurnEnd(float targetAp) {
  if (currentBody.hasAtmo && currentBody.lowSpace > 0.0f) return ASC_TURN_END_ATMO_FRAC * currentBody.lowSpace;
  return ASC_TURN_END_AIRLESS_FRAC * targetAp;
}

// Apoapsis altitude of the orbit through (r, vr, vt); huge when it escapes.
static float _lpApoapsis(float r, float vr, float vt, float mu, float R) {
  const float E = 0.5f * (vr * vr + vt * vt) - mu / r;
  if (E >= 0.0f) return 1.0e9f;
  const float a = -mu / (2.0f * E), hh = r * vt;
  const float e = sqrtf(fmaxf(0.0f, 1.0f - hh * hh / (mu * a)));
  return a * (1.0f + e) - R;
}

// Integrate from downrange x, altitude h, surface velocity (vx, vz). Writes up to LP_SIM_N
// points to ox / oh (the first is the start); returns how many; meco = the index of the
// engine cut (-1 none); out = the cut was the dV running out rather than the target being
// reached; apex = whether it ended at the apex rather than the ground.
static uint8_t _lpSimulate(float x, float h, float vx, float vz, float off, float a, float dv,
                           bool program, float loft, float targetAp,
                           float *ox, float *oh, int8_t &meco, bool &out, bool &apex) {
  const float R  = (currentBody.radius > 1.0f) ? currentBody.radius : 600000.0f;
  const float mu = currentBody.gravity * R * R;
  const float turnEnd = _lpTurnEnd(targetAp);
  float vt = vx + off, used = 0.0f, t = 0.0f, nextRec = 0.0f;
  bool  powered = (a > 0.0f && dv > 0.0f), turning = false;
  uint8_t n = 0; meco = -1; apex = false; out = false;
  auto rec = [&]() { if (n < LP_SIM_N) { ox[n] = x; oh[n] = h; n++; } };
  rec();
  for (int i = 0; i < 4000 && t < 900.0f; i++) {
    const float r = R + h;
    if (powered && (used >= dv || _lpApoapsis(r, vz, vt, mu, R) >= targetAp)) {
      powered = false; out = (used >= dv);
      rec(); meco = (int8_t)(n - 1);
    }
    if (!powered && vz <= 0.0f && t > 0.0f) { apex = true; break; }
    if (h < 0.0f) break;
    const float dt = powered ? 0.25f : 0.5f;
    float ax = 0.0f, az = 0.0f;
    if (powered) {
      float dx, dz;
      const float sx = vt - off, sp = sqrtf(sx * sx + vz * vz);
      if (program) {
        if (!turning && (h - _lpLiftH >= ASC_TURN_START_ALT_M || sp >= ASC_TURN_START_VEL_MS)) turning = true;
        float pitch = 90.0f;
        if (turning) {
          const float frac = constrain((h - _lpLiftH - ASC_TURN_START_ALT_M) / fmaxf(turnEnd - ASC_TURN_START_ALT_M, 1.0f), 0.0f, 1.0f);
          const float top = 90.0f - ASC_PITCH_KICK_DEG;
          pitch = top - top * powf(frac, loft);
        }
        dx = cosf(pitch * (float)DEG_TO_RAD); dz = sinf(pitch * (float)DEG_TO_RAD);
      } else if (sp > 1.0f) { dx = sx / sp; dz = vz / sp; }
      else                   { dx = 0.0f;    dz = 1.0f; }
      ax = a * dx; az = a * dz; used += a * dt;
    }
    vt += (ax - vz * vt / r) * dt;
    vz += (az - mu / (r * r) + vt * vt / r) * dt;
    x  += (vt - off) * dt * R / r;
    h  += vz * dt;
    t  += dt;
    if (t >= nextRec) { rec(); nextRec = t + (powered ? 4.0f : 6.0f); if (n >= LP_SIM_N - 2) nextRec = 1.0e9f; }
  }
  if (n < LP_SIM_N) { ox[n] = x; oh[n] = fmaxf(h, 0.0f); n++; } else { ox[n - 1] = x; oh[n - 1] = fmaxf(h, 0.0f); }
  return n;
}

// The path ahead from now. The current throttle and the current stage only: with the
// throttle closed it is the coast; staging or opening the throttle changes the inputs
// and the next frame's prediction follows. Prograde by hand; the pitch program and the
// autopilot's target while it is armed.
static void _lpPredict() {
  const float vh  = _lpHorizSpeed(), vv = state.verticalVel;
  const float off = sqrtf(fmaxf(0.0f, state.orbitalVel * state.orbitalVel - vv * vv)) - vh;
  const float thr = (state.throttle > SCFT_STAGE_CUE_THROTTLE) ? state.throttle : 0.0f;
  const float aFull = (state.stageDeltaV > 0.0f && state.stageBurnTime > 0.0f) ? state.stageDeltaV / state.stageBurnTime : 0.0f;
  bool apex, out;
  _lpPredN = _lpSimulate(_lpDownrange, state.altitude, vh, vv, off, thr * aFull, state.stageDeltaV,
                         state.apArmed, state.apArmed ? state.apLoft : 1.0f, _lpTargetAp(),
                         _lpPredX, _lpPredH, _lpPredMeco, out, apex);
  _lpPredApex = apex; _lpPredOut = out;
}

// The ideal turn: the autopilot's pitch program flown from the pad at full throttle, at
// the acceleration and ground speed captured at liftoff. Worked out again only when its
// inputs change (target, loft, body, liftoff values).
static void _lpIdeal() {
  const float a   = (_lpLiftA > 0.0f) ? _lpLiftA
                  : ((state.stageDeltaV > 0.0f && state.stageBurnTime > 0.0f) ? state.stageDeltaV / state.stageBurnTime : 0.0f);
  const float off = (_lpLiftA > 0.0f) ? _lpLiftOff
                  : sqrtf(fmaxf(0.0f, state.orbitalVel * state.orbitalVel - state.verticalVel * state.verticalVel)) - _lpHorizSpeed();
  const float loft = state.apArmed ? state.apLoft : 1.0f, tgt = _lpTargetAp();
  const float key = a * 7.0f + off * 0.013f + loft * 1000.0f + tgt * 0.001f + currentBody.radius * 1.0e-6f + _lpLiftH * 0.1f;
  if (key == _lpIdealKey) return;
  _lpIdealKey = key;
  int8_t meco; bool apex, out;
  _lpIdealN = (a > currentBody.gravity) ? _lpSimulate(0.0f, _lpLiftH, 0.0f, 0.0f, off, a, 1.0e9f, true, loft, tgt,
                                                      _lpIdealX, _lpIdealH, meco, out, apex) : 0;
}

/***************************************************************************************
   DRAW
****************************************************************************************/
static void _lpDash(KCM_TFT &tft, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t c, uint8_t on, uint8_t off) {
  const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  if (len < 1.0f) return;
  for (float s = 0.0f; s < len; s += on + off) {
    const float e = fminf(s + on, len);
    tft.drawLine(x0 + (int16_t)(dx * s / len), y0 + (int16_t)(dy * s / len),
                 x0 + (int16_t)(dx * e / len), y0 + (int16_t)(dy * e / len), c);
  }
}

static void _lpPrint(KCM_TFT &tft, const tFont *f, int16_t x, int16_t y, const char *s, uint16_t c, int8_t align) {
  const int16_t w = getFontStringWidth(f, s);
  tft.setFont(*f); tft.setTextColor(c);
  tft.setCursor(align < 0 ? x : align == 0 ? x - w / 2 : x - w, y);
  tft.print(s);
}

static void _lpKm(char *b, size_t n, float m) {
  if (m >= 10000.0f || fmodf(m, 1000.0f) < 1.0f) snprintf(b, n, "%d", (int)lroundf(m / 1000.0f));
  else snprintf(b, n, "%.1f", m / 1000.0f);
}

static void _lpDrawProfile(KCM_TFT &tft) {
  const bool  armed  = state.apArmed;
  const float atm    = _lpAtmTop();
  const float safe   = (currentBody.minSafe > atm) ? currentBody.minSafe : atm;
  _lpPredict();
  _lpIdeal();
  float predXMax = 0.0f, predHMax = 0.0f;
  for (uint8_t i = 0; i < _lpPredN; i++) { predXMax = fmaxf(predXMax, _lpPredX[i]); predHMax = fmaxf(predHMax, _lpPredH[i]); }
  (void)predHMax;

  float ystep, xstep;
  float yneed = fmaxf(atm > 0.0f ? atm * 1.14f : safe * 1.5f, state.altitude * 1.1f);
  if (state.apoapsis > 0.0f) yneed = fmaxf(yneed, state.apoapsis * 1.08f);
  if (armed) yneed = fmaxf(yneed, state.apTargetAlt * 1.08f);
  yneed = fmaxf(yneed, _lpTargetAp() * 1.08f);
  const float yTop = _lpNice(yneed, ystep);
  float xneed = fmaxf(20000.0f, _lpDownrange * 1.1f);
  // The prediction is framed to its engine cut; its coast is included while it stays within
  // 2.5x of that (a coast towards orbit can run hundreds of km, which would squash the
  // ascent into the corner -- the apex is still marked on the altitude scale as Ap).
  {
    const float cutX = (_lpPredMeco > 0) ? _lpPredX[_lpPredMeco] : _lpDownrange;
    xneed = fmaxf(xneed, cutX * 1.15f);
    const float lim = 2.5f * fmaxf(cutX, fmaxf(_lpDownrange, 20000.0f));
    if (predXMax <= lim) xneed = fmaxf(xneed, predXMax * 1.05f);
  }
  const float xMax = _lpNice(xneed, xstep);

  auto X = [&](float d) -> int16_t { return (int16_t)(LP_PX0 + constrain(d / xMax, 0.0f, 1.0f) * (LP_PX1 - LP_PX0)); };
  auto Y = [&](float h) -> int16_t { return (int16_t)(LP_PY1 - constrain(h / yTop, 0.0f, 1.0f) * (LP_PY1 - LP_PY0)); };

  // Altitude scale.
  tft.drawLine(LP_SC_X, LP_PY0, LP_SC_X, LP_PY1, TFT_GREY);
  _lpPrint(tft, &Roboto_Black_12, 4, LP_PY0 + 14, "km", TFT_GREY, -1);
  for (float h = 0.0f; h <= yTop + 1.0f; h += ystep / 4.0f) {
    const bool major = fmodf(h + 1.0f, ystep) < 2.0f;
    tft.drawLine(LP_SC_X - (major ? 8 : 4), Y(h), LP_SC_X, Y(h), TFT_GREY);
    if (!major) continue;
    // A scale number the Ap label would sit on is left out: the label names that height.
    if (state.apoapsis > 0.0f && state.apoapsis <= yTop && abs(Y(h) - Y(state.apoapsis)) < 12) continue;
    char b[8];
    if (h < 1.0f) snprintf(b, sizeof b, "GND"); else _lpKm(b, sizeof b, h);
    _lpPrint(tft, &Roboto_Black_12, LP_SC_X - 12, Y(h) - 6, b, TFT_LIGHT_GREY, 1);
  }
  tft.fillTriangle(LP_SC_X + 4, Y(state.altitude), LP_SC_X + 16, Y(state.altitude) - 6, LP_SC_X + 16, Y(state.altitude) + 6, TFT_NEON_GREEN);
  if (state.apoapsis > 0.0f && state.apoapsis <= yTop) {
    const int16_t ya = Y(state.apoapsis);
    tft.drawTriangle(LP_SC_X + 4, ya, LP_SC_X + 16, ya - 6, LP_SC_X + 16, ya + 6, LP_AMBER);
    _lpPrint(tft, &Roboto_Black_12, LP_SC_X - 12, ya - 6, "Ap", LP_AMBER, 1);
  }

  // Box, grid, downrange axis.
  tft.fillRect(LP_PX0, LP_PY0, LP_PX1 - LP_PX0, LP_PY1 - LP_PY0, LP_PLOT_BG);
  for (float h = ystep; h < yTop - 1.0f; h += ystep) _lpDash(tft, LP_PX0, Y(h), LP_PX1, Y(h), LP_GRID, 2, 6);
  for (float d = 0.0f; d <= xMax + 1.0f; d += xstep / 2.0f) {
    const bool major = fmodf(d + 1.0f, xstep) < 2.0f;
    tft.drawLine(X(d), LP_PY1, X(d), LP_PY1 - (major ? 8 : 4), TFT_GREY);
  }
  {
    char b[32], m[12];
    _lpPrint(tft, &Roboto_Black_12, LP_PX0 + 4, LP_PY1 - 22, "0", TFT_GREY, -1);
    _lpKm(m, sizeof m, xMax / 2.0f); snprintf(b, sizeof b, "%s km downrange", m);
    _lpPrint(tft, &Roboto_Black_12, (LP_PX0 + LP_PX1) / 2, LP_PY1 - 22, b, TFT_GREY, 0);
    _lpKm(m, sizeof m, xMax);
    _lpPrint(tft, &Roboto_Black_12, LP_PX1 - 4, LP_PY1 - 22, m, TFT_GREY, 1);
  }

  // Reference lines: the atmosphere top (or, airless, the highest terrain), the target
  // apoapsis (armed), the apoapsis.
  if (atm > 0.0f) {
    _lpDash(tft, LP_PX0, Y(atm), LP_PX1, Y(atm), TFT_SKY, 3, 4);
    char b[20], k[8]; _lpKm(k, sizeof k, atm); snprintf(b, sizeof b, "ATM %s km", k);
    _lpPrint(tft, &Roboto_Black_12, LP_PX1 - 4, Y(atm) - 16, b, TFT_SKY, 1);
  } else if (safe > 0.0f) {
    _lpDash(tft, LP_PX0, Y(safe), LP_PX1, Y(safe), TFT_LIGHT_GREY, 3, 4);
    char b[24], k[8]; _lpKm(k, sizeof k, safe); snprintf(b, sizeof b, "TERRAIN %s km", k);
    _lpPrint(tft, &Roboto_Black_12, LP_PX1 - 4, Y(safe) - 16, b, TFT_LIGHT_GREY, 1);
  }
  if (armed && state.apTargetAlt > 0.0f) {
    const int16_t yt = Y(state.apTargetAlt);
    _lpDash(tft, LP_PX0, yt, LP_PX1, yt, TFT_NEON_GREEN, 6, 4);
    char b[24], k[8]; _lpKm(k, sizeof k, state.apTargetAlt); snprintf(b, sizeof b, "TGT Ap %s km", k);
    _lpPrint(tft, &Roboto_Black_12, LP_PX1 - 4, yt + 4, b, TFT_NEON_GREEN, 1);
  }
  if (state.apoapsis > 0.0f && state.apoapsis <= yTop)
    _lpDash(tft, LP_PX0, Y(state.apoapsis), LP_PX1, Y(state.apoapsis), LP_AMBER, 2, 5);

  // Lines are clipped at the box: a curve leaving it stops at the edge.
  auto inBox = [&](float x, float h) { return x <= xMax * 1.001f && h <= yTop * 1.001f && h >= 0.0f; };
  // The ideal turn, thin sky blue from the pad.
  for (uint8_t i = 1; i < _lpIdealN; i++) {
    if (!inBox(_lpIdealX[i], _lpIdealH[i])) break;
    tft.drawLine(X(_lpIdealX[i - 1]), Y(_lpIdealH[i - 1]), X(_lpIdealX[i]), Y(_lpIdealH[i]), TFT_SKY);
  }
  // The predicted path, dashed light grey: the engine cut marked, the apex ringed.
  for (uint8_t i = 1; i < _lpPredN; i++) {
    if (!inBox(_lpPredX[i], _lpPredH[i])) break;
    const int16_t x0 = X(_lpPredX[i - 1]), y0 = Y(_lpPredH[i - 1]), x1 = X(_lpPredX[i]), y1 = Y(_lpPredH[i]);
    _lpDash(tft, x0, y0, x1, y1, TFT_LIGHT_GREY, 6, 4);
    _lpDash(tft, x0, y0 + 1, x1, y1 + 1, TFT_LIGHT_GREY, 6, 4);
  }
  if (_lpPredMeco > 0 && inBox(_lpPredX[_lpPredMeco], _lpPredH[_lpPredMeco])) {
    const int16_t mx = X(_lpPredX[_lpPredMeco]), my = Y(_lpPredH[_lpPredMeco]);
    tft.fillCircle(mx, my, 4, _lpPredOut ? TFT_YELLOW : TFT_WHITE);
    _lpPrint(tft, &Roboto_Black_12, mx + 8, my + 4, _lpPredOut ? "STAGE OUT" : "MECO", _lpPredOut ? TFT_YELLOW : TFT_WHITE, -1);
  }
  if (_lpPredN > 1) {
    const float ex = _lpPredX[_lpPredN - 1], eh = _lpPredH[_lpPredN - 1];
    if (inBox(ex, eh)) {
      if (_lpPredApex) { tft.drawCircle(X(ex), Y(eh), 5, LP_AMBER); tft.drawCircle(X(ex), Y(eh), 6, LP_AMBER); }
      else { const int16_t ix = X(ex), iy = Y(0.0f); tft.drawLine(ix - 5, iy - 5, ix + 5, iy + 5, TFT_RED); tft.drawLine(ix - 5, iy + 5, ix + 5, iy - 5, TFT_RED); }
    }
  }
  // Legend, top left of the box.
  {
    const int16_t lx = LP_PX0 + 8, ly = LP_PY0 + 8;
    tft.drawLine(lx, ly + 6, lx + 20, ly + 6, TFT_NEON_GREEN); tft.drawLine(lx, ly + 7, lx + 20, ly + 7, TFT_NEON_GREEN);
    _lpPrint(tft, &Roboto_Black_12, lx + 26, ly, "flown", TFT_LIGHT_GREY, -1);
    _lpDash(tft, lx, ly + 22, lx + 20, ly + 22, TFT_LIGHT_GREY, 6, 4);
    _lpPrint(tft, &Roboto_Black_12, lx + 26, ly + 16, state.apArmed ? "predicted (A/P)" : (state.throttle > SCFT_STAGE_CUE_THROTTLE ? "predicted" : "coast"), TFT_LIGHT_GREY, -1);
    tft.drawLine(lx, ly + 38, lx + 20, ly + 38, TFT_SKY);
    _lpPrint(tft, &Roboto_Black_12, lx + 26, ly + 32, "ideal turn", TFT_LIGHT_GREY, -1);
  }

  // The path flown.
  for (uint8_t i = 1; i < _lpCount; i++) {
    const int16_t x0 = X(_lpDr[i - 1]), y0 = Y(_lpAlt[i - 1]), x1 = X(_lpDr[i]), y1 = Y(_lpAlt[i]);
    for (int8_t o = -1; o <= 2; o++) tft.drawLine(x0 + (o == 2), y0 + (o < 2 ? o : 0), x1 + (o == 2), y1 + (o < 2 ? o : 0), TFT_NEON_GREEN);
  }
  if (_lpCount) {
    const int16_t xl = X(_lpDr[_lpCount - 1]), yl = Y(_lpAlt[_lpCount - 1]);
    tft.drawLine(xl, yl, X(_lpDownrange), Y(state.altitude), TFT_NEON_GREEN);
  }
  tft.fillCircle(X(_lpDownrange), Y(state.altitude), 6, TFT_NEON_GREEN);
  tft.drawRect(LP_PX0, LP_PY0, LP_PX1 - LP_PX0, LP_PY1 - LP_PY0 + 1, TFT_DARK_GREY);

  // STAGE overlay: today's rule.
  if (state.stageDeltaV <= LNCH_AS_STAGE_EMPTY_MS) {
    const int16_t w = 180, h = 62, x = (LP_PX0 + LP_PX1) / 2 - w / 2, y = LP_PY0 + 112;
    tft.fillRoundRect(x, y, w, h, 6, 0xB000);
    tft.drawRoundRect(x, y, w, h, 6, TFT_WHITE);
    tft.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 5, TFT_WHITE);
    _lpPrint(tft, &Roboto_Black_28, x + w / 2, y + 10, "STAGE", TFT_WHITE, 0);
    _lpPrint(tft, &Roboto_Black_12, x + w / 2, y + 44, "stage \xCE\x94V spent", TFT_WHITE, 0);
  }
}

static void _lpDrawFpa(KCM_TFT &tft) {
  const int16_t cx = LP_FPA_CX, cy = LP_FPA_CY, R = LP_FPA_R;
  auto P = [&](float deg, float r, int16_t &x, int16_t &y) {
    const float a = deg * (float)DEG_TO_RAD; x = cx + (int16_t)lroundf(r * cosf(a)); y = cy - (int16_t)lroundf(r * sinf(a));
  };
  _lpPrint(tft, &Roboto_Black_12, LP_HDG_X1, LP_PY0 + 2, "FPA", TFT_LIGHT_GREY, 1);
  int16_t px, py, nx, ny;
  P(90.0f, R, px, py);
  for (int d = 85; d >= -90; d -= 5) { P((float)d, R, nx, ny); tft.drawLine(px, py, nx, ny, TFT_LIGHT_GREY); px = nx; py = ny; }
  for (int d = -90; d <= 90; d += 15) {
    const bool lng = (d % 45 == 0);
    P((float)d, R, px, py); P((float)d, R + (lng ? 10 : 6), nx, ny);
    tft.drawLine(px, py, nx, ny, TFT_LIGHT_GREY);
  }
  tft.drawLine(cx, cy, cx + R, cy, TFT_GREY);
  _lpPrint(tft, &Roboto_Black_12, cx + 8, cy - R - 16, "+90\xB0", TFT_GREY, -1);
  _lpPrint(tft, &Roboto_Black_12, cx + R + 12, cy - 6, "0\xB0", TFT_GREY, -1);
  _lpPrint(tft, &Roboto_Black_12, cx + 8, cy + R + 4, "-90\xB0", TFT_GREY, -1);
  // Guides just inside the arc, pointing out at it: today's gravity-turn guide (yellow);
  // armed, the command (sky).
  auto bug = [&](float deg, uint16_t c) {
    int16_t tx, ty, ax, ay, bx, by;
    P(deg, R - 3, tx, ty); P(deg + 7.0f, R - 14, ax, ay); P(deg - 7.0f, R - 14, bx, by);
    tft.fillTriangle(tx, ty, ax, ay, bx, by, c);
  };
  bug(_lnchAsComputeTargetFPA(), TFT_YELLOW);
  if (state.apArmed) bug(state.apCmdPitch, TFT_SKY);
  const float fpa = _lnchAsComputeFPA();
  P(fpa, R - 8, nx, ny);
  for (int8_t o = -2; o <= 2; o++) tft.drawLine(cx, cy + o, nx, ny + o, TFT_DARK_GREEN);
  tft.fillCircle(cx, cy, 4, TFT_DARK_GREEN);
  // Value box.
  char b[10]; snprintf(b, sizeof b, "%+d\xB0", (int)lroundf(fpa));
  tft.drawRect(486, 240, 72, 26, TFT_LIGHT_GREY);
  _lpPrint(tft, &Roboto_Black_20, 522, 244, b, TFT_NEON_GREEN, 0);
}

static void _lpBox(KCM_TFT &tft, int16_t y, const char *lbl, const String &v, uint16_t c) {
  tft.drawRect(LP_CX, y, 118, 42, TFT_DARK_GREY);
  _lpPrint(tft, &Roboto_Black_12, LP_CX + 6, y + 4, lbl, TFT_GREY, -1);
  _lpPrint(tft, &Roboto_Black_20, LP_CX + 112, y + 18, v.c_str(), c, 1);
}

static void _lpDrawHdg(KCM_TFT &tft) {
  float hdg = state.heading; while (hdg < 0.0f) hdg += 360.0f; while (hdg >= 360.0f) hdg -= 360.0f;
  const float pxPerDeg = (LP_HDG_X1 - LP_HDG_X0) / (2.0f * LP_HDG_SPAN);
  const int16_t cxT = (LP_HDG_X0 + LP_HDG_X1) / 2;
  auto XH = [&](float d) -> int16_t {
    float diff = d - hdg; while (diff > 180.0f) diff -= 360.0f; while (diff < -180.0f) diff += 360.0f;
    return (int16_t)(cxT + constrain(diff, -LP_HDG_SPAN, LP_HDG_SPAN) * pxPerDeg);
  };
  _lpPrint(tft, &Roboto_Black_12, LP_HDG_X0, LP_HDG_Y - 50, "HDG", TFT_LIGHT_GREY, -1);
  tft.drawLine(LP_HDG_X0, LP_HDG_Y, LP_HDG_X1, LP_HDG_Y, TFT_GREY);
  for (int d = (int)floorf(hdg - LP_HDG_SPAN); d <= (int)ceilf(hdg + LP_HDG_SPAN); d++) {
    const int dd = ((d % 360) + 360) % 360;
    if (dd % 5) continue;
    const float diff = (float)d - hdg;
    if (fabsf(diff) > LP_HDG_SPAN) continue;
    const int16_t x = (int16_t)(cxT + diff * pxPerDeg);
    tft.drawLine(x, LP_HDG_Y, x, LP_HDG_Y + (dd % 10 ? 5 : 9), TFT_LIGHT_GREY);
    if (dd % 10 == 0 && fabsf(diff) > 4.0f && fabsf(diff) < LP_HDG_SPAN - 2.0f) {
      char b[6]; snprintf(b, sizeof b, "%d", dd);
      _lpPrint(tft, &Roboto_Black_12, x, LP_HDG_Y + 22, b, TFT_GREY, 0);
    }
  }
  auto tri = [&](float d, uint16_t c) {
    const int16_t x = XH(d);
    tft.fillTriangle(x, LP_HDG_Y + 2, x - 6, LP_HDG_Y + 12, x + 6, LP_HDG_Y + 12, c);
  };
  if (state.surfaceVel >= LNCH_AS_HDG_VEL_MIN_MS) tri(state.srfVelHeading, TFT_NEON_GREEN);
  tri(LNCH_AS_HDG_LAUNCH_AZ, TFT_YELLOW);
  if (state.apArmed) tri(state.apCmdHeading, TFT_SKY);
  int h = (int)lroundf(hdg) % 360;
  char b[8]; snprintf(b, sizeof b, "%03d\xB0", h);
  tft.fillRect(cxT - 27, LP_HDG_Y - 32, 54, 28, TFT_BLACK);
  tft.drawRect(cxT - 27, LP_HDG_Y - 32, 54, 28, TFT_LIGHT_GREY);
  _lpPrint(tft, &Roboto_Black_20, cxT, LP_HDG_Y - 27, b, TFT_NEON_GREEN, 0);
  if (state.apArmed) {
    char t[32], k[8]; _lpKm(k, sizeof k, state.apTargetAlt);
    snprintf(t, sizeof t, "TGT %s km  INC %d\xB0", k, (int)lroundf(state.apInclination));
    _lpPrint(tft, &Roboto_Black_12, LP_HDG_X0, LP_HDG_Y + 40, t, TFT_SKY, -1);
    _lpPrint(tft, &Roboto_Black_12, LP_HDG_X0, LP_HDG_Y + 58, state.apSoutherly ? "LAUNCH SOUTH" : "LAUNCH NORTH", TFT_SKY, -1);
  }
}

static void _lpDrawAtmoBar(KCM_TFT &tft) {
  const float atm = _lpAtmTop();
  const int16_t w = LP_AB_X1 - LP_AB_X0;
  _lpPrint(tft, &Roboto_Black_12, 6, LP_AB_Y + 2, "ATMO", TFT_LIGHT_GREY, -1);
  if (atm <= 0.0f) {
    tft.fillRect(LP_AB_X0, LP_AB_Y, w, LP_AB_H, TFT_OFF_BLACK);
    tft.drawRect(LP_AB_X0, LP_AB_Y, w, LP_AB_H, TFT_GREY);
    _lpPrint(tft, &Roboto_Black_12, LP_AB_X0 + w / 2, LP_AB_Y + 9, "NO ATMOSPHERE", TFT_GREY, 0);
    return;
  }
  // Density bands by altitude, the old gauge's colours: SKY (dense) to NAVY (thin).
  // Their edges are the fractions of the atmosphere's depth where KSP's (rho/rho0)^0.25
  // gauge crosses 0.75 and 0.35 on Kerbin, which hold roughly for every stock atmosphere.
  const int16_t xa = LP_AB_X0 + (int16_t)(0.09f * w), xb = LP_AB_X0 + (int16_t)(0.34f * w);
  tft.fillRect(LP_AB_X0, LP_AB_Y, xa - LP_AB_X0, LP_AB_H, TFT_SKY);
  tft.fillRect(xa, LP_AB_Y, xb - xa, LP_AB_H, TFT_FRENCH_BLUE);
  tft.fillRect(xb, LP_AB_Y, LP_AB_X1 - xb, LP_AB_H, TFT_NAVY);
  tft.drawRect(LP_AB_X0, LP_AB_Y, w, LP_AB_H, TFT_GREY);
  for (uint8_t i = 1; i < 14; i++) {
    const int16_t x = LP_AB_X0 + w * i / 14;
    tft.drawLine(x, LP_AB_Y, x, LP_AB_Y + (i % 7 ? 5 : 9), TFT_LIGHT_GREY);
  }
  const float f = constrain(state.altitude / atm, 0.0f, 1.0f);
  const int16_t x = LP_AB_X0 + (int16_t)(f * w);
  tft.fillTriangle(x, LP_AB_Y - 2, x - 6, LP_AB_Y - 12, x + 6, LP_AB_Y - 12, TFT_WHITE);
  tft.fillTriangle(x, LP_AB_Y + LP_AB_H + 2, x - 6, LP_AB_Y + LP_AB_H + 12, x + 6, LP_AB_Y + LP_AB_H + 12, TFT_WHITE);
  char b[16], k[8];
  _lpKm(k, sizeof k, state.altitude); snprintf(b, sizeof b, "%s km", k);
  _lpPrint(tft, &Roboto_Black_12, constrain(x + 10, LP_AB_X0, LP_AB_X1 - 50), LP_AB_Y - 16, b, TFT_WHITE, -1);
  snprintf(b, sizeof b, "%d %%", (int)lroundf(f * 100.0f));
  _lpPrint(tft, &Roboto_Black_12, 6, LP_AB_Y + 18, b, TFT_GREY, -1);
  _lpKm(k, sizeof k, atm / 2.0f); snprintf(b, sizeof b, "%s km", k);
  _lpPrint(tft, &Roboto_Black_12, LP_AB_X0, LP_AB_Y + LP_AB_H + 14, "GND", TFT_GREY, 0);
  _lpPrint(tft, &Roboto_Black_12, LP_AB_X0 + w / 2, LP_AB_Y + LP_AB_H + 14, b, TFT_GREY, 0);
  _lpKm(k, sizeof k, atm); snprintf(b, sizeof b, "%s km", k);
  _lpPrint(tft, &Roboto_Black_12, LP_AB_X1, LP_AB_Y + LP_AB_H + 14, b, TFT_GREY, 0);
}

// Entry points, called by the ASCENT left-panel hooks in Screen_LNCH_Ascent.ino.
void lnchProfileChrome(KCM_TFT &tft) { (void)tft; }   // nothing static: the panel repaints whole

void lnchProfileDraw(KCM_TFT &tft) {
  tft.fillRect(0, TITLE_TOP, LP_LEFT_W, SCREEN_H - TITLE_TOP, TFT_BLACK);
  _lpDrawProfile(tft);
  _lpDrawFpa(tft);
  _lpBox(tft, 272, "V.VRT m/s", formatSepI64((int64_t)lroundf(state.verticalVel)),
         state.verticalVel < 0.0f ? TFT_RED : TFT_NEON_GREEN);
  {
    const bool orb = _lnchAsShowOrbitalVelocity();
    _lpBox(tft, 320, orb ? "V.ORB m/s" : "V.SRF m/s",
           formatSepI64((int64_t)lroundf(orb ? state.orbitalVel : state.surfaceVel)), TFT_NEON_GREEN);
  }
  _lpDrawHdg(tft);
  _lpDrawAtmoBar(tft);
}
