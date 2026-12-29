/***************************************************************************************
   landing_autopilot.cpp — DESC / HOVR / BRAKE / ENTRY.
   Contract in landing_autopilot.h; design in Mission_Autopilot.md §5, §7.2, §7.7.
****************************************************************************************/
#include "dap.h"
#include "landing_autopilot.h"
#include "attitude_controller.h"
#include "control_links.h"
#include "debug.h"
#include <math.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "hold_autopilot.h"


struct LpTelemetry {
  uint8_t vesselType = 0, situation = 0;
  float altSea = 0, radarAlt = 0, velSurface = 0, velVertical = 0, mach = 0;
  float heading = 0, pitch = 0, roll = 0, orbVelHeading = 0, orbVelPitch = 0;
  float airDensity = 0; bool inAtmo = false;
  float gravity = 9.81f, flyHigh = 18000.0f, radius = 600000.0f; char bodyName[24] = {0};
  float throttle = 0;
  float srfVelHeading = 0, srfVelPitch = 0;
  bool  tgtAvail = false; float tgtHeading = 0, tgtPitch = 0, tgtDist = 0; uint32_t tgtMs = 0;
  uint32_t lastMs = 0;
};
static LpTelemetry lp_t;
static LandingConfig lp_c;

static LpMode  lp_mode = LP_MODE_OFF;
static bool    lp_entry = false;
static bool    lp_brakeFiring = false;
static bool    lp_attRefVert = false;   // ATT REF = VERT: the vertical hold at every speed
static bool    lp_vertAuto   = false;   // RETRO handed over to the vertical hold (near-zero speed)
// Who is flying the attitude right now, so each hand-over does its set-up once:
// stock SAS (retrograde), the vertical hold's raw rotation, or ENTRY's raw rotation.
enum LpAttSrc : uint8_t { LP_ATT_SAS = 0, LP_ATT_VERT, LP_ATT_ENTRY };
static uint8_t lp_attSrc = LP_ATT_SAS;
static float   lp_descRate = -3.0f, lp_hovrAlt = 50.0f, lp_twr = 0.0f, lp_margin = 150.0f, lp_entryAoa = 8.0f, lp_entryRoll = 0.0f;
static float   lp_thrInt = 0.0f, lp_thrOut = 0.0f, lp_ignAlt = 0.0f;
static bool    lp_brakeMarginal = false;
static uint8_t lp_sasMode = 255;
static uint8_t lp_reason = HP_REASON_NONE; static uint32_t lp_reasonMs = 0;
static uint32_t lp_lastUpdateMs = 0;
static AttState lp_att;
// TGT (0.22.0, E-36)
static uint8_t lp_tgt = 0;              // 0 off, 1 ON, 2 BESIDE
static bool    lp_tgtWait = false, lp_tgtOver = false, lp_tgtLost = false, lp_tgtFar = false;
static float   lp_apprSpd = 10.0f, lp_tgtDist = 0.0f, lp_tgtTilt = 0.0f, lp_tgtBrg = 0.0f, lp_thrBase = 0.0f;
static float   lp_besideN = 1.0f, lp_besideE = 0.0f;   // BESIDE: the approach direction at engage, fixed

static void lpSetReason(uint8_t r) { if (r == HP_REASON_PILOT) r = HP_REASON_NONE; lp_reason = r; lp_reasonMs = millis(); }
static inline bool lpOnGround() { return lp_t.situation == KSP_SIT_LANDED || lp_t.situation == KSP_SIT_SPLASHED; }

LandingConfig lpDefaultConfig() {
  LandingConfig c;
  c.entryGains = attRocketGains();
  c.vertGains  = attRocketGains();   // the ascent autopilot's VERTICAL-phase loop, same gains
  c.descKp = 0.05f; c.descKi = 0.02f; c.descSlew = 0.5f;
  c.hovrKp = 0.3f; c.hovrVsCap = 10.0f;
  c.vertHoldEnterSpeed = 1.5f; c.vertHoldExitSpeed = 3.0f;
  c.brakeFactorEst = 0.25f; c.brakeFactorMeas = 0.10f; c.brakeFactorTwr = 0.05f;
  c.brakeLatencyS = 2.0f; c.brakeMinAccelG = 1.2f; c.brakeMarginalFrac = 0.9f;
  c.entryHandoffSpeed = 250.0f; c.entryPlaneMach = 2.5f; c.entryPlaneQ = 5000.0f;
  c.maxControlDeflection = 1.0f;
  c.telemetryTimeout = 2000;
  c.tgtTilt = 20.0f; c.tgtTiltLow = 5.0f; c.tgtLowAlt = 10.0f; c.tgtHoldAlt = 50.0f; c.tgtHoldDist = 10.0f;
  c.tgtOverDist = 3.0f; c.tgtOverSpeed = 0.5f; c.tgtFar = 5000.0f; c.tgtBeside = 25.0f; c.tgtStick = 0.1f;
  c.apprMin = 1.0f; c.apprMax = 50.0f;
  c.descMin = -50.0f; c.descMax = 20.0f; c.hovrMin = 2.0f; c.hovrMax = 5000.0f; c.twrMin = 0.0f; c.twrMax = 20.0f;
  c.marginMin = 0.0f; c.marginMax = 5000.0f; c.aoaMin = -30.0f; c.aoaMax = 40.0f; c.rollMin = -180.0f; c.rollMax = 180.0f;
  return c;
}

