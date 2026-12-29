// Stage 14 selftest: the launch window (0.23.0, expansion spec E-37,
// Expansion_Autopilot_Modes.md §9): the site from the pad orbit; the two windows a day
// against a brute-force sweep, AN and DN and the azimuth against the ascent law; NO PASS
// and ANY TIME; the Kepler propagation against an RK4 integration; PHASE's first window
// within 5 deg, NO PHASE after 60; then on a turning pad: WAIT, the countdown, the plan
// held in the last 30 s, the warp, the launch (staged or GO), LATE, the insertion angle,
// DISARM, NO TARGET and leaving the ground; the opcodes and the frames.
#include "harness.h"
#include "launch_window.h"
#include "ascent_autopilot.h"
#include "burn_autopilot.h"
#include "infodisp_link.h"
#include "control_links.h"
#include <math.h>

static const double KPI = 3.14159265358979323846, KD2R = KPI / 180;
static const double R = 600000, MU = 9.81 * R * R, DAY = 21549.425, W = 2 * KPI / DAY;
static const uint32_t SG1_AP = 1u << 21, SG1_ENGINE = 1u << 22;
static void preset(Bench &b) { b.m(MOD_FUNCTION).state = SG1_AP | SG1_ENGINE; }

// A target in a circular (or elliptical) orbit, in the body's frame at t = 0: X toward the
// site's meridian on the equator, Y east, Z the spin axis
struct Orb { double i, lan, u0, a, e = 0; };
static void tgtState(const Orb &o, double t, double r[3], double v[3]) {
  // in-plane: perifocal with periapsis at the node for simplicity (argPe 0)
  double n = sqrt(MU / (o.a * o.a * o.a));
  double M = o.u0 + n * t, E = M;
  for (int k = 0; k < 50; k++) E -= (E - o.e * sin(E) - M) / (1 - o.e * cos(E));
  double nu = 2 * atan2(sqrt(1 + o.e) * sin(E / 2), sqrt(1 - o.e) * cos(E / 2));
  double p = o.a * (1 - o.e * o.e), rr = p / (1 + o.e * cos(nu));
  double vr = sqrt(MU / p) * o.e * sin(nu), vt = sqrt(MU / p) * (1 + o.e * cos(nu));
  double P[3] = { cos(o.lan), sin(o.lan), 0 }, Q[3] = { -cos(o.i) * sin(o.lan), cos(o.i) * cos(o.lan), sin(o.i) };
  for (int k = 0; k < 3; k++) {
    double rad = cos(nu) * P[k] + sin(nu) * Q[k], tan_ = -sin(nu) * P[k] + cos(nu) * Q[k];
    r[k] = rr * rad; v[k] = vr * rad + vt * tan_;
  }
}
// The body frame (X, Y, Z) into the site's local E, N, U at t = 0 for latitude lat
static void toEnu(double lat, const double x[3], double o[3]) {
  // X = cos(lat) up - sin(lat) north; Y = east; Z = sin(lat) up + cos(lat) north
  o[0] = x[1];
  o[1] = -sin(lat) * x[0] + cos(lat) * x[2];
  o[2] = cos(lat) * x[0] + sin(lat) * x[2];
}
static LwInput input(double lat, const Orb &o) {
  LwInput in; in.latitude = lat; in.omega = W; in.rSite = R; in.mu = MU;
  double r[3], v[3]; tgtState(o, 0, r, v);
  toEnu(lat, r, in.rt); toEnu(lat, v, in.vt);
  return in;
}
static double crossingSweep(const LwInput &in, double from, int *dir) {   // the next n.up = 0 by brute force, 1 s steps
  double n[3] = { in.rt[1] * in.vt[2] - in.rt[2] * in.vt[1], in.rt[2] * in.vt[0] - in.rt[0] * in.vt[2], in.rt[0] * in.vt[1] - in.rt[1] * in.vt[0] };
  double up[3]; lwUp(in, from, up);
  double prev = n[0] * up[0] + n[1] * up[1] + n[2] * up[2];
  for (double t = from + 1; t < from + DAY + 2; t += 1) {
    lwUp(in, t, up);
    double f = n[0] * up[0] + n[1] * up[1] + n[2] * up[2];
    if ((prev < 0) != (f < 0)) { *dir = f > prev ? 1 : -1; return t - 1 + prev / (prev - f); }
    prev = f;
  }
  return -1;
}
static bool near(double a, double b, double tol) { return fabs(a - b) <= tol; }
static double ascentAz(double inc, double lat, bool south) {     // the ascent autopilot's law (ascent_autopilot.cpp)
  double s = cos(inc * KD2R) / cos(lat * KD2R);
  if (s > 1) s = 1;
  if (s < -1) s = -1;
  double az = asin(s) / KD2R;
  if (south) az = 180 - az;
  return fmod(az + 360, 360);
}

