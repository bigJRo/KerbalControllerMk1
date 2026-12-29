/***************************************************************************************
   burn_autopilot.cpp — burn executor, planners and approach-rate hold.
   Contract in burn_autopilot.h; design in Mission_Autopilot.md §4, §7.1, §7.3, §7.7, and for
   CIRC, MATCH PLANE, KILL REL and TRANSFER (0.18.0) Expansion_Autopilot_Modes.md §2, §3, §5, §11.
****************************************************************************************/
#include "dap.h"
#include "burn_autopilot.h"
#include "attitude_controller.h"
#include "control_links.h"
#include "debug.h"
#include <math.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include "hold_autopilot.h"     // HP_REASON_* shared reason codes
#include "ksp_frame.h"          // rotSetAutoAxes: KILL REL steers with the master's own loop


struct BpTelemetry {
  bool  nodeAvailable = false; float nodeTimeTo = 0, nodeDv = 0, nodeDuration = 0, nodeHeading = 0, nodePitch = 0;
  float ecc = 0, sma = 0, inc = 0, lan = 0, argPe = 0, trueAnom = 0, period = 0;
  float apoapsis = 0, periapsis = 0, timeToAp = 0, timeToPe = 0, velOrbital = 0;
  float heading = 0, pitch = 0, roll = 0, orbVelHeading = 0, orbVelPitch = 0;
  bool  tgtAvailable = false; float tgtDist = 0, tgtVel = 0, tgtHeading = 0, tgtPitch = 0, tgtVelHeading = 0, tgtVelPitch = 0;
  float bodyRadius = 600000.0f, bodyGravity = 9.81f; char bodyName[24] = {0};
  float safeAlt = 70000.0f, soiRadius = 84159286.0f;   // Kerbin until the SOI message says otherwise
  bool  rcsOn = false;
  uint32_t lastMs = 0, tgtMs = 0;
};
static BpTelemetry bp_t;
static BurnConfig  bp_c;

static BpMode   bp_mode  = BP_MODE_NONE;
static BpPhase  bp_phase = BP_PHASE_IDLE;
static BurnPlan bp_plan;
static BurnPlan bp_planAtExec;
static BurnPlan bp_planLastS;      // KILL REL: the plan of one second before
static bool     bp_autoWarp = true;
static bool     bp_appr = false;
static float    bp_targetAp = 100000.0f, bp_targetPe = 80000.0f, bp_targetInc = 0.0f;
static float    bp_apprRate = -2.0f, bp_apprDist = 50.0f;
static float    bp_thrOut = 0.0f, bp_dvRemaining = 0.0f;
static uint8_t  bp_reason = HP_REASON_NONE; static uint32_t bp_reasonMs = 0;
static uint32_t bp_lastUpdateMs = 0, bp_alignStartMs = 0, bp_settledSince = 0, bp_burnStartMs = 0, bp_doneMs = 0, bp_lastPlanMs = 0;
static float    bp_prevRemaining = 0.0f;
static AttState bp_att;
static bool     bp_incAtAN = true;    // plane change: which node the plan uses
static float    bp_nodeDt = 0.0f;     // INC and MATCH: s to the node at plan time ...
static uint32_t bp_nodePlanMs = 0;    // ... and when
static uint8_t  bp_planWhy = HP_REASON_REFUSED;   // why the last planner refused
static bool     bp_steer = false;     // the master's own attitude loop has the rotation axes (KILL REL)
// CIRC and MATCH
static uint8_t  bp_circAt = 0;        // 1 Ap, 2 Pe (0: the rule's pick)
static uint8_t  bp_matchAt = 1;       // 1 AN, 2 DN
static float    bp_relInc = 0.0f;     // live relative inclination, deg (0: no target)
// KILL REL
static bool     bp_killConfirm = false, bp_killFar = false, bp_killNow = false, bp_killRcs = false, bp_killByXfer = false;
static uint32_t bp_killRcsMs = 0;
static float    bp_killRefH = 0.0f, bp_killRefP = 0.0f;
// TRANSFER, and the closest approach it and KILL REL show
static bool     bp_xferConfirm = false, bp_xferLower = false, bp_xferMatchFirst = false;
static float    bp_xferR2 = 0.0f, bp_xferArrive = 0.0f, bp_xferT = 0.0f;   // m; s after the plan was made; s
static float    bp_caDist = 0.0f, bp_caTime = 0.0f, bp_caRelSpeed = 0.0f;  // m, s from bp_caMs, m/s
static uint32_t bp_caMs = 0;
// FINISH and the flameout check, 0.20.0 (Expansion_Master_Options_Design.md §2)
static const uint32_t BP_FIN_OFFER_MS = 120000, BP_FIN_STAGE_WAIT_MS = 1000, BP_ENG_MS = 2000;
static const float    BP_ENG_THROTTLE = 0.5f, BP_ENG_FRACTION = 0.2f;
static bool     bp_finOffer = false, bp_finUsed = false, bp_finArmed = false, bp_inFinish = false;
static BpMode   bp_finMode = BP_MODE_NONE;
static uint8_t  bp_finStage = 0;      // 1: staged, throttle held at zero
static uint32_t bp_finMs = 0;
static float    bp_burnAccel = 0.0f;  // the acceleration expected at full throttle, at ignition
static uint32_t bp_engSince = 0;
static bool     bp_engStaged = false;
static bool     bp_finDue = false;    // a FINISH whose ignition had passed: due through ALIGN, never rolled to the next orbit

static void bpSetReason(uint8_t r) { if (r == HP_REASON_PILOT) r = HP_REASON_NONE; bp_reason = r; bp_reasonMs = millis(); }
static inline float bpMu() { return bp_t.bodyGravity * bp_t.bodyRadius * bp_t.bodyRadius; }
static inline float d2r(float d) { return d * 0.0174532925199f; }

BurnConfig bpDefaultConfig() {
  BurnConfig c;
  c.alignTolDeg = 2.0f; c.alignSettleRate = 0.5f; c.alignSettleMs = 3000; c.alignTimeoutMs = 30000;
  c.alignLeadS = 20.0f; c.taperS = 3.0f; c.throttleFloor = 0.05f; c.cutDv = 0.2f; c.minBurnS = 1.0f;
  c.replanDvFrac = 0.05f; c.replanDvMin = 2.0f; c.replanTignS = 10.0f;
  c.apprKa = 0.5f; c.apprKl = 0.5f; c.apprDeadband = 0.05f; c.apprRateDivisor = 20.0f; c.apprAbortDivisor = 5.0f;
  c.trnSignX = 1.0f; c.trnSignY = 1.0f; c.trnSignZ = 1.0f;
  c.telemetryTimeout = 2000;
  c.apMin = 0.0f; c.apMax = 2.0e9f; c.peMin = 0.0f; c.peMax = 2.0e9f; c.incMin = 0.0f; c.incMax = 180.0f;
  c.killCutDv = 1.0f; c.killRcsDone = 0.1f; c.killRcsTimeoutMs = 30000; c.killFreezeSpeed = 0.3f;
  c.killMaxDeflection = 0.6f; c.matchWarnDeg = 0.5f; c.matchMaxDeg = 5.0f; c.xferMinLeadS = 60.0f;
  c.apprRateMin = -20.0f; c.apprRateMax = 5.0f; c.apprDistMin = 5.0f; c.apprDistMax = 5000.0f;
  return c;
}

void bpInit() { bp_c = bpDefaultConfig(); bp_mode = BP_MODE_NONE; bp_phase = BP_PHASE_IDLE; bp_plan.valid = false; attReset(bp_att); bp_lastUpdateMs = millis(); }
BurnConfig &bpGetConfig() { return bp_c; }

/***************************************************************************************
   Outputs
****************************************************************************************/
static void bpThrottle(float t) {
  bp_thrOut = attClampf(t, 0.0f, 1.0f);
  thrAutoThrottle(THR_OWNER_BURN, bp_thrOut);
  aeNoteThrottle(bp_thrOut);
}

// Hands the throttle back where it is: an abort, a re-plan or APPR off never cuts it.
// Only a completed burn (DONE) cuts, explicitly, before releasing.
static void bpReleaseVehicle(bool sasStability) {
  thrAutoRelease(THR_OWNER_BURN);
  if (bp_steer) { rotClearAutoAxes(); bp_steer = false; }
  bp_killRcs = false;
  if (sasStability) { kspActionGroup(SAS_ACTION, true); kspSasMode(AP_STABILITYASSIST); }
  arbReleaseAttitude(AP_OWNER_BURN);
  arbReleaseThrottle(AP_OWNER_BURN);
}

/***************************************************************************************
   Orbital mechanics helpers
****************************************************************************************/
// Time from true anomaly nu0 to nu1 (degrees) on the current orbit, seconds, >= 0.
static float bpTimeBetween(float nu0, float nu1) {
  float e = bp_t.ecc; if (e >= 0.999f || bp_t.period <= 0.0f) return 0.0f;
  auto meanAnom = [&](float nuDeg) {
    float nu = d2r(nuDeg);
    float E = 2.0f * atanf(sqrtf((1.0f - e) / (1.0f + e)) * tanf(nu * 0.5f));
    return E - e * sinf(E);
  };
  float dM = meanAnom(nu1) - meanAnom(nu0);
  while (dM < 0.0f) dM += 2.0f * PI;
  return dM / (2.0f * PI / bp_t.period);
}
static float bpRadiusAt(float nuDeg) {
  float e = bp_t.ecc, a = bp_t.sma;
  return a * (1.0f - e * e) / (1.0f + e * cosf(d2r(nuDeg)));
}
static float bpSpeedAt(float r) { return sqrtf(bpMu() * (2.0f / r - 1.0f / bp_t.sma)); }