void lpInit() { lp_c = lpDefaultConfig(); lp_mode = LP_MODE_OFF; lp_entry = false; attReset(lp_att); lp_lastUpdateMs = millis(); }
LandingConfig &lpGetConfig() { return lp_c; }

/***************************************************************************************
   Outputs
****************************************************************************************/
static void lpThrottle(float t) {
  lp_thrOut = attClampf(t, 0.0f, 1.0f);
  thrAutoThrottle(THR_OWNER_LANDING, lp_thrOut);
  aeNoteThrottle(lp_thrOut);
}

static void lpSas(uint8_t mode) {
  if (lp_sasMode == mode) return;
  kspActionGroup(SAS_ACTION, true);
  kspSasMode(mode);
  lp_sasMode = mode;
}

static void lpReleaseThrottleOwner() { thrAutoRelease(THR_OWNER_LANDING); arbReleaseThrottle(AP_OWNER_LANDING); }
static void lpReleaseAttitudeOwner(bool sasStability) {
  rotClearAutoAxes();
  if (sasStability) { kspActionGroup(SAS_ACTION, true); kspSasMode(AP_STABILITYASSIST); }
  lp_sasMode = 255;
  lp_attSrc = LP_ATT_SAS; lp_vertAuto = false;
  arbReleaseAttitude(AP_OWNER_LANDING);
}

/***************************************************************************************
   Ignition altitude (Mission_Autopilot.md §7.2, review decision q.4)
****************************************************************************************/
static float lpAccel() { return (lp_twr > 0.0f) ? lp_twr * lp_t.gravity : aeAccel(); }
static uint8_t lpAccelSource() { return (lp_twr > 0.0f) ? (uint8_t)AE_SRC_TWR : aeSource(); }

// The burn from (h, vh, vs): full thrust `a` against the surface velocity until the speed
// is down to stopV. Returns the radar altitude it ends at, below zero when it cannot
// stop in time (so the search below can bracket the answer).
static float lpBurnEnd(float h, float vh, float vs, float a, float g0, float R, float ground, float stopV) {
  const float dt = 0.25f;
  for (int i = 0; i < 4000; i++) {
    const float v = sqrtf(vh * vh + vs * vs);
    if (v <= stopV || h < -20000.0f) break;
    const float r = R + ground + (h > 0.0f ? h : 0.0f);
    const float net = g0 * (R / r) * (R / r) - vh * vh / r;
    vh -= a * vh / v * dt;
    if (vh < 0.0f) vh = 0.0f;
    vs += (-a * vs / v - net) * dt;
    h += vs * dt;
  }
  return h;
}

float lpBrakeIgnitionAlt(float radarAlt, float altSea, float velVertical, float velSurface,
                         float a, float gravity, float radius, float margin, float descRate, float latencyS) {
  if (radarAlt <= 0.0f || a <= gravity || gravity <= 0.0f) return 0.0f;
  const float R = (radius > 1.0f) ? radius : 600000.0f;
  const float ground = (altSea > radarAlt) ? altSea - radarAlt : 0.0f;
  const float vv = velVertical;
  const float vh = sqrtf(fmaxf(0.0f, velSurface * velSurface - vv * vv));
  const float r0 = R + ground + radarAlt;
  const float an = gravity * (R / r0) * (R / r0) - vh * vh / r0;   // net fall acceleration, no burn
  // No-burn impact time: radarAlt + vv t - an t^2 / 2 = 0, first positive root.
  float tImp = -1.0f;
  if (fabsf(an) < 1e-4f) { if (vv < 0.0f) tImp = radarAlt / -vv; }
  else {
    const float disc = vv * vv + 2.0f * an * radarAlt;
    if (disc >= 0.0f) {
      const float s = sqrtf(disc), t1 = (vv + s) / an, t2 = (vv - s) / an;
      if (t1 > 0.0f) tImp = t1;
      if (t2 > 0.0f && (tImp < 0.0f || t2 < tImp)) tImp = t2;
    }
  }
  if (tImp <= 0.0f) return 0.0f;
  const float stopV = (descRate < -0.5f) ? -descRate : 0.5f;
  auto hAt  = [&](float t) { return radarAlt + vv * t - 0.5f * an * t * t; };
  auto endAt = [&](float t) { return lpBurnEnd(hAt(t), vh, vv - an * t, a, gravity, R, ground, stopV); };
  if (endAt(0.0f) < margin) return radarAlt;                        // already past it: fire now
  float lo = 0.0f, hi = tImp;
  for (uint8_t i = 0; i < 18; i++) {
    const float mid = 0.5f * (lo + hi);
    if (endAt(mid) >= margin) lo = mid; else hi = mid;
  }
  const float tIgn = lo - latencyS;
  return (tIgn <= 0.0f) ? radarAlt : hAt(tIgn);
}

