/***************************************************************************************
   programs.cpp — the expansion programs' values (programs.h). Their rows are in
   dsky.cpp with the autopilot pages'; the row numbers here follow those tables.
****************************************************************************************/
#include "programs.h"
#include "config.h"
#include "simpit_link.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/*-------------------------------------------------------------------------------------
  The stock bodies: gravitational parameter (m³/s²), radius (m), parent, semi-major
  axis about the parent (m). KSP wiki values; the selftest checks the radii and μ
  against Software/Common/body_params.h.
-------------------------------------------------------------------------------------*/
#if !defined(KCM_HOST)
struct BodyInfo { const char *name; const char *parent; double mu, radius, sma; };
#endif
static const BodyInfo BODIES[] = {
  { "Kerbol",    "",       1.1723328e18,  261600000, 0 },
  { "Moho",   "Kerbol",    1.6860938e11,  250000,    5263138304.0 },
  { "Eve",    "Kerbol",    8.1717302e12,  700000,    9832684544.0 },
  { "Gilly",  "Eve",    8.2894498e6,   13000,     31500000.0 },
  { "Kerbin", "Kerbol",    3.5316000e12,  600000,    13599840256.0 },
  { "Mun",    "Kerbin", 6.5138398e10,  200000,    12000000.0 },
  { "Minmus", "Kerbin", 1.7658000e9,   60000,     47000000.0 },
  { "Duna",   "Kerbol",    3.0136321e11,  320000,    20726155264.0 },
  { "Ike",    "Duna",   1.8568369e10,  130000,    3200000.0 },
  { "Dres",   "Kerbol",    2.1484489e10,  138000,    40839348203.0 },
  { "Jool",   "Kerbol",    2.8252800e14,  6000000,   68773560320.0 },
  { "Laythe", "Jool",   1.9620000e12,  500000,    27184000.0 },
  { "Vall",   "Jool",   2.0748150e11,  300000,    43152000.0 },
  { "Tylo",   "Jool",   2.8252800e12,  600000,    68500000.0 },
  { "Bop",    "Jool",   2.4868349e9,   65000,     128500000.0 },
  { "Pol",    "Jool",   7.2170208e8,   44000,     179890000.0 },
  { "Eeloo",  "Kerbol",    7.4410815e10,  210000,    90118820000.0 },
};
static const uint8_t NBODIES = sizeof BODIES / sizeof BODIES[0];

static const BodyInfo *body(const char *name) {
  if (!name || !name[0]) return nullptr;
  for (auto &b : BODIES) if (!strcmp(b.name, name)) return &b;
  return nullptr;
}
#if defined(KCM_HOST)
const BodyInfo *progBody(const char *name) { return body(name); }
#endif

/*-------------------------------------------------------------------------------------
  Rows (dsky.cpp P20, P21, P40, P41)
-------------------------------------------------------------------------------------*/
enum { O_AP, O_PE, O_TAP, O_TPE, O_PERIOD, O_INC, O_ECC, O_SMA, O_SPEED, O_CIRC_AP, O_CIRC_PE, O_N };
enum { M_IN, M_DV, M_BURN, M_START, M_STAGE, M_TOTAL, M_ENOUGH, M_HDG, M_PITCH, M_N };
enum { T_MODE, T_ALT, T_BODY, T_BURN1, T_BURN2, T_TOTAL, T_TIME, T_PHASE, T_FROM, T_N };
enum { G_DIST, G_CLOSURE, G_SPEED, G_BRG, G_ELEV, G_TIME, G_STOP, G_N };

static const uint8_t PROGS[] = { 20, 21, 40, 41 };
static const uint8_t ROWS_MAX = 11;
struct Prog { char text[ROWS_MAX][24]; bool held, has; };
static Prog g_p[4];
static float g_orb[O_N], g_mark[O_N];             // P20's values, numerically, and the snapshot
static bool  g_orbOk[O_N], g_markOk[O_N], g_marked;
static uint32_t g_lastMs;
static bool g_first = true;

// P40's inputs
static bool    g_toBody;                          // MODE: ALT or BODY
static float   g_tgtAlt = 100000;
static int8_t  g_dest = -1;                       // index into BODIES, −1 none

static int8_t idx(uint8_t p) { for (uint8_t i = 0; i < 4; i++) if (PROGS[i] == p) return (int8_t)i; return -1; }
bool progIs(uint8_t p) { return idx(p) >= 0; }
bool progHeld(uint8_t p) { int8_t i = idx(p); return i >= 0 && g_p[i].held; }
bool progHasData(uint8_t p) { int8_t i = idx(p); return i >= 0 && g_p[i].has; }
bool progMarked() { return g_marked; }
const char *progBodyName() { return g_dest >= 0 ? BODIES[g_dest].name : ""; }

