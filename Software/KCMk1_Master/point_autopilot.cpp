/***************************************************************************************
   point_autopilot.cpp — POINTING (point_autopilot.h).
****************************************************************************************/
#include "point_autopilot.h"
#include "attitude_controller.h"
#include "control_links.h"
#include "hold_autopilot.h"     // HP_REASON_*
#include "ksp_frame.h"
#include "dap.h"
#include "debug.h"
#include <math.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>

static const float    PT_MAX_DEFLECTION = 0.6f;    // the stick limit at AUTH 100 %, as KILL REL's
static const uint32_t PT_TELEMETRY_MS   = 2000;

static float    pt_h, pt_p, pt_r;                  // the present attitude
static uint32_t pt_attMs;                          // when it came (0: never)
static float    pt_tp = 0.0f, pt_th = 90.0f, pt_tr = PT_ROLL_FREE;   // targets
static bool     pt_targetsSet;                     // keyed (or NOW) since boot or a vessel change
static float    pt_cv[3], pt_cr;                   // the command: nose vector (N, E, Up) and roll
static bool     pt_on;
static uint8_t  pt_reason; static uint32_t pt_reasonMs;
static uint32_t pt_lastMs;
static AttState pt_att;

static inline float d2r(float d) { return d * 0.0174532925199f; }
static inline float r2d(float r) { return r * 57.2957795131f; }
static void vec(float hdg, float pitch, float v[3]) {
  float p = d2r(pitch), h = d2r(hdg);
  v[0] = cosf(p) * cosf(h); v[1] = cosf(p) * sinf(h); v[2] = sinf(p);
}
static float dot(const float a[3], const float b[3]) { return a[0]*b[0] + a[1]*b[1] + a[2]*b[2]; }
static float angle(const float a[3], const float b[3]) { float d = dot(a, b); d = d > 1.0f ? 1.0f : d < -1.0f ? -1.0f : d; return r2d(acosf(d)); }
static void toAngles(const float v[3], float &hdg, float &pitch) {
  float u = v[2] > 1.0f ? 1.0f : v[2] < -1.0f ? -1.0f : v[2];
  pitch = r2d(asinf(u));
  hdg = attWrap360(r2d(atan2f(v[1], v[0])));
}
static bool rollFree() { return pt_tr >= 1.0e8f; }
static void setReason(uint8_t r) { pt_reason = r; pt_reasonMs = millis(); }
static bool fresh() { return pt_attMs != 0 && millis() - pt_attMs <= PT_TELEMETRY_MS; }

void ptInit() {
  pt_on = false; pt_reason = HP_REASON_NONE; pt_attMs = 0; pt_targetsSet = false;
  pt_tp = 0.0f; pt_th = 90.0f; pt_tr = PT_ROLL_FREE;
  attReset(pt_att); pt_lastMs = millis();
}

static void release() {
  rotClearAutoAxes();
  kspActionGroup(SAS_ACTION, true); kspSasMode(AP_STABILITYASSIST);
  arbReleaseAttitude(AP_OWNER_POINT);
}

void ptDisconnect(uint8_t reason) {
  if (!pt_on) return;
  pt_on = false;
  release();
  setReason(reason == HP_REASON_PILOT ? (uint8_t)HP_REASON_NONE : reason);
  dbg(DBG_AP, "POINT off (%s)", hpReasonName(reason));
}

void ptArbiterDrop() {                              // the new owner is recorded: no release of the arbiter
  if (!pt_on) return;
  pt_on = false;
  rotClearAutoAxes();
  setReason(HP_REASON_OTHER_AP);
}

void ptNow() {
  if (pt_attMs == 0) return;
  pt_tp = pt_p; pt_th = attWrap360(pt_h);
  if (!rollFree()) pt_tr = pt_r;
  pt_targetsSet = true;
}

bool ptEngage(bool on) {
  if (!on) { ptDisconnect(HP_REASON_PILOT); return true; }
  if (pt_on) return true;
  if (!fresh()) { setReason(HP_REASON_TELEMETRY); return false; }
  if (!pt_targetsSet) ptNow();                     // nothing keyed: hold where it is
  arbTakeAttitude(AP_OWNER_POINT);
  kspActionGroup(SAS_ACTION, false);
  attReset(pt_att);
  vec(pt_h, pt_p, pt_cv); pt_cr = pt_r;            // the slew starts from the present attitude
  pt_on = true; pt_lastMs = millis();
  setReason(HP_REASON_NONE);
  dbg(DBG_AP, "POINT on: pitch %s hdg %s roll %s", fstr(pt_tp, 1), fstr(pt_th, 0), rollFree() ? "FREE" : fstr(pt_tr, 0));
  return true;
}

bool ptSetPitch(float v)   { if (!(v >= -90.0f && v <= 90.0f)) return false; pt_tp = v; pt_targetsSet = true; return true; }
bool ptSetHeading(float v) { if (!(v >= 0.0f && v <= 360.0f)) return false; pt_th = attWrap360(v); pt_targetsSet = true; return true; }
bool ptSetRoll(float v) {
  if (v >= 1.0e8f) { pt_tr = PT_ROLL_FREE; return true; }
  if (!(v >= -180.0f && v <= 180.0f)) return false;
  pt_tr = v; pt_targetsSet = true; return true;
}