// The braking acceleration derated by the safety factor of its source (5 % TWR, 10 %
// measured, 25 % estimated), then the integrated ignition point. Worked out at most
// 10 times a second; the console and the status frame read the same value.
static float lpIgnitionAltitude() {
  static float    cached = 0.0f;
  static uint32_t lastMs = 0;
  const uint32_t now = millis();
  if (lastMs && now - lastMs < 100) return cached;
  lastMs = now;
  float k = lp_c.brakeFactorEst;
  switch (lpAccelSource()) { case AE_SRC_MEAS: k = lp_c.brakeFactorMeas; break; case AE_SRC_TWR: k = lp_c.brakeFactorTwr; break; default: break; }
  cached = lpBrakeIgnitionAlt(lp_t.radarAlt, lp_t.altSea, lp_t.velVertical, lp_t.velSurface,
                              lpAccel() / (1.0f + k), lp_t.gravity, lp_t.radius, lp_margin, lp_descRate,
                              lp_c.brakeLatencyS);
  return cached;
}

/***************************************************************************************
   Engage / disconnect
****************************************************************************************/
// Leaves the throttle where it is: no mode change or hand-back cuts it (#82). Touchdown
// is the one exception and cuts it explicitly (lpUpdate, LANDED).
static void lpDropThrottleModes(uint8_t reason) {
  if (lp_mode == LP_MODE_OFF) return;
  lp_mode = LP_MODE_OFF; lp_brakeFiring = false;
  lp_tgt = 0;                           // TGT goes with the vertical it rode on
  lpReleaseThrottleOwner();
  if (!lp_entry) lpReleaseAttitudeOwner(true);
  lpSetReason(reason);
}

static void lpDropEntry(uint8_t reason) {
  if (!lp_entry) return;
  lp_entry = false;
  if (lp_mode == LP_MODE_OFF) lpReleaseAttitudeOwner(true);
  lpSetReason(reason);
}

void lpDisconnectAll(uint8_t reason) {
  lpDropThrottleModes(reason);
  lpDropEntry(reason);
}
void lpDropThrottleModesReason(uint8_t reason) { lpDropThrottleModes(reason); }
void lpArbiterDropAttitude() { lpDropEntry(HP_REASON_OTHER_AP); lpDropThrottleModes(HP_REASON_OTHER_AP); }
void lpArbiterDropThrottle() { lpDropThrottleModes(HP_REASON_OTHER_AP); }

bool lpEngage(uint8_t mode, bool on) {
  if (!on) { if (lp_mode == mode) lpDropThrottleModes(HP_REASON_PILOT); return true; }
  if (mode < LP_MODE_DESC || mode > LP_MODE_BRAKE) return false;
  if ((millis() - lp_t.lastMs) > lp_c.telemetryTimeout) { lpSetReason(HP_REASON_REFUSED); return false; }
  if (lpOnGround()) { lpSetReason(HP_REASON_REFUSED); return false; }
  if (mode == LP_MODE_BRAKE && lpAccel() < lp_c.brakeMinAccelG * lp_t.gravity) { lpSetReason(HP_REASON_REFUSED); return false; }

  bool wasOff = (lp_mode == LP_MODE_OFF);
  arbTakeAttitude(AP_OWNER_LANDING);
  arbTakeThrottle(AP_OWNER_LANDING);
  if (wasOff) {
    float cur = thrLeverDriven() ? thrCurrentThrottle() : lp_t.throttle;
    lp_thrInt = lp_thrOut = attClampf(cur, 0.0f, 1.0f);
  } else {
    lp_thrInt = lp_thrOut;              // switching modes: the new loop starts from the throttle as it is
  }
  lp_thrBase = lp_thrInt;
  switch (mode) {
    case LP_MODE_HOVR:  lp_hovrAlt = attClampf(roundf(lp_t.radarAlt), lp_c.hovrMin, lp_c.hovrMax); break;
    case LP_MODE_BRAKE: lp_brakeFiring = false; break;
    default: break;
  }
  lp_mode = (LpMode)mode;
  lp_sasMode = 255;                     // force the SAS mode to be re-asserted
  return true;
}

bool lpEngageEntry(bool on) {
  if (!on) { lpDropEntry(HP_REASON_PILOT); return true; }
  if ((millis() - lp_t.lastMs) > lp_c.telemetryTimeout || lpOnGround()) { lpSetReason(HP_REASON_REFUSED); return false; }
  arbTakeAttitude(AP_OWNER_LANDING);
  lp_tgt = 0;                          // ENTRY refuses TGT, and ends it
  kspActionGroup(SAS_ACTION, false);   // raw rotation for ENTRY
  lp_sasMode = 255;
  attReset(lp_att);
  lp_attSrc = LP_ATT_ENTRY;
  lp_entry = true;
  return true;
}

