// Stage 10 selftest: the burn executor's rendezvous modes (master 0.18.0) and the target's
// relative velocity, whose direction Simpit sends as the VESSEL's relative to the target
// (KSP ship_tgtVelocity). Each test flies a small simulation: the two craft as points
// in the vessel's local frame (north, east, up), Simpit's messages built from them, the
// master's outputs (translation, throttle, SAS) read back and applied.
#include "harness.h"
#include "autopilots.h"
#include "control_links.h"
#include "burn_autopilot.h"
#include "hold_autopilot.h"
#include <math.h>

static const uint32_t SG1_AP = 1u << 21, SG1_ENGINE = 1u << 22;
static void preset(Bench &b) { b.m(MOD_FUNCTION).state = SG1_AP | SG1_ENGINE; }

static const float D2R = 0.0174532925199f, R2D = 57.2957795131f;
static const SimpitSent *lastSent(byte type);
struct V3 { float n, e, u; };
static V3 add(V3 a, V3 b) { return { a.n + b.n, a.e + b.e, a.u + b.u }; }
static V3 mul(V3 a, float k) { return { a.n * k, a.e * k, a.u * k }; }
static float dot(V3 a, V3 b) { return a.n * b.n + a.e * b.e + a.u * b.u; }
static float len(V3 a) { return sqrtf(dot(a, a)); }
// (n, e, u) is left-handed (e × n = u): the right-handed product is the formula negated.
static V3 cross(V3 a, V3 b) { return { -(a.e * b.u - a.u * b.e), -(a.u * b.n - a.n * b.u), -(a.n * b.e - a.e * b.n) }; }
static V3 dirOf(float hdg, float pitch) { float p = pitch * D2R, h = hdg * D2R; return { cosf(p) * cosf(h), cosf(p) * sinf(h), sinf(p) }; }
static void hpOf(V3 v, float &hdg, float &pitch) {
  float l = len(v); if (l < 1e-6f) { hdg = 0; pitch = 0; return; }
  pitch = asinf(v.u / l) * R2D; hdg = atan2f(v.e, v.n) * R2D; if (hdg < 0) hdg += 360.0f;
}

static void flightStatus(bool target) {
  flightStatusMessage fs = {};
  fs.flightStatusFlags = FLIGHT_IN_FLIGHT | (target ? FLIGHT_HAS_TARGET : 0);
  fs.vesselSituation = 32;                         // ORBITING
  fs.vesselType = 2;
  inbound(FLIGHT_STATUS_MESSAGE, &fs, sizeof fs);
}

// Simpit's TARGETINFO from the target's offset p (target − vessel) and the vessel's
// velocity relative to the target vRel, as KSP sends it.
static void targetInfo(V3 p, V3 vRel) {
  targetMessage m = {};
  m.distance = len(p); hpOf(p, m.heading, m.pitch);
  m.velocity = len(vRel); hpOf(vRel, m.velocityHeading, m.velocityPitch);
  inbound(TARGETINFO_MESSAGE, &m, sizeof m);
}
static void pointing(float hdg, float pitch, float roll = 0.0f, float pvH = 90.0f, float pvP = 0.0f) {
  vesselPointingMessage vp = { hdg, pitch, roll, pvH, pvP, pvH, pvP };
  inbound(ROTATION_DATA_MESSAGE, &vp, sizeof vp);
}

static const SimpitSent *lastSent(byte type) {
  auto &v = stubSimpit().sent;
  for (auto it = v.rbegin(); it != v.rend(); ++it) if (it->type == type) return &*it;
  return nullptr;
}
static float trnAxis(int i) {                      // the last translation command, -1..1 (X right, Y up, Z forward)
  const SimpitSent *s = lastSent(TRANSLATION_MESSAGE);
  if (!s || s->b.size() < 7) return 0.0f;
  int16_t v = (int16_t)(s->b[2 * i] | s->b[2 * i + 1] << 8);
  return v / 32767.0f;
}

// APPR: the vessel 400 m from the target, drifting sideways at 0.6 m/s and closing at 6
// m/s and sinking at 0.4, nose on the target. With the rate set to -2 m/s (closing at 2) it must settle
// closing near 2 m/s with the drift nulled, and hold at HOLD AT; before 0.18.0 it
// settled opening.
static void testApproach(Bench &b) {
  printf("rendezvous: APPR closes on the target (the relative-velocity sign)\n");
  V3 p = { 400.0f, 0.0f, 0.0f };                   // target due north, level
  V3 vRel = { 6.0f, 0.6f, -0.4f };                 // the vessel's velocity relative to the target: closing, drifting east and down
  flightStatus(true);
  targetInfo(p, vRel);
  pointing(0.0f, 0.0f);
  runFor(50);
  CHECK(bpSetApprRate(-2.0f) && bpSetApprDist(50.0f), "APPR rate and HOLD AT set");
  CHECK(bpEngageApproach(true) && bpGetStatus().apprEngaged, "APPR engaged");
  const float acc = 0.4f;                          // RCS: m/s² per unit command
  float minRate = 1e9f, maxRate = -1e9f, rateAt200 = 0.0f;
  for (int i = 0; i < 4000 && len(p) > 52.0f; i++) {   // 0.05 s steps, up to 200 s
    float h, pt; hpOf(p, h, pt);
    flightStatus(true); targetInfo(p, vRel); pointing(h, pt);
    runFor(50);
    V3 fwd = dirOf(h, pt), r0 = dirOf(h + 90.0f, 0.0f), up = cross(r0, fwd);
    V3 a = add(add(mul(r0, trnAxis(0) * acc), mul(up, trnAxis(1) * acc)), mul(fwd, trnAxis(2) * acc));
    vRel = add(vRel, mul(a, 0.05f));
    p = add(p, mul(vRel, -0.05f));                 // the target's offset shrinks as the vessel closes
    float closing = dot(vRel, mul(p, 1.0f / len(p)));
    if (len(p) < 300.0f && len(p) > 100.0f) { minRate = fminf(minRate, closing); maxRate = fmaxf(maxRate, closing); }
    if (len(p) < 210.0f && rateAt200 == 0.0f) rateAt200 = closing;
  }
  float side = len(add(vRel, mul(p, -dot(vRel, p) / dot(p, p))));
  CHECK(len(p) < 60.0f, "reached HOLD AT (range %.0f m)", len(p));
  CHECK(rateAt200 > 1.5f && rateAt200 < 2.5f, "closing at about 2 m/s at 200 m (%.2f)", rateAt200);
  CHECK(minRate > 0.3f, "never opening on the way in (least closing %.2f m/s)", minRate);
  CHECK(side < 0.15f, "the sideways drift nulled (%.2f m/s)", side);
  runFor(3000);
  bpEngageApproach(false);
  runFor(50);
}

