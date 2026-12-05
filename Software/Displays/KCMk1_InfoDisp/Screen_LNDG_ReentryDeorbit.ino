/***************************************************************************************
   Screen_LNDG_ReentryDeorbit.ino -- DE-ORBIT mode of the RE-ENTRY screen (screen_LNDGRE).

   1.23.0 (gap G2). On a body with no atmosphere there is no re-entry, and until now the
   mission ladder had nothing for the fall from orbit: a lander leaving Mun orbit sat on
   ORBIT until POWERED DESCENT took it at 10 km. RE-ENTRY is the screen for "coming down
   from orbit", so on an airless body it becomes DE-ORBIT: the same key, the same screen
   id, a layout for a fall that only engines can stop. The mode follows the body
   (currentBody.hasAtmo); the title bar reads DE-ORBIT and the sidebar key DEORB.

   Left zone (x < RE_DIV_X):
     - ALTITUDE tape   : altitude above sea level, with the ground under the vessel
                         (altitude - radar altitude) in brown, the body's highest
                         terrain, and markers for the vessel (white), periapsis (magenta)
                         and the ignition altitude (orange).
     - BRAKE PROFILE   : radar altitude against time, from the November expansion
                         concept. The descent flown so far (solid green, ending in a
                         white dot), the fall with no burn (dashed grey) to its impact,
                         the ignition point (orange ring) and the braking burn from it
                         (dotted green) down to the final descent at a set rate.
     - RETRO ALIGNMENT : the RE-ENTRY ball, smaller: surface retrograde against the nose.
     - STOP dV / STAGE dV : what stopping and setting down will cost against what the
                         stage holds; then the throttle.
   Text panel (x >= RE_TXT_X): T+GRND, ALT.RDR, V.SRF, V.VRT, PeA, T+IGN; STG.BRN and
   dV.STG; GEAR and SAS.

   Where the numbers come from. The braking burn is integrated: full thrust against the
   surface velocity, gravity less the centrifugal term of the horizontal speed, until the
   speed is down to the final descent rate; the rest goes down at that rate.
     - With the landing autopilot's BRAKE armed (landing frame 0xA9, sent to this panel)
       the plan is the autopilot's: its acceleration, margin and descent rate, and its
       ignition altitude (Mission_Autopilot.md 7.2),
           h_ign = v^2 / (2 (a - g)) (1 + k) + |vs| 2 s + MARGIN,
       met on the no-burn path. So the screen shows where the autopilot will fire.
     - Otherwise the panel estimates the acceleration from the stage: dV.STG / STG.BRN,
       the stage's average at full throttle (KSP's stage burn time is at full thrust),
       derated by the autopilot's 25 % factor for an estimate. The ignition point is the
       LATEST one whose burn still ends MARGIN above the ground, found by bisection, less
       the autopilot's 2 s latency allowance. The autopilot's formula is not used here:
       it takes the whole speed as vertical, which is right for a final descent and fires
       far too early for a burn that is mostly killing horizontal speed. Radar
   altitude is taken as the height above flat ground ahead, which is what every screen
   on this panel assumes.
****************************************************************************************/
#include "KCMk1_InfoDisp.h"

// ── Layout ──
static const int16_t DO_CH_X = 124, DO_CH_Y = 88, DO_CH_W = 446, DO_CH_H = 300;   // chart plot box
static const int16_t DO_CH_R = DO_CH_X + DO_CH_W, DO_CH_B = DO_CH_Y + DO_CH_H;
static const int16_t DO_BALL_CX = 198, DO_BALL_CY = 502, DO_BALL_R = 70;
static const int16_t DO_BAR_X = 300, DO_BAR_W = 258;                 // dV bar and throttle bar
static const int16_t DO_DV_Y = 456, DO_DV_H = 34;
static const int16_t DO_TH_Y = 556, DO_TH_H = 18;
static const uint16_t DO_PLOT_BG = 0x18E3;                            // chart background (~#1C1C1C)
static const uint16_t DO_GRID    = 0x31A6;                            // grid lines (~#303430)

// ── Descent history (the path flown) ──
static const uint8_t  DO_HIST_N = 96;
static const uint32_t DO_HIST_MS = 2000;            // one sample every 2 s: 192 s of history
static float    _doHistH[DO_HIST_N];
static uint32_t _doHistT[DO_HIST_N];
static uint8_t  _doHistHead = 0, _doHistCount = 0;
static uint32_t _doHistLast = 0;

void deorbHistoryClear() { _doHistHead = 0; _doHistCount = 0; _doHistLast = 0; }

void deorbHistoryPush(uint32_t ms, float h) {
  _doHistH[_doHistHead] = h; _doHistT[_doHistHead] = ms;
  _doHistHead = (uint8_t)((_doHistHead + 1) % DO_HIST_N);
  if (_doHistCount < DO_HIST_N) _doHistCount++;
  _doHistLast = ms;
}

static void _doHistorySample() {
  const uint32_t now = millis();
  // A gap (another screen, a pause) makes the old path meaningless against "now".
  if (_doHistCount && now - _doHistLast > 4 * DO_HIST_MS) deorbHistoryClear();
  if (!_doHistCount || now - _doHistLast >= DO_HIST_MS) deorbHistoryPush(now, state.radarAlt);
}

// ── The plan ──
static DeorbPlan _doPlan;