static void bpVec(float hdg, float pitch, float v[3]) {   // navball frame: N, E, Up
  float p = d2r(pitch), h = d2r(hdg);
  v[0] = cosf(p) * cosf(h); v[1] = cosf(p) * sinf(h); v[2] = sinf(p);
}
static float bpDot(const float a[3], const float b[3]) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
// The cross product in the navball frame. (N, E, Up) in that order is a LEFT-handed set
// (E × N = Up), so the textbook formula on these components gives the negated vector; the
// sign is put back here. Before 0.18.0 it was not, and APPR's body "up" axis pointed down:
// its vertical translation pushed a vertical drift the wrong way.
static void  bpCross(const float a[3], const float b[3], float o[3]) {
  o[0] = -(a[1]*b[2] - a[2]*b[1]); o[1] = -(a[2]*b[0] - a[0]*b[2]); o[2] = -(a[0]*b[1] - a[1]*b[0]);
}
static float bpNorm(float a[3]) { float n = sqrtf(bpDot(a, a)); if (n > 0.0f) for (int i = 0; i < 3; i++) a[i] /= n; return n; }

static bool bpTargetFresh() { return bp_t.tgtAvailable && (millis() - bp_t.tgtMs) <= bp_c.telemetryTimeout; }

// The two craft in the navball frame at the vessel (N, E, Up): the vessel at r on the local
// vertical with its orbital velocity v, the target at rt = r + D·los moving at vt = v + V·rel
// (rel is the target's velocity relative to the vessel). Expansion_Autopilot_Modes.md §3.2.
static bool bpStateVectors(float r[3], float v[3], float rt[3], float vt[3]) {
  if (!bpTargetFresh() || bp_t.sma == 0.0f) return false;
  float los[3], rel[3];
  r[0] = 0.0f; r[1] = 0.0f; r[2] = bpRadiusAt(bp_t.trueAnom);
  bpVec(bp_t.orbVelHeading, bp_t.orbVelPitch, v); for (int i = 0; i < 3; i++) v[i] *= bp_t.velOrbital;
  bpVec(bp_t.tgtHeading, bp_t.tgtPitch, los);
  bpVec(bp_t.tgtVelHeading, bp_t.tgtVelPitch, rel);
  for (int i = 0; i < 3; i++) { rt[i] = r[i] + bp_t.tgtDist * los[i]; vt[i] = v[i] + bp_t.tgtVel * rel[i]; }
  return true;
}

// The target's plane against the vessel's (the expansion's P42 computePlane, in the master).
struct BpPlane { bool ok; uint8_t why; float relInc, nuAN, nuDN; };
static BpPlane bpPlane() {
  BpPlane pl = {}; pl.ok = false; pl.why = HP_REASON_NO_TARGET;
  float r[3], v[3], rt[3], vt[3];
  if (!bpStateVectors(r, v, rt, vt)) return pl;
  if (bp_t.ecc >= 1.0f || bp_t.sma <= 0.0f) { pl.why = HP_REASON_NO_ORBIT; return pl; }
  float rtn = sqrtf(bpDot(rt, rt));
  if (0.5f * bpDot(vt, vt) - bpMu() / rtn >= 0.0f || rtn > bp_t.soiRadius) { pl.why = HP_REASON_TGT_SOI; return pl; }
  float h[3], ht[3], n[3], rh[3] = { 0.0f, 0.0f, 1.0f }, y[3];
  bpCross(r, v, h); bpCross(rt, vt, ht);
  if (bpNorm(h) == 0.0f || bpNorm(ht) == 0.0f) { pl.why = HP_REASON_REFUSED; return pl; }
  bpCross(h, ht, n);
  // atan2 of the sine and cosine, not acos: near zero acos of a float has a resolution of
  // ~0.002 deg, enough noise in the live cut for the overshoot test to end the burn early.
  pl.relInc = atan2f(sqrtf(bpDot(n, n)), bpDot(h, ht)) * 57.2957795131f;
  bpCross(h, rh, y);                                   // the direction of motion, square to r
  if (bpNorm(n) < 1e-6f) { pl.nuAN = bp_t.trueAnom; pl.nuDN = attWrap360(bp_t.trueAnom + 180.0f); }
  else {
    // At +n the vessel crosses the target's plane downward (its velocity there, h × n, has a
    // component along -ht), so +n is the DN and -n the AN. Angles counted in the direction of motion.
    float aDN = atan2f(bpDot(n, y), bpDot(n, rh)) * 57.2957795131f;
    pl.nuDN = attWrap360(bp_t.trueAnom + aDN);
    pl.nuAN = attWrap360(pl.nuDN + 180.0f);
  }
  pl.ok = true; pl.why = HP_REASON_NONE;
  return pl;
}

/***************************************************************************************
   Two-body motion in the vessel's orbital plane (TRANSFER). Angles from the vessel's
   radius at plan time, counted in its direction of motion; double for the long waits.
****************************************************************************************/
struct BpOrb { double a, e, w, M0, n, t0; };      // semi-major axis, eccentricity, periapsis angle, mean anomaly at t0
static double bpMeanFromTrue(double e, double nu) {
  double E = 2.0 * atan(sqrt((1.0 - e) / (1.0 + e)) * tan(nu * 0.5));
  return E - e * sin(E);
}
static void bpOrbAt(const BpOrb &o, double t, double &x, double &y) {
  double M = fmod(o.M0 + o.n * (t - o.t0), 2.0 * PI);
  double E = M;
  for (int i = 0; i < 12; i++) E -= (E - o.e * sin(E) - M) / (1.0 - o.e * cos(E));
  double nu = 2.0 * atan2(sqrt(1.0 + o.e) * sin(E * 0.5), sqrt(1.0 - o.e) * cos(E * 0.5));
  double r = o.a * (1.0 - o.e * cos(E));
  x = r * cos(o.w + nu); y = r * sin(o.w + nu);
}
static double bpWrapPi(double a) { a = fmod(a + PI, 2.0 * PI); if (a < 0.0) a += 2.0 * PI; return a - PI; }

// Both orbits in the plane frame at this instant (t = 0). False with the reason in bp_planWhy.
static bool bpPlaneOrbits(BpOrb &ov, BpOrb &ot) {
  float r[3], v[3], rt[3], vt[3];
  if (!bpStateVectors(r, v, rt, vt)) { bp_planWhy = HP_REASON_NO_TARGET; return false; }
  if (bp_t.ecc >= 1.0f || bp_t.sma <= 0.0f || bp_t.period <= 0.0f) { bp_planWhy = HP_REASON_NO_ORBIT; return false; }
  double mu = bpMu();
  ov.a = bp_t.sma; ov.e = bp_t.ecc; ov.n = sqrt(mu / (ov.a * ov.a * ov.a)); ov.t0 = 0.0;
  ov.w = -d2r(bp_t.trueAnom); ov.M0 = bpMeanFromTrue(ov.e, d2r(bp_t.trueAnom));
  float h[3], x[3] = { 0.0f, 0.0f, 1.0f }, y[3];
  bpCross(r, v, h); bpNorm(h); bpCross(h, x, y); bpNorm(y);
  double rx = bpDot(rt, x), ry = bpDot(rt, y), vx = bpDot(vt, x), vy = bpDot(vt, y);
  double rn = sqrt(rx * rx + ry * ry), v2 = vx * vx + vy * vy;
  double en = 0.5 * v2 - mu / rn;
  if (en >= 0.0 || rn > bp_t.soiRadius) { bp_planWhy = HP_REASON_TGT_SOI; return false; }
  if (rx * vy - ry * vx <= 0.0) { bp_planWhy = HP_REASON_NO_ORBIT; return false; }   // retrograde to the vessel
  double rv = rx * vx + ry * vy;
  double ex = ((v2 - mu / rn) * rx - rv * vx) / mu, ey = ((v2 - mu / rn) * ry - rv * vy) / mu;
  ot.a = -mu / (2.0 * en); ot.e = sqrt(ex * ex + ey * ey); ot.t0 = 0.0;
  ot.w = (ot.e > 1e-7) ? atan2(ey, ex) : 0.0;
  ot.n = sqrt(mu / (ot.a * ot.a * ot.a));
  ot.M0 = bpMeanFromTrue(ot.e, bpWrapPi(atan2(ry, rx) - ot.w));
  return true;
}

// The least distance between two orbits over [t0, t1], 200 steps; its time and the relative speed there.
static void bpClosest(const BpOrb &a, const BpOrb &b, double t0, double t1, float &dist, float &tAt, float &relSpeed) {
  double best = 1e30, bestT = t0;
  for (int i = 0; i <= 200; i++) {
    double t = t0 + (t1 - t0) * i / 200.0, ax, ay, bx, by;
    bpOrbAt(a, t, ax, ay); bpOrbAt(b, t, bx, by);
    double d = hypot(ax - bx, ay - by);
    if (d < best) { best = d; bestT = t; }
  }
  double ax0, ay0, bx0, by0, ax1, ay1, bx1, by1;
  bpOrbAt(a, bestT, ax0, ay0); bpOrbAt(b, bestT, bx0, by0);
  bpOrbAt(a, bestT + 1.0, ax1, ay1); bpOrbAt(b, bestT + 1.0, bx1, by1);
  dist = (float)best; tAt = (float)bestT;
  relSpeed = (float)hypot((ax1 - ax0) - (bx1 - bx0), (ay1 - ay0) - (by1 - by0));
}