static bool lpInRange(float v, float lo, float hi) { return !(v < lo || v > hi); }
bool lpSetDescRate(float v)  { if (!lpInRange(v, lp_c.descMin, lp_c.descMax)) return false; lp_descRate = v; return true; }
bool lpSetHovrAlt(float v)   { if (!lpInRange(v, lp_c.hovrMin, lp_c.hovrMax)) return false; lp_hovrAlt = v; return true; }
bool lpSetTwr(float v)       { if (!lpInRange(v, lp_c.twrMin, lp_c.twrMax)) return false; lp_twr = v; aeSetTwrOverride(v, lp_t.gravity); return true; }
bool lpSetMargin(float v)    { if (!lpInRange(v, lp_c.marginMin, lp_c.marginMax)) return false; lp_margin = v; return true; }
bool lpSetEntryAoa(float v)  { if (!lpInRange(v, lp_c.aoaMin, lp_c.aoaMax)) return false; lp_entryAoa = v; return true; }
bool lpSetEntryRoll(float v) { if (!lpInRange(v, lp_c.rollMin, lp_c.rollMax)) return false; lp_entryRoll = v; return true; }
void lpSetAttRef(bool vert) { lp_attRefVert = vert; }

bool lpSetApprSpd(float v)   { if (!lpInRange(v, lp_c.apprMin, lp_c.apprMax)) return false; lp_apprSpd = v; return true; }

/***************************************************************************************
   TGT (0.22.0, E-36; Expansion_Autopilot_Modes.md §10)
****************************************************************************************/
static const float LP_D2R = 0.0174532925199f;
static inline bool lpTgtFresh() { return lp_t.tgtAvail && (millis() - lp_t.tgtMs) <= lp_c.telemetryTimeout; }

// The target's horizontal position from the vessel (north, east), m
static void lpTgtPos(float *n, float *e) {
  const float dh = lp_t.tgtDist * cosf(lp_t.tgtPitch * LP_D2R);
  *n = dh * cosf(lp_t.tgtHeading * LP_D2R); *e = dh * sinf(lp_t.tgtHeading * LP_D2R);
}
// The aim: the target, or BESIDE's point tgtBeside short of it on the approach side
static void lpTgtAim(float *n, float *e) {
  lpTgtPos(n, e);
  if (lp_tgt == 2) { *n -= lp_c.tgtBeside * lp_besideN; *e -= lp_c.tgtBeside * lp_besideE; }
}
static void lpTgtEnd(uint8_t reason) {
  if (!lp_tgt) return;
  lp_tgt = 0; lp_tgtWait = lp_tgtOver = lp_tgtLost = lp_tgtFar = false; lp_tgtTilt = 0.0f;
  lpSetReason(reason);
}

void lpTgtLaw(float aimN, float aimE, float vN, float vE, float g, float apprSpd, float tiltMax, bool hold,
              float *tilt, float *bearing) {
  const float d = sqrtf(aimN * aimN + aimE * aimE);
  const float aMax = g * tanf(tiltMax * LP_D2R);
  float wN = 0.0f, wE = 0.0f;
  if (!hold && d > 0.01f) {
    const float ah = 0.5f * aMax;                                  // half of what the lean allows: the margin to stop
    const float vw = fminf(apprSpd, fminf(sqrtf(2.0f * ah * d), 0.3f * d));
    wN = vw * aimN / d; wE = vw * aimE / d;
  }
  float aN = 0.5f * (wN - vN), aE = 0.5f * (wE - vE);
  const float a = sqrtf(aN * aN + aE * aE);
  if (a > aMax && a > 0.0f) { aN *= aMax / a; aE *= aMax / a; }
  const float ac = fminf(a, aMax);
  *tilt = (g > 0.0f) ? atanf(ac / g) / LP_D2R : 0.0f;
  *bearing = attWrap360(atan2f(aE, aN) / LP_D2R);
}

bool lpEngageTgt(uint8_t bits) {
  if (!(bits & LP_TGT_CMD_ON)) { lpTgtEnd(HP_REASON_PILOT); return true; }
  if ((millis() - lp_t.lastMs) > lp_c.telemetryTimeout || lpOnGround() || lp_entry || lp_t.radarAlt <= 0.0f) {
    lpSetReason(HP_REASON_REFUSED); return false;
  }
  if (!lpTgtFresh()) { lpSetReason(HP_REASON_NO_TARGET); return false; }
  float n, e; lpTgtPos(&n, &e);
  const float d = sqrtf(n * n + e * e);
  if (!lp_tgt && d > lp_c.tgtFar && !(bits & LP_TGT_CMD_FAR_OK)) { lpSetReason(HP_REASON_FAR); return false; }
  if (lp_mode == LP_MODE_OFF && !lpEngage(LP_MODE_HOVR, true)) return false;   // nothing flying the vertical: HOVR here
  const uint8_t want = (bits & LP_TGT_CMD_BESIDE) ? 2 : 1;
  if (want == 2 && lp_tgt != 2) {        // the approach side, fixed now
    if (d > 1.0f) { lp_besideN = n / d; lp_besideE = e / d; } else { lp_besideN = 1.0f; lp_besideE = 0.0f; }
  }
  if (!lp_tgt) { lp_tgtWait = lp_tgtOver = lp_tgtLost = false; }
  lp_tgt = want;
  return true;
}