static float _doNoBurnH(const DeorbPlan &p, float t) { return p.h + p.vv * t - 0.5f * p.an * t * t; }

// Ignition altitude by the autopilot's formula at total speed v and vertical speed vs.
static float _doIgnAlt(const DeorbPlan &p, float v, float vs) {
  const float g = currentBody.gravity;
  return v * v / (2.0f * (p.a - g)) * (1.0f + p.k) + fabsf(vs) * 2.0f + p.margin;
}

// Full thrust against the surface velocity from ignition at t0 (s from now on the no-burn
// path) until the speed is down to the final descent rate. Returns the radar altitude
// the burn ends at -- below zero when it cannot stop in time, so the search can bracket
// it. With record, fills the plan's curve, burn time and end altitude.
static float _doBurnFrom(DeorbPlan &p, float t0, bool record) {
  const float R  = currentBody.radius > 1.0f ? currentBody.radius : 200000.0f;
  const float g0 = state.altitude - state.radarAlt;          // ground height under the vessel
  const float a  = p.ap ? p.a : p.a / (1.0f + p.k);           // the estimate's safety factor
  const float stopV = -p.desc, dt = 0.25f;
  float vh = p.vh, vs = p.vv - p.an * t0, h = _doNoBurnH(p, t0), t = 0.0f;
  uint8_t n = 0;
  if (record) { p.cT[n] = t0; p.cH[n] = fmaxf(h, 0.0f); n++; }
  for (int i = 0; i < 4000; i++) {
    const float v = sqrtf(vh * vh + vs * vs);
    if (v <= stopV) break;
    if (!record && h < -20000.0f) break;
    const float rr  = R + g0 + fmaxf(h, 0.0f);
    const float net = currentBody.gravity * (R / rr) * (R / rr) - vh * vh / rr;
    vh += -a * vh / v * dt;
    vs += (-a * vs / v - net) * dt;
    if (vh < 0.0f) vh = 0.0f;
    h += vs * dt; t += dt;
    if (record && (i % 8) == 7 && n < DO_CURVE_N - 1) { p.cT[n] = t0 + t; p.cH[n] = fmaxf(h, 0.0f); n++; }
  }
  if (record) {
    p.cT[n] = t0 + t; p.cH[n] = fmaxf(h, 0.0f); n++;
    p.nCurve = n; p.tBurn = t; p.hEnd = fmaxf(h, 0.0f);
  }
  return h;
}

static void _doComputePlan(DeorbPlan &p) {
  memset(&p, 0, sizeof(p));
  p.tIgn = -1.0f; p.tImpact = -1.0f;
  p.h  = state.radarAlt;
  p.vv = state.verticalVel;
  p.vh = sqrtf(fmaxf(0.0f, state.surfaceVel * state.surfaceVel - p.vv * p.vv));
  const float R  = currentBody.radius > 1.0f ? currentBody.radius : 200000.0f;
  const float r  = R + fmaxf(state.altitude, 0.0f);
  const float gl = currentBody.gravity * (R / r) * (R / r);
  p.an = gl - p.vh * p.vh / r;
  p.falling = (p.h > 0.0f && !(state.situation & (sit_Landed | sit_Splashed)) && p.vv < 0.0f);

  // No-burn impact: h + vv t - an t^2 / 2 = 0, the first positive root.
  if (p.h > 0.0f) {
    if (fabsf(p.an) < 1e-4f) { if (p.vv < 0.0f) p.tImpact = p.h / -p.vv; }
    else {
      const float disc = p.vv * p.vv + 2.0f * p.an * p.h;
      if (disc >= 0.0f) {
        const float s = sqrtf(disc), t1 = (p.vv + s) / p.an, t2 = (p.vv - s) / p.an;
        float t = -1.0f;
        if (t1 > 0.0f) t = t1;
        if (t2 > 0.0f && (t < 0.0f || t2 < t)) t = t2;
        p.tImpact = t;
      }
    }
  }

  // Braking acceleration: the autopilot's when BRAKE is armed, else the stage average.
  static const float kBySource[3] = { 0.25f, 0.10f, 0.05f };   // EST, MEAS, TWR
  if ((state.ldFlags & 0x02) && state.ldAccelEst > 0.0f) {
    p.ap = true; p.a = state.ldAccelEst;
    p.k = kBySource[state.ldAccelSource < 3 ? state.ldAccelSource : 0];
    p.margin = state.ldMargin; p.desc = state.ldDescRate;
  } else {
    p.a = (state.stageDeltaV > 0.0f && state.stageBurnTime > 0.0f) ? state.stageDeltaV / state.stageBurnTime : 0.0f;
    p.k = 0.25f; p.margin = DEORB_MARGIN_M; p.desc = DEORB_DESC_RATE_MS;
  }
  if (p.desc > -0.5f) p.desc = -0.5f;
  if (p.a <= 0.0f) return;
  p.lowTwr = (p.a <= 1.2f * currentBody.gravity);
  if (p.lowTwr || !p.falling || p.tImpact < 0.0f) return;

  // Ignition. With the autopilot's BRAKE armed, where the autopilot will fire: the first
  // time on the no-burn path that h falls to its h_ign. Without it, the latest ignition
  // that still stops at the margin: the burn below is integrated from a trial ignition
  // time, and bisection finds the time whose burn ends exactly MARGIN up, less the same
  // 2 s latency allowance the autopilot carries. (The autopilot's formula takes the whole
  // speed as vertical, which is right for a final descent and far too early for a burn
  // that is mostly killing horizontal speed: from 20 km over the Mun it fires at 16 km.)
  if (p.ap) {
    const float dt = 0.25f;
    float prevT = 0.0f, prevD = 0.0f;
    for (float t = 0.0f; t <= p.tImpact; t += dt) {
      const float vs = p.vv - p.an * t;
      const float v  = sqrtf(p.vh * p.vh + vs * vs);
      const float d  = _doNoBurnH(p, t) - _doIgnAlt(p, v, vs);
      if (d <= 0.0f) {
        if (t == 0.0f) { p.late = true; p.tIgn = 0.0f; }
        else           p.tIgn = prevT + dt * prevD / (prevD - d);
        break;
      }
      prevT = t; prevD = d;
    }
  } else {
    float lo = 0.0f, hi = p.tImpact;
    if (_doBurnFrom(p, 0.0f, false) < p.margin) { p.late = true; p.tIgn = 0.0f; }
    else {
      for (uint8_t i = 0; i < 18; i++) {
        const float mid = 0.5f * (lo + hi);
        if (_doBurnFrom(p, mid, false) >= p.margin) lo = mid; else hi = mid;
      }
      p.tIgn = fmaxf(0.0f, lo - DEORB_LATENCY_S);
    }
  }
  if (p.tIgn < 0.0f) return;
  p.hIgn = fmaxf(0.0f, _doNoBurnH(p, p.tIgn));
  _doBurnFrom(p, p.tIgn, true);
  const float tail = p.hEnd / -p.desc;
  p.tTouch = p.tIgn + p.tBurn + tail;
  // dV at the acceleration the burn was planned on (the derated one for an estimate,
  // which also carries its longer gravity loss), plus hovering down the last stretch.
  p.stopDv = (p.ap ? p.a : p.a / (1.0f + p.k)) * p.tBurn + currentBody.gravity * tail;
}