bool ptEngaged() { return pt_on; }

void ptIngestAttitude(float heading, float pitch, float roll) { pt_h = heading; pt_p = pitch; pt_r = roll; pt_attMs = millis(); }

void ptVesselChanged() { ptDisconnect(HP_REASON_PILOT); pt_targetsSet = false; pt_attMs = 0; }

// The command one step toward the target: the nose along the great circle, roll on its own.
static void slew(float dt) {
  float t[3]; vec(pt_th, pt_tp, t);
  float step = dapRate() * dt;
  float a = angle(pt_cv, t);
  if (a <= step || a < 1e-3f) { memcpy(pt_cv, t, sizeof t); }
  else {
    float th = d2r(a), f = d2r(step) / th, s = sinf(th);
    float k0 = sinf((1.0f - f) * th) / s, k1 = sinf(f * th) / s;
    for (int i = 0; i < 3; i++) pt_cv[i] = k0 * pt_cv[i] + k1 * t[i];
    float n = sqrtf(dot(pt_cv, pt_cv)); for (int i = 0; i < 3; i++) pt_cv[i] /= n;
  }
  if (!rollFree()) {
    float e = attWrap180(pt_tr - pt_cr);
    pt_cr = attWrap180(pt_cr + (fabsf(e) <= step ? e : (e > 0 ? step : -step)));
  }
}

static float errorNow() {
  float n[3], t[3]; vec(pt_h, pt_p, n); vec(pt_th, pt_tp, t);
  float e = angle(n, t);
  if (!rollFree()) e = fmaxf(e, fabsf(attWrap180(pt_tr - pt_r)));
  return e;
}

void ptUpdate() {
  uint32_t now = millis();
  float dt = (now - pt_lastMs) * 0.001f;
  pt_lastMs = now;
  if (!pt_on) return;
  if (dt <= 0.0f || dt > 0.5f) dt = 0.02f;
  if (!fresh()) { ptDisconnect(HP_REASON_TELEMETRY); return; }
  slew(dt);
  float ch, cp; toAngles(pt_cv, ch, cp);
  AttMeasure m; m.pitch = pt_p; m.heading = pt_h; m.roll = pt_r;
  attUpdateRates(pt_att, m, dt);
  AttCommand c = attSteerRocket(pt_att, attRocketGains(), m, cp, ch, !rollFree(), pt_cr, PT_MAX_DEFLECTION * dapAuth(), dt);
  rotSetAutoAxes(c.pitch, c.yaw, c.roll, ROT_AXIS_PITCH | ROT_AXIS_YAW | (rollFree() ? 0 : ROT_AXIS_ROLL));
}

PointStatus ptGetStatus() {
  PointStatus s;
  s.engaged = pt_on; s.rollFree = rollFree();
  s.reason = pt_reason;
  uint32_t age = (millis() - pt_reasonMs) / 1000UL;
  s.reasonAge = (pt_reason == HP_REASON_NONE) ? 255 : (age > 255 ? 255 : (uint8_t)age);
  s.pitch = pt_tp; s.heading = pt_th; s.roll = rollFree() ? 0.0f : pt_tr;
  s.error = (pt_on && pt_attMs) ? errorNow() : 0.0f;
  return s;
}

bool ptConsoleLine(const char *s) {
  while (*s == ' ') s++;
  if (*s == '\0' || !strncasecmp(s, "STATUS", 6)) {
    PointStatus p = ptGetStatus();
    conPrintf("POINT %s  pitch %s  hdg %s  roll %s  error %s deg  reason %s", p.engaged ? "ON " : "off",
              fstr(p.pitch, 1), fstr(p.heading, 0), p.rollFree ? "FREE" : fstr(p.roll, 0), fstr(p.error, 1),
              hpReasonName(p.reason));
    return true;
  }
  if (!strcasecmp(s, "ON"))  { if (!ptEngage(true)) conPrintf("point: refused (%s)", hpReasonName(pt_reason)); return true; }
  if (!strcasecmp(s, "OFF")) { ptEngage(false); return true; }
  if (!strcasecmp(s, "NOW")) { ptNow(); return ptConsoleLine(""); }
  if (!strncasecmp(s, "PITCH ", 6)) return ptSetPitch((float)atof(s + 6)) && ptConsoleLine("");
  if (!strncasecmp(s, "HDG ", 4))   return ptSetHeading((float)atof(s + 4)) && ptConsoleLine("");
  if (!strncasecmp(s, "ROLL ", 5)) {
    const char *v = s + 5;
    return (!strcasecmp(v, "FREE") ? ptSetRoll(PT_ROLL_FREE) : ptSetRoll((float)atof(v))) && ptConsoleLine("");
  }
  return false;
}