// One step of TGT. Sets the lean and bearing for the vertical hold and the flags; false when TGT ended.
static bool lpTgtStep() {
  if (fabsf(rotPilotPitch()) > lp_c.tgtStick || fabsf(rotPilotYaw()) > lp_c.tgtStick) { lpTgtEnd(HP_REASON_STICK); return false; }
  const float vh = lp_t.velSurface * cosf(lp_t.srfVelPitch * LP_D2R);
  const float vN = vh * cosf(lp_t.srfVelHeading * LP_D2R), vE = vh * sinf(lp_t.srfVelHeading * LP_D2R);
  if (!lpTgtFresh()) lp_tgtLost = true;
  float aimN = 0.0f, aimE = 0.0f;
  if (!lp_tgtLost) lpTgtAim(&aimN, &aimE);
  lp_tgtDist = sqrtf(aimN * aimN + aimE * aimE);
  if (lp_tgtLost && vh < lp_c.tgtOverSpeed) { lpTgtEnd(HP_REASON_NO_TARGET); return false; }   // drift nulled: upright, then off
  const bool low = lp_t.radarAlt < lp_c.tgtLowAlt;
  lpTgtLaw(aimN, aimE, vN, vE, lp_t.gravity, lp_apprSpd, low ? lp_c.tgtTiltLow : lp_c.tgtTilt, low || lp_tgtLost,
           &lp_tgtTilt, &lp_tgtBrg);
  lp_tgtOver = !lp_tgtLost && lp_tgtDist < lp_c.tgtOverDist && vh < lp_c.tgtOverSpeed;
  lp_tgtFar  = !lp_tgtLost && lp_tgtDist > lp_c.tgtFar;
  lp_tgtWait = !lp_tgtLost && lp_mode == LP_MODE_DESC && lp_t.radarAlt < lp_c.tgtHoldAlt && lp_tgtDist > lp_c.tgtHoldDist;
  return true;
}

bool lpAnyEngaged() { return lp_mode != LP_MODE_OFF || lp_entry; }

/***************************************************************************************
   Loops
****************************************************************************************/
static float lpDescLoop(float vsCmd, float dt) {
  float err = vsCmd - lp_t.velVertical;
  lp_thrInt = attClampf(lp_thrInt + lp_c.descKi * err * dt, 0.0f, 1.0f);
  float target = attClampf(lp_c.descKp * err + lp_thrInt, 0.0f, 1.0f);
  float step = lp_c.descSlew * dt;
  if      (target > lp_thrBase + step) target = lp_thrBase + step;
  else if (target < lp_thrBase - step) target = lp_thrBase - step;
  lp_thrBase = target;                  // before TGT's lean feedforward
  return target;
}

// Vertical hold: nose straight up, whatever the velocity. Stock SAS has no such mode --
// RADIAL OUT, which this used to use, is "up with the velocity direction removed", so it is
// vertical only while moving horizontally; in a vertical descent it lies near the horizon
// (0.5 m/s of drift at -4 m/s puts it 83 deg off vertical, toward the drift) and with no
// drift it is undefined. Instead the shared attitude loop is driven to pitch 90 with the
// heading target set to the current heading, as the ascent autopilot's VERTICAL phase does
// on the pad: the pitch error is the tilt, rotated into the body axes by roll, so the lean
// is taken out in whatever direction it lies, and heading -- meaningless when pointing
// straight up -- is never fought. Roll is left alone. SAS is off while this flies.
// TGT (0.22.0) leans it `tilt` degrees toward `bearing`: the nose's horizontal component
// wanted, less the one it has, split along and across the current heading into a pitch
// error and a heading error the shared loop already knows how to fly (the heading error
// as the angle the nose must move, with the heading rate scaled the same way).
static void lpVertHold(float dt, float tilt = 0.0f, float bearing = 0.0f) {
  if (lp_attSrc != LP_ATT_VERT) {
    kspActionGroup(SAS_ACTION, false);
    lp_sasMode = 255;
    attReset(lp_att);
    lp_attSrc = LP_ATT_VERT;
  }
  AttMeasure m; m.pitch = lp_t.pitch; m.heading = lp_t.heading; m.roll = lp_t.roll;
  attUpdateRates(lp_att, m, dt);
  float cmdPitch = 90.0f, cmdHdg = lp_t.heading;
  const float rh = lp_att.rateHeading;
  if (tilt > 0.0f) {
    const float cp = cosf(lp_t.pitch * LP_D2R), h = lp_t.heading * LP_D2R, st = sinf(tilt * LP_D2R);
    const float eN = st * cosf(bearing * LP_D2R) - cp * cosf(h), eE = st * sinf(bearing * LP_D2R) - cp * sinf(h);
    const float eRad = eN * cosf(h) + eE * sinf(h), ePerp = -eN * sinf(h) + eE * cosf(h);
    cmdPitch = lp_t.pitch - eRad / LP_D2R;
    cmdHdg = attWrap360(lp_t.heading + ePerp / LP_D2R);
    lp_att.rateHeading = rh * cp;                // heading degrees near the zenith are small angles of the nose
  }
  AttCommand c = attSteerRocket(lp_att, lp_c.vertGains, m, cmdPitch, cmdHdg,
                                false, 0.0f, lp_c.maxControlDeflection * dapAuth(), dt);
  lp_att.rateHeading = rh;
  rotSetAutoAxes(c.pitch, c.yaw, 0.0f, ROT_AXIS_PITCH | ROT_AXIS_YAW);
}

