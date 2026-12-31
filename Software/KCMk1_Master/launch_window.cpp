/***************************************************************************************
   launch_window.cpp — the launch window (E-37). Contract in launch_window.h; design in
   Expansion_Autopilot_Modes.md §9.
****************************************************************************************/
#include "launch_window.h"
#include "debug.h"
#include <math.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>

static const double LW_PI = 3.14159265358979323846, LW_D2R = LW_PI / 180.0;
static const double LW_ANY = 0.000872664;        // sin 0.05 deg: every moment a window
static const float  LW_PHASE_TOL = 5.0f;         // deg: a PHASE window within this of PHASE
static const uint16_t LW_SEARCH = 60;            // windows looked at in PHASE

/***************************************************************************************
   Vectors
****************************************************************************************/
static inline double dot(const double a[3], const double b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static inline void cross(const double a[3], const double b[3], double o[3]) {
  double x = a[1] * b[2] - a[2] * b[1], y = a[2] * b[0] - a[0] * b[2], z = a[0] * b[1] - a[1] * b[0];
  o[0] = x; o[1] = y; o[2] = z;
}
static inline double norm(const double a[3]) { return sqrt(dot(a, a)); }
static inline void unit(double a[3]) { double n = norm(a); if (n > 0) { a[0] /= n; a[1] /= n; a[2] /= n; } }
static inline double wrap2pi(double a) { a = fmod(a, 2 * LW_PI); return a < 0 ? a + 2 * LW_PI : a; }
static inline double wrapPi(double a) { a = wrap2pi(a); return a > LW_PI ? a - 2 * LW_PI : a; }
static void enu(double hdgDeg, double pitchDeg, double o[3]) {          // a direction from heading and pitch
  double h = hdgDeg * LW_D2R, p = pitchDeg * LW_D2R;
  o[0] = cos(p) * sin(h); o[1] = cos(p) * cos(h); o[2] = sin(p);
}

/***************************************************************************************
   The site and the plane
****************************************************************************************/
void lwSite(float incDeg, float argPeDeg, float trueAnomRad, float vOrb, float rSite, double *lat, double *omega) {
  // On the pad the vessel's orbit is the ground's motion: its inclination is the site's
  // latitude and the argument of latitude places it north or south of the equator.
  double s = sin(incDeg * LW_D2R) * sin(argPeDeg * LW_D2R + trueAnomRad);
  if (s > 1) s = 1;
  if (s < -1) s = -1;
  *lat = asin(s);
  double c = cos(*lat);
  *omega = (rSite > 0 && c > 1e-4) ? vOrb / (rSite * c) : 0;
}

// The spin axis Z and the two axes of the site's circle about it, in the t = 0 frame
static void axes(double lat, double Z[3], double e1[3], double e2[3]) {
  double s = sin(lat), c = cos(lat);
  Z[0] = 0; Z[1] = c; Z[2] = s;
  e1[0] = 0; e1[1] = -s * c; e1[2] = c * c;      // up less its share along Z
  e2[0] = c; e2[1] = 0; e2[2] = 0;               // Z x e1: east, the way the site moves
}
void lwUp(const LwInput &in, double t, double up[3]) {
  double Z[3], e1[3], e2[3]; axes(in.latitude, Z, e1, e2);
  double th = in.omega * t, s = sin(in.latitude);
  for (int i = 0; i < 3; i++) up[i] = s * Z[i] + cos(th) * e1[i] + sin(th) * e2[i];
}

static void normal(const LwInput &in, double n[3]) { cross(in.rt, in.vt, n); unit(n); }

// The launch along the plane at t: the azimuth, and whether it heads south (the DN window)
static void direction(const LwInput &in, const double n[3], double t, float *az, bool *dn) {
  double up[3], Z[3], e1[3], e2[3], d[3], north[3], east[3];
  lwUp(in, t, up); axes(in.latitude, Z, e1, e2);
  cross(n, up, d);                                // along the plane, the way the target goes
  double zu = dot(Z, up);
  for (int i = 0; i < 3; i++) north[i] = Z[i] - zu * up[i];
  unit(north);
  cross(north, up, east);
  double a = atan2(dot(d, east), dot(d, north)) / LW_D2R;
  if (a < 0) a += 360;
  *az = (float)a; *dn = dot(d, north) < 0;
}

/***************************************************************************************
   The target's orbit, propagated (Kepler)
****************************************************************************************/
float lwAngleAhead(const LwInput &in, double t) {
  const double *r = in.rt, *v = in.vt;
  double h[3], n[3]; cross(r, v, h); normal(in, n);
  double rm = norm(r), vm = norm(v), mu = in.mu;
  if (mu <= 0 || rm <= 0) return NAN;
  double a = 1.0 / (2.0 / rm - vm * vm / mu);
  if (!(a > 0)) return NAN;                       // not a closed orbit
  double vxh[3]; cross(v, h, vxh);
  double ev[3]; for (int i = 0; i < 3; i++) ev[i] = vxh[i] / mu - r[i] / rm;
  double e = norm(ev);
  double p[3];
  if (e > 1e-7) { for (int i = 0; i < 3; i++) p[i] = ev[i] / e; } else { for (int i = 0; i < 3; i++) p[i] = r[i] / rm; e = 0; }
  double q[3]; cross(n, p, q);
  double nu0 = atan2(dot(r, q), dot(r, p));
  double E0 = 2 * atan(sqrt((1 - e) / (1 + e)) * tan(nu0 / 2));
  double M = E0 - e * sin(E0) + sqrt(mu / (a * a * a)) * t;
  M = wrapPi(M);
  double E = M;
  for (int i = 0; i < 30; i++) { double f = E - e * sin(E) - M; E -= f / (1 - e * cos(E)); if (fabs(f) < 1e-12) break; }
  double nu = 2 * atan2(sqrt(1 + e) * sin(E / 2), sqrt(1 - e) * cos(E / 2));
  double up[3]; lwUp(in, t, up);
  double site = atan2(dot(up, q), dot(up, p));
  return (float)(wrapPi(nu - site) / LW_D2R);
}

/***************************************************************************************
   The solver
****************************************************************************************/
bool lwSolve(const LwInput &in, uint8_t mode, uint8_t side, double tMin, float phaseDeg, LwPlan &o) {
  memset(&o, 0, sizeof o);
  if (in.omega <= 0 || norm(in.rt) <= 0 || norm(in.vt) <= 0) return false;
  double n[3], Z[3], e1[3], e2[3];
  normal(in, n); axes(in.latitude, Z, e1, e2);
  const double A = dot(n, e1), B = dot(n, e2), C = sin(in.latitude) * dot(n, Z), S = sqrt(A * A + B * B);
  const double period = 2 * LW_PI / in.omega, base = atan2(B, A);
  double nz = dot(n, Z);
  if (nz > 1) nz = 1;
  if (nz < -1) nz = -1;
  o.inc = (float)(acos(nz) / LW_D2R);
  // the candidate angles in a day
  double th[2]; uint8_t nth;
  if (S < LW_ANY && fabs(C) < LW_ANY) {
    o.anyTime = true; o.valid = true; o.tWindow = tMin > 0 ? tMin : 0;
    direction(in, n, o.tWindow, &o.azimuth, &o.dn);
    if (mode == LW_PHASE) { o.angleAt = lwAngleAhead(in, o.tWindow); o.phaseErr = (float)(wrapPi((o.angleAt - phaseDeg) * LW_D2R) / LW_D2R); }
    o.searched = 1;
    return true;
  }
  if (C * C >= S * S) {                           // the plane never passes overhead: the nearest
    o.noPass = true;
    th[0] = base + (C > 0 ? LW_PI : 0); nth = 1;
    double m = fabs(C) - S; if (m > 1) m = 1;
    o.leftover = (float)(asin(m) / LW_D2R);
  } else {
    double w = acos(-C / S);
    th[0] = base + w; th[1] = base - w; nth = 2;
  }
  // the windows in time order, day by day
  struct W { double t; float az; bool dn; };
  W day[2];
  for (uint8_t i = 0; i < nth; i++) {
    day[i].t = wrap2pi(th[i]) / in.omega;
    direction(in, n, day[i].t, &day[i].az, &day[i].dn);
  }
  if (nth == 2 && day[1].t < day[0].t) { W x = day[0]; day[0] = day[1]; day[1] = x; }
  const uint16_t limit = mode == LW_PHASE ? LW_SEARCH : 2 * nth + 2;
  bool have = false; float bestErr = 1e9f; W best = { 0, 0, false }; float bestAngle = 0;
  uint16_t looked = 0;
  for (uint16_t k = 0; looked < limit && k < 4 * LW_SEARCH; k++) {
    W w = day[k % nth]; w.t += period * (double)(k / nth);
    if (w.t < tMin) continue;
    if (!o.noPass && side == LW_AN && w.dn) continue;      // NO PASS: the one nearest, whichever side
    if (!o.noPass && side == LW_DN && !w.dn) continue;
    looked++;
    if (mode != LW_PHASE) { best = w; have = true; break; }      // the nearer (or the side asked for)
    float ang = lwAngleAhead(in, w.t);
    if (isnan(ang)) return false;
    float err = (float)(wrapPi((ang - phaseDeg) * LW_D2R) / LW_D2R);
    if (fabsf(err) < fabsf(bestErr)) { bestErr = err; best = w; bestAngle = ang; have = true; }
    if (fabsf(err) <= LW_PHASE_TOL) break;                     // the first within 5 deg
  }
  if (!have) return false;
  o.valid = true; o.tWindow = best.t; o.azimuth = best.az; o.dn = best.dn; o.searched = looked;
  if (mode == LW_PHASE) { o.angleAt = bestAngle; o.phaseErr = bestErr; o.noPhase = fabsf(bestErr) > LW_PHASE_TOL; }
  return true;
}

/***************************************************************************************
   State
****************************************************************************************/
struct LwTel {
  uint8_t situation = 0; bool hasTarget = false;
  float inc = 0, argPe = 0, trueAnom = 0, vOrb = 0, altSea = 0, radius = 600000, gravity = 9.81f;
  float obtHdg = 90, obtPitch = 0;
  bool tgtAvail = false; float tDist = 0, tVel = 0, tHdg = 0, tPitch = 0, tVelHdg = 0, tVelPitch = 0;
  uint32_t orbMs = 0, tgtMs = 0;
};
static LwTel    lw_t;
static uint8_t  lw_window = LW_OFF, lw_mode = LW_PLANE;
static float    lw_phase = 15.0f, lw_lead = 0.0f;
static LwPlan   lw_plan;
static uint32_t lw_planMs = 0, lw_lastSolveMs = 0;
static bool     lw_frozen = false, lw_late = false;
static float    lw_lateS = 0, lw_insertion = NAN;

static const uint8_t SIT_LANDED = 1, SIT_SPLASHED = 2, SIT_PRELAUNCH = 4;   // KSP situation bits (Simpit)

void lwInit() { lw_window = LW_OFF; lw_mode = LW_PLANE; lw_phase = 15; lw_lead = 0; memset(&lw_plan, 0, sizeof lw_plan); lw_frozen = false; }
bool lwSetWindow(uint8_t v) { if (v > LW_AUTO) return false; if (lw_frozen) return false; lw_window = v; lw_lastSolveMs = 0; lw_insertion = NAN; return true; }
bool lwSetMode(uint8_t m)   { if (m > LW_PHASE || lw_frozen) return false; lw_mode = m; lw_lastSolveMs = 0; return true; }
bool lwSetPhase(float d)    { if (d < -180 || d > 180 || lw_frozen) return false; lw_phase = d; lw_lastSolveMs = 0; return true; }
bool lwSetLead(float s)     { if (s < -300 || s > 300 || lw_frozen) return false; lw_lead = s; lw_lastSolveMs = 0; return true; }
uint8_t lwWindow() { return lw_window; }
uint8_t lwMode()   { return lw_mode; }
float   lwPhase()  { return lw_phase; }
float   lwLead()   { return lw_lead; }
bool    lwOn()     { return lw_window != LW_OFF; }
const LwPlan &lwGetPlan() { return lw_plan; }
bool lwOnGround() { return (lw_t.situation & (SIT_LANDED | SIT_SPLASHED | SIT_PRELAUNCH)) != 0; }
bool lwHasTarget() { return lw_t.hasTarget && lw_t.tgtAvail && millis() - lw_t.tgtMs < 3000; }
float lwTimeToWindow() { return lw_plan.valid ? (float)(lw_plan.tWindow - (millis() - lw_planMs) * 0.001) : NAN; }
float lwTimeToLaunch() { return lw_plan.valid ? lwTimeToWindow() - lw_lead : NAN; }
void  lwFreeze(bool on) { lw_frozen = on; }
void  lwNoteLate(bool late, float s) { lw_late = late; lw_lateS = s; }
void  lwNoteInsertion(float a) { lw_insertion = a; }
static bool snapshot(LwInput &in);
float lwAheadNow() {
  if (!lwHasTarget()) return NAN;
  LwInput in; snapshot(in);
  double up[3] = { 0, 0, 1 }, x[3], vv[3];
  enu(lw_t.obtHdg, lw_t.obtPitch, vv);
  cross(up, in.rt, x);
  double ang = atan2(norm(x), dot(up, in.rt)) / LW_D2R;
  double rel[3] = { in.rt[0], in.rt[1], in.rt[2] - in.rSite };
  return (float)(dot(rel, vv) >= 0 ? ang : -ang);
}

uint8_t lwFlags() {
  if (!lwOn()) return 0;
  const LwPlan &p = lw_plan;
  return (uint8_t)(LWF_ON | (p.dn ? LWF_DN : 0) | (p.noPass ? LWF_NOPASS : 0) | (lw_mode == LW_PHASE ? LWF_PHASE : 0) |
                   (p.noPhase ? LWF_NOPHASE : 0) | (p.anyTime ? LWF_ANYTIME : 0) | (lw_late ? LWF_LATE : 0) | (p.valid ? LWF_VALID : 0));
}

static bool snapshot(LwInput &in) {
  const float rS = lw_t.radius + lw_t.altSea;
  lwSite(lw_t.inc, lw_t.argPe, lw_t.trueAnom, lw_t.vOrb, rS, &in.latitude, &in.omega);
  in.rSite = rS;
  in.mu = (double)lw_t.gravity * lw_t.radius * lw_t.radius;
  double los[3], vv[3], vr[3];
  enu(lw_t.tHdg, lw_t.tPitch, los);
  enu(lw_t.obtHdg, lw_t.obtPitch, vv);
  enu(lw_t.tVelHdg, lw_t.tVelPitch, vr);     // the vessel's velocity relative to the target (KSP's ship_tgtVelocity)
  for (int i = 0; i < 3; i++) {
    in.rt[i] = (i == 2 ? rS : 0) + lw_t.tDist * los[i];
    in.vt[i] = lw_t.vOrb * vv[i] - lw_t.tVel * vr[i];
  }
  return in.omega > 0;
}

void lwUpdate() {
  if (!lwOn() || lw_frozen) return;
  uint32_t now = millis();
  uint32_t every = lw_mode == LW_PHASE ? 10000 : 1000;
  if (lw_lastSolveMs && now - lw_lastSolveMs < every) return;
  lw_lastSolveMs = now ? now : 1;
  LwInput in;
  if (!lwOnGround() || !lwHasTarget() || !snapshot(in)) { lw_plan.valid = false; return; }
  uint8_t side = lw_window;
  LwPlan p;
  double tMin = lw_lead > 0 ? lw_lead : 0;
  if (lwSolve(in, lw_mode, side, tMin, lw_phase, p)) { p.latitude = (float)(in.latitude / LW_D2R); lw_plan = p; lw_planMs = now; }
  else lw_plan.valid = false;
}

uint8_t lwBuildFrame(uint8_t *f) {
  memset(f, 0, LW_FRAME_LEN);
  const LwPlan &p = lw_plan;
  f[0] = LW_SYNC; f[1] = 11; f[2] = lw_mode; f[3] = lw_window; f[4] = lwFlags(); f[5] = 0;
  float v[10] = { p.angleAt, lw_phase, p.phaseErr, p.valid ? lwTimeToWindow() : 0.0f, p.azimuth, p.leftover, lw_lead,
                  (float)p.searched, p.inc, lw_insertion };
  memcpy(f + 6, v, sizeof v);
  return LW_FRAME_LEN;
}

bool lwConsoleLine(const char *l) {
  if (!strncasecmp(l, "STATUS", 6) || !*l) {
    const LwPlan &p = lw_plan;
    conPrintf("LW window=%u mode=%u phase=%s lead=%s valid=%d t=%s az=%s inc=%s left=%s ahead=%s err=%s dn=%d nopass=%d any=%d nophase=%d",
              lw_window, lw_mode, fstr(lw_phase, 1), fstr(lw_lead, 0), p.valid, fstr(lwTimeToWindow(), 0), fstr(p.azimuth, 1),
              fstr(p.inc, 2), fstr(p.leftover, 2), fstr(p.angleAt, 1), fstr(p.phaseErr, 1), p.dn, p.noPass, p.anyTime, p.noPhase);
    return true;
  }
  const char *sp = strchr(l, ' '); float v = sp ? atof(sp + 1) : 0;
  if (!strncasecmp(l, "WINDOW", 6)) return lwSetWindow((uint8_t)v);
  if (!strncasecmp(l, "MODE", 4))   return lwSetMode((uint8_t)v);
  if (!strncasecmp(l, "PHASE", 5))  return lwSetPhase(v);
  if (!strncasecmp(l, "LEAD", 4))   return lwSetLead(v);
  return false;
}

/***************************************************************************************
   Telemetry
****************************************************************************************/
void lwIngestFlightStatus(uint8_t situation, bool hasTarget) { lw_t.situation = situation; lw_t.hasTarget = hasTarget; if (!hasTarget) lw_t.tgtAvail = false; }
void lwIngestOrbit(float inc, float argPe, float trueAnom) { lw_t.inc = inc; lw_t.argPe = argPe; lw_t.trueAnom = trueAnom; lw_t.orbMs = millis(); }
void lwIngestVelocity(float orbital) { lw_t.vOrb = orbital; }
void lwIngestAltitude(float sealevel) { lw_t.altSea = sealevel; }
void lwIngestBody(float radius, float gravity) { if (radius > 0) lw_t.radius = radius; if (gravity > 0) lw_t.gravity = gravity; }
void lwIngestAttitude(float h, float p) { lw_t.obtHdg = h; lw_t.obtPitch = p; }
void lwIngestTarget(bool a, float d, float v, float h, float p, float vh, float vp) {
  lw_t.tgtAvail = a; lw_t.tDist = d; lw_t.tVel = v; lw_t.tHdg = h; lw_t.tPitch = p; lw_t.tVelHdg = vh; lw_t.tVelPitch = vp; lw_t.tgtMs = millis();
}
void lwVesselChanged() { lw_window = LW_OFF; lw_frozen = false; lw_late = false; lw_plan.valid = false; lw_t.tgtAvail = false; lw_insertion = NAN; }