static void testMaths() {
  printf("launch window: the site\n");
  double lat, om;
  lwSite(30, 60, (float)(30 * KD2R), (float)(W * R * cos(30 * KD2R)), (float)R, &lat, &om);
  CHECK(near(lat / KD2R, 30, 1e-3) && near(om, W, 1e-9), "a pad at 30 N: latitude and spin from the pad orbit (%.4f, %.3e)", lat / KD2R, om);
  lwSite(30, 200, (float)(70 * KD2R), (float)(W * R * cos(30 * KD2R)), (float)R, &lat, &om);
  CHECK(near(lat / KD2R, -30, 1e-3), "argument of latitude 270: 30 S (%.3f)", lat / KD2R);

  printf("launch window: PLANE\n");
  const double lats[] = { 0, -0.1 * KD2R, 20 * KD2R };
  const double incs[] = { 6, 28.5, 51.6, 98 };
  int ok = 0, tried = 0, azOk = 0;
  for (double la : lats) for (double inc : incs) {
    Orb o = { inc * KD2R, 1.234, 0.3, 700000 };
    LwInput in = input(la, o);
    for (uint8_t side = LW_AN; side <= LW_DN; side++) {
      LwPlan p; tried++;
      if (!lwSolve(in, LW_PLANE, side, 0, 0, p)) continue;
      if (inc < fabs(la / KD2R)) { if (p.noPass) { ok++; azOk++; } continue; }   // NO PASS: tested below
      int dir = 0; double t = crossingSweep(in, 0, &dir), t2 = crossingSweep(in, t + 5, &dir);
      bool hit = near(p.tWindow, t, 2) || near(p.tWindow, t2, 2);
      double az = ascentAz(inc, la / KD2R, side == LW_DN);
      bool azGood = near(p.azimuth, az, 0.3) || (inc > 90 && near(fmod(p.azimuth - az + 540, 360) - 180, 0, 0.3));
      if (hit && p.dn == (side == LW_DN) && near(p.inc, inc, 0.01)) ok++;
      if (azGood) azOk++;
    }
  }
  CHECK(ok == tried, "the windows of %d cases against a 1 s sweep, AN and DN told apart, the inclination, NO PASS where it must be (%d)", tried, ok);
  CHECK(azOk == tried, "the azimuth as the ascent law gives it for that inclination (%d of %d)", azOk, tried);
  { Orb o = { 51.6 * KD2R, 1.234, 0.3, 700000 }; LwInput in = input(0, o);
    LwPlan a, n, d; lwSolve(in, LW_PLANE, LW_AUTO, 0, 0, a); lwSolve(in, LW_PLANE, LW_AN, 0, 0, n); lwSolve(in, LW_PLANE, LW_DN, 0, 0, d);
    CHECK(near(a.tWindow, fmin(n.tWindow, d.tWindow), 1e-6), "AUTO: the nearer (%.0f s; AN %.0f, DN %.0f)", a.tWindow, n.tWindow, d.tWindow);
    LwPlan l; lwSolve(in, LW_PLANE, LW_AN, n.tWindow + 1, 0, l);
    CHECK(near(l.tWindow, n.tWindow + DAY, 1), "a window inside the lead: the next day's");
  }
  { Orb o = { 10 * KD2R, 0.5, 0, 700000 }; LwInput in = input(30 * KD2R, o); LwPlan p;
    CHECK(lwSolve(in, LW_PLANE, LW_AUTO, 0, 0, p) && p.noPass && near(p.leftover, 20, 0.05), "30 N, a 10 deg target: NO PASS, 20 deg left over (%.2f)", p.leftover); }
  { Orb o = { 0, 0, 0.7, 700000 }; LwInput in = input(0, o); LwPlan p;
    CHECK(lwSolve(in, LW_PLANE, LW_AUTO, 0, 0, p) && p.anyTime && p.tWindow == 0 && near(p.azimuth, 90, 0.01), "equator, equatorial target: ANY TIME, due east"); }

  printf("launch window: the Kepler propagation\n");
  { Orb o = { 30 * KD2R, 0.8, 1.0, 900000, 0.1 }; LwInput in = input(0, o);
    // RK4 from the same state, 3 h
    double r[3] = { in.rt[0], in.rt[1], in.rt[2] }, v[3] = { in.vt[0], in.vt[1], in.vt[2] };
    const double h = 0.5; double t = 0, worst = 0;
    auto acc = [](const double *p, double *a) { double m = sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]); for (int k = 0; k < 3; k++) a[k] = -MU * p[k] / (m * m * m); };
    for (int step = 0; step < 21600; step++) {
      double k1r[3], k1v[3], k2r[3], k2v[3], k3r[3], k3v[3], k4r[3], k4v[3], tr[3], tv[3];
      for (int k = 0; k < 3; k++) k1r[k] = v[k];
      acc(r, k1v);
      for (int k = 0; k < 3; k++) { tr[k] = r[k] + h / 2 * k1r[k]; tv[k] = v[k] + h / 2 * k1v[k]; }
      for (int k = 0; k < 3; k++) k2r[k] = tv[k];
      acc(tr, k2v);
      for (int k = 0; k < 3; k++) { tr[k] = r[k] + h / 2 * k2r[k]; tv[k] = v[k] + h / 2 * k2v[k]; }
      for (int k = 0; k < 3; k++) k3r[k] = tv[k];
      acc(tr, k3v);
      for (int k = 0; k < 3; k++) { tr[k] = r[k] + h * k3r[k]; tv[k] = v[k] + h * k3v[k]; }
      for (int k = 0; k < 3; k++) k4r[k] = tv[k];
      acc(tr, k4v);
      for (int k = 0; k < 3; k++) { r[k] += h / 6 * (k1r[k] + 2 * k2r[k] + 2 * k3r[k] + k4r[k]); v[k] += h / 6 * (k1v[k] + 2 * k2v[k] + 2 * k3v[k] + k4v[k]); }
      t += h;
      if (step % 1800 == 1799) {
        // the RK4 position's angle ahead of the site, in the plane
        LwInput at = in; for (int k = 0; k < 3; k++) { at.rt[k] = r[k]; at.vt[k] = v[k]; }
        float kep = lwAngleAhead(in, t);
        double up[3]; lwUp(in, t, up);
        // the same measure from the integrated state at its own t = 0 needs the site at t: compare directly
        double hh[3] = { in.rt[1] * in.vt[2] - in.rt[2] * in.vt[1], in.rt[2] * in.vt[0] - in.rt[0] * in.vt[2], in.rt[0] * in.vt[1] - in.rt[1] * in.vt[0] };
        double hm = sqrt(hh[0] * hh[0] + hh[1] * hh[1] + hh[2] * hh[2]);
        for (int k = 0; k < 3; k++) hh[k] /= hm;
        double c[3] = { up[1] * r[2] - up[2] * r[1], up[2] * r[0] - up[0] * r[2], up[0] * r[1] - up[1] * r[0] };
        double sgn = c[0] * hh[0] + c[1] * hh[1] + c[2] * hh[2];
        // project up into the plane
        double un = up[0] * hh[0] + up[1] * hh[1] + up[2] * hh[2];
        double upp[3];
        for (int k = 0; k < 3; k++) upp[k] = up[k] - un * hh[k];
        double cc[3] = { upp[1] * r[2] - upp[2] * r[1], upp[2] * r[0] - upp[0] * r[2], upp[0] * r[1] - upp[1] * r[0] };
        double ang = atan2(sqrt(cc[0] * cc[0] + cc[1] * cc[1] + cc[2] * cc[2]) * (sgn >= 0 ? 1 : -1), upp[0] * r[0] + upp[1] * r[1] + upp[2] * r[2]) / KD2R;
        double d = fabs(fmod(kep - ang + 540, 360) - 180);
        if (d > worst) worst = d;
        (void)at;
      }
    }
    CHECK(worst < 0.05, "e = 0.1 over 3 h: Kepler against RK4 within 0.05 deg (%.4f)", worst);
  }

  printf("launch window: PHASE\n");
  { Orb o = { 28.5 * KD2R, 2.0, 0.4, 760000 }; LwInput in = input(-0.1 * KD2R, o);   // not in step with the day
    LwPlan p; bool ok2 = lwSolve(in, LW_PHASE, LW_AUTO, 0, 27, p);
    CHECK(ok2 && !p.noPhase && fabsf(p.phaseErr) <= 5 && near(lwAngleAhead(in, p.tWindow), 27 + p.phaseErr, 0.01),
          "the first window with the target 27 +-5 deg ahead (%.1f deg, %u looked at, %.1f h)", p.angleAt, p.searched, p.tWindow / 3600);
    // every earlier window (both sides) misses by more than 5
    int dir; double t = 0; bool earlierOk = true; int n = 0;
    while (true) { t = crossingSweep(in, t + 2, &dir); if (t < 0 || t >= p.tWindow - 3) break; n++;
      float e = fmodf(lwAngleAhead(in, t) - 27 + 540, 360) - 180; if (fabsf(e) <= 5) earlierOk = false; }
    CHECK(earlierOk && n + 1 == p.searched, "every earlier window missed by more than 5 deg (%d earlier)", n);
  }
  { double a = cbrt(MU * pow(DAY / 2 / (2 * KPI), 2));       // half a day: the angle repeats each day
    Orb o = { 40 * KD2R, 0.9, 0.0, a }; LwInput in = input(0, o);
    LwPlan p0; lwSolve(in, LW_PHASE, LW_AN, 0, 0, p0);
    float miss = fmodf(p0.angleAt + 90 + 540, 360) - 180;   // aim 90 deg off the AN's repeating angle
    LwPlan p; lwSolve(in, LW_PHASE, LW_AN, 0, p0.angleAt + 90, p);
    CHECK(p.valid && p.noPhase && p.searched == 60 && fabsf(fabsf(p.phaseErr) - 90) < 1, "a target in step with the day: NO PHASE after 60 windows, the best shown (%.1f; %.1f)", p.phaseErr, miss);
  }
}