/***************************************************************************************
   Planners
****************************************************************************************/
static BurnPlan bpPlanNode() {
  BurnPlan p = {}; p.valid = false;
  if (!bp_t.nodeAvailable || bp_t.nodeDv <= 0.1f) return p;
  p.sasMode = AP_MANEUVER; p.dvTotal = bp_t.nodeDv;
  p.duration = aeBurnDuration(bp_t.nodeDv);
  if (p.duration <= 0.0f) p.duration = bp_t.nodeDuration;    // Simpit's own estimate as fallback
  p.tIgnition = bp_t.nodeTimeTo - p.duration * 0.5f;
  p.warpInstant = TIMEWARP_TO_NEXT_MANEUVER; p.warpDelay = -(p.duration * 0.5f + bp_c.alignLeadS);
  p.valid = true; return p;
}

// AP: burn at periapsis to put apoapsis at the target. PE: mirror at apoapsis.
static BurnPlan bpPlanApsis(bool changeAp) {
  BurnPlan p = {}; p.valid = false;
  if (bp_t.sma <= 0.0f) return p;
  float R = bp_t.bodyRadius, mu = bpMu();
  float rBurn = R + (changeAp ? bp_t.periapsis : bp_t.apoapsis);
  float rOther = R + (changeAp ? bp_targetAp : bp_targetPe);
  if (rBurn <= 0.0f || rOther <= 0.0f) return p;
  float v  = sqrtf(mu * (2.0f / rBurn - 1.0f / bp_t.sma));
  float a2 = (rBurn + rOther) * 0.5f;
  float v2 = sqrtf(mu * (2.0f / rBurn - 1.0f / a2));
  float dv = v2 - v;
  if (fabsf(dv) < 0.5f) return p;
  p.sasMode = (dv > 0.0f) ? AP_PROGRADE : AP_RETROGRADE;
  p.dvTotal = dv;
  p.duration = aeBurnDuration(dv);
  float tTo = changeAp ? bp_t.timeToPe : bp_t.timeToAp;
  p.tIgnition = tTo - p.duration * 0.5f;
  p.warpInstant = changeAp ? TIMEWARP_TO_PERIAPSIS : TIMEWARP_TO_APOAPSIS;
  p.warpDelay = -(p.duration * 0.5f + bp_c.alignLeadS);
  p.valid = true; return p;
}

static BurnPlan bpPlanInc() {
  BurnPlan p = {}; p.valid = false;
  if (bp_t.sma <= 0.0f || bp_t.period <= 0.0f) return p;
  float di = bp_targetInc - bp_t.inc;
  if (fabsf(di) < 0.05f) return p;
  float nuAN = attWrap360(360.0f - bp_t.argPe), nuDN = attWrap360(180.0f - bp_t.argPe);
  float tAN = bpTimeBetween(bp_t.trueAnom, nuAN), tDN = bpTimeBetween(bp_t.trueAnom, nuDN);
  bp_incAtAN = (tAN <= tDN);
  float nuNode = bp_incAtAN ? nuAN : nuDN;
  float tNode  = bp_incAtAN ? tAN : tDN;
  float vNode  = bpSpeedAt(bpRadiusAt(nuNode));
  float dv = 2.0f * vNode * sinf(d2r(fabsf(di)) * 0.5f);
  // Raising inclination at the ascending node is a normal burn; at the descending node it is mirrored.
  bool normal = (di > 0.0f) == bp_incAtAN;
  p.sasMode = normal ? AP_NORMAL : AP_ANTINORMAL;
  p.dvTotal = dv;
  p.duration = aeBurnDuration(dv);
  p.tIgnition = tNode - p.duration * 0.5f;
  p.warpInstant = TIMEWARP_TO_NOW; p.warpDelay = p.tIgnition - bp_c.alignLeadS;
  bp_nodeDt = tNode; bp_nodePlanMs = millis();
  p.valid = true; return p;
}

/* CIRC (Expansion_Autopilot_Modes.md §2): the rule's apsis, and the plan at the one chosen. */
static uint8_t bpCircRule() {
  if (bp_t.ecc >= 1.0f || bp_t.sma <= 0.0f) return 2;            // hyperbolic: a capture at Pe
  if (bp_t.periapsis < bp_t.safeAlt) return 1;                     // sub-orbital: raise Pe at Ap
  return bp_t.timeToAp <= bp_t.timeToPe ? 1 : 2;                   // the next apsis
}
static uint8_t bpCircAt() { return bp_circAt ? bp_circAt : bpCircRule(); }

static BurnPlan bpPlanCirc() {
  BurnPlan p = {}; p.valid = false; bp_planWhy = HP_REASON_REFUSED;
  if (bp_t.sma == 0.0f) return p;
  bool atAp = bpCircAt() == 1;
  if (atAp && (bp_t.ecc >= 1.0f || bp_t.sma <= 0.0f)) { bp_planWhy = HP_REASON_NO_AP; return p; }
  if (!atAp && bp_t.periapsis < bp_t.safeAlt) { bp_planWhy = HP_REASON_PE_ATMO; return p; }
  float tTo = atAp ? bp_t.timeToAp : bp_t.timeToPe;
  if (tTo < 0.0f) return p;                                        // the apsis is past
  float r = bp_t.bodyRadius + (atAp ? bp_t.apoapsis : bp_t.periapsis), mu = bpMu();
  if (r <= 0.0f) return p;
  float v = sqrtf(fmaxf(0.0f, mu * (2.0f / r - 1.0f / bp_t.sma)));  // a < 0 on a hyperbola: the same formula
  float dv = sqrtf(mu / r) - v;
  if (fabsf(dv) < 0.5f) return p;                                  // already circular
  p.sasMode = dv > 0.0f ? AP_PROGRADE : AP_RETROGRADE;
  p.dvTotal = dv; p.duration = aeBurnDuration(dv);
  p.tIgnition = tTo - p.duration * 0.5f;
  p.warpInstant = atAp ? TIMEWARP_TO_APOAPSIS : TIMEWARP_TO_PERIAPSIS;
  p.warpDelay = -(p.duration * 0.5f + bp_c.alignLeadS);
  p.valid = true; return p;
}

/* MATCH PLANE (§3): at the node chosen, rotate the horizontal velocity h/r by the relative
   inclination. ANTI-NORMAL at the AN (the vessel crosses the target's plane upward there),
   NORMAL at the DN. */
static BurnPlan bpPlanMatch() {
  BurnPlan p = {}; p.valid = false;
  BpPlane pl = bpPlane();
  if (!pl.ok) { bp_planWhy = pl.why; return p; }
  bp_relInc = pl.relInc;
  if (pl.relInc < 0.05f) { bp_planWhy = HP_REASON_ALIGNED; return p; }
  bool atAN = bp_matchAt != 2;
  float nu = atAN ? pl.nuAN : pl.nuDN;
  float tNode = bpTimeBetween(bp_t.trueAnom, nu);
  float pp = bp_t.sma * (1.0f - bp_t.ecc * bp_t.ecc);
  float vh = sqrtf(bpMu() * pp) / bpRadiusAt(nu);
  p.sasMode = atAN ? AP_ANTINORMAL : AP_NORMAL;
  p.dvTotal = 2.0f * vh * sinf(d2r(pl.relInc) * 0.5f);
  p.duration = aeBurnDuration(p.dvTotal);
  p.tIgnition = tNode - p.duration * 0.5f;
  p.warpInstant = TIMEWARP_TO_NOW; p.warpDelay = p.tIgnition - bp_c.alignLeadS;
  p.aux = pl.relInc;
  bp_nodeDt = tNode; bp_nodePlanMs = millis();
  p.valid = true; return p;
}

/* KILL REL (§5): the relative motion as a straight line. r the target's offset, v the
   target's velocity relative to the vessel, so the offset goes as r + v·t. */