// The plan is worked out once per frame, for both the chart and the panel. The ladder
// uses none of it: what screen to show never depends on this estimate.
static void _doUpdatePlan() { _doComputePlan(_doPlan); }

/***************************************************************************************
   WIDGET: ALTITUDE TAPE
****************************************************************************************/
static void _doDrawTape(KCM_TFT &tft) {
  const DeorbPlan &p = _doPlan;
  const float ground = fmaxf(0.0f, state.altitude - state.radarAlt);
  float top = fmaxf(state.altitude, currentBody.minSafe) * 1.15f;
  if (top < 1000.0f) top = 1000.0f;
  static const float steps[] = { 200, 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000 };
  float step = 100000.0f;
  for (uint8_t i = 0; i < 9; i++) if (steps[i] >= top / 5.0f) { step = steps[i]; break; }
  top = ceilf(top / step) * step;

  const int16_t yTop = RE_TAPE_Y + RE_TAPE_M, yBot = RE_TAPE_BOT - RE_TAPE_M, uh = yBot - yTop;
  auto y = [&](float a) -> int16_t { float f = a / top; f = constrain(f, 0.0f, 1.0f); return (int16_t)(yBot - f * uh); };
  const int16_t ix = RE_TAPE_X + 1, iw = RE_TAPE_W - 2, barR = RE_TAPE_X + RE_TAPE_W;

  tft.fillRect(14, RE_TAPE_Y, (barR + RE_TAPE_GUT) - 14, RE_TAPE_H + 2, TFT_BLACK);
  tft.fillRect(ix, yTop, iw, uh, TFT_OFF_BLACK);
  if (ground > 0.0f) tft.fillRect(ix, y(ground), iw, yBot - y(ground), TFT_UPS_BROWN);
  // Highest terrain on the body: the altitude no orbit below is safe from.
  if (currentBody.minSafe > 0.0f) {
    const int16_t ym = y(currentBody.minSafe);
    for (int16_t x = ix; x < ix + iw; x += 6) tft.drawLine(x, ym, min(x + 3, ix + iw - 1), ym, TFT_LIGHT_GREY);
  }

  tft.setFont(Roboto_Black_12);
  tft.setTextColor(TFT_LIGHT_GREY, TFT_BLACK);
  for (float m = 0.0f; m <= top + 1.0f; m += step) {
    const int16_t ty = y(m);
    tft.drawLine(RE_TAPE_X + 1, ty, RE_TAPE_X + 8, ty, TFT_LIGHT_GREY);
    tft.drawLine(barR - 9, ty, barR - 2, ty, TFT_LIGHT_GREY);
    char buf[8];
    if (step < 1000.0f) snprintf(buf, sizeof(buf), "%.1f", m / 1000.0f);
    else                snprintf(buf, sizeof(buf), "%d", (int)(m / 1000.0f + 0.5f));
    const int16_t lw = getFontStringWidth(&Roboto_Black_12, buf);
    tft.setCursor(RE_TAPE_X - 3 - lw, max((int)RE_TAPE_Y, min((int)(RE_TAPE_BOT - 14), (int)ty - 7)));
    tft.print(buf);
  }
  tft.drawRect(RE_TAPE_X, yTop, RE_TAPE_W, uh, TFT_GREY);

  // Markers in the right gutter: ignition (orange), periapsis (magenta), vessel (white).
  auto marker = [&](float alt, uint16_t c, bool hollow) {
    const int16_t my = y(alt), mx = barR + 3;
    if (hollow) tft.drawTriangle(mx, my, mx + 12, my - 7, mx + 12, my + 7, c);
    else        tft.fillTriangle(mx, my, mx + 12, my - 7, mx + 12, my + 7, c);
  };
  if (p.tIgn >= 0.0f) marker(ground + p.hIgn, TFT_ORANGE, false);
  {
    const bool below = (state.periapsis < 0.0f);
    marker(fmaxf(state.periapsis, 0.0f), TFT_MAGENTA, below);   // hollow: below sea level
    tft.setTextColor(TFT_MAGENTA, TFT_BLACK);
    tft.setCursor(barR + 16, y(fmaxf(state.periapsis, 0.0f)) - 6);
    tft.print("Pe");
  }
  tft.fillRect(ix - 1, y(state.altitude) - 1, iw + 2, 3, TFT_WHITE);
  marker(state.altitude, TFT_WHITE, false);
}