/***************************************************************************************
   A turning pad on the equator, the target in a 45 deg orbit over the node 100 s ahead
****************************************************************************************/
static Orb g_o;
static double g_tau = 0;
static bool g_has = true;
static uint8_t g_sit = 4;           // PRELAUNCH
static double g_lat = 0;
static void pad() {
  double r[3], v[3]; tgtState(g_o, g_tau, r, v);
  const double c = cos(W * g_tau), s = sin(W * g_tau), rs = R + 70, cf = cos(g_lat), sf = sin(g_lat);
  double up[3] = { cf * c, cf * s, sf }, east[3] = { -s, c, 0 }, north[3] = { -sf * c, -sf * s, cf };
  double rv[3] = { rs * up[0], rs * up[1], rs * up[2] }, vv[3] = { W * rs * cf * east[0], W * rs * cf * east[1], 0 };
  double los[3], rel[3]; for (int k = 0; k < 3; k++) { los[k] = r[k] - rv[k]; rel[k] = vv[k] - v[k]; }
  auto local = [&](const double *x, double *o) { o[0] = x[0] * east[0] + x[1] * east[1] + x[2] * east[2];
    o[1] = x[0] * north[0] + x[1] * north[1] + x[2] * north[2]; o[2] = x[0] * up[0] + x[1] * up[1] + x[2] * up[2]; };
  double L[3], V[3]; local(los, L); local(rel, V);
  double d = sqrt(L[0] * L[0] + L[1] * L[1] + L[2] * L[2]), vm = sqrt(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]);
  const char k[] = "Kerbin"; inbound(SOI_MESSAGE, (const byte *)k, 6);
  orbitInfoMessage om = {}; om.inclination = (float)(g_lat / KD2R); om.argPeriapsis = 0; om.trueAnomaly = (float)(KPI / 2); inbound(ORBIT_MESSAGE, &om, sizeof om);
  altitudeMessage a = { 70, 0 }; inbound(ALTITUDE_MESSAGE, &a, sizeof a);
  velocityMessage w = { (float)(W * rs * cf), 0, 0 }; inbound(VELOCITY_MESSAGE, &w, sizeof w);
  vesselPointingMessage p = { 90, 90, 0, 90, 0, 0, 0 }; inbound(ROTATION_DATA_MESSAGE, &p, sizeof p);
  flightStatusMessage fs = {}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT | (g_has ? FLIGHT_HAS_TARGET : 0); fs.vesselSituation = g_sit; fs.vesselType = 2;
  inbound(FLIGHT_STATUS_MESSAGE, &fs, sizeof fs);
  if (g_has) {
    targetMessage t = { (float)d, (float)vm, (float)(atan2(L[0], L[1]) / KD2R), (float)(asin(L[2] / d) / KD2R),
                        (float)(atan2(V[0], V[1]) / KD2R), (float)(asin(V[2] / vm) / KD2R) };
    if (t.heading < 0) t.heading += 360;
    if (t.velocityHeading < 0) t.velocityHeading += 360;
    inbound(TARGETINFO_MESSAGE, &t, sizeof t);
  }
}
static void wait(double s) { for (double x = 0; x < s; x += 0.5) { g_tau += 0.5; pad(); runFor(500); } }
static bool stageSent() { for (auto &m : stubSimpit().sent) if (m.type == AGACTIVATE_MESSAGE && m.b.size() == 1 && m.b[0] == STAGE_ACTION) return true; return false; }