static float bpCaTimeLive() { return bp_caTime - (millis() - bp_caMs) * 0.001f; }
static BurnPlan bpPlanKill() {
  BurnPlan p = {}; p.valid = false;
  if (!bpTargetFresh()) { bp_planWhy = HP_REASON_NO_TARGET; return p; }
  float los[3], rel[3], r[3], v[3];
  bpVec(bp_t.tgtHeading, bp_t.tgtPitch, los); bpVec(bp_t.tgtVelHeading, bp_t.tgtVelPitch, rel);
  float speed = bp_t.tgtVel;
  for (int i = 0; i < 3; i++) { r[i] = bp_t.tgtDist * los[i]; v[i] = speed * rel[i]; }
  if (speed < bp_c.killRcsDone) { bp_planWhy = HP_REASON_REFUSED; return p; }   // nothing to kill
  float tca = -bpDot(r, v) / (speed * speed), dca;
  if (tca > 0.0f) { float m[3]; for (int i = 0; i < 3; i++) m[i] = r[i] + v[i] * tca; dca = sqrtf(bpDot(m, m)); }
  else { tca = 0.0f; dca = bp_t.tgtDist; }
  bp_killNow = tca <= 0.0f;
  bp_killFar = bp_t.period > 0.0f && tca > bp_t.period / 8.0f;
  // Armed by TRANSFER: its own closest approach, from both orbits, until that is within 1/8
  // of an orbit, where the straight line is good (at transfer range it is not, near or far).
  if (bp_killByXfer && bp_t.period > 0.0f && bpCaTimeLive() > bp_t.period / 8.0f && bp_caRelSpeed > 0.0f) {
    tca = bpCaTimeLive(); dca = bp_caDist; speed = bp_caRelSpeed; bp_killFar = bp_killNow = false;
  } else { bp_caDist = dca; bp_caTime = tca; bp_caRelSpeed = speed; bp_caMs = millis(); }
  float ts = tca;                                                  // the stop point
  if (!bp_killNow && dca < bp_apprDist) ts = tca - sqrtf(bp_apprDist * bp_apprDist - dca * dca) / speed;
  if (ts < 0.0f) ts = 0.0f;
  p.sasMode = BP_SAS_OWN; p.dvTotal = speed; p.duration = aeBurnDuration(speed);
  p.tIgnition = ts - p.duration * 0.5f;
  p.warpInstant = TIMEWARP_TO_NOW; p.warpDelay = p.tIgnition - bp_c.alignLeadS;
  p.valid = true; return p;
}

/* TRANSFER (§11): a half-orbit from r1 at the burn to r2, the target orbit's radius
   opposite, timed so the target arrives there too. Both orbits by Kepler's equation; the
   burn time is the first root ahead of the phase condition, scanned then bisected. */
static BurnPlan bpPlanTransfer() {
  BurnPlan p = {}; p.valid = false;
  BpPlane pl = bpPlane();
  if (!pl.ok) { bp_planWhy = pl.why; return p; }
  bp_relInc = pl.relInc;
  bp_xferMatchFirst = pl.relInc > bp_c.matchWarnDeg;
  if (pl.relInc > bp_c.matchMaxDeg) { bp_planWhy = HP_REASON_MATCH_FIRST; return p; }
  BpOrb ov, ot;
  if (!bpPlaneOrbits(ov, ot)) return p;
  const double mu = bpMu(), pt = ot.a * (1.0 - ot.e * ot.e);
  double r1 = 0, r2 = 0, T = 0, th1 = 0;
  auto phase = [&](double tb) {
    double x, y; bpOrbAt(ov, tb, x, y);
    r1 = hypot(x, y); th1 = atan2(y, x);
    double tha = th1 + PI;
    r2 = pt / (1.0 + ot.e * cos(tha - ot.w));
    double ax = 0.5 * (r1 + r2);
    T = PI * sqrt(ax * ax * ax / mu);
    double tx, ty; bpOrbAt(ot, tb + T, tx, ty);
    return bpWrapPi(atan2(ty, tx) - tha);
  };
  double Pv = 2.0 * PI / ov.n, dn = fabs(ov.n - ot.n);
  double span = (dn > 1e-12 ? 2.0 * PI / dn : 1e9);
  if (span > 2000.0 * Pv) span = 2000.0 * Pv;                    // close orbits: the wait is capped, not endless
  span += Pv;
  int steps = (int)(span / (Pv / 90.0)); if (steps < 360) steps = 360; if (steps > 6000) steps = 6000;
  // The burn at least xferMinLeadS ahead when it is armed; once armed the re-plans look from
  // now, or the window would jump to the next one as the burn comes within the lead.
  double lead = (bp_mode == BP_MODE_TRANSFER) ? 0.0 : bp_c.xferMinLeadS, h = span / steps, t0 = lead, f0 = phase(t0), tb = -1.0;
  for (int i = 1; i <= steps && tb < 0.0; i++) {
    double t1 = lead + h * i, f1 = phase(t1);
    if ((f0 <= 0.0) != (f1 <= 0.0) && fabs(f1 - f0) < PI) {       // a root, not the wrap at ±π
      double lo = t0, hi = t1, flo = f0;
      for (int k = 0; k < 40; k++) {
        double mid = 0.5 * (lo + hi), fm = phase(mid);
        if ((fm <= 0.0) == (flo <= 0.0)) { lo = mid; flo = fm; } else hi = mid;
      }
      tb = 0.5 * (lo + hi);
    }
    t0 = t1; f0 = f1;
  }
  if (tb < 0.0) { bp_planWhy = HP_REASON_REFUSED; return p; }
  phase(tb);                                                       // r1, r2, T, th1 at the root
  double v1 = sqrt(mu * (2.0 / r1 - 1.0 / ov.a)), ax = 0.5 * (r1 + r2);
  double vx1 = sqrt(mu * (2.0 / r1 - 1.0 / ax));
  float dv = (float)(vx1 - v1);
  if (fabsf(dv) < 0.5f) { bp_planWhy = HP_REASON_REFUSED; return p; }
  bp_xferLower = r2 < r1; bp_xferR2 = (float)r2; bp_xferT = (float)T; bp_xferArrive = (float)(tb + T);
  // The closest approach over the transfer's last quarter: the transfer ellipse from the burn.
  BpOrb ox; ox.a = ax; ox.e = fabs(r2 - r1) / (r1 + r2); ox.n = PI / T; ox.t0 = tb;
  ox.w = bp_xferLower ? th1 + PI : th1; ox.M0 = bp_xferLower ? PI : 0.0;
  bpClosest(ox, ot, tb + 0.75 * T, tb + T, bp_caDist, bp_caTime, bp_caRelSpeed); bp_caMs = millis();
  p.sasMode = dv > 0.0f ? AP_PROGRADE : AP_RETROGRADE;
  p.dvTotal = dv; p.duration = aeBurnDuration(dv);
  p.tIgnition = (float)tb - p.duration * 0.5f;
  p.warpInstant = TIMEWARP_TO_NOW; p.warpDelay = p.tIgnition - bp_c.alignLeadS;
  p.valid = true; return p;
}

// The closest approach as flown, after the transfer burn: the vessel's orbit as it is now.
static void bpTransferAsFlown(uint32_t planMs) {
  BpOrb ov, ot;
  if (!bpPlaneOrbits(ov, ot)) return;
  float tArr = bp_xferArrive - (millis() - planMs) * 0.001f;
  if (tArr <= 0.0f) return;
  float t0 = tArr - 0.25f * bp_xferT; if (t0 < 0.0f) t0 = 0.0f;
  bpClosest(ov, ot, t0, tArr, bp_caDist, bp_caTime, bp_caRelSpeed); bp_caMs = millis();
}

static BurnPlan bpPlan(BpMode m) {
  BurnPlan p;
  bp_planWhy = (m == BP_MODE_NODE) ? HP_REASON_NO_NODE : HP_REASON_REFUSED;
  switch (m) {
    case BP_MODE_NODE: p = bpPlanNode(); break;
    case BP_MODE_AP:   p = bpPlanApsis(true); break;
    case BP_MODE_PE:   p = bpPlanApsis(false); break;
    case BP_MODE_INC:  p = bpPlanInc(); break;
    case BP_MODE_CIRC: p = bpPlanCirc(); break;
    case BP_MODE_MATCH: p = bpPlanMatch(); break;
    case BP_MODE_KILL: p = bpPlanKill(); break;
    case BP_MODE_TRANSFER: p = bpPlanTransfer(); break;
    default: p = {}; p.valid = false; break;
  }
  p.madeMs = millis();
  return p;
}

// Live ignition time and remaining delta-V for the armed plan.
static float bpTIgnitionLive() {
  switch (bp_mode) {
    case BP_MODE_NODE: return bp_t.nodeTimeTo - bp_plan.duration * 0.5f;
    case BP_MODE_AP:   return bp_t.timeToPe - bp_plan.duration * 0.5f;
    case BP_MODE_PE:   return bp_t.timeToAp - bp_plan.duration * 0.5f;
    case BP_MODE_INC:
    case BP_MODE_MATCH: return bp_nodeDt - (millis() - bp_nodePlanMs) * 0.001f - bp_plan.duration * 0.5f;
    case BP_MODE_CIRC: return (bpCircAt() == 1 ? bp_t.timeToAp : bp_t.timeToPe) - bp_plan.duration * 0.5f;
    case BP_MODE_KILL:
    case BP_MODE_TRANSFER: return bp_plan.tIgnition - (millis() - bp_plan.madeMs) * 0.001f;
    default: return 0.0f;
  }
}