/***************************************************************************************
   WIDGET: BRAKE PROFILE (radar altitude against time)
****************************************************************************************/
static void _doDashed(KCM_TFT &tft, int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t c, uint8_t on, uint8_t off) {
  const float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  if (len < 1.0f) return;
  for (float s = 0.0f; s < len; s += on + off) {
    const float e = fminf(s + on, len);
    tft.drawLine(x0 + (int16_t)(dx * s / len), y0 + (int16_t)(dy * s / len),
                 x0 + (int16_t)(dx * e / len), y0 + (int16_t)(dy * e / len), c);
  }
}

static void _doDrawProfile(KCM_TFT &tft) {
  const DeorbPlan &p = _doPlan;
  const uint32_t now = millis();

  // Time window: enough ahead for the impact and the end of the braking burn (the slow
  // final descent after it runs off the right edge), a quarter of that behind.
  float ahead = fmaxf(p.tImpact, p.tIgn >= 0.0f ? p.tIgn + p.tBurn : 0.0f);
  ahead = constrain(ahead * 1.12f, 30.0f, 900.0f);
  const float behind = ahead * 0.25f;
  // Height: the highest point of the flown path in the window, or now.
  float hMax = fmaxf(p.h, 1.0f);
  for (uint8_t i = 0; i < _doHistCount; i++) {
    const uint8_t j = (uint8_t)((_doHistHead + DO_HIST_N - 1 - i) % DO_HIST_N);
    if ((now - _doHistT[j]) / 1000.0f <= behind) hMax = fmaxf(hMax, _doHistH[j]);
  }
  static const float steps[] = { 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000 };
  float hs = 50000.0f;
  for (uint8_t i = 0; i < 10; i++) if (steps[i] * 4.0f >= hMax * 1.1f) { hs = steps[i]; break; }
  const float hTop = ceilf(hMax * 1.1f / hs) * hs;

  auto X = [&](float t) -> int16_t { return (int16_t)(DO_CH_X + (t + behind) / (ahead + behind) * DO_CH_W); };
  auto Y = [&](float h) -> int16_t { float f = constrain(h / hTop, 0.0f, 1.0f); return (int16_t)(DO_CH_B - f * DO_CH_H); };

  // Plot box, grid and axes.
  tft.fillRect(DO_CH_X, DO_CH_Y, DO_CH_W, DO_CH_H + 1, DO_PLOT_BG);
  tft.setFont(Roboto_Black_12);
  for (float hh = hs; hh < hTop + 1.0f; hh += hs) {
    const int16_t gy = Y(hh);
    tft.drawLine(DO_CH_X, gy, DO_CH_R - 1, gy, DO_GRID);
    char buf[12];
    if (hh >= 1000.0f) snprintf(buf, sizeof(buf), "%g km", hh / 1000.0f); else snprintf(buf, sizeof(buf), "%d m", (int)hh);
    tft.setTextColor(TFT_GREY);
    tft.setCursor(DO_CH_X + 4, gy + 3); tft.print(buf);
  }
  tft.drawLine(DO_CH_X, DO_CH_B, DO_CH_R - 1, DO_CH_B, TFT_LIGHT_GREY);         // the ground
  tft.drawLine(DO_CH_X, DO_CH_B + 1, DO_CH_R - 1, DO_CH_B + 1, TFT_LIGHT_GREY);
  const int16_t xNow = X(0.0f);
  _doDashed(tft, xNow, DO_CH_Y, xNow, DO_CH_B, TFT_GREY, 3, 4);
  tft.setTextColor(TFT_GREY); tft.setCursor(xNow + 4, DO_CH_Y + 4); tft.print("NOW");

  // Time axis caption, under the box.
  {
    char buf[40], a[12], b[12];
    snprintf(a, sizeof(a), "%s", formatTimeCompact(behind).c_str());
    snprintf(b, sizeof(b), "%s", formatTimeCompact(ahead).c_str());
    snprintf(buf, sizeof(buf), "-%s  ...  +%s", a, b);
    tft.fillRect(DO_CH_X, DO_CH_B + 3, DO_CH_W, 16, TFT_BLACK);
    textCenter(tft, &Roboto_Black_12, DO_CH_X, DO_CH_B + 3, DO_CH_W, 14, String(buf), TFT_GREY, TFT_BLACK);
  }

  // The path flown: solid green, oldest to newest, ending at now.
  {
    int16_t px = -1, py = -1;
    for (int i = (int)_doHistCount - 1; i >= 0; i--) {
      const uint8_t j = (uint8_t)((_doHistHead + DO_HIST_N - 1 - i) % DO_HIST_N);
      const float t = -(float)(now - _doHistT[j]) / 1000.0f;
      if (-t > behind) continue;
      const int16_t x = X(t), yy = Y(_doHistH[j]);
      if (px >= 0) { tft.drawLine(px, py, x, yy, TFT_NEON_GREEN); tft.drawLine(px, py + 1, x, yy + 1, TFT_NEON_GREEN); }
      px = x; py = yy;
    }
    if (px >= 0) { tft.drawLine(px, py, xNow, Y(p.h), TFT_NEON_GREEN); tft.drawLine(px, py + 1, xNow, Y(p.h) + 1, TFT_NEON_GREEN); }
  }

  // The fall with no burn: dashed grey to the impact, labelled with its time.
  if (p.tImpact > 0.0f) {
    const float tEnd = fminf(p.tImpact, ahead);
    const uint8_t N = 40;
    for (uint8_t i = 0; i < N; i += 2) {
      const float t0 = tEnd * i / N, t1 = tEnd * (i + 1) / N;
      tft.drawLine(X(t0), Y(_doNoBurnH(p, t0)), X(t1), Y(_doNoBurnH(p, t1)), TFT_LIGHT_GREY);
    }
    if (p.tImpact <= ahead) {
      const int16_t ix = X(p.tImpact), iy = DO_CH_B;
      tft.drawLine(ix - 5, iy - 5, ix + 5, iy + 5, TFT_RED); tft.drawLine(ix - 5, iy + 5, ix + 5, iy - 5, TFT_RED);
    }
  }

  // Legend, top right: what each line is, with the impact time and the descent rate.
  {
    const int16_t lx = DO_CH_R - 206, ly = DO_CH_Y + 8;
    tft.setFont(Roboto_Black_12);
    tft.drawLine(lx, ly + 6, lx + 22, ly + 6, TFT_NEON_GREEN); tft.drawLine(lx, ly + 7, lx + 22, ly + 7, TFT_NEON_GREEN);
    tft.setTextColor(TFT_LIGHT_GREY); tft.setCursor(lx + 30, ly); tft.print("flown");
    _doDashed(tft, lx, ly + 24, lx + 22, ly + 24, TFT_LIGHT_GREY, 4, 3);
    tft.setCursor(lx + 30, ly + 18);
    if (p.tImpact > 0.0f) { tft.print("no burn: impact "); tft.print(formatTimeCompact(p.tImpact)); }
    else                    tft.print("no burn: no impact");
    _doDashed(tft, lx, ly + 42, lx + 22, ly + 42, TFT_NEON_GREEN, 2, 3);
    tft.setCursor(lx + 30, ly + 36);
    char buf[24]; snprintf(buf, sizeof(buf), "brake, then %d m/s", (int)lroundf(p.desc));
    tft.print(buf);
  }

  // The braking burn: dotted green from the ignition point, then the final descent.
  if (p.tIgn >= 0.0f && p.nCurve > 1) {
    for (uint8_t i = 1; i < p.nCurve; i++) {
      if (p.cT[i - 1] > ahead) break;
      const int16_t x0 = X(p.cT[i - 1]), y0 = Y(p.cH[i - 1]), x1 = X(fminf(p.cT[i], ahead)), y1 = Y(p.cH[i]);
      _doDashed(tft, x0, y0, x1, y1, TFT_NEON_GREEN, 2, 3);
      _doDashed(tft, x0, y0 + 1, x1, y1 + 1, TFT_NEON_GREEN, 2, 3);
    }
    const float tE = p.tIgn + p.tBurn;
    if (tE < ahead) {
      const float tTo = fminf(p.tTouch, ahead);
      const float hTo = p.hEnd + p.desc * (tTo - tE);
      _doDashed(tft, X(tE), Y(p.hEnd), X(tTo), Y(fmaxf(hTo, 0.0f)), TFT_NEON_GREEN, 2, 3);
    }
    // Ignition ring and its label.
    const int16_t gx = X(p.tIgn), gy = Y(p.hIgn);
    const uint16_t ic = p.late ? TFT_RED : TFT_ORANGE;
    tft.drawCircle(gx, gy, 8, ic); tft.drawCircle(gx, gy, 9, ic); tft.drawCircle(gx, gy, 10, ic);
    char l1[24], l2[28];
    if (p.late) snprintf(l1, sizeof(l1), "IGN NOW");
    else        snprintf(l1, sizeof(l1), "IGN %s", formatAlt(p.hIgn).c_str());
    snprintf(l2, sizeof(l2), "%s margin %d m", p.ap ? "A/P" : "est.", (int)lroundf(p.margin));
    tft.setFont(Roboto_Black_16);
    const int16_t w1 = getFontStringWidth(&Roboto_Black_16, l1);
    int16_t lx = gx + 14;
    if (lx + w1 > DO_CH_R - 4) lx = gx - 14 - w1;
    const int16_t ly = max((int)DO_CH_Y + 22, gy - 22);
    tft.setTextColor(ic); tft.setCursor(lx, ly); tft.print(l1);
    tft.setFont(Roboto_Black_12); tft.setCursor(lx, ly + 20); tft.print(l2);
  } else if (p.falling) {
    const char *msg = (p.a <= 0.0f) ? "NO THRUST ON THIS STAGE" : (p.lowTwr ? "THRUST TOO LOW TO BRAKE" : nullptr);
    if (msg) textCenter(tft, &Roboto_Black_16, DO_CH_X, DO_CH_Y + 30, DO_CH_W, 20, String(msg), TFT_RED, DO_PLOT_BG);
  }

  // Now.
  tft.fillCircle(xNow, Y(p.h), 6, TFT_WHITE);
  tft.drawRect(DO_CH_X - 1, DO_CH_Y - 1, DO_CH_W + 2, DO_CH_H + 3, TFT_GREY);
}