/*-------------------------------------------------------------------------------------
  Formats
-------------------------------------------------------------------------------------*/
static void group(const char *in, char *out, size_t n) {   // 1234567.8 → 1,234,567.8
  const char *dot = strchr(in, '.');
  size_t intLen = dot ? (size_t)(dot - in) : strlen(in);
  size_t lead = (in[0] == '-' || in[0] == '+') ? 1 : 0;
  size_t o = 0;
  for (size_t i = 0; i < intLen && o + 2 < n; i++) {
    out[o++] = in[i];
    size_t left = intLen - i - 1;
    if (i >= lead && left && left % 3 == 0) out[o++] = ',';
  }
  for (const char *p = in + intLen; *p && o + 1 < n; p++) out[o++] = *p;
  out[o] = 0;
}
static void fDist(float m, char *b, size_t n) {
  char raw[24], g[32];
  if (fabsf(m) >= 1.0e7f) { snprintf(raw, sizeof raw, "%.0f", (double)(m / 1000.0f)); group(raw, g, sizeof g); snprintf(b, n, "%s km", g); }
  else { snprintf(raw, sizeof raw, "%.0f", (double)m); group(raw, g, sizeof g); snprintf(b, n, "%s m", g); }
}
static void fSpeed(float v, char *b, size_t n, bool sign = false) {
  char raw[24], g[32]; snprintf(raw, sizeof raw, sign ? "%+.1f" : "%.1f", (double)v); group(raw, g, sizeof g); snprintf(b, n, "%s m/s", g);
}
static void fDeg(float d, char *b, size_t n) { snprintf(b, n, "%.1f\xB0", (double)d); }
// A duration: 02:03, 1:02:03, past a Kerbin day (6 h) 12d 01:02:03
static void fDur(float s, char *b, size_t n) {
  if (!(s >= 0) || s > 1.0e10f) { snprintf(b, n, "---"); return; }
  long t = (long)s;
  long d = t / 21600, h = (t / 3600) % 6, m = (t / 60) % 60, sec = t % 60;
  if (d) snprintf(b, n, "%ldd %ld:%02ld:%02ld", d, h, m, sec);
  else if (t >= 3600) snprintf(b, n, "%ld:%02ld:%02ld", t / 3600, m, sec);
  else snprintf(b, n, "%02ld:%02ld", m, sec);
}
static void fCount(float s, char *b, size_t n) {    // T-, or T+ once past
  char d[24]; fDur(fabsf(s), d, sizeof d);
  snprintf(b, n, "T%c%s", s < 0 ? '+' : '-', d);
}

/*-------------------------------------------------------------------------------------
  Orbital mechanics (two-body, circular for the transfers)
-------------------------------------------------------------------------------------*/
static float visViva(double mu, double r, double a) { double v2 = mu * (2.0 / r - 1.0 / a); return v2 > 0 ? (float)sqrt(v2) : 0; }
static double hohmannDv1(double mu, double r1, double r2) { return sqrt(mu / r1) * (sqrt(2.0 * r2 / (r1 + r2)) - 1.0); }
static double hohmannDv2(double mu, double r1, double r2) { return sqrt(mu / r2) * (1.0 - sqrt(2.0 * r1 / (r1 + r2))); }
static double hohmannTime(double mu, double r1, double r2) { double a = (r1 + r2) / 2; return M_PI * sqrt(a * a * a / mu); }
static double phaseAngle(double mu, double r1, double r2) {     // the target's lead at departure, 0–360°
  double t = hohmannTime(mu, r1, r2);
  double T2 = 2 * M_PI * sqrt(r2 * r2 * r2 / mu);
  double p = 180.0 - 360.0 * t / T2;
  p = fmod(p, 360.0); if (p < 0) p += 360.0;
  return p;
}