static float bpRemainingLive() {
  float mu = bpMu(), a = bp_t.sma;
  switch (bp_mode) {
    case BP_MODE_NODE: return bp_t.nodeDv;
    case BP_MODE_AP: {   // burning at Pe: d(Ap)/dv = 4 a^2 v / mu
      float v = bp_t.velOrbital > 1.0f ? bp_t.velOrbital : 1.0f;
      float dAp = bp_targetAp - bp_t.apoapsis;
      return (bp_plan.dvTotal >= 0.0f ? dAp : -dAp) * mu / (4.0f * a * a * v);
    }
    case BP_MODE_PE: {
      float v = bp_t.velOrbital > 1.0f ? bp_t.velOrbital : 1.0f;
      float dPe = bp_targetPe - bp_t.periapsis;
      return (bp_plan.dvTotal >= 0.0f ? dPe : -dPe) * mu / (4.0f * a * a * v);
    }
    case BP_MODE_INC: {
      float di = bp_targetInc - bp_t.inc;
      return 2.0f * bp_t.velOrbital * sinf(d2r(fabsf(di)) * 0.5f);
    }
    case BP_MODE_CIRC: {   // the horizontal speed against the circular speed here: smooth through circular
      float r = bpRadiusAt(bp_t.trueAnom), vv = bp_t.velOrbital * sinf(d2r(bp_t.orbVelPitch));
      float vh = sqrtf(fmaxf(0.0f, bp_t.velOrbital * bp_t.velOrbital - vv * vv));
      return fabsf(sqrtf(mu / r) - vh);
    }
    case BP_MODE_MATCH: {  // from the live relative inclination
      float vv = bp_t.velOrbital * sinf(d2r(bp_t.orbVelPitch));
      float vh = sqrtf(fmaxf(0.0f, bp_t.velOrbital * bp_t.velOrbital - vv * vv));
      return 2.0f * vh * sinf(d2r(bp_relInc) * 0.5f);
    }
    case BP_MODE_KILL: return bp_t.tgtVel;
    case BP_MODE_TRANSFER: {   // the opposite apsis to r2: the AP or PE cut
      float v = bp_t.velOrbital > 1.0f ? bp_t.velOrbital : 1.0f, alt2 = bp_xferR2 - bp_t.bodyRadius;
      float d = bp_xferLower ? (bp_t.periapsis - alt2) : (alt2 - bp_t.apoapsis);
      return d * mu / (4.0f * a * a * v);
    }
    default: return 0.0f;
  }
}

/***************************************************************************************
   Pointing reference for alignment (navball frame heading / pitch)
****************************************************************************************/
static void bpPointingRef(float &hdg, float &pitch) {
  switch (bp_plan.sasMode) {
    case BP_SAS_OWN:    hdg = bp_killRefH; pitch = bp_killRefP; break;   // KILL REL: along the target's relative velocity
    case AP_MANEUVER:   hdg = bp_t.nodeHeading; pitch = bp_t.nodePitch; break;
    case AP_PROGRADE:   hdg = bp_t.orbVelHeading; pitch = bp_t.orbVelPitch; break;
    case AP_RETROGRADE: hdg = attWrap360(bp_t.orbVelHeading + 180.0f); pitch = -bp_t.orbVelPitch; break;
    // The orbit normal is perpendicular to the radius vector, so it is horizontal, at the
    // orbital prograde heading -90 deg (anti-normal +90). Review decision q.2.
    case AP_NORMAL:     hdg = attWrap360(bp_t.orbVelHeading - 90.0f); pitch = 0.0f; break;
    default:            hdg = attWrap360(bp_t.orbVelHeading + 90.0f); pitch = 0.0f; break;
  }
}

static float bpPointingError() {
  float h, p; bpPointingRef(h, p);
  float a1 = d2r(bp_t.pitch), a2 = d2r(p), dh = d2r(attWrap180(bp_t.heading - h));
  float c = sinf(a1) * sinf(a2) + cosf(a1) * cosf(a2) * cosf(dh);
  return acosf(attClampf(c, -1.0f, 1.0f)) * 57.2957795131f;
}

/***************************************************************************************
   Arm / execute / abort
****************************************************************************************/
// a is the newer plan. Ignition times count from when each was made, so the older one's is
// brought forward by the time between (before 0.18.0 they were compared as they stood, so a
// burn waiting more than replanTignS after EXEC dropped back to PLANNED as RE-PLANNED).
// KILL REL and TRANSFER: more than 5 s, or 10 % of the time to ignition or of the delta-V
// (Expansion_Autopilot_Modes.md §5.2, §11.4); MATCH also on the relative inclination moving 0.1 deg.
static bool bpPlanChanged(const BurnPlan &a, const BurnPlan &b) {
  float bIgn = b.tIgnition - (int32_t)(a.madeMs - b.madeMs) * 0.001f;
  float dT = fabsf(a.tIgnition - bIgn);
  if (a.sasMode != b.sasMode) return true;
  if (bp_mode == BP_MODE_KILL || bp_mode == BP_MODE_TRANSFER)
    return dT > fmaxf(5.0f, 0.10f * fabsf(bIgn)) || fabsf(a.dvTotal - b.dvTotal) > fmaxf(0.5f, 0.10f * fabsf(b.dvTotal));
  if (bp_mode == BP_MODE_MATCH && fabsf(a.aux - b.aux) > 0.1f) return true;
  float dvTol = fmaxf(bp_c.replanDvMin, fabsf(a.dvTotal) * bp_c.replanDvFrac);
  return fabsf(a.dvTotal - b.dvTotal) > dvTol || dT > bp_c.replanTignS;
}

bool bpArm(BpMode mode, bool on) {
  bp_finDue = false;
  if (!bp_inFinish) { bp_finOffer = false; bp_finUsed = false; bp_finArmed = false; }   // the pilot's own arming
  if (!on) {
    if (bp_mode == mode) { if (bp_phase >= BP_PHASE_ALIGN && bp_phase <= BP_PHASE_BURN) bpAbort(HP_REASON_PILOT); bp_mode = BP_MODE_NONE; bp_phase = BP_PHASE_IDLE; bp_plan.valid = false; bp_killByXfer = false; }
    return true;
  }
  if (mode == BP_MODE_NONE || mode > BP_MODE_TRANSFER) return false;
  if ((millis() - bp_t.lastMs) > bp_c.telemetryTimeout) { bpSetReason(HP_REASON_REFUSED); return false; }
  bool keepXfer = (mode == BP_MODE_KILL) && bp_killByXfer;     // bpAbort clears it
  if (bp_phase >= BP_PHASE_ALIGN && bp_phase <= BP_PHASE_BURN) bpAbort(HP_REASON_PILOT);
  bp_killByXfer = keepXfer;
  BurnPlan p = bpPlan(mode);
  if (!p.valid) { bpSetReason(bp_planWhy); return false; }
  // The warnings that take a second PRO (§5.2, §11.3): refused unless the console says it was confirmed.
  if (mode == BP_MODE_KILL && bp_killFar && !bp_killConfirm) { bpSetReason(HP_REASON_FAR); return false; }
  if (mode == BP_MODE_TRANSFER && bp_xferMatchFirst && !bp_xferConfirm) { bpSetReason(HP_REASON_MATCH_FIRST); return false; }
  if (fabsf(p.dvTotal) > aeStageDv() + 1.0f && !asEnabled()) { bpSetReason(HP_REASON_FUEL); return false; }
  if (bp_appr) bpEngageApproach(false);          // exclusive with the burn modes
  bp_mode = mode; bp_plan = p; bp_phase = BP_PHASE_PLANNED; bp_lastPlanMs = millis();
  return true;
}

bool bpExecute() {
  uint32_t now = millis();
  if (bp_phase == BP_PHASE_PLANNED) {
    if (!bp_plan.valid) return false;
    arbTakeAttitude(AP_OWNER_BURN); arbTakeThrottle(AP_OWNER_BURN);
    if (bp_plan.sasMode == BP_SAS_OWN) { kspActionGroup(SAS_ACTION, false); bp_steer = true; }   // KILL REL
    else { kspActionGroup(SAS_ACTION, true); kspSasMode(bp_plan.sasMode); }
    attReset(bp_att);
    bp_planAtExec = bp_planLastS = bp_plan;
    bp_phase = BP_PHASE_ALIGN; bp_alignStartMs = now; bp_settledSince = 0;
    return true;
  }
  if (bp_phase == BP_PHASE_WARP_READY && bp_autoWarp) {
    if (!arbCanWarp(AP_OWNER_BURN)) return false;
    kspTimewarpTo(bp_plan.warpInstant, bp_plan.warpDelay);
    bp_phase = BP_PHASE_WARP;
    return true;
  }
  return false;
}

void bpAbort(uint8_t reason) {
  bool was = (bp_phase >= BP_PHASE_ALIGN && bp_phase <= BP_PHASE_BURN), planned = (bp_phase == BP_PHASE_PLANNED);
  bp_finArmed = false; bp_finDue = false;
  if (was && bp_phase == BP_PHASE_BURN && (reason == HP_REASON_FUEL || reason == HP_REASON_ENG) && !bp_finUsed && bp_mode != BP_MODE_NONE) {
    bp_finOffer = true; bp_finMode = bp_mode; bp_finMs = millis();    // the burn stopped short: offer FINISH (§2.2)
  }
  if (was) { bpReleaseVehicle(true); bp_phase = BP_PHASE_ABORT; bp_doneMs = millis(); bpSetReason(reason); }
  else if (bp_phase != BP_PHASE_IDLE) { bp_phase = BP_PHASE_IDLE; }
  bp_mode = BP_MODE_NONE; bp_plan.valid = false; bp_killByXfer = false;
  if (bp_appr) { bp_appr = false; bpReleaseVehicle(true); if (!was) bpSetReason(reason); }
  else if (planned && reason != HP_REASON_PILOT) bpSetReason(reason);   // an armed plan dropped (0.18.0)
}