/***************************************************************************************
   WIDGET: STOP dV vs STAGE dV, and the throttle
****************************************************************************************/
static void _doDrawBars(KCM_TFT &tft) {
  const DeorbPlan &p = _doPlan;
  tft.fillRect(DO_BAR_X - 8, 408, DO_BAR_W + 16, 190, TFT_BLACK);
  textCenter(tft, &Roboto_Black_12, DO_BAR_X, 412, DO_BAR_W, 14, String("STOP \xCE\x94V vs STAGE \xCE\x94V"), TFT_LIGHT_GREY, TFT_BLACK);

  const bool have = (p.tIgn >= 0.0f);
  float top = fmaxf(state.stageDeltaV, have ? p.stopDv : 0.0f) * 1.2f;
  static const float steps[] = { 50, 100, 200, 250, 500, 1000, 2000, 5000 };
  float st = 5000.0f;
  for (uint8_t i = 0; i < 8; i++) if (steps[i] * 5.0f >= top) { st = steps[i]; break; }
  top = fmaxf(ceilf(top / st) * st, st);
  auto X = [&](float v) -> int16_t { return (int16_t)(DO_BAR_X + constrain(v / top, 0.0f, 1.0f) * DO_BAR_W); };

  const bool shortDv = have && p.stopDv > state.stageDeltaV;
  tft.fillRect(DO_BAR_X, DO_DV_Y, DO_BAR_W, DO_DV_H, TFT_OFF_BLACK);
  tft.fillRect(DO_BAR_X, DO_DV_Y, X(state.stageDeltaV) - DO_BAR_X, DO_DV_H, shortDv ? TFT_DARK_RED : TFT_DARK_GREEN);
  tft.drawRect(DO_BAR_X - 1, DO_DV_Y - 1, DO_BAR_W + 2, DO_DV_H + 2, TFT_GREY);
  tft.setFont(Roboto_Black_12);
  {
    char b[12]; snprintf(b, sizeof(b), "%d", (int)lroundf(state.stageDeltaV));
    const int16_t w = getFontStringWidth(&Roboto_Black_12, b);
    const int16_t sx = X(state.stageDeltaV);
    tft.setTextColor(shortDv ? TFT_RED : TFT_NEON_GREEN);
    tft.setCursor(sx - w - 4 < DO_BAR_X + 2 ? sx + 4 : sx - w - 4, DO_DV_Y + DO_DV_H - 16); tft.print(b);
  }
  if (have) {
    const int16_t sx = X(p.stopDv);
    tft.fillRect(sx - 1, DO_DV_Y - 6, 3, DO_DV_H + 12, TFT_WHITE);
    char b[16]; snprintf(b, sizeof(b), "STOP %d", (int)lroundf(p.stopDv));
    const int16_t w = getFontStringWidth(&Roboto_Black_12, b);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(constrain(sx - w / 2, DO_BAR_X, DO_BAR_X + DO_BAR_W - w), DO_DV_Y - 22); tft.print(b);
  }
  // Axis.
  tft.setTextColor(TFT_GREY, TFT_BLACK);
  for (float v = 0.0f; v <= top + 0.5f; v += st) {
    char b[8]; snprintf(b, sizeof(b), "%d", (int)v);
    const int16_t w = getFontStringWidth(&Roboto_Black_12, b), x = X(v);
    tft.drawLine(x, DO_DV_Y + DO_DV_H + 1, x, DO_DV_Y + DO_DV_H + 4, TFT_GREY);
    tft.setCursor(constrain(x - w / 2, DO_BAR_X - 6, DO_BAR_X + DO_BAR_W + 6 - w), DO_DV_Y + DO_DV_H + 6); tft.print(b);
  }
  {
    char b[40];
    if (!have) snprintf(b, sizeof(b), "m/s");
    else if (shortDv) snprintf(b, sizeof(b), "m/s  SHORT %d m/s", (int)lroundf(p.stopDv - state.stageDeltaV));
    else snprintf(b, sizeof(b), "m/s  margin %d m/s", (int)lroundf(state.stageDeltaV - p.stopDv));
    textCenter(tft, &Roboto_Black_12, DO_BAR_X, DO_DV_Y + DO_DV_H + 22, DO_BAR_W, 14, String(b),
               shortDv ? TFT_RED : TFT_LIGHT_GREY, TFT_BLACK);
  }

  // Throttle.
  tft.setFont(Roboto_Black_12); tft.setTextColor(TFT_LIGHT_GREY, TFT_BLACK);
  tft.setCursor(DO_BAR_X - 6, DO_TH_Y + 3); tft.print("THRTL");
  const int16_t tx = DO_BAR_X + 46, tw = DO_BAR_W - 46;
  tft.fillRect(tx, DO_TH_Y, tw, DO_TH_H, TFT_OFF_BLACK);
  const float th = constrain(state.throttle, 0.0f, 1.0f);
  if (th > 0.0f) tft.fillRect(tx, DO_TH_Y, (int16_t)(th * tw), DO_TH_H, TFT_DARK_GREEN);
  tft.drawRect(tx - 1, DO_TH_Y - 1, tw + 2, DO_TH_H + 2, TFT_GREY);
}