/*-------------------------------------------------------------------------------------
  The destinations P40 offers from here: this body's moons, and the other planets
  when this body is a planet
-------------------------------------------------------------------------------------*/
static bool destOk(int8_t i, const BodyInfo *here) {
  if (i < 0 || i >= NBODIES || !here) return false;
  const BodyInfo &b = BODIES[i];
  if (!strcmp(b.parent, here->name)) return true;                       // a moon of this body
  return !strcmp(here->parent, "Kerbol") && !strcmp(b.parent, "Kerbol") && &b != here;   // another planet
}
// The order offered: this body's moons, then the other planets, each in table order
static uint8_t destList(const BodyInfo *here, int8_t *out) {
  uint8_t n = 0;
  if (!here) return 0;
  for (int8_t i = 0; i < NBODIES; i++) if (!strcmp(BODIES[i].parent, here->name)) out[n++] = i;
  for (int8_t i = 0; i < NBODIES; i++) if (destOk(i, here) && strcmp(BODIES[i].parent, here->name)) out[n++] = i;
  return n;
}
static void nextDest(const BodyInfo *here) {
  int8_t list[NBODIES];
  uint8_t n = destList(here, list);
  if (!n) { g_dest = -1; return; }
  for (uint8_t k = 0; k < n; k++) if (list[k] == g_dest) { g_dest = list[(k + 1) % n]; return; }
  g_dest = list[0];
}

/*-------------------------------------------------------------------------------------
  Compute
-------------------------------------------------------------------------------------*/
static void setAll(Prog &p, uint8_t rows, const char *t) { for (uint8_t r = 0; r < rows; r++) snprintf(p.text[r], 24, "%s", t); }

static void computeOrbit(Prog &p, const KspData &k, const BodyInfo *b) {
  for (auto &o : g_orbOk) o = false;
  p.has = k.apsValid || k.orbValid;
  if (!p.has) { setAll(p, O_N, "---"); return; }
  if (k.apsValid) { g_orb[O_AP] = k.apoapsis; g_orb[O_PE] = k.periapsis; g_orbOk[O_AP] = g_orbOk[O_PE] = true;
                    g_orb[O_TAP] = (float)k.timeToAp; g_orb[O_TPE] = (float)k.timeToPe; g_orbOk[O_TAP] = g_orbOk[O_TPE] = true; }
  if (k.orbValid) { g_orb[O_PERIOD] = k.period; g_orb[O_INC] = k.inclination; g_orb[O_ECC] = k.eccentricity; g_orb[O_SMA] = k.sma;
                    g_orbOk[O_PERIOD] = g_orbOk[O_INC] = g_orbOk[O_ECC] = g_orbOk[O_SMA] = true; }
  if (k.velValid) { g_orb[O_SPEED] = k.orbitalVel; g_orbOk[O_SPEED] = true; }
  if (b && k.apsValid && k.orbValid && k.sma > 0) {
    double rA = b->radius + k.apoapsis, rP = b->radius + k.periapsis;
    if (k.eccentricity < 1.0f) {
      g_orb[O_CIRC_AP] = (float)(sqrt(b->mu / rA) - visViva(b->mu, rA, k.sma)); g_orbOk[O_CIRC_AP] = true;
    }
    if (rP > 0) { g_orb[O_CIRC_PE] = (float)(sqrt(b->mu / rP) - visViva(b->mu, rP, k.sma)); g_orbOk[O_CIRC_PE] = true; }
  }
  for (uint8_t r = 0; r < O_N; r++) {
    char *t = p.text[r];
    if (!g_orbOk[r]) { snprintf(t, 24, "---"); continue; }
    float v = g_orb[r];
    switch (r) {
      case O_AP: case O_PE: case O_SMA: fDist(v, t, 24); break;
      case O_TAP: case O_TPE: fCount(v, t, 24); break;
      case O_PERIOD: fDur(v, t, 24); break;
      case O_INC: fDeg(v, t, 24); break;
      case O_ECC: snprintf(t, 24, "%.4f", (double)v); break;
      case O_SPEED: fSpeed(v, t, 24); break;
      case O_CIRC_AP: case O_CIRC_PE: fSpeed(v, t, 24, true); break;
    }
  }
  if (k.eccentricity >= 1.0f) { snprintf(p.text[O_AP], 24, "ESCAPE"); snprintf(p.text[O_TAP], 24, "---"); snprintf(p.text[O_PERIOD], 24, "---"); }
}

static void computeNode(Prog &p, const KspData &k) {
  p.has = k.nodeValid || k.dvValid;
  setAll(p, M_N, "---");
  if (!k.nodeValid) snprintf(p.text[M_IN], 24, "NO NODE");
  else {
    fCount(k.nodeTime, p.text[M_IN], 24);
    fSpeed(k.nodeDv, p.text[M_DV], 24);
    fDur(k.nodeDuration, p.text[M_BURN], 24);
    fCount(k.nodeTime - k.nodeDuration / 2, p.text[M_START], 24);
    fDeg(fmodf(k.nodeHeading + 360.0f, 360.0f), p.text[M_HDG], 24);
    snprintf(p.text[M_PITCH], 24, "%+.1f\xB0", (double)k.nodePitch);
  }
  if (k.dvValid) {
    fSpeed(k.stageDv, p.text[M_STAGE], 24);
    fSpeed(k.totalDv, p.text[M_TOTAL], 24);
    if (k.nodeValid) snprintf(p.text[M_ENOUGH], 24, "%s", k.stageDv >= k.nodeDv ? "THIS STAGE" : k.totalDv >= k.nodeDv ? "STAGING" : "NOT ENOUGH");
  }
}