bool bpArmCirc(uint8_t at) {
  if (at == 0) return bpArm(BP_MODE_CIRC, false);
  if (at > 2) return false;
  bp_circAt = at; return bpArm(BP_MODE_CIRC, true);
}
bool bpArmMatch(uint8_t at) {
  if (at == 0) return bpArm(BP_MODE_MATCH, false);
  if (at > 2) return false;
  bp_matchAt = at; return bpArm(BP_MODE_MATCH, true);
}
bool bpArmKill(uint8_t how) {
  if (how == 0) return bpArm(BP_MODE_KILL, false);
  if (how > 2) return false;
  bp_killConfirm = (how == 2); bp_killByXfer = false;
  return bpArm(BP_MODE_KILL, true);
}
bool bpArmTransfer(uint8_t how) {
  if (how == 0) return bpArm(BP_MODE_TRANSFER, false);
  if (how > 2) return false;
  bp_xferConfirm = (how == 2);
  return bpArm(BP_MODE_TRANSFER, true);
}

void bpArbiterDrop() { bp_finStage = 0; bpAbort(HP_REASON_OTHER_AP); }

// FINISH (§2.2): stage once with the throttle at zero; bpUpdate re-plans after 1 s.
bool bpFinish() {
  if (!bp_finOffer) { bpSetReason(HP_REASON_REFUSED); return false; }
  if ((millis() - bp_t.lastMs) > bp_c.telemetryTimeout) { bpSetReason(HP_REASON_TELEMETRY); return false; }
  bp_finOffer = false; bp_finUsed = true;
  arbTakeThrottle(AP_OWNER_BURN);
  bpThrottle(0.0f);
  kspActionGroup(STAGE_ACTION, true);
  bp_finStage = 1; bp_finMs = millis();
  bpSetReason(HP_REASON_NONE);
  return true;
}

static void bpFinishService(uint32_t now) {
  if (bp_finOffer && now - bp_finMs > BP_FIN_OFFER_MS) bp_finOffer = false;
  if (bp_finStage != 1) return;
  bpThrottle(0.0f);
  if (now - bp_finMs < BP_FIN_STAGE_WAIT_MS) return;
  bp_finStage = 0;
  thrAutoRelease(THR_OWNER_BURN); arbReleaseThrottle(AP_OWNER_BURN);
  bp_killConfirm = bp_xferConfirm = true;          // the crew confirmed them when they first armed
  bp_inFinish = true;
  bool ok = bpArm(bp_finMode, true);
  bp_inFinish = false;
  if (!ok) return;                                 // refused: its reason stands
  if (bp_plan.tIgnition <= bp_c.alignLeadS) { bpExecute(); bp_finDue = bp_plan.tIgnition <= 0.0f; }   // due: the burn goes on
  else bp_finArmed = true;                         // moved later: armed, EXEC as usual
}

bool bpEngageApproach(bool on) {
  if (!on) { if (bp_appr) { bp_appr = false; bpReleaseVehicle(true); } return true; }
  if (!bp_t.tgtAvailable) { bpSetReason(HP_REASON_NO_TARGET); return false; }
  if (bp_phase != BP_PHASE_IDLE) { bp_mode = BP_MODE_NONE; bp_phase = BP_PHASE_IDLE; bp_plan.valid = false; }
  arbTakeAttitude(AP_OWNER_BURN);
  kspActionGroup(SAS_ACTION, true);
  kspSasMode(AP_TARGET);
  bp_appr = true;
  return true;
}

static bool bpInRange(float v, float lo, float hi) { return !(v < lo || v > hi); }
bool bpSetTargetAp(float v)  { if (!bpInRange(v, bp_c.apMin, bp_c.apMax)) return false; bp_targetAp = v; if (bp_mode == BP_MODE_AP && bp_phase == BP_PHASE_PLANNED) bp_plan = bpPlan(bp_mode); return true; }
bool bpSetTargetPe(float v)  { if (!bpInRange(v, bp_c.peMin, bp_c.peMax)) return false; bp_targetPe = v; if (bp_mode == BP_MODE_PE && bp_phase == BP_PHASE_PLANNED) bp_plan = bpPlan(bp_mode); return true; }
bool bpSetTargetInc(float v) { if (!bpInRange(v, bp_c.incMin, bp_c.incMax)) return false; bp_targetInc = v; if (bp_mode == BP_MODE_INC && bp_phase == BP_PHASE_PLANNED) bp_plan = bpPlan(bp_mode); return true; }
bool bpSetApprRate(float v)  { if (!bpInRange(v, bp_c.apprRateMin, bp_c.apprRateMax)) return false; bp_apprRate = v; return true; }
bool bpSetApprDist(float v)  { if (!bpInRange(v, bp_c.apprDistMin, bp_c.apprDistMax)) return false; bp_apprDist = v; return true; }
void bpSetAutoWarp(bool on)  { bp_autoWarp = on; }

bool bpArmed()      { return bp_phase >= BP_PHASE_PLANNED && bp_phase <= BP_PHASE_BURN; }
bool bpExecuting()  { return bp_phase >= BP_PHASE_ALIGN && bp_phase <= BP_PHASE_BURN; }
bool bpAnyEngaged() { return bpArmed() || bp_appr; }

/***************************************************************************************
   Approach-rate hold: SAS target mode keeps the nose on the target, so the body frame is
   roughly the line-of-sight frame. Relative velocity and line of sight are rotated into
   the body frame with the vessel's heading, pitch and roll; forward translation closes
   the rate error, lateral translation nulls the sideways components.
****************************************************************************************/

// The relative velocity along the line of sight brought to rateSp and across it to zero, by
// RCS translation in the vessel's body axes (whatever its attitude). rel is the TARGET's
// velocity relative to the vessel (autopilots.cpp reverses Simpit's): a thrust a changes it
// by -a, so a = -Ka·(rateSp - vAlong)·los + Kl·vLat. (Before 0.18.0 the signs matched the
// unreversed vector and APPR settled opening; with the nose on the target, as APPR has it,
// this is the same law per axis.)
static void bpTranslate(float rateSp) {
  float fwd[3], r0[3], up0[3], right[3], up[3];
  bpVec(bp_t.heading, bp_t.pitch, fwd);
  bpVec(bp_t.heading + 90.0f, 0.0f, r0);
  bpCross(r0, fwd, up0);
  float cr = cosf(d2r(bp_t.roll)), sr = sinf(d2r(bp_t.roll));
  for (int i = 0; i < 3; i++) { right[i] = r0[i] * cr + up0[i] * sr; up[i] = up0[i] * cr - r0[i] * sr; }
  float los[3], rel[3];
  bpVec(bp_t.tgtHeading, bp_t.tgtPitch, los);
  bpVec(bp_t.tgtVelHeading, bp_t.tgtVelPitch, rel);
  for (int i = 0; i < 3; i++) rel[i] *= bp_t.tgtVel;
  float vAlong = bpDot(rel, los);                    // + = opening
  float vLat[3]; for (int i = 0; i < 3; i++) vLat[i] = rel[i] - vAlong * los[i];
  float eAlong = rateSp - vAlong;
  float aAlong = (fabsf(eAlong) < bp_c.apprDeadband) ? 0.0f : -bp_c.apprKa * eAlong;
  const float *axis[3] = { right, up, fwd };
  float cmd[3];
  for (int k = 0; k < 3; k++) {
    float lat = bpDot(vLat, axis[k]);
    if (fabsf(lat) < bp_c.apprDeadband) lat = 0.0f;
    cmd[k] = attClampf(aAlong * bpDot(los, axis[k]) + bp_c.apprKl * lat, -1.0f, 1.0f);
  }
  // The translation channel holds these axes while engaged (ksp_frame.h).
  trnSetAuto(cmd[0] * bp_c.trnSignX, cmd[1] * bp_c.trnSignY, cmd[2] * bp_c.trnSignZ, TRN_AXIS_X | TRN_AXIS_Y | TRN_AXIS_Z);
}

static void bpUpdateApproach(float dt) {
  (void)dt;
  if (!bp_t.tgtAvailable) { bpEngageApproach(false); bpSetReason(HP_REASON_NO_TARGET); return; }
  float range = bp_t.tgtDist;
  float los[3], rel[3];
  bpVec(bp_t.tgtHeading, bp_t.tgtPitch, los);
  bpVec(bp_t.tgtVelHeading, bp_t.tgtVelPitch, rel);
  float vAlong = bp_t.tgtVel * bpDot(rel, los);     // + = opening
  if (vAlong < -range / bp_c.apprAbortDivisor && range > bp_apprDist) {
    bpEngageApproach(false); bpSetReason(HP_REASON_REFUSED); return;   // closing too fast for the range
  }
  float rateSp = bp_apprRate;                                          // negative = closing
  float maxClose = -range / bp_c.apprRateDivisor;
  if (rateSp < maxClose) rateSp = maxClose;
  if (range <= bp_apprDist) rateSp = 0.0f;
  bpTranslate(rateSp);
}