/***************************************************************************************
   CHROME / DRAW
****************************************************************************************/
static const uint8_t DO_NR = 8;

static void _lndgChromeDeorbit(KCM_TFT &tft) {
  tft.drawLine(RE_DIV_X, TITLE_TOP, RE_DIV_X, SCREEN_H - 1, TFT_GREY);
  drawVerticalText(tft, 0, RE_TAPE_Y, 14, RE_TAPE_H, &Roboto_Black_12, "ALTITUDE", TFT_LIGHT_GREY, TFT_BLACK);
  textCenter(tft, &Roboto_Black_12, DO_CH_X, DO_CH_Y - 16, DO_CH_W, 14, String("BRAKE PROFILE"), TFT_LIGHT_GREY, TFT_BLACK);

  static const char *labels[6] = { "T+GRND", "ALT.RDR", "V.SRF", "V.VRT", "PeA", "T+IGN" };
  for (uint8_t r = 0; r < 6; r++)
    printDispChrome(tft, RE_LF, RE_TXT_X, rowYFor(r, DO_NR), RE_TXT_W, rowHFor(DO_NR), labels[r], COL_LABEL, COL_BACK, COL_NO_BDR);
  tft.drawLine(RE_DIV_X, rowYFor(6, DO_NR) - ROW_PAD, CONTENT_W - 1, rowYFor(6, DO_NR) - ROW_PAD, TFT_GREY);
  const uint16_t RHW = RE_TXT_W / 2;
  {
    const uint16_t y = rowYFor(6, DO_NR), h = rowHFor(DO_NR);
    printDispChrome(tft, RE_LF6, RE_TXT_X, y, RHW - ROW_PAD, h, "STG.BRN", COL_LABEL, COL_BACK, COL_NO_BDR);
    printDispChrome(tft, RE_LF6, RE_TXT_X + RHW + ROW_PAD, y, RHW - ROW_PAD, h, "\xCE\x94V.STG", COL_LABEL, COL_BACK, COL_NO_BDR);
  }
  for (int8_t dx = -1; dx <= 1; dx++)
    tft.drawLine(RE_TXT_X + RHW + dx, rowYFor(6, DO_NR), RE_TXT_X + RHW + dx, SCREEN_H - 1, TFT_GREY);
}