static void computeTransfer(Prog &p, const KspData &k, const BodyInfo *b) {
  setAll(p, T_N, "");
  snprintf(p.text[T_MODE], 24, "%s", g_toBody ? "BODY" : "ALT");
  if (!g_toBody) fDist(g_tgtAlt, p.text[T_ALT], 24);
  if (g_dest >= 0 && !destOk(g_dest, b)) g_dest = -1;   // the SOI changed
  if (g_toBody && g_dest < 0) nextDest(b);
  snprintf(p.text[T_BODY], 24, "%s", g_toBody ? (g_dest >= 0 ? BODIES[g_dest].name : "NONE HERE") : "");
  p.has = b && k.orbValid && k.sma > 0;
  if (!p.has) { for (uint8_t r = T_BURN1; r < T_N; r++) snprintf(p.text[r], 24, "---"); return; }
  double r1 = k.sma;                                 // the current orbit, taken as circular
  fDist((float)(r1 - b->radius), p.text[T_FROM], 24);
  if (!g_toBody) {
    double r2 = b->radius + g_tgtAlt;
    double d1 = hohmannDv1(b->mu, r1, r2), d2 = hohmannDv2(b->mu, r1, r2);
    fSpeed((float)d1, p.text[T_BURN1], 24, true);
    fSpeed((float)d2, p.text[T_BURN2], 24, true);
    fSpeed((float)(fabs(d1) + fabs(d2)), p.text[T_TOTAL], 24);
    fDur((float)hohmannTime(b->mu, r1, r2), p.text[T_TIME], 24);
    snprintf(p.text[T_PHASE], 24, "---");
    return;
  }
  if (g_dest < 0) { for (uint8_t r = T_BURN1; r < T_FROM; r++) snprintf(p.text[r], 24, "---"); return; }
  const BodyInfo &d = BODIES[g_dest];
  snprintf(p.text[T_BURN2], 24, "---");
  if (!strcmp(d.parent, b->name)) {                  // a moon: Hohmann out to its orbit
    double dv = hohmannDv1(b->mu, r1, d.sma);
    fSpeed((float)dv, p.text[T_BURN1], 24, true);
    fSpeed((float)fabs(dv), p.text[T_TOTAL], 24);
    fDur((float)hohmannTime(b->mu, r1, d.sma), p.text[T_TIME], 24);
    fDeg((float)phaseAngle(b->mu, r1, d.sma), p.text[T_PHASE], 24);
  } else {                                           // another planet: ejection from this orbit
    const BodyInfo *sun = &BODIES[0];
    double R1 = b->sma, R2 = d.sma;
    double vinf = fabs(hohmannDv1(sun->mu, R1, R2));
    double dv = sqrt(vinf * vinf + 2 * b->mu / r1) - sqrt(b->mu / r1);
    fSpeed((float)dv, p.text[T_BURN1], 24, true);
    fSpeed((float)dv, p.text[T_TOTAL], 24);
    fDur((float)hohmannTime(sun->mu, R1, R2), p.text[T_TIME], 24);
    fDeg((float)phaseAngle(sun->mu, R1, R2), p.text[T_PHASE], 24);
  }
}

static void computeTarget(Prog &p, const KspData &k) {
  p.has = k.hasTarget && k.tgtValid;
  if (!p.has) { setAll(p, G_N, "---"); snprintf(p.text[G_DIST], 24, k.hasTarget ? "---" : "NO TARGET"); return; }
  fDist(k.tgtDistance, p.text[G_DIST], 24);
  fSpeed(k.tgtClosure, p.text[G_CLOSURE], 24, true);
  fSpeed(k.tgtSpeed, p.text[G_SPEED], 24);
  fDeg(fmodf(k.tgtHeading + 360.0f, 360.0f), p.text[G_BRG], 24);
  snprintf(p.text[G_ELEV], 24, "%+.1f\xB0", (double)k.tgtPitch);
  if (k.tgtClosure < -0.05f) fCount(k.tgtDistance / -k.tgtClosure, p.text[G_TIME], 24);
  else snprintf(p.text[G_TIME], 24, "OPENING");
  fSpeed(k.tgtSpeed, p.text[G_STOP], 24);
}