/***************************************************************************************
   Executor
****************************************************************************************/
void bpUpdate() {
  uint32_t now = millis();
  float dt = (now - bp_lastUpdateMs) * 0.001f;
  bp_lastUpdateMs = now;
  if (dt <= 0.0f || dt > 0.5f) dt = 0.02f;

  if ((bp_phase == BP_PHASE_DONE || bp_phase == BP_PHASE_ABORT) && now - bp_doneMs > 5000) bp_phase = BP_PHASE_IDLE;
  bpFinishService(now);
  if (!bp_appr && !bp_killRcs) trnClearAuto();      // the approach hold and the KILL REL finish have let go
  if (!bpAnyEngaged()) return;

  if ((now - bp_t.lastMs) > bp_c.telemetryTimeout) { bpAbort(HP_REASON_TELEMETRY); return; }

  if (bp_appr) { bpUpdateApproach(dt); if (!bpArmed()) return; }

  // Node vanished / stage spent
  if (bp_mode == BP_MODE_NODE && !bp_t.nodeAvailable && bp_phase != BP_PHASE_BURN) { bpAbort(HP_REASON_NO_NODE); return; }
  // The modes that work against the target lose it in any phase (Expansion_Autopilot_Modes.md §3.3, §5.3)
  bool tgtMode = bp_mode == BP_MODE_MATCH || bp_mode == BP_MODE_KILL || bp_mode == BP_MODE_TRANSFER;
  if (tgtMode && !bpTargetFresh()) { bpAbort(HP_REASON_NO_TARGET); return; }
  if (bp_mode == BP_MODE_MATCH && bp_phase == BP_PHASE_BURN) {           // the cut follows the live plane
    BpPlane pl = bpPlane();
    if (!pl.ok) { bpAbort(pl.why); return; }
    bp_relInc = pl.relInc;
  }
  if (bp_mode == BP_MODE_KILL) {
    if (bp_t.tgtVel >= bp_c.killFreezeSpeed) { bp_killRefH = bp_t.tgtVelHeading; bp_killRefP = bp_t.tgtVelPitch; }
    if (bpExecuting() && bp_t.tgtDist < bp_apprDist * 0.5f) { bpAbort(HP_REASON_TOO_CLOSE); return; }   // not to start a burn there either
  }

  // Re-plan while the pilot can still see it: a material change drops back to PLANNED. KILL
  // REL's straight line is cheap and moves as the craft close, so it is remade every update.
  if ((bp_phase == BP_PHASE_PLANNED || bp_phase == BP_PHASE_ALIGN || bp_phase == BP_PHASE_WARP_READY) && !bp_finDue) {
    bool second = now - bp_lastPlanMs >= 1000;
    if (second || bp_mode == BP_MODE_KILL) {
      BurnPlan p = bpPlan(bp_mode);
      if (p.valid) {
        // KILL REL's estimate drifts steadily as the orbits curve the straight line, so it is
        // held to the plan of one second before: only a jump (a burn, a new target) re-plans.
        // The others are held to the plan the crew executed.
        if (second && bp_phase != BP_PHASE_PLANNED && bpPlanChanged(p, bp_mode == BP_MODE_KILL ? bp_planLastS : bp_planAtExec)) {
          bpReleaseVehicle(true); bp_phase = BP_PHASE_PLANNED; bpSetReason(HP_REASON_REPLAN);
        }
        bp_plan = p;
        if (second) bp_planLastS = p;
      }
      if (second) bp_lastPlanMs = now;
    }
  }

  AttMeasure m; m.pitch = bp_t.pitch; m.heading = bp_t.heading; m.roll = bp_t.roll;
  attUpdateRates(bp_att, m, dt);
  if (bp_steer) {          // KILL REL: the master's own loop, SAS off (§5.3), as the ascent autopilot steers
    AttCommand c = attSteerRocket(bp_att, attRocketGains(), m, bp_killRefP, bp_killRefH, false, 0.0f, bp_c.killMaxDeflection * dapAuth(), dt);
    rotSetAutoAxes(c.pitch, c.yaw, c.roll, ROT_AXIS_PITCH | ROT_AXIS_YAW);
  }

  switch (bp_phase) {
    case BP_PHASE_ALIGN: {
      float err = bpPointingError();
      float rate = fmaxf(fabsf(bp_att.ratePitch), fmaxf(fabsf(bp_att.rateHeading), fabsf(bp_att.rateRoll)));
      if (rate < bp_c.alignSettleRate) { if (bp_settledSince == 0) bp_settledSince = now; } else bp_settledSince = 0;
      bool settled = bp_settledSince && (now - bp_settledSince >= bp_c.alignSettleMs);
      if (err < bp_c.alignTolDeg && settled) bp_phase = BP_PHASE_WARP_READY;
      else if (now - bp_alignStartMs > bp_c.alignTimeoutMs) { bpAbort(HP_REASON_ALIGN); return; }
      break;
    }
    case BP_PHASE_WARP_READY:
    case BP_PHASE_WARP: {
      // Alignment is re-checked continuously (a pilot warp can disturb it); ignition when due.
      if (bpPointingError() > bp_c.alignTolDeg * 2.0f && bp_phase == BP_PHASE_WARP_READY) { bp_phase = BP_PHASE_ALIGN; bp_alignStartMs = now; bp_settledSince = 0; break; }
      if (bpTIgnitionLive() <= 0.0f || bp_finDue) {
        bp_finDue = false;
        bp_phase = BP_PHASE_BURN; bp_burnStartMs = now; bp_prevRemaining = bpRemainingLive();
        bp_burnAccel = aeAccel(); bp_engSince = 0; bp_engStaged = false; bp_finArmed = false;
      }
      break;
    }
    case BP_PHASE_BURN: {
      if (bp_killRcs) {    // KILL REL's finish: RCS to a relative speed of zero (§5.3)
        bpTranslate(0.0f);
        if (bp_t.tgtVel < bp_c.killRcsDone || now - bp_killRcsMs > bp_c.killRcsTimeoutMs) {
          trnClearAuto(); bpReleaseVehicle(true);
          bp_phase = BP_PHASE_DONE; bp_doneMs = now; bp_mode = BP_MODE_NONE; bp_plan.valid = false;
        }
        break;
      }
      float rem = bpRemainingLive();
      bp_dvRemaining = rem;
      float a = aeAccel();
      float taperBand = (a > 0.0f) ? a * bp_c.taperS : 5.0f;
      float thr = 1.0f;
      if (rem < taperBand) thr = fmaxf(bp_c.throttleFloor, rem / taperBand);
      bool overshoot = (now - bp_burnStartMs > (uint32_t)(bp_c.minBurnS * 1000)) && (rem > bp_prevRemaining + 0.05f);
      float cut = (bp_mode == BP_MODE_KILL) ? bp_c.killCutDv : bp_c.cutDv;
      if (rem <= cut || overshoot) {
        bpThrottle(0.0f);                 // burn complete: the cut is part of the burn
        if (bp_mode == BP_MODE_KILL && bp_t.rcsOn && bp_t.tgtVel >= bp_c.killRcsDone) {
          bp_killRcs = true; bp_killRcsMs = now; break;     // the RCS finish, still in BURN
        }
        BpMode was = bp_mode; uint32_t planMs = bp_plan.madeMs;
        bpReleaseVehicle(true);
        bp_phase = BP_PHASE_DONE; bp_doneMs = now; bp_mode = BP_MODE_NONE; bp_plan.valid = false;
        if (was == BP_MODE_TRANSFER) {    // the closest approach as flown, then KILL REL armed (§11.4)
          bpTransferAsFlown(planMs);
          bp_killByXfer = true; bp_killConfirm = true;
          BurnPlan k = bpPlan(BP_MODE_KILL);
          if (k.valid) { bp_mode = BP_MODE_KILL; bp_plan = k; bp_phase = BP_PHASE_PLANNED; bp_lastPlanMs = now; }
          else bp_killByXfer = false;
        }
        break;
      }
      bp_prevRemaining = rem;
      if (aeStageDv() < 5.0f && !asEnabled() && rem > 5.0f) { bpAbort(HP_REASON_FUEL); return; }
      // Flameout (§2.3): at more than half throttle in vacuum, the felt acceleration under a fifth of
      // the expected for 2 s. With AUTO STAGE on, one stage is tried first.
      if (!aeInAtmo() && aeFeltFresh() && bp_thrOut > BP_ENG_THROTTLE && bp_burnAccel > 0.0f) {
        if (aeFeltAccel() < BP_ENG_FRACTION * bp_burnAccel * bp_thrOut) {
          if (bp_engSince == 0) bp_engSince = now;
          else if (now - bp_engSince >= BP_ENG_MS) {
            if (asEnabled() && !bp_engStaged) { kspActionGroup(STAGE_ACTION, true); bp_engStaged = true; bp_engSince = now; }
            else { bpAbort(HP_REASON_ENG); return; }
          }
        } else bp_engSince = 0;
      }
      bpThrottle(thr);
      asMaybeStage(asEnabled(), thr, rem);
      break;
    }
    default: break;
  }
}

/***************************************************************************************
   Status / console
****************************************************************************************/
static uint8_t bpAge(uint8_t r, uint32_t ms) { if (r == HP_REASON_NONE) return 255; uint32_t a = (millis() - ms) / 1000UL; return a > 255 ? 255 : (uint8_t)a; }