// Retrograde through stock SAS. In a descent surface-retrograde points straight up and
// tilts against any drift, so it also cancels horizontal speed.
static void lpSasRetro() {
  if (lp_attSrc != LP_ATT_SAS) { rotClearAutoAxes(); lp_attSrc = LP_ATT_SAS; }
  lpSas(AP_RETROGRADE);
}

static void lpUpdateThrottleModes(uint32_t now, float dt) {
  (void)now;
  // Attitude reference. RETRO: retrograde -- until the TOTAL surface speed is too low for
  // its direction to mean anything (a hover, the last moment before touchdown), when the
  // vertical hold takes over; it hands back above vertHoldExitSpeed. (The old test was
  // horizontal speed under 1 m/s, which is every vertical descent, where retrograde is
  // already exactly vertical.) VERT: the vertical hold at every speed.
  const float spd = lp_t.velSurface;
  if (lp_vertAuto) { if (spd > lp_c.vertHoldExitSpeed)  lp_vertAuto = false; }
  else             { if (spd < lp_c.vertHoldEnterSpeed) lp_vertAuto = true;  }
  // TGT flies the vertical hold, leaning, whatever ATT REF says, while DESC or HOVR fly the
  // vertical (BRAKE's burn is not steered: TGT starts at its hand-over to DESC)
  const bool tgtFlies = lp_tgt && !lp_entry && (lp_mode == LP_MODE_DESC || lp_mode == LP_MODE_HOVR) && lpTgtStep();
  if (!tgtFlies) { lp_tgtTilt = 0.0f; if (!lp_tgt) lp_tgtWait = lp_tgtOver = lp_tgtFar = false; }
  if (!lp_entry) {
    if (tgtFlies)                          lpVertHold(dt, lp_tgtTilt, lp_tgtBrg);
    else if (lp_attRefVert || lp_vertAuto) lpVertHold(dt);
    else                                   lpSasRetro();
  }
  const float ff = tgtFlies ? 1.0f / cosf(lp_tgtTilt * LP_D2R) : 1.0f;   // a lean does not sink the vessel

  lp_ignAlt = lpIgnitionAltitude();
  float a = lpAccel(), g = lp_t.gravity;
  float need = (a > g && lp_t.radarAlt > 0.0f) ? (lp_t.velSurface * lp_t.velSurface / (2.0f * fmaxf(lp_t.radarAlt, 1.0f)) + g) : 0.0f;
  lp_brakeMarginal = (need > lp_c.brakeMarginalFrac * a);

  switch (lp_mode) {
    case LP_MODE_DESC: {
      const float rate = (tgtFlies && lp_tgtWait) ? fmaxf(lp_descRate, 0.0f) : lp_descRate;   // TGT WAIT: no descent off the aim
      lpThrottle(lpDescLoop(rate, dt) * ff);
      break;
    }
    case LP_MODE_HOVR: {
      float vsCmd = attClampf(lp_c.hovrKp * (lp_hovrAlt - lp_t.radarAlt), -lp_c.hovrVsCap, lp_c.hovrVsCap);
      lpThrottle(lpDescLoop(vsCmd, dt) * ff);
      break;
    }
    case LP_MODE_BRAKE: {
      if (!lp_brakeFiring) {
        lpThrottle(0.0f);
        if (lp_t.radarAlt <= lp_ignAlt && lp_t.velVertical < 0.0f) lp_brakeFiring = true;
      } else {
        lpThrottle(1.0f);
        // Speed killed: hand off to DESC. The TOTAL surface speed, as the ignition point
        // assumes (0.13.0): the old test, vertical speed up to the descent rate, handed a
        // burn that was still killing horizontal speed to DESC, which holds only vertical.
        if (lp_t.velSurface <= fabsf(lp_descRate)) {
          lp_mode = LP_MODE_DESC; lp_brakeFiring = false;
          lp_thrInt = lp_thrBase = lp_thrOut;
        }
      }
      break;
    }
    default: break;
  }
  asMaybeStage(asEnabled(), lp_thrOut, 50.0f);
}