static void compute(uint8_t i) {
  const KspData &k = ksp();
  Prog &p = g_p[i];
  const BodyInfo *b = body(k.soi);
  bool live = k.connected && k.flightScene;
  if (!live && PROGS[i] != 40) {
    setAll(p, ROWS_MAX, ""); p.has = false;
    if (PROGS[i] == 20) memset(g_orbOk, 0, sizeof g_orbOk);
    return;
  }
  switch (PROGS[i]) {
    case 20: computeOrbit(p, k, b); break;
    case 21: computeNode(p, k); break;
    case 40: computeTransfer(p, k, live ? b : nullptr); break;
    case 41: computeTarget(p, k); break;
  }
}

void progService() {
  uint32_t now = millis();
  if (!g_first && now - g_lastMs < PROG_REFRESH_MS) return;
  g_first = false; g_lastMs = now;
  for (uint8_t i = 0; i < 4; i++) if (!g_p[i].held) compute(i);
}

/*-------------------------------------------------------------------------------------
  Keys
-------------------------------------------------------------------------------------*/
RowState progRowState(uint8_t program, uint8_t row) {
  RowState s = { -1, false, 0, nullptr };
  if (program == 40) {
    if (row == T_MODE) { s.engaged = g_toBody; s.text = g_toBody ? "BODY" : "ALT"; }
    if (row == T_ALT)  { s.hasValue = true; s.value = g_tgtAlt; }
    if (row == T_BODY) { s.engaged = g_dest >= 0; s.text = g_toBody ? (g_dest >= 0 ? BODIES[g_dest].name : "NONE") : "-"; }
  }
  return s;
}

void progSet(uint8_t program, uint8_t row, float v) {
  if (program == 40 && row == T_ALT) { g_tgtAlt = v; g_toBody = false; }
  int8_t i = idx(program);
  if (i >= 0) compute((uint8_t)i);                  // at once, held or not: the pilot asked
}

void progPro(uint8_t program, uint8_t row) {
  if (program != 40) return;
  const BodyInfo *b = body(ksp().soi);
  if (row == T_MODE) g_toBody = !g_toBody;
  if (row == T_BODY) { g_toBody = true; nextDest(b); }
  compute((uint8_t)idx(40));
}

void progMark(uint8_t program) {
  if (program != 20) return;
  memcpy(g_mark, g_orb, sizeof g_mark);
  memcpy(g_markOk, g_orbOk, sizeof g_markOk);
  g_marked = true;
}

void progHold(uint8_t program) {
  int8_t i = idx(program);
  if (i < 0) return;
  g_p[i].held = !g_p[i].held;
  if (!g_p[i].held) compute((uint8_t)i);
}

void progValueText(uint8_t program, uint8_t row, char *buf, size_t n) {
  int8_t i = idx(program);
  if (i < 0 || row >= ROWS_MAX) { buf[0] = 0; return; }
  snprintf(buf, n, "%s", g_p[i].text[row]);
}

static void numText(uint8_t r, float v, char *b, size_t n, bool sign) {
  switch (r) {
    case O_AP: case O_PE: case O_SMA: { char t[24]; fDist(v, t, sizeof t); snprintf(b, n, "%s%s", sign && v >= 0 ? "+" : "", t); break; }
    case O_TAP: case O_TPE: case O_PERIOD: { char t[24]; fDur(fabsf(v), t, sizeof t); snprintf(b, n, "%s%s", sign ? (v < 0 ? "-" : "+") : "", t); break; }
    case O_INC: snprintf(b, n, sign ? "%+.1f\xB0" : "%.1f\xB0", (double)v); break;
    case O_ECC: snprintf(b, n, sign ? "%+.4f" : "%.4f", (double)v); break;
    default: fSpeed(v, b, n, sign); break;
  }
}

void progMarkText(uint8_t row, char *buf, size_t n) {
  buf[0] = 0;
  if (!g_marked || row >= O_N || !g_markOk[row]) return;
  if (row == O_TAP || row == O_TPE) { snprintf(buf, n, "-"); return; }   // a countdown has no meaning later
  numText(row, g_mark[row], buf, n, false);
}

void progChangeText(uint8_t row, char *buf, size_t n) {
  buf[0] = 0;
  if (!g_marked || row >= O_N || !g_markOk[row] || !g_orbOk[row] || row == O_TAP || row == O_TPE) return;
  numText(row, g_orb[row] - g_mark[row], buf, n, true);
}