/***************************************************************************************
   A two-body simulator for the burn modes: the vessel and the target about a Kerbin-like
   body (inertial, non-rotating, z the spin axis), Simpit's messages made from it each
   step, and the master's burn flown back: the throttle from the executor, the attitude
   from the SAS mode it set (held exactly) or, with SAS off, from its rotation commands.
****************************************************************************************/
namespace orb {
typedef double D;
struct V { D x, y, z; };
static V operator+(V a, V b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static V operator-(V a, V b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static V operator*(V a, D k) { return { a.x * k, a.y * k, a.z * k }; }
static D dt(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V cr(V a, V b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
static D ln(V a) { return sqrt(dt(a, a)); }
static V un(V a) { D l = ln(a); return l > 0 ? a * (1.0 / l) : a; }
static const D RB = 600000.0, GB = 9.81, MU = GB * RB * RB, PI_ = 3.14159265358979;

struct Body { V r, v; };
static V accel(V r) { D l = ln(r); return r * (-MU / (l * l * l)); }
static void step(Body &b, V thrust, D h) {          // velocity Verlet
  V a0 = accel(b.r) + thrust;
  b.r = b.r + b.v * h + a0 * (0.5 * h * h);
  V a1 = accel(b.r) + thrust;
  b.v = b.v + (a0 + a1) * (0.5 * h);
}
// A circular or elliptic orbit: altitude of Pe and Ap, inclination, LAN, the vessel's angle from the AN.
static Body orbit(D peAlt, D apAlt, D incDeg, D lanDeg, D argPeDeg, D nuDeg) {
  D rp = RB + peAlt, ra = RB + apAlt, a = (rp + ra) / 2, e = (ra - rp) / (ra + rp), p = a * (1 - e * e);
  D nu = nuDeg * PI_ / 180, w = argPeDeg * PI_ / 180, i = incDeg * PI_ / 180, O = lanDeg * PI_ / 180;
  D r = p / (1 + e * cos(nu));
  V P = { cos(nu) * r, sin(nu) * r, 0 }, Q = { -sin(nu) * sqrt(MU / p), (e + cos(nu)) * sqrt(MU / p), 0 };
  auto rot = [&](V q) {   // Rz(O) Rx(i) Rz(w)
    V a1 = { q.x * cos(w) - q.y * sin(w), q.x * sin(w) + q.y * cos(w), q.z };
    V a2 = { a1.x, a1.y * cos(i) - a1.z * sin(i), a1.y * sin(i) + a1.z * cos(i) };
    return V{ a2.x * cos(O) - a2.y * sin(O), a2.x * sin(O) + a2.y * cos(O), a2.z };
  };
  return { rot(P), rot(Q) };
}
struct Elems { D e, a, inc, lan, argPe, nu, period, ap, pe, tAp, tPe; };
static Elems elems(const Body &b) {
  Elems o; V h = cr(b.r, b.v), z = { 0, 0, 1 }, n = cr(z, h);
  D r = ln(b.r), v2 = dt(b.v, b.v);
  V ev = cr(b.v, h) * (1 / MU) - un(b.r);
  o.e = ln(ev); o.a = 1 / (2 / r - v2 / MU);
  o.inc = acos(h.z / ln(h)) * 180 / PI_;
  if (ln(n) < 1e-9) n = { 1, 0, 0 };
  o.lan = atan2(n.y, n.x) * 180 / PI_; if (o.lan < 0) o.lan += 360;
  V ee = o.e > 1e-9 ? ev : n;
  D w = acos(fmax(-1.0, fmin(1.0, dt(un(n), un(ee))))); if (ee.z < 0 || (ln(cr(z, h)) < 1e-9 && cr(n, ee).z < 0)) w = 2 * PI_ - w;
  o.argPe = w * 180 / PI_;
  D nu = acos(fmax(-1.0, fmin(1.0, dt(un(ee), un(b.r))))); if (dt(b.r, b.v) < 0) nu = 2 * PI_ - nu;
  o.nu = nu * 180 / PI_;
  if (o.e < 1) {
    o.period = 2 * PI_ * sqrt(o.a * o.a * o.a / MU);
    o.ap = o.a * (1 + o.e) - RB; o.pe = o.a * (1 - o.e) - RB;
    D E = 2 * atan(sqrt((1 - o.e) / (1 + o.e)) * tan(nu / 2)), M = E - o.e * sin(E), nn = 2 * PI_ / o.period;
    if (M < 0) M += 2 * PI_;
    o.tPe = (2 * PI_ - M) / nn; o.tAp = (M <= PI_ ? PI_ - M : 3 * PI_ - M) / nn;
  } else { o.period = 0; o.ap = -1; o.pe = o.a * (1 - o.e) - RB; o.tAp = 0; o.tPe = 100; }
  return o;
}
// The navball frame at r: north, east, up.
static void frame(V r, V &N, V &E, V &U) {
  U = un(r); E = cr(V{ 0, 0, 1 }, U);
  if (ln(E) < 1e-9) E = { 0, 1, 0 };
  E = un(E); N = cr(U, E);
}
static void hp(V r, V w, float &hdg, float &pitch) {
  V N, E, U; frame(r, N, E, U);
  D l = ln(w); if (l <= 0) { hdg = 0; pitch = 0; return; }
  pitch = (float)(asin(dt(w, U) / l) * 180 / PI_);
  D hh = atan2(dt(w, E), dt(w, N)) * 180 / PI_; if (hh < 0) hh += 360;
  hdg = (float)hh;
}
static V dir(V r, float hdg, float pitch) {
  V N, E, U; frame(r, N, E, U);
  D h = hdg * PI_ / 180, p = pitch * PI_ / 180;
  return N * (cos(p) * cos(h)) + E * (cos(p) * sin(h)) + U * sin(p);
}
}  // namespace orb
using orb::Body;

struct OrbSim {
  Body ves, tgt;
  bool hasTarget = true, rcs = false;
  float hdg = 90, pitch = 0;                 // the vessel's nose
  double aMax = 5.0, rcsAcc = 0.2;           // m/s² at full throttle; RCS per unit command
  double t = 0;
  uint8_t sasMode = AP_STABILITYASSIST; bool sasOn = true;
  float trn[3] = { 0, 0, 0 }, rotP = 0, rotY = 0;   // what KSP holds: the last command of each
  bool felt = false; double engOut = 1.0, lastA = 0; int stages = 0;   // the g-force and vacuum messages; the engine's share; STAGE seen (0.20.0)

  void send() {
    using namespace orb;
    Elems e = elems(ves);
    orbitInfoMessage oi = { (float)e.e, (float)e.a, (float)e.inc, (float)e.lan, (float)e.argPe, (float)e.nu, 0.0f, (float)e.period };
    inbound(ORBIT_MESSAGE, &oi, sizeof oi);
    apsidesMessage ap = { (float)e.pe, (float)e.ap }; inbound(APSIDES_MESSAGE, &ap, sizeof ap);
    apsidesTimeMessage at = { (int32_t)lround(e.tPe), (int32_t)lround(e.tAp) }; inbound(APSIDESTIME_MESSAGE, &at, sizeof at);
    float vh, vp; hp(ves.r, ves.v, vh, vp);
    velocityMessage vm = { (float)ln(ves.v), (float)ln(ves.v), (float)dt(ves.v, un(ves.r)) }; inbound(VELOCITY_MESSAGE, &vm, sizeof vm);
    vesselPointingMessage pm = { hdg, pitch, 0.0f, vh, vp, vh, vp }; inbound(ROTATION_DATA_MESSAGE, &pm, sizeof pm);
    deltaVMessage dv = { 2000.0f, 2000.0f }; inbound(DELTAV_MESSAGE, &dv, sizeof dv);
    burnTimeMessage bt = { (float)(2000.0 / aMax), (float)(2000.0 / aMax) }; inbound(BURNTIME_MESSAGE, &bt, sizeof bt);
    byte act = rcs ? RCS_ACTION : 0; inbound(ACTIONSTATUS_MESSAGE, &act, 1);
    if (felt) {
      airspeedMessage as = { 0.0f, 0.0f, (float)(lastA / 9.81) }; inbound(AIRSPEED_MESSAGE, &as, sizeof as);
      atmoConditionsMessage at = {}; at.atmoCharacteristics = HAS_ATMOSPHERE; inbound(ATMO_CONDITIONS_MESSAGE, &at, sizeof at);
    }
    flightStatus(hasTarget);
    if (hasTarget) {
      V d = tgt.r - ves.r, rv = ves.v - tgt.v;          // Simpit: the vessel's velocity relative to the target
      targetMessage m = {};
      m.distance = (float)ln(d); m.velocity = (float)ln(rv);
      hp(ves.r, d, m.heading, m.pitch); hp(ves.r, rv, m.velocityHeading, m.velocityPitch);
      inbound(TARGETINFO_MESSAGE, &m, sizeof m);
    }
  }
  // The attitude the SAS mode holds, exactly.
  void sas() {
    using namespace orb;
    V h = un(cr(ves.r, ves.v)), w;
    switch (sasMode) {
      case AP_PROGRADE: w = ves.v; break;  case AP_RETROGRADE: w = ves.v * -1.0; break;
      case AP_NORMAL: w = h; break;        case AP_ANTINORMAL: w = h * -1.0; break;
      default: return;
    }
    hp(ves.r, w, hdg, pitch);
  }
  // Everything the master sent since the last step, in order; then forgotten.
  void readCommands(double h) {
    auto i16 = [](const SimpitSent &x, int o) { return (int16_t)(x.b[o] | x.b[o + 1] << 8) / 32767.0f; };
    for (auto &x : stubSimpit().sent) {
      if (x.type == SAS_MODE_MESSAGE && !x.b.empty()) sasMode = x.b[0];
      if (x.type == AGACTIVATE_MESSAGE && !x.b.empty() && (x.b[0] & SAS_ACTION)) sasOn = true;
      if (x.type == AGACTIVATE_MESSAGE && !x.b.empty() && (x.b[0] & STAGE_ACTION)) stages++;
      if (x.type == AGDEACTIVATE_MESSAGE && !x.b.empty() && (x.b[0] & SAS_ACTION)) sasOn = false;
      if (x.type == TRANSLATION_MESSAGE && x.b.size() >= 6) for (int k = 0; k < 3; k++) trn[k] = i16(x, 2 * k);
      if (x.type == ROTATION_MESSAGE && x.b.size() >= 6) { rotP = i16(x, 0); rotY = i16(x, 4); }   // pitch, roll, yaw
    }
    stubSimpit().sent.clear();
    if (sasOn) sas();
    else {                                   // 60 deg/s at full deflection
      pitch += 60.0f * rotP * (float)h; if (pitch > 89.0f) pitch = 89.0f; if (pitch < -89.0f) pitch = -89.0f;
      hdg += 60.0f * rotY * (float)h / cosf(pitch * D2R); hdg = fmodf(hdg + 360.0f, 360.0f);
    }
  }
  // One step of h seconds (the master's loop each 50 ms, or once a step while coasting).
  void fly(double h, uint32_t loopStep = 5) {
    using namespace orb;
    send();
    runFor((uint32_t)(h * 1000.0), loopStep);
    readCommands(h);
    V nose = dir(ves.r, hdg, pitch);
    lastA = bpGetStatus().cmdThrottle * aMax * engOut;
    V thrust = nose * lastA;
    {                                        // RCS: X right, Y up, Z forward
      V right = dir(ves.r, hdg + 90.0f, 0.0f), up = un(cr(right, nose));
      thrust = thrust + (right * trn[0] + up * trn[1] + nose * trn[2]) * rcsAcc;
    }
    step(ves, thrust, h); step(tgt, V{ 0, 0, 0 }, h);
    t += h;
  }
  // Until the executor leaves the phases that fly, or a limit.
  bool flyUntil(bool (*done)(), double limit, double h = 0.05) {
    for (double t0 = t; t - t0 < limit; ) { fly(h); if (done()) return true; }
    return false;
  }
};

static bool burnOver() { BurnStatus s = bpGetStatus(); return s.phase == BP_PHASE_DONE || s.phase == BP_PHASE_ABORT || s.phase == BP_PHASE_IDLE; }
static double relIncDeg(const OrbSim &s) {
  using namespace orb;
  return acos(fmax(-1.0, fmin(1.0, dt(un(cr(s.ves.r, s.ves.v)), un(cr(s.tgt.r, s.tgt.v)))))) * 180 / PI_;
}

static void testCirc(Bench &b) {
  using namespace orb;
  printf("rendezvous: CIRC at Ap, the rule, the refusals, the 60-byte frame (0.18.0)\n");
  OrbSim s;
  s.hasTarget = false;
  // Pe 80 km, Ap 150 km; the vessel 150 s before Ap.
  D a = RB + 115000.0, e = 35000.0 / (RB + 115000.0), P = 2 * PI_ * sqrt(a * a * a / MU), n = 2 * PI_ / P;
  D M = PI_ - 150.0 * n, E = M; for (int i = 0; i < 30; i++) E -= (E - e * sin(E) - M) / (1 - e * cos(E));
  D nu = 2 * atan(sqrt((1 + e) / (1 - e)) * tan(E / 2)) * 180 / PI_;
  s.ves = orbit(80000, 150000, 0, 0, 0, nu);
  s.tgt = s.ves;
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(bpArmCirc(2) == false && bpGetStatus().reason == HP_REASON_NONE + 0 ? true : bpGetStatus().reason != 0, "CIRC at Pe refused or planned");
  // Pe 80 km is above Kerbin's 70 km: Pe is allowed; the rule picks the next apsis, Ap.
  CHECK(bpArmCirc(1) && bpGetStatus().mode == BP_MODE_CIRC && bpGetStatus().sub == 1, "CIRC at Ap armed: mode 5, byte 6 = 1");
  BurnStatus st = bpGetStatus();
  D vAp = sqrt(MU * (2 / (RB + 150000.0) - 1 / a)), dvExp = sqrt(MU / (RB + 150000.0)) - vAp;
  CHECK(fabs(st.dvTotal - dvExp) < 0.5, "planned delta-V %.1f m/s, vis-viva %.1f", st.dvTotal, dvExp);
  CHECK(st.tIgnition > 140.0f - st.burnDuration && st.tIgnition < 152.0f, "ignition half the burn before Ap (%.1f s, burn %.1f s)", st.tIgnition, st.burnDuration);
  b.rig.id2.screen = 16; s.fly(0.5);
  const auto *f = b.rig.id2.lastFrame(0xA8);
  CHECK(f && f->size() == 52 && (*f)[2] == 5 && (*f)[6] == 1, "Information Display 2 gets 52 bytes of the frame, mode 5, Ap");
  CHECK(bpExecute() && bpGetStatus().phase == BP_PHASE_ALIGN, "EXEC: aligning (SAS prograde)");
  bool replan = false, burned = false; float eMin = 1;
  for (double t0 = s.t; s.t - t0 < 400 && !burnOver(); ) {
    s.fly(0.05);
    if (bpGetStatus().reason == HP_REASON_REPLAN) replan = true;
    if (bpGetStatus().phase == BP_PHASE_BURN) burned = true;
  }
  orb::Elems el = elems(s.ves); (void)eMin;
  CHECK(!replan, "no RE-PLANNED while waiting 2 minutes for ignition (the 0.18.0 fix)");
  CHECK(burned && bpGetStatus().phase == BP_PHASE_DONE, "burned, then DONE");
  CHECK(el.e < 0.002 && fabs(el.a - (RB + 150000.0)) < 3000.0, "circular at the Ap altitude: e %.4f, a %.0f km", el.e, el.a / 1000.0);
  CHECK(s.sasMode == AP_STABILITYASSIST, "SAS back to stability assist");
  b.rig.id2.screen = 0;

  // The refusals
  s.ves = orbit(40000, 150000, 0, 0, 0, 120);                   // Pe in the atmosphere
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(!bpArmCirc(2) && bpGetStatus().reason == HP_REASON_PE_ATMO, "Pe 40 km: CIRC at Pe refused, Pe IN ATMOSPHERE");
  CHECK(bpArmCirc(1) && bpGetStatus().sub == 1, "... at Ap armed");
  bpArmCirc(0);
  CHECK(bpGetStatus().mode == BP_MODE_NONE, "payload 0 disarms");
  s.ves.r = { RB + 300000.0, 0, 0 }; s.ves.v = { -200.0, sqrt(2.4 * MU / (RB + 300000.0)), 0 };   // hyperbolic, inbound
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(!bpArmCirc(1) && bpGetStatus().reason == HP_REASON_NO_AP, "hyperbolic: CIRC at Ap refused, NO Ap");
}

static void testMatch(Bench &b) {
  using namespace orb;
  (void)b;
  printf("rendezvous: MATCH PLANE against the target's plane\n");
  OrbSim s;
  // Vessel 100 km equatorial; target 130 km at 2.5 deg, its AN on the equator 40 deg ahead of
  // the vessel. There the target climbs through the vessel's plane, so the VESSEL crosses
  // the target's plane downward: it is the vessel's relative DN.
  s.ves = orbit(100000, 100000, 0, 0, 0, 0);
  s.tgt = orbit(130000, 130000, 2.5, 40, 0, 200);
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(bpArmMatch(2), "MATCH at the DN armed");
  BurnStatus st = bpGetStatus();
  D v = ln(s.ves.v), dvExp = 2 * v * sin(2.5 * PI_ / 360.0);
  CHECK(st.mode == BP_MODE_MATCH && st.sub == 2 && fabs(st.targetInc - 2.5f) < 0.05f, "mode 6, DN, float [2] the relative inclination %.2f", st.targetInc);
  CHECK(fabs(st.dvTotal - dvExp) < 0.5, "delta-V %.1f, 2 v sin(di/2) %.1f", st.dvTotal, dvExp);
  D tNode = 40.0 / 360.0 * 2 * PI_ * sqrt(pow(RB + 100000.0, 3) / MU);
  CHECK(fabs(st.tIgnition + st.burnDuration * 0.5f - tNode) < 3.0, "the node %.0f s ahead (%.0f expected)", st.tIgnition + st.burnDuration * 0.5f, tNode);
  CHECK(bpArmMatch(1) && bpGetStatus().sub == 1 && bpGetStatus().tIgnition > st.tIgnition + 900.0f, "MATCH at the AN: half an orbit later");
  CHECK(bpArmMatch(2) && bpExecute(), "back to the DN, EXEC");
  s.flyUntil(burnOver, 600);
  CHECK(bpGetStatus().phase == BP_PHASE_DONE, "flown to DONE (phase %u reason %u)", bpGetStatus().phase, bpGetStatus().reason);
  CHECK(relIncDeg(s) < 0.06, "relative inclination now %.3f deg", relIncDeg(s));
  CHECK(s.sasMode == AP_STABILITYASSIST, "stability assist after");
  CHECK(bpGetStatus().reason != HP_REASON_REPLAN, "no RE-PLANNED on the way");

  printf("rendezvous: MATCH refusals, a lost target\n");
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(!bpArmMatch(1) && bpGetStatus().reason == HP_REASON_ALIGNED, "aligned: refused, ALIGNED");
  s.tgt.v = s.tgt.v * 1.5;                                      // escaping: not bound to this body
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(!bpArmMatch(1) && bpGetStatus().reason == HP_REASON_TGT_SOI, "a target not bound to this body: TGT SOI");
  s.tgt = orbit(130000, 130000, 4.0, 100, 0, 200);
  s.hasTarget = false; for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(!bpArmMatch(1) && bpGetStatus().reason == HP_REASON_NO_TARGET, "no target: NO TARGET");
  s.hasTarget = true; for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(bpArmMatch(1) && bpExecute(), "armed and aligning");
  s.hasTarget = false;
  for (int i = 0; i < 60; i++) s.fly(0.05);
  CHECK(bpGetStatus().phase == BP_PHASE_ABORT && bpGetStatus().reason == HP_REASON_NO_TARGET, "target lost while aligning: abort, NO TARGET");
  for (int i = 0; i < 120; i++) s.fly(0.05);
}

static void testKill(Bench &b) {
  using namespace orb;
  (void)b;
  printf("rendezvous: KILL REL at the closest approach, the RCS finish\n");
  OrbSim s;
  s.tgt = orbit(100000, 100000, 0, 0, 0, 0);
  // The vessel 2 km behind along the track, 15 m/s faster, 1 m/s off sideways and 80 m below.
  V along = un(s.tgt.v), up = un(s.tgt.r), side = un(cr(along, up));
  s.ves.r = s.tgt.r - along * 2000.0 - up * 80.0; s.ves.v = s.tgt.v + along * 15.0 + side * 1.0;
  s.rcs = true; s.hdg = 0; s.pitch = 0;
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(bpArmKill(1) && bpGetStatus().mode == BP_MODE_KILL, "armed: mode 7");
  BurnStatus st = bpGetStatus();
  CHECK(st.caTime > 110.0f && st.caTime < 150.0f && st.caDist < 300.0f, "closest approach %.0f m in %.0f s", st.caDist, st.caTime);
  CHECK(st.tIgnition < st.caTime && st.tIgnition > st.caTime - 20.0f, "ignition before it, HOLD AT and half the burn (%.1f s)", st.tIgnition);
  CHECK(bpExecute(), "EXEC: the master's own attitude loop, SAS off");
  s.fly(0.5);
  CHECK(!s.sasOn, "SAS off for KILL REL");
  bool rcsSeen = false; double minD = 1e9;
  for (double t0 = s.t; s.t - t0 < 300 && !burnOver(); ) {
    s.fly(0.05);
    minD = fmin(minD, ln(s.tgt.r - s.ves.r));
    if (bpGetStatus().sub & 0x08) rcsSeen = true;
  }
  double rel = ln(s.ves.v - s.tgt.v), d = ln(s.tgt.r - s.ves.r);
  CHECK(bpGetStatus().phase == BP_PHASE_DONE, "DONE (reason %u)", bpGetStatus().reason);
  CHECK(rcsSeen, "the engine cut at 1 m/s, then the RCS finish");
  CHECK(rel < 0.15, "relative speed %.2f m/s", rel);
  CHECK(d > 25.0 && minD > 25.0 && d < 400.0, "stopped short of the target, off HOLD AT: %.0f m (least %.0f)", d, minD);
  CHECK(s.sasOn && s.sasMode == AP_STABILITYASSIST, "SAS back on, stability assist");

  printf("rendezvous: KILL REL far, opening, too close\n");
  s.ves.r = s.tgt.r - along * 9000.0; s.ves.v = s.tgt.v + along * 20.0;   // 450 s away: over 1/8 of the orbit
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(!bpArmKill(1) && bpGetStatus().reason == HP_REASON_FAR, "FAR: payload 1 refused");
  CHECK(bpArmKill(2) && (bpGetStatus().sub & 0x02), "payload 2 (confirmed) arms it, FAR flagged");
  bpArmKill(0);
  s.ves.r = s.tgt.r - along * 900.0; s.ves.v = s.tgt.v - along * 5.0;      // opening
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(bpArmKill(1) && (bpGetStatus().sub & 0x04) && bpGetStatus().tIgnition <= 0.0f, "opening: KILL NOW");
  bpArmKill(0);
  s.ves.r = s.tgt.r - along * 60.0; s.ves.v = s.tgt.v + along * 8.0;       // HOLD AT 50 m: the burn starts inside 25 m
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(bpArmKill(1) && bpExecute(), "armed and executed close in");
  for (int i = 0; i < 200 && !burnOver(); i++) s.fly(0.05);
  CHECK(bpGetStatus().phase == BP_PHASE_ABORT && bpGetStatus().reason == HP_REASON_TOO_CLOSE, "inside HOLD AT / 2: abort, TOO CLOSE");
  for (int i = 0; i < 120; i++) s.fly(0.05);
}

static void testTransfer(Bench &b) {
  using namespace orb;
  (void)b;
  printf("rendezvous: TRANSFER, then KILL REL armed\n");
  OrbSim s;
  D r1 = RB + 100000.0, r2 = RB + 150000.0, ax = (r1 + r2) / 2, T = PI_ * sqrt(ax * ax * ax / MU);
  D nT = sqrt(MU / (r2 * r2 * r2)), nV = sqrt(MU / (r1 * r1 * r1));
  D theta = PI_ - nT * T;                                   // the target ahead at the burn
  D lead = 200.0, phi = theta + (nV - nT) * lead;           // the burn 200 s from now
  s.ves = orbit(100000, 100000, 0, 0, 0, 0);
  s.tgt = orbit(150000, 150000, 0, 0, 0, phi * 180 / PI_);
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(bpArmTransfer(1) && bpGetStatus().mode == BP_MODE_TRANSFER, "armed: mode 8");
  BurnStatus st = bpGetStatus();
  D dvExp = sqrt(MU * (2 / r1 - 1 / ax)) - sqrt(MU / r1);
  CHECK(fabs(st.tIgnition + st.burnDuration * 0.5f - lead) < 3.0, "burn %.1f s ahead, the Hohmann phase gives %.0f", st.tIgnition + st.burnDuration * 0.5f, lead);
  CHECK(fabs(st.dvTotal - dvExp) < 0.5 && !(st.sub & 0x01), "raising, %.1f m/s (Hohmann %.1f)", st.dvTotal, dvExp);
  CHECK(st.caDist < 500.0f && fabs(st.caTime - (lead + T)) < 0.3 * T, "planned closest approach %.0f m at %.0f s", st.caDist, st.caTime);
  CHECK(bpExecute(), "EXEC");
  s.flyUntil(burnOver, 400);
  CHECK(bpGetStatus().mode == BP_MODE_KILL || bpGetStatus().phase == BP_PHASE_DONE, "the burn flown");
  st = bpGetStatus();
  CHECK(st.mode == BP_MODE_KILL && st.phase == BP_PHASE_PLANNED && (st.flags2 & 0x01), "DONE, and KILL REL armed by the transfer");
  CHECK(st.caDist < 2000.0f && st.caTime > 0.5 * T, "as flown: closest approach %.0f m in %.0f s", st.caDist, st.caTime);
  CHECK(st.tIgnition > 0.5 * T, "KILL REL waits for the transfer's closest approach (%.0f s), not the straight line", st.tIgnition);
  // Coast to the arrival with the loop once a step, then the kill.
  CHECK(bpExecute(), "EXEC on KILL REL");
  double minD = 1e9;
  for (double t0 = s.t; s.t - t0 < T + 300 && !burnOver(); ) {
    bool coast = bpGetStatus().phase == BP_PHASE_WARP_READY && bpGetStatus().tIgnition > 60.0f;   // the loop once a step
    s.fly(coast ? 0.1 : 0.05, coast ? 10 : 5);
    minD = fmin(minD, ln(s.tgt.r - s.ves.r));
  }
  double rel = ln(s.ves.v - s.tgt.v);
  CHECK(bpGetStatus().phase == BP_PHASE_DONE, "KILL REL DONE (phase %u reason %u)", bpGetStatus().phase, bpGetStatus().reason);
  CHECK(rel < 1.2 && minD < 3000.0, "at the target: relative speed %.2f m/s, least range %.0f m", rel, minD);

  printf("rendezvous: TRANSFER refusals\n");
  s.ves = orbit(100000, 100000, 0, 0, 0, 0);
  s.tgt = orbit(150000, 150000, 2.0, 30, 0, 100);
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(!bpArmTransfer(1) && bpGetStatus().reason == HP_REASON_MATCH_FIRST, "2 deg apart: payload 1 refused, MATCH FIRST");
  CHECK(bpArmTransfer(2) && (bpGetStatus().sub & 0x02), "payload 2 arms it, flagged");
  bpArmTransfer(0);
  s.tgt = orbit(150000, 150000, 6.0, 30, 0, 100);
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(!bpArmTransfer(2) && bpGetStatus().reason == HP_REASON_MATCH_FIRST, "6 deg: refused even confirmed");
  s.tgt = orbit(80000, 80000, 0, 0, 0, 100);                // lower: a lowering transfer
  for (int i = 0; i < 4; i++) s.fly(0.05);
  bool ok = bpArmTransfer(1);
  CHECK(ok && (bpGetStatus().sub & 0x01), "a lower target: lowering");
  bpArmTransfer(0);
}

// FINISH and the flameout check (0.20.0, Expansion_Master_Options_Design.md §2): the engine
// quits halfway through a CIRC burn; ENG stops it and offers FINISH; FINISH stages,
// re-plans the rest and burns it.
static void testFinish(Bench &b) {
  using namespace orb;
  (void)b;
  printf("FINISH: the flameout check, ENG, the restart (0.20.0)\n");
  OrbSim s;
  s.hasTarget = false; s.felt = true;
  asSetEnabled(false);
  D a = RB + 115000.0, e = 35000.0 / (RB + 115000.0), P = 2 * PI_ * sqrt(a * a * a / MU), n = 2 * PI_ / P;
  D M = PI_ - 40.0 * n, E = M; for (int i = 0; i < 30; i++) E -= (E - e * sin(E) - M) / (1 - e * cos(E));
  s.ves = orbit(80000, 150000, 0, 0, 0, 2 * atan(sqrt((1 + e) / (1 - e)) * tan(E / 2)) * 180 / PI_);
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(!bpFinish() && bpGetStatus().reason == HP_REASON_REFUSED, "FINISH with nothing offered: refused");
  CHECK(bpArmCirc(1) && bpExecute(), "CIRC at Ap armed and executed");
  for (double t0 = s.t; s.t - t0 < 200 && bpGetStatus().phase != BP_PHASE_BURN; ) s.fly(0.05);
  for (int i = 0; i < 100; i++) s.fly(0.05);     // 5 s into the burn
  float dvLeft = bpGetStatus().dvRemaining;
  CHECK(bpGetStatus().phase == BP_PHASE_BURN && !bpGetStatus().finishOffered, "burning, %.0f m/s to go", dvLeft);
  s.engOut = 0.0;                                // flameout
  double tOut = s.t;
  while (s.t - tOut < 5 && bpGetStatus().phase == BP_PHASE_BURN) s.fly(0.05);
  CHECK(bpGetStatus().phase == BP_PHASE_ABORT && bpGetStatus().reason == HP_REASON_ENG, "stopped with reason ENG (phase %u reason %u)",
        bpGetStatus().phase, bpGetStatus().reason);
  CHECK(s.t - tOut > 1.9 && s.t - tOut < 2.6, "after 2 s without thrust (%.2f s)", s.t - tOut);
  CHECK(bpGetStatus().finishOffered, "FINISH offered");
  orb::Elems el;
  CHECK(s.stages == 0, "AUTO STAGE off: nothing staged");
  s.engOut = 1.0;                                // the next stage lights
  CHECK(bpFinish() && s.stages == 0, "FINISH taken");
  s.fly(0.05);
  CHECK(s.stages == 1 && bpGetStatus().cmdThrottle == 0.0f, "staged once, the throttle held at zero");
  CHECK(!bpFinish(), "FINISH is offered once");
  for (int i = 0; i < 25; i++) s.fly(0.05);
  BurnStatus st = bpGetStatus();
  CHECK(st.mode == BP_MODE_CIRC && st.phase == BP_PHASE_PLANNED && st.finishArmed && st.tIgnition > 1000.0f,
        "1 s later: re-planned; past Ap, so the next Ap: FINISH ARMED (%.0f s)", st.tIgnition);
  CHECK(!st.finishOffered, "the offer gone");
  bpArmCirc(0);
  CHECK(!bpGetStatus().finishArmed, "disarmed: the flag clears");

  // A long burn (1 m/s²) stopped early: the rest is due now, so FINISH burns it.
  s.aMax = 1.0;
  M = PI_ - 150.0 * n; E = M; for (int i = 0; i < 30; i++) E -= (E - e * sin(E) - M) / (1 - e * cos(E));
  s.ves = orbit(80000, 150000, 0, 0, 0, 2 * atan(sqrt((1 + e) / (1 - e)) * tan(E / 2)) * 180 / PI_);
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(bpArmCirc(1) && bpExecute(), "a long CIRC executed");
  for (double t0 = s.t; s.t - t0 < 300 && bpGetStatus().phase != BP_PHASE_BURN; ) s.fly(0.05);
  for (int i = 0; i < 40; i++) s.fly(0.05);
  s.engOut = 0.0; tOut = s.t;
  while (s.t - tOut < 5 && bpGetStatus().phase == BP_PHASE_BURN) s.fly(0.05);
  s.engOut = 1.0;
  CHECK(bpGetStatus().reason == HP_REASON_ENG && bpFinish(), "ENG, FINISH");
  for (int i = 0; i < 25; i++) s.fly(0.05);
  st = bpGetStatus();
  CHECK(st.mode == BP_MODE_CIRC && st.phase >= BP_PHASE_ALIGN && st.phase <= BP_PHASE_BURN && !st.finishArmed,
        "1 s later: re-planned and executing (phase %u, ignition %.1f s)", st.phase, st.tIgnition);
  s.flyUntil(burnOver, 400);
  el = elems(s.ves);
  CHECK(bpGetStatus().phase == BP_PHASE_DONE && el.e < 0.004, "finished: DONE, e %.4f (phase %u reason %u stages %d)", el.e, bpGetStatus().phase, bpGetStatus().reason, s.stages);
  s.aMax = 5.0;

  printf("FINISH: the lapse, AUTO STAGE first\n");
  s.ves = orbit(80000, 150000, 0, 0, 0, 2 * atan(sqrt((1 + e) / (1 - e)) * tan(E / 2)) * 180 / PI_);
  for (int i = 0; i < 4; i++) s.fly(0.05);
  CHECK(bpArmCirc(1) && bpExecute(), "armed again");
  for (double t0 = s.t; s.t - t0 < 200 && bpGetStatus().phase != BP_PHASE_BURN; ) s.fly(0.05);
  asSetEnabled(true);
  s.engOut = 0.0; s.stages = 0; tOut = s.t;
  while (s.t - tOut < 8 && bpGetStatus().phase == BP_PHASE_BURN) s.fly(0.05);
  CHECK(s.stages == 1 && bpGetStatus().reason == HP_REASON_ENG && s.t - tOut > 3.8, "AUTO STAGE: staged once at 2 s, ENG at 4 s (%.1f s)", s.t - tOut);
  asSetEnabled(false);
  CHECK(bpGetStatus().finishOffered, "offered");
  bpArmCirc(1);
  CHECK(!bpGetStatus().finishOffered, "the pilot arms something: the offer lapses");
  bpArmCirc(0);
  s.engOut = 1.0;
}

static void testConsoleOps(Bench &b) {
  using namespace orb;
  printf("rendezvous: the opcodes 0x45, 0x46, 0x47, 0x62 through the console path\n");
  OrbSim s;
  s.ves = orbit(100000, 120000, 0, 0, 0, 30);
  s.tgt = orbit(130000, 130000, 2.5, 40, 0, 200);
  for (int i = 0; i < 4; i++) s.fly(0.05);
  auto cmd = [&](uint8_t op, float v) { b.rig.id2.command(op, v); for (int i = 0; i < 4; i++) s.fly(0.05); };
  cmd(0x46, 2.0f); CHECK(bpGetStatus().mode == BP_MODE_MATCH && bpGetStatus().sub == 2, "0x46 2: MATCH at the DN");
  cmd(0x45, 1.0f); CHECK(bpGetStatus().mode == BP_MODE_CIRC, "0x45 1: CIRC replaces it (reason %u)", bpGetStatus().reason);
  cmd(0x45, 0.0f); CHECK(bpGetStatus().mode == BP_MODE_NONE, "0x45 0: disarmed");
  cmd(0x62, 2.0f); CHECK(bpGetStatus().mode == BP_MODE_TRANSFER, "0x62 2: TRANSFER (MATCH FIRST confirmed)");
  cmd(0x62, 0.0f); CHECK(bpGetStatus().mode == BP_MODE_NONE, "0x62 0: disarmed");
  s.tgt.r = s.ves.r + un(s.ves.v) * 1500.0; s.tgt.v = s.ves.v - un(s.ves.v) * 12.0;
  for (int i = 0; i < 4; i++) s.fly(0.05);
  cmd(0x47, 1.0f); CHECK(bpGetStatus().mode == BP_MODE_KILL, "0x47 1: KILL REL");
  cmd(0x47, 0.0f); CHECK(bpGetStatus().mode == BP_MODE_NONE, "0x47 0: disarmed");
}

void runStage10() {
  Bench b;
  powerOnBoot(b, 1, preset);
  enterFlight();
  testApproach(b);
  testCirc(b);
  testMatch(b);
  testKill(b);
  testTransfer(b);
  testConsoleOps(b);
  testFinish(b);
  leaveFlight();
}