static void boot(Bench &b, double nodeIn) {
  powerOnBoot(b, 1, preset);
  enterFlight();
  g_tau = 0; g_has = true; g_sit = 4; g_lat = 0;
  g_o = Orb{ 45 * KD2R, W * nodeIn, 0.2, 700000, 0 };     // over the node (the site in the plane) at nodeIn s
  pad(); runFor(200); pad(); runFor(200);
}

static void testWait(Bench &b) {
  printf("launch window: WAIT and the launch\n");
  boot(b, 100);
  CHECK(!lwOn() && lwFlags() == 0, "power-up: WINDOW off");
  idlApply(0x3B, 3.0f); wait(1.5);
  const LwPlan &p = lwGetPlan();
  CHECK(lwOn() && p.valid && !p.dn && near(lwTimeToWindow(), 98.5, 1.5) && near(p.inc, 45, 0.05) && near(p.azimuth, 45, 0.3),
        "0x3B 3: the AN window in 98 s, 45 deg, azimuth 045 (%.1f s, %.2f, %.1f)", lwTimeToWindow(), p.inc, p.azimuth);
  idlApply(0x10, 1.0f); wait(1);
  AscentStatus s = apGetStatus();
  CHECK(s.armed && s.phase == AP_PHASE_WAIT && arbAttitudeOwner() != AP_OWNER_ASCENT && arbThrottleOwner() == AP_OWNER_ASCENT, "ARM: WAIT, the attitude not taken");
  uint8_t f[IDL_FRAME_MAX]; uint8_t n = idlBuildFrame(0xA5, f); float tl; memcpy(&tl, f + 4 + 8 * 4, 4);
  CHECK(n == 40 && f[2] == 12 && (f[1] & 0x09) == 0x09 && near(tl, 96.5, 2), "ascent frame: phase 12, WINDOW on, float 8 the time to launch (%.1f)", tl);
  wait(40);
  CHECK(near(lwTimeToLaunch(), 56, 2), "the countdown follows the turning pad (%.1f)", lwTimeToLaunch());
  wait(30);
  const float held = lwGetPlan().azimuth;
  CHECK(lwTimeToLaunch() < 30, "inside 30 s");
  wait(5);
  CHECK(lwGetPlan().azimuth == held, "the plan held");
  stubSimpit().sent.clear();
  apGetConfig().autoLaunch = true;
  wait(30);
  s = apGetStatus();
  CHECK(s.phase == AP_PHASE_VERTICAL && arbAttitudeOwner() == AP_OWNER_ASCENT && stageSent(), "T-0: VERTICAL, the attitude taken, staged (autoLaunch)");
  CHECK(near(apGetConfig().targetInclination, 45, 0.05) && !apGetConfig().launchSoutherly && near(apGetConfig().launchLatitude, 0, 0.05),
        "the plan's inclination, side and latitude into the ascent");
  apGetConfig().autoLaunch = false;
  wait(25);
  CHECK(lwFlags() & LWF_LATE, "still on the pad 25 s later: LATE");
  apDisarm();
  CHECK(!(lwFlags() & LWF_LATE), "DISARM clears it");
}

