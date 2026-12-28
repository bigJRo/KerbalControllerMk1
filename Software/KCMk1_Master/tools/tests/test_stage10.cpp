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
struct V3 { float n, e, u; };
static V3 add(V3 a, V3 b) { return { a.n + b.n, a.e + b.e, a.u + b.u }; }
static V3 mul(V3 a, float k) { return { a.n * k, a.e * k, a.u * k }; }
static float dot(V3 a, V3 b) { return a.n * b.n + a.e * b.e + a.u * b.u; }
static float len(V3 a) { return sqrtf(dot(a, a)); }
static V3 cross(V3 a, V3 b) { return { a.e * b.u - a.u * b.e, a.u * b.n - a.n * b.u, a.n * b.e - a.e * b.n }; }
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
// m/s, nose on the target. With the rate set to -2 m/s (closing at 2) it must settle
// closing near 2 m/s with the drift nulled, and hold at HOLD AT; before 0.18.0 it
// settled opening.
static void testApproach(Bench &b) {
  printf("rendezvous: APPR closes on the target (the relative-velocity sign)\n");
  V3 p = { 400.0f, 0.0f, 0.0f };                   // target due north, level
  V3 vRel = { 6.0f, 0.6f, 0.0f };                  // the vessel's velocity relative to the target: closing, drifting east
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

void runStage10() {
  Bench b;
  powerOnBoot(b, 1, preset);
  enterFlight();
  testApproach(b);
  leaveFlight();
}