BurnStatus bpGetStatus() {
  BurnStatus s;
  s.mode = bp_mode; s.phase = bp_phase; s.reason = bp_reason; s.reasonAge = bpAge(bp_reason, bp_reasonMs);
  s.armed = bpArmed(); s.executing = bpExecuting(); s.autoWarp = bp_autoWarp; s.autoStage = asEnabled();
  s.targetAvailable = bp_t.tgtAvailable; s.nodeAvailable = bp_t.nodeAvailable; s.apprEngaged = bp_appr;
  s.targetAp = bp_targetAp; s.targetPe = bp_targetPe; s.targetInc = bp_targetInc; s.apprRate = bp_apprRate; s.apprDist = bp_apprDist;
  s.dvTotal = bp_plan.valid ? fabsf(bp_plan.dvTotal) : 0.0f;
  s.dvRemaining = (bp_phase == BP_PHASE_BURN) ? bp_dvRemaining : s.dvTotal;
  s.tIgnition = bp_plan.valid ? bpTIgnitionLive() : 0.0f;
  s.burnDuration = bp_plan.valid ? bp_plan.duration : 0.0f;
  s.accelEst = aeAccel(); s.cmdThrottle = bp_thrOut;
  s.sub = 0; s.flags2 = 0;
  switch (bp_mode) {
    case BP_MODE_CIRC:  s.sub = bpCircAt(); break;
    case BP_MODE_MATCH: s.sub = bp_matchAt == 2 ? 2 : 1; s.targetInc = bp_plan.valid ? bp_plan.aux : bp_relInc; break;
    case BP_MODE_KILL:  s.sub = (bp_killFar ? 0x02 : 0) | (bp_killNow ? 0x04 : 0) | (bp_killRcs ? 0x08 : 0);
                        s.flags2 = bp_killByXfer ? 0x01 : 0; break;
    case BP_MODE_TRANSFER: s.sub = (bp_xferLower ? 0x01 : 0) | (bp_xferMatchFirst ? 0x02 : 0); break;
    default: break;
  }
  bool ca = (bp_mode == BP_MODE_KILL || bp_mode == BP_MODE_TRANSFER) && bp_plan.valid;
  s.caDist = ca ? bp_caDist : 0.0f;
  s.caTime = ca ? fmaxf(0.0f, bpCaTimeLive()) : 0.0f;
  s.relInc = bpTargetFresh() ? bp_relInc : 0.0f;
  s.finishOffered = bp_finOffer || bp_finStage == 1;
  s.finishArmed = bp_finArmed && bp_phase == BP_PHASE_PLANNED;
  return s;
}

const char *bpPhaseName(uint8_t p) {
  switch (p) {
    case BP_PHASE_PLANNED: return "PLANNED"; case BP_PHASE_ALIGN: return "ALIGNING"; case BP_PHASE_WARP_READY: return "WARP READY";
    case BP_PHASE_WARP: return "WARPING"; case BP_PHASE_BURN: return "BURNING"; case BP_PHASE_DONE: return "DONE"; case BP_PHASE_ABORT: return "ABORT";
    default: return "IDLE";
  }
}

static bool bpHasWord(const char *s, const char *w) {   // " W" anywhere, any case (no strcasestr on every libc)
  size_t n = strlen(w);
  for (; *s; s++) if (s[0] == ' ' && strncasecmp(s + 1, w, n) == 0) return true;
  return false;
}

bool bpConsoleLine(const char *line) {
  if (strncasecmp(line, "ARM ", 4) == 0) {
    const char *n = line + 4;
    if (strncasecmp(n, "CIRC", 4) == 0) return bpArmCirc(bpHasWord(n, "PE") ? 2 : 1);
    if (strncasecmp(n, "MATCH", 5) == 0) return bpArmMatch(bpHasWord(n, "DN") ? 2 : 1);
    if (strncasecmp(n, "KILL", 4) == 0) return bpArmKill(bpHasWord(n, "FAR") ? 2 : 1);
    if (strncasecmp(n, "XFER", 4) == 0) return bpArmTransfer(bpHasWord(n, "OK") ? 2 : 1);
    BpMode m = strncasecmp(n, "NODE", 4) == 0 ? BP_MODE_NODE : strncasecmp(n, "AP", 2) == 0 ? BP_MODE_AP :
               strncasecmp(n, "PE", 2) == 0 ? BP_MODE_PE : strncasecmp(n, "INC", 3) == 0 ? BP_MODE_INC : BP_MODE_NONE;
    return bpArm(m, true);
  }
  if (strncasecmp(line, "EXEC", 4) == 0)  return bpExecute();
  if (strncasecmp(line, "APPR ", 5) == 0) return bpEngageApproach(atoi(line + 5) != 0);
  if (strncasecmp(line, "WARP ", 5) == 0) { bpSetAutoWarp(atoi(line + 5) != 0); return true; }
  if (strncasecmp(line, "STAGE ", 6) == 0) { asSetEnabled(atoi(line + 6) != 0); return true; }
  if (strncasecmp(line, "SET ", 4) == 0) {
    const char *a = line + 4; const char *sp = strchr(a, ' '); if (!sp) return false; float v = atof(sp + 1);
    if (strncasecmp(a, "AP", 2) == 0 && a[2] == ' ')  return bpSetTargetAp(v);
    if (strncasecmp(a, "PE", 2) == 0 && a[2] == ' ')  return bpSetTargetPe(v);
    if (strncasecmp(a, "INC", 3) == 0) return bpSetTargetInc(v);
    if (strncasecmp(a, "RATE", 4) == 0) return bpSetApprRate(v);
    if (strncasecmp(a, "DIST", 4) == 0) return bpSetApprDist(v);
    return false;
  }
  if (strncasecmp(line, "OFF", 3) == 0) { bpAbort(HP_REASON_PILOT); return true; }
  if (strncasecmp(line, "STATUS", 6) == 0) {
    BurnStatus s = bpGetStatus();
    conPrintf("BP mode=%u sub=%u phase=%s dv=%s rem=%s tign=%s dur=%s a=%s ca=%s/%s irel=%s reason=%s", s.mode, s.sub,
              bpPhaseName(s.phase), fstr(s.dvTotal, 1), fstr(s.dvRemaining, 1), fstr(s.tIgnition, 0), fstr(s.burnDuration, 0),
              fstr(s.accelEst, 2), fstr(s.caDist, 0), fstr(s.caTime, 0), fstr(s.relInc, 2), hpReasonName(s.reason));
    return true;
  }
  return false;
}

/***************************************************************************************
   Telemetry ingest
****************************************************************************************/
static inline void bpStamp() { bp_t.lastMs = millis(); }
void bpIngestNode(float timeTo, float dv, float duration, float heading, float pitch) {
  bp_t.nodeAvailable = (dv > 0.01f); bp_t.nodeTimeTo = timeTo; bp_t.nodeDv = dv; bp_t.nodeDuration = duration;
  bp_t.nodeHeading = heading; bp_t.nodePitch = pitch; bpStamp();
}
void bpIngestOrbit(float ecc, float sma, float inc, float lan, float argPe, float trueAnom, float period) {
  bp_t.ecc = ecc; bp_t.sma = sma; bp_t.inc = inc; bp_t.lan = lan; bp_t.argPe = argPe; bp_t.trueAnom = trueAnom; bp_t.period = period; bpStamp();
}
void bpIngestApsides(float apoapsis, float periapsis) { bp_t.apoapsis = apoapsis; bp_t.periapsis = periapsis; bpStamp(); }
void bpIngestApsidesTime(float toAp, float toPe)      { bp_t.timeToAp = toAp; bp_t.timeToPe = toPe; bpStamp(); }
void bpIngestVelocity(float orbital)                  { bp_t.velOrbital = orbital; bpStamp(); }
void bpIngestAttitude(float heading, float pitch, float roll, float orbVelHeading, float orbVelPitch) {
  bp_t.heading = heading; bp_t.pitch = pitch; bp_t.roll = roll; bp_t.orbVelHeading = orbVelHeading; bp_t.orbVelPitch = orbVelPitch; bpStamp();
}
void bpIngestTarget(bool available, float distance, float velocity, float heading, float pitch, float velHeading, float velPitch) {
  bp_t.tgtAvailable = available; bp_t.tgtDist = distance; bp_t.tgtVel = velocity; bp_t.tgtHeading = heading; bp_t.tgtPitch = pitch;
  bp_t.tgtVelHeading = velHeading; bp_t.tgtVelPitch = velPitch;
  bp_t.tgtMs = millis();
}
void bpIngestRcs(bool on) { bp_t.rcsOn = on; }
void bpIngestHasTarget(bool has) { if (!has) bp_t.tgtAvailable = false; }
void bpIngestBodyLimits(float safeAlt, float soiRadius) {
  if (safeAlt >= 0.0f) bp_t.safeAlt = safeAlt;
  if (soiRadius > 0.0f) bp_t.soiRadius = soiRadius;
}
void bpIngestBody(float radius, float gravity, const char *name) {
  bool changed = name && strncmp(name, bp_t.bodyName, sizeof(bp_t.bodyName)) != 0;
  if (radius > 0.0f) bp_t.bodyRadius = radius;
  if (gravity > 0.0f) bp_t.bodyGravity = gravity;
  if (name) { strncpy(bp_t.bodyName, name, sizeof(bp_t.bodyName) - 1); bp_t.bodyName[sizeof(bp_t.bodyName) - 1] = '\0'; }
  if (changed) bp_finOffer = false;
  if (changed && bpAnyEngaged()) bpAbort(HP_REASON_SOI);
}
void bpVesselChanged() {
  bp_mode = BP_MODE_NONE; bp_phase = BP_PHASE_IDLE; bp_plan.valid = false; bp_appr = false;
  if (bp_steer) { rotClearAutoAxes(); bp_steer = false; }
  bp_killRcs = bp_killByXfer = false; bp_circAt = 0; bp_matchAt = 1;
  bp_finOffer = bp_finUsed = bp_finArmed = false; bp_finStage = 0;
  arbReleaseAttitude(AP_OWNER_BURN); arbReleaseThrottle(AP_OWNER_BURN);
  bp_reason = HP_REASON_NONE; bp_t.lastMs = millis();
}