static void testEnds(Bench &b) {
  printf("launch window: ends, warp, NO PASS\n");
  boot(b, 400);
  idlApply(0x3B, 3.0f); wait(1.5);
  bpSetAutoWarp(true); stubSimpit().sent.clear();
  idlApply(0x10, 1.0f); wait(1);
  bool warped = false;
  for (auto &m : stubSimpit().sent) if (m.type == TIMEWARP_TO_MESSAGE && m.b.size() == 5) { float d; memcpy(&d, &m.b[1], 4); warped = near(d, 367, 3); }
  CHECK(apGetStatus().phase == AP_PHASE_WAIT && warped, "WARP on: warped to T-30 s");
  bpSetAutoWarp(false);
  g_has = false; wait(1);
  CHECK(!apIsArmed(), "the target lost: WAIT ends");
  g_has = true; wait(1.5);
  idlApply(0x10, 1.0f); wait(1);
  g_sit = 8; wait(1);
  CHECK(!apIsArmed(), "off the ground in WAIT: ends");
  g_sit = 4; wait(1);
  idlApply(0x10, 1.0f); wait(1);
  idlApply(0x11, 0.0f); wait(1);
  CHECK(!apIsArmed() && lwOn(), "DISARM: ends, WINDOW stays on");
  // NO PASS needs the confirmation: 30 N, a 10 deg target
  idlApply(0x3B, 0.0f);
  boot(b, 400); g_lat = 30 * KD2R; g_o = Orb{ 10 * KD2R, 0.5, 0.2, 700000, 0 }; wait(1);
  idlApply(0x3B, 3.0f); wait(1.5);
  CHECK(lwGetPlan().noPass && near(lwGetPlan().leftover, 20, 0.1) && ([]{ uint8_t f[IDL_FRAME_MAX]; idlBuildFrame(0xA5, f); return (f[1] & 0x20) != 0; })(), "30 N, 10 deg: NO PASS, 20 deg left over, ascent flag bit 5 (%.2f)", lwGetPlan().leftover);
  idlApply(0x10, 1.0f); wait(1);
  CHECK(!apIsArmed(), "ARM 1: refused");
  idlApply(0x10, 2.0f); wait(1);
  CHECK(apIsArmed() && apGetStatus().phase == AP_PHASE_WAIT, "ARM 2 (confirmed): WAIT");
  apDisarm();
  idlApply(0x3B, 0.0f);
  CHECK(!lwOn() && !lwSetLead(400) && lwSetLead(-30) && lwSetPhase(20) && !lwSetPhase(200) && lwSetMode(1) && !lwSetMode(2),
        "0x3B 0: off; LEAD -300..300, PHASE -180..180, MODE 0|1");
  lwSetLead(0); lwSetMode(0); lwSetPhase(15);
  uint8_t f[64]; CHECK(lwBuildFrame(f) == 46 && f[0] == 0xA1 && f[1] == 11, "the 0xA1 frame: 46 bytes, page 11");
}

void runStage14() {
  Bench b;
  testMaths();
  testWait(b);
  testEnds(b);
}