static void lpUpdateEntry(uint32_t now, float dt) {
  (void)now;
  // Hand-off by vessel type (review decision q.5)
  if (lp_t.vesselType == KSP_TYPE_PLANE) {
    float q = 0.5f * lp_t.airDensity * lp_t.velSurface * lp_t.velSurface;
    if (lp_t.mach < lp_c.entryPlaneMach && q > lp_c.entryPlaneQ && lp_t.altSea < lp_t.flyHigh) {
      lp_entry = false;
      lpReleaseAttitudeOwner(false);
      lpSetReason(HP_REASON_HANDOFF);
      hpEngage(HP_MODE_ATT, true);     // captures the current pitch and bank on the aircraft console
      hpEngage(HP_MODE_ROLL, true);
      return;
    }
  } else if (lp_t.velSurface < lp_c.entryHandoffSpeed) {
    lpDropEntry(HP_REASON_HANDOFF);
    return;
  }
  AttMeasure m; m.pitch = lp_t.pitch; m.heading = lp_t.heading; m.roll = lp_t.roll;
  attUpdateRates(lp_att, m, dt);
  float refHdg = attWrap360(lp_t.orbVelHeading + 180.0f);
  float refPitch = -lp_t.orbVelPitch;
  AttCommand c = attSteerRocket(lp_att, lp_c.entryGains, m, attClampf(refPitch + lp_entryAoa, -89.0f, 89.0f), refHdg,
                                true, lp_entryRoll, lp_c.maxControlDeflection * dapAuth(), dt);
  rotSetAutoAxes(c.pitch, c.yaw, c.roll, ROT_AXIS_PITCH | ROT_AXIS_YAW | ROT_AXIS_ROLL);
}

void lpUpdate() {
  uint32_t now = millis();
  float dt = (now - lp_lastUpdateMs) * 0.001f;
  lp_lastUpdateMs = now;
  if (dt <= 0.0f || dt > 0.5f) dt = 0.02f;
  if (!lpAnyEngaged()) return;

  // Failsafe: telemetry loss keeps the throttle where it is and hands over.
  if ((now - lp_t.lastMs) > lp_c.telemetryTimeout) { lpDisconnectAll(HP_REASON_TELEMETRY); return; }
  if (lpOnGround()) { lpThrottle(0.0f); lpDisconnectAll(HP_REASON_LANDED); lpThrottle(0.0f); return; }

  if (lp_mode != LP_MODE_OFF) lpUpdateThrottleModes(now, dt);
  if (lp_entry) lpUpdateEntry(now, dt);
}

/***************************************************************************************
   Status / console
****************************************************************************************/
LandingStatus lpGetStatus() {
  LandingStatus s;
  s.mode = lp_mode; s.entry = lp_entry; s.engaged = lpAnyEngaged();
  s.brakeArmed = (lp_mode == LP_MODE_BRAKE && !lp_brakeFiring); s.brakeFiring = lp_brakeFiring;
  s.attRefVert = lp_attRefVert; s.autoStage = asEnabled(); s.landed = lpOnGround();
  s.vertHold = (lp_mode != LP_MODE_OFF && !lp_entry && lp_attSrc == LP_ATT_VERT);
  s.brakeMarginal = lp_brakeMarginal;
  s.reason = lp_reason; uint32_t a = (millis() - lp_reasonMs) / 1000UL; s.reasonAge = (lp_reason == HP_REASON_NONE) ? 255 : (a > 255 ? 255 : (uint8_t)a);
  s.accelSource = lpAccelSource();
  s.descRate = lp_descRate; s.hovrAlt = lp_hovrAlt; s.twrOverride = lp_twr; s.margin = lp_margin;
  s.entryAoa = lp_entryAoa; s.entryRoll = lp_entryRoll;
  s.ignitionAlt = lpIgnitionAltitude(); s.accelEst = lpAccel(); s.cmdThrottle = lp_thrOut;
  s.tgt = lp_tgt ? (uint8_t)(LP_TGT_ON | (lp_tgt == 2 ? LP_TGT_BESIDE : 0) | (lp_tgtWait ? LP_TGT_WAIT : 0) |
                             (lp_tgtOver ? LP_TGT_OVER : 0) | (lp_tgtFar ? LP_TGT_FAR : 0)) : 0;
  s.apprSpd = lp_apprSpd; s.tgtDist = lp_tgt ? lp_tgtDist : 0.0f; s.tgtTilt = lp_tgtTilt;
  return s;
}