static void _lndgDrawDeorbit(KCM_TFT &tft) {
  const uint16_t RHW = RE_TXT_W / 2;
  uint16_t fg, bg;
  auto val = [&](uint8_t row, const char *label, const String &v, uint16_t f, uint16_t b) {
    drawValue(tft, screen_LNDGRE, row, RE_TXT_X, RE_TXT_W, label, v, f, b, RE_VF, DO_NR);
  };

  ttgAdvanceAccel();
  _doHistorySample();
  _doUpdatePlan();
  const DeorbPlan &p = _doPlan;

  _doDrawTape(tft);
  _doDrawProfile(tft);
  _reDrawBallAt(tft, DO_BALL_CX, DO_BALL_CY, DO_BALL_R);
  _doDrawBars(tft);

  // Row 0: T+GRND, the time to the ground if nothing is done.
  {
    const float tg = estimateTimeToGround();
    lndgTGroundColors(tg, fg, bg);
    val(0, "T+GRND", tg >= 0.0f ? formatTimeCompact(tg) : String("---"), fg, bg);
  }
  // Row 1: ALT.RDR
  fg = (state.radarAlt < ALT_RDR_ALARM_M) ? TFT_WHITE : (state.radarAlt < ALT_RDR_WARN_M) ? TFT_YELLOW : TFT_DARK_GREEN;
  bg = (state.radarAlt < ALT_RDR_ALARM_M) ? TFT_RED : TFT_BLACK;
  val(1, "ALT.RDR", formatAlt(state.radarAlt), fg, bg);
  // Row 2: V.SRF
  val(2, "V.SRF", fmtMs(state.surfaceVel), TFT_DARK_GREEN, TFT_BLACK);
  // Row 3: V.VRT — hazard colours only near the ground, as on RE-ENTRY.
  {
    const float vv = state.verticalVel;
    if (state.radarAlt < ALT_RDR_WARN_M) {
      fg = (vv < LNDG_VVRT_ALARM_MS) ? TFT_WHITE : (vv < LNDG_VVRT_WARN_MS) ? TFT_YELLOW : TFT_DARK_GREEN;
      bg = (vv < LNDG_VVRT_ALARM_MS) ? TFT_RED : TFT_BLACK;
    } else { fg = TFT_DARK_GREEN; bg = TFT_BLACK; }
    val(3, "V.VRT", fmtMs(vv), fg, bg);
  }
  // Row 4: PeA — below the ground under the vessel is an impact course; below the
  // body's highest terrain is an orbit that is not safe.
  {
    const float ground = state.altitude - state.radarAlt;
    if (state.periapsis < ground)                { fg = TFT_WHITE; bg = TFT_RED; }
    else if (state.periapsis < currentBody.minSafe) { fg = TFT_YELLOW; bg = TFT_BLACK; }
    else                                         { fg = TFT_DARK_GREEN; bg = TFT_BLACK; }
    val(4, "PeA", formatAlt(state.periapsis), fg, bg);
  }
  // Row 5: T+IGN — time to the braking burn on the plan.
  {
    if (p.tIgn < 0.0f)      val(5, "T+IGN", "---", TFT_DARK_GREY, TFT_BLACK);
    else if (p.late)        val(5, "T+IGN", "NOW", TFT_WHITE, TFT_RED);
    else if (p.tIgn < DEORB_TIGN_WARN_S) val(5, "T+IGN", formatTimeCompact(p.tIgn), TFT_YELLOW, TFT_BLACK);
    else                    val(5, "T+IGN", formatTimeCompact(p.tIgn), TFT_DARK_GREEN, TFT_BLACK);
  }
  // Row 6: STG.BRN | dV.STG (half-width values beside their labels)
  {
    const uint16_t y = rowYFor(6, DO_NR), h = rowHFor(DO_NR);
    auto half = [&](uint8_t slot, uint16_t x, uint16_t w, const String &v, uint16_t f, uint16_t b) {
      RowCache &c = rowCache[screen_LNDGRE][slot];
      if (c.value == v && c.fg == f && c.bg == b) return;
      printValue(tft, &Roboto_Black_20, x, y, w, h, "", v, f, b, COL_BACK, printState[screen_LNDGRE][slot]);
      c.value = v; c.fg = f; c.bg = b;
    };
    // Seconds while it fits the half cell beside its label; the compact m:s form above that.
    String sb = "---";
    if (state.stageBurnTime > 0.0f)
      sb = (state.stageBurnTime < 1000.0f) ? String((int)lroundf(state.stageBurnTime)) + " s"
                                           : formatTimeCompact(state.stageBurnTime);
    half(6, RE_TXT_X + 86, RHW - ROW_PAD - 86, sb, state.stageBurnTime > 0.0f ? TFT_DARK_GREEN : TFT_DARK_GREY, TFT_BLACK);
    const bool shortDv = (p.tIgn >= 0.0f && p.stopDv > state.stageDeltaV);
    char b[12]; snprintf(b, sizeof(b), "%d", (int)lroundf(state.stageDeltaV));
    half(11, RE_TXT_X + RHW + ROW_PAD + 86, RHW - ROW_PAD - 86, String(b),
         shortDv ? TFT_WHITE : TFT_DARK_GREEN, shortDv ? TFT_RED : TFT_BLACK);
  }
  // Row 7: GEAR | SAS
  {
    const uint16_t y = rowYFor(7, DO_NR), rh = SCREEN_H - y;
    const uint16_t xL = RE_TXT_X - 2, wL = RHW + 2, xR = RE_TXT_X + RHW, wR = CONTENT_W - xR;
    {
      const bool down = state.gear_on;
      const String gv = down ? "DOWN" : "UP";
      RowCache &gc = rowCache[screen_LNDGRE][13];
      if (gc.value != gv) {
        ButtonLabel btn = down
            ? ButtonLabel{ "GEAR", TFT_WHITE,     TFT_WHITE,     TFT_DARK_GREEN, TFT_DARK_GREEN, TFT_GREY, TFT_GREY }
            : ButtonLabel{ "GEAR", TFT_DARK_GREY, TFT_DARK_GREY, TFT_OFF_BLACK,  TFT_OFF_BLACK,  TFT_GREY, TFT_GREY };
        drawButton(tft, xL, y, wL, rh, btn, RE_BTN, false);
        gc.value = gv;
      }
    }
    {
      // RETR is the braking attitude and STAB the hold; anything else held while
      // falling at a surface is shown red, as on RE-ENTRY. SAS off is not an alarm here:
      // with no air there is nothing to tumble the vessel.
      const char *ss; uint16_t sfg, sbg;
      switch (state.sasMode) {
        case 255: ss = "SAS";  sfg = TFT_DARK_GREY; sbg = TFT_OFF_BLACK;  break;
        case 0:   ss = "STAB"; sfg = TFT_WHITE;     sbg = TFT_DARK_GREEN; break;
        case 2:   ss = "RETR"; sfg = TFT_WHITE;     sbg = TFT_DARK_GREEN; break;
        default: { const char *v; uint16_t f, b; sasNavballLabel(state.sasMode, v, f, b);
                   ss = v; sfg = TFT_WHITE; sbg = TFT_RED; } break;
      }
      RowCache &sc = rowCache[screen_LNDGRE][14];
      const String ssv = ss;
      if (sc.value != ssv || sc.fg != sfg || sc.bg != sbg) {
        ButtonLabel btn = { ss, sfg, sfg, sbg, sbg, TFT_GREY, TFT_GREY };
        drawButton(tft, xR, y, wR, rh, btn, RE_BTN, false);
        sc.value = ssv; sc.fg = sfg; sc.bg = sbg;
      }
    }
  }
}