bool lpConsoleLine(const char *line) {
  if (strncasecmp(line, "ENG ", 4) == 0) {
    const char *n = line + 4; const char *sp = strchr(n, ' '); bool on = sp ? (atoi(sp + 1) != 0) : true;
    if (strncasecmp(n, "DESC", 4) == 0)  return lpEngage(LP_MODE_DESC, on);
    if (strncasecmp(n, "HOVR", 4) == 0)  return lpEngage(LP_MODE_HOVR, on);
    if (strncasecmp(n, "BRAKE", 5) == 0) return lpEngage(LP_MODE_BRAKE, on);
    if (strncasecmp(n, "ENTRY", 5) == 0) return lpEngageEntry(on);
    if (strncasecmp(n, "TGT", 3) == 0)   { const char *b = sp ? strchr(sp + 1, ' ') : nullptr; return lpEngageTgt(on ? (uint8_t)(LP_TGT_CMD_ON | LP_TGT_CMD_FAR_OK | (b && strncasecmp(b + 1, "BESIDE", 6) == 0 ? LP_TGT_CMD_BESIDE : 0)) : 0); }
    return false;
  }
  if (strncasecmp(line, "SET ", 4) == 0) {
    const char *a = line + 4; const char *sp = strchr(a, ' '); if (!sp) return false; float v = atof(sp + 1);
    if (strncasecmp(a, "RATE", 4) == 0)   return lpSetDescRate(v);
    if (strncasecmp(a, "ALT", 3) == 0)    return lpSetHovrAlt(v);
    if (strncasecmp(a, "TWR", 3) == 0)    return lpSetTwr(v);
    if (strncasecmp(a, "MARGIN", 6) == 0) return lpSetMargin(v);
    if (strncasecmp(a, "AOA", 3) == 0)    return lpSetEntryAoa(v);
    if (strncasecmp(a, "ROLL", 4) == 0)   return lpSetEntryRoll(v);
    if (strncasecmp(a, "APPR", 4) == 0)   return lpSetApprSpd(v);
    if (strncasecmp(a, "TILT", 4) == 0)   { if (v < 1.0f || v > 45.0f) return false; lp_c.tgtTilt = v; return true; }
    if (strncasecmp(a, "VERT", 4) == 0 || strncasecmp(a, "RADIAL", 6) == 0) { lpSetAttRef(v != 0.0f); return true; }   // RADIAL: old name
    return false;
  }
  if (strncasecmp(line, "OFF", 3) == 0) { lpDisconnectAll(HP_REASON_PILOT); return true; }
  if (strncasecmp(line, "STATUS", 6) == 0) {
    LandingStatus s = lpGetStatus();
    conPrintf("LP mode=%u entry=%d ign=%s a=%s src=%u thr=%s reason=%s", s.mode, s.entry, fstr(s.ignitionAlt, 0),
              fstr(s.accelEst, 2), s.accelSource, fstr(s.cmdThrottle, 2), hpReasonName(s.reason));
    conPrintf("LP tgt=0x%02X appr=%s dist=%s tilt=%s (limit %s)", s.tgt, fstr(s.apprSpd, 0), fstr(s.tgtDist, 0),
              fstr(s.tgtTilt, 1), fstr(lp_c.tgtTilt, 0));
    return true;
  }
  return false;
}

/***************************************************************************************
   Telemetry ingest
****************************************************************************************/
static inline void lpStamp() { lp_t.lastMs = millis(); }
void lpIngestFlightStatus(uint8_t vesselType, uint8_t situation) { lp_t.vesselType = vesselType; lp_t.situation = situation; lpStamp(); }
void lpIngestAltitude(float sealevel, float surface) { lp_t.altSea = sealevel; lp_t.radarAlt = surface; lpStamp(); }
void lpIngestVelocity(float surface, float vertical) { lp_t.velSurface = surface; lp_t.velVertical = vertical; lpStamp(); }
void lpIngestAirspeed(float mach)                    { lp_t.mach = mach; lpStamp(); }
void lpIngestAttitude(float heading, float pitch, float roll, float orbVelHeading, float orbVelPitch) {
  lp_t.heading = heading; lp_t.pitch = pitch; lp_t.roll = roll; lp_t.orbVelHeading = orbVelHeading; lp_t.orbVelPitch = orbVelPitch; lpStamp();
}
void lpIngestAtmo(float airDensity, bool inAtmosphere) { lp_t.airDensity = airDensity; lp_t.inAtmo = inAtmosphere; lpStamp(); }
void lpIngestBody(float gravity, float flyHigh, const char *name, float radius) {
  if (radius > 0.0f) lp_t.radius = radius;
  bool changed = name && strncmp(name, lp_t.bodyName, sizeof(lp_t.bodyName)) != 0;
  if (gravity > 0.0f) lp_t.gravity = gravity;
  lp_t.flyHigh = (flyHigh > 0.0f) ? flyHigh : 18000.0f;
  if (name) { strncpy(lp_t.bodyName, name, sizeof(lp_t.bodyName) - 1); lp_t.bodyName[sizeof(lp_t.bodyName) - 1] = '\0'; }
  if (changed && lpAnyEngaged()) lpDisconnectAll(HP_REASON_SOI);
}
void lpIngestThrottle(float t01) { lp_t.throttle = attClampf(t01, 0.0f, 1.0f); }
void lpIngestTarget(bool available, float heading, float pitch, float distance) {
  lp_t.tgtAvail = available; lp_t.tgtHeading = heading; lp_t.tgtPitch = pitch; lp_t.tgtDist = distance; lp_t.tgtMs = millis();
}
void lpIngestSrfVel(float heading, float pitch) { lp_t.srfVelHeading = heading; lp_t.srfVelPitch = pitch; }
void lpVesselChanged() {
  lp_mode = LP_MODE_OFF; lp_entry = false; lp_brakeFiring = false; lp_sasMode = 255;
  lp_tgt = 0; lp_tgtWait = lp_tgtOver = lp_tgtLost = lp_tgtFar = false; lp_tgtTilt = 0.0f; lp_t.tgtAvail = false;
  lp_attSrc = LP_ATT_SAS; lp_vertAuto = false;
  rotClearAutoAxes(); arbReleaseAttitude(AP_OWNER_LANDING); arbReleaseThrottle(AP_OWNER_LANDING);
  lp_reason = HP_REASON_NONE; lp_t.lastMs = millis();
}
