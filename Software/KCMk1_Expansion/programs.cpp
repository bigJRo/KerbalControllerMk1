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
  axis about the parent (m), the atmosphere's top (m, 0 for none; 0.6.0, for P22). KSP
  wiki values; the selftest checks the radii, μ and atmosphere against
  Software/Common/body_params.h.
-------------------------------------------------------------------------------------*/
#if !defined(KCM_HOST)
struct BodyInfo { const char *name; const char *parent; double mu, radius, sma, atmo; };
#endif
static const BodyInfo BODIES[] = {
  { "Kerbol", "",       1.1723328e18,  261600000, 0,              600000 },
  { "Moho",   "Kerbol", 1.6860938e11,  250000,    5263138304.0,   0 },
  { "Eve",    "Kerbol", 8.1717302e12,  700000,    9832684544.0,   90000 },
  { "Gilly",  "Eve",    8.2894498e6,   13000,     31500000.0,     0 },
  { "Kerbin", "Kerbol", 3.5316000e12,  600000,    13599840256.0,  70000 },
  { "Mun",    "Kerbin", 6.5138398e10,  200000,    12000000.0,     0 },
  { "Minmus", "Kerbin", 1.7658000e9,   60000,     47000000.0,     0 },
  { "Duna",   "Kerbol", 3.0136321e11,  320000,    20726155264.0,  50000 },
  { "Ike",    "Duna",   1.8568369e10,  130000,    3200000.0,      0 },
  { "Dres",   "Kerbol", 2.1484489e10,  138000,    40839348203.0,  0 },
  { "Jool",   "Kerbol", 2.8252800e14,  6000000,   68773560320.0,  200000 },
  { "Laythe", "Jool",   1.9620000e12,  500000,    27184000.0,     50000 },
  { "Vall",   "Jool",   2.0748150e11,  300000,    43152000.0,     0 },
  { "Tylo",   "Jool",   2.8252800e12,  600000,    68500000.0,     0 },
  { "Bop",    "Jool",   2.4868349e9,   65000,     128500000.0,    0 },
  { "Pol",    "Jool",   7.2170208e8,   44000,     179890000.0,    0 },
  { "Eeloo",  "Kerbol", 7.4410815e10,  210000,    90118820000.0,  0 },
};
static const uint8_t NBODIES = sizeof BODIES / sizeof BODIES[0];
// The highest terrain, m (body_params.h minSafe), by BODIES' order: the safe height of an
// airless body (0.10.0, CIRC). Checked against body_params.h by the selftest.
static const float MIN_SAFE[] = { 1000000, 6900, 7600, 7500, 6800, 7100, 5800, 8300, 12800, 5700, 120000, 6100, 8000, 13000, 21800, 4900, 3800 };
static_assert(sizeof MIN_SAFE / sizeof MIN_SAFE[0] == sizeof BODIES / sizeof BODIES[0], "MIN_SAFE follows BODIES");

static const BodyInfo *body(const char *name) {
  if (!name || !name[0]) return nullptr;
  for (auto &b : BODIES) if (!strcmp(b.name, name)) return &b;
  return nullptr;
}
float progSurfaceGravity(const char *name) { const BodyInfo *b = body(name); return b ? (float)(b->mu / (b->radius * b->radius)) : 0.0f; }
float progSafeAlt(const char *name) {
  for (uint8_t i = 0; i < NBODIES; i++) if (!strcmp(BODIES[i].name, name)) return BODIES[i].atmo > 0 ? (float)BODIES[i].atmo : MIN_SAFE[i];
  return -1.0f;
}
float progAtmosphere(const char *name) { const BodyInfo *b = body(name); return b ? (float)b->atmo : -1.0f; }
bool progBodyMu(const char *name, double &mu, double &radius, double &atmo) {
  const BodyInfo *b = body(name);
  if (!b) return false;
  mu = b->mu; radius = b->radius; atmo = b->atmo;
  return true;
}
static ProgTransferGfx g_tx;
static ProgPlaneGfx    g_pl;
const ProgTransferGfx &progTransferGfx() { return g_tx; }
const ProgPlaneGfx &progPlaneGfx() { return g_pl; }
#if defined(KCM_HOST)
const BodyInfo *progBody(const char *name) { return body(name); }
#endif

/*-------------------------------------------------------------------------------------
  Rows (dsky.cpp P20 … P42)
-------------------------------------------------------------------------------------*/
enum { O_AP, O_PE, O_TAP, O_TPE, O_PERIOD, O_INC, O_ECC, O_SMA, O_SPEED, O_CIRC_AP, O_CIRC_PE, O_N };
enum { M_IN, M_DV, M_BURN, M_START, M_STAGE, M_TOTAL, M_ENOUGH, M_HDG, M_PITCH, M_N };
enum { E_TGT_PE, E_PE, E_ATMO, E_STATUS, E_IN, E_SPEED, E_ANGLE, E_DV, E_N };                    // P22
enum { S_RADAR, S_ALT, S_VVRT, S_GND, S_SRF, S_IMPACT, S_FALL, S_ISPEED, S_GRAV, S_TRACK, S_N };  // P23
enum { D_STAGE, D_TOTAL, D_SBURN, D_TBURN, D_CIRC, D_AFTER_CIRC, D_NODE, D_AFTER_NODE, D_ESCAPE, D_N };   // P24
enum { T_MODE, T_ALT, T_BODY, T_BURN1, T_BURN2, T_TOTAL, T_TIME, T_PHASE, T_FROM, T_N };
enum { G_DIST, G_CLOSURE, G_SPEED, G_BRG, G_ELEV, G_TIME, G_STOP, G_N };
enum { I_REF, I_TGT, I_INC, I_CHANGE, I_NODE, I_IN, I_SPEED, I_DV, I_BURN, I_OTHER, I_N };       // P42

static const uint8_t PROGS[] = { 20, 21, 22, 23, 24, 40, 41, 42 };
static const uint8_t NPROGS = sizeof PROGS;
static const uint8_t ROWS_MAX = 11;
struct Prog { char text[ROWS_MAX][24]; bool held, has; };
static Prog g_p[NPROGS];
static float g_orb[O_N], g_mark[O_N];             // P20's values, numerically, and the snapshot
static bool  g_orbOk[O_N], g_markOk[O_N], g_marked;
static uint32_t g_lastMs;
static bool g_first = true;

// P40's inputs
static bool    g_toBody;                          // MODE: ALT or BODY
static float   g_tgtAlt = 100000;
static int8_t  g_dest = -1;                       // index into BODIES, −1 none
// P22's and P42's inputs
static float   g_tgtPe = 30000;                   // the Pe to aim for, m
static float   g_tgtInc = 0;                      // the inclination wanted, deg
static bool    g_planeTgt = false;                // P42 REF: false the equator, true the target's plane

static int8_t idx(uint8_t p) { for (uint8_t i = 0; i < NPROGS; i++) if (PROGS[i] == p) return (int8_t)i; return -1; }
bool progIs(uint8_t p) { return idx(p) >= 0; }
bool progHeld(uint8_t p) { int8_t i = idx(p); return i >= 0 && g_p[i].held; }
bool progHasData(uint8_t p) { int8_t i = idx(p); return i >= 0 && g_p[i].has; }
bool progMarked() { return g_marked; }
bool progMarkApPe(float &ap, float &pe) {
  if (!g_marked || !g_markOk[O_AP]) return false;
  ap = g_mark[O_AP]; pe = g_mark[O_PE];
  return true;
}
float progTgtPe() { return g_tgtPe; }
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

// Mean anomaly of a true anomaly ν (rad): elliptic M = E − e sin E; hyperbolic M = e sinh F − F
static double meanFromTrue(double nu, double e) {
  if (e < 1.0) {
    double E = 2.0 * atan(sqrt((1.0 - e) / (1.0 + e)) * tan(nu / 2.0));
    return E - e * sin(E);
  }
  double F = 2.0 * atanh(sqrt((e - 1.0) / (e + 1.0)) * tan(nu / 2.0));
  return e * sinh(F) - F;
}
static double meanMotion(double mu, double a) { double aa = fabs(a); return sqrt(mu / (aa * aa * aa)); }
static double wrap2pi(double x) { x = fmod(x, 2 * M_PI); return x < 0 ? x + 2 * M_PI : x; }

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

/* P22 ENTRY: where the orbit meets the atmosphere's top. The crossing on the way in is
   at true anomaly −ν_e, cos ν_e = (p / r_e − 1) / e; its time before Pe comes from the
   mean anomaly, elliptic or hyperbolic, and the time to Pe Simpit sends. The speed is
   vis-viva at r_e, the angle the flight path angle there (cos γ = h / (r v)). The Δv is
   a burn at Ap that moves Pe to TGT Pe (elliptic orbits). */
static void computeEntry(Prog &p, const KspData &k, const BodyInfo *b) {
  setAll(p, E_N, "---");
  fDist(g_tgtPe, p.text[E_TGT_PE], 24);
  p.has = b && k.apsValid;
  if (!p.has) return;
  fDist(k.periapsis, p.text[E_PE], 24);
  const double atmo = b->atmo;
  if (atmo <= 0) { snprintf(p.text[E_ATMO], 24, "NONE"); snprintf(p.text[E_STATUS], 24, "NO ATMOSPHERE"); }
  else {
    fDist((float)atmo, p.text[E_ATMO], 24);
    if (k.altValid && k.altitude < atmo) snprintf(p.text[E_STATUS], 24, "IN ATMOSPHERE");
    else snprintf(p.text[E_STATUS], 24, "%s", k.periapsis < atmo ? "ENTRY" : "NO ENTRY");
  }
  if (!k.orbValid || k.sma == 0) return;
  const double e = k.eccentricity, a = k.sma, mu = b->mu, R = b->radius;
  const double pp = a * (1.0 - e * e);                       // semi-latus rectum (a < 0 past escape)
  if (atmo > 0 && k.periapsis < atmo && !(k.altValid && k.altitude < atmo) && e > 1e-6 && pp > 0) {
    const double re = R + atmo;
    double c = (pp / re - 1.0) / e;
    if (c >= -1.0 && c <= 1.0) {
      const double nu = acos(c);                             // 0 … π: the crossing is at −ν
      const double tBeforePe = fabs(meanFromTrue(nu, e)) / meanMotion(mu, a);
      const double t = (double)k.timeToPe - tBeforePe;
      if (t >= 0) fCount((float)t, p.text[E_IN], 24);
      const float v = visViva(mu, re, a);
      fSpeed(v, p.text[E_SPEED], 24);
      if (v > 0) {
        double cg = sqrt(mu * pp) / (re * v); if (cg > 1) cg = 1;
        snprintf(p.text[E_ANGLE], 24, "%.1f\xB0", -acos(cg) * 180.0 / M_PI);
      }
    }
  }
  if (e < 1.0 && a > 0) {                                    // a burn at Ap to put Pe at TGT Pe
    const double rA = a * (1.0 + e), rP = R + g_tgtPe;
    if (rP > 0) fSpeed((float)(visViva(mu, rA, (rA + rP) / 2.0) - visViva(mu, rA, a)), p.text[E_DV], 24, true);
  }
}

/* P23 SURFACE: the ground below. IMPACT IN at the present descent rate; FREE FALL and
   IMPACT SPD with the body's surface gravity and no thrust or drag, which is the worst
   case a lander has to beat. */
static void computeSurface(Prog &p, const KspData &k, const BodyInfo *b) {
  setAll(p, S_N, "---");
  p.has = k.altValid || k.velValid;
  if (!p.has) return;
  const double g = b ? b->mu / (b->radius * b->radius) : 0;
  if (b) snprintf(p.text[S_GRAV], 24, "%.2f m/s\xB2", g);
  if (k.rotValid) fDeg(fmodf(k.srfVelHeading + 360.0f, 360.0f), p.text[S_TRACK], 24);
  if (k.altValid) { fDist(k.radarAlt, p.text[S_RADAR], 24); fDist(k.altitude, p.text[S_ALT], 24); }
  if (!k.velValid) return;
  const float vv = k.verticalVel, h = sqrtf(fmaxf(0.0f, k.surfaceVel * k.surfaceVel - vv * vv));
  fSpeed(vv, p.text[S_VVRT], 24, true);
  fSpeed(h, p.text[S_GND], 24);
  fSpeed(k.surfaceVel, p.text[S_SRF], 24);
  if (!k.altValid) return;
  const double hgt = k.radarAlt > 0 ? k.radarAlt : 0, down = -vv;
  if (down > 0.1) fCount((float)(hgt / down), p.text[S_IMPACT], 24);
  else snprintf(p.text[S_IMPACT], 24, "NOT DESCENDING");
  if (g > 0) {
    const double vimp = sqrt(down * down + 2.0 * g * hgt);
    fCount((float)((vimp - down) / g), p.text[S_FALL], 24);
    fSpeed((float)sqrt(vimp * vimp + (double)h * h), p.text[S_ISPEED], 24);
  }
}

/* P24 DELTA-V: what the vessel has against what the orbit asks: circularising at Ap,
   the node, escape from here. A negative AFTER is a shortfall. */
static void computeDeltaV(Prog &p, const KspData &k, const BodyInfo *b) {
  setAll(p, D_N, "---");
  p.has = k.dvValid || k.burnValid;
  if (!p.has) return;
  if (k.burnValid) { fDur(k.stageBurn, p.text[D_SBURN], 24); fDur(k.totalBurn, p.text[D_TBURN], 24); }
  if (!k.dvValid) return;
  fSpeed(k.stageDv, p.text[D_STAGE], 24);
  fSpeed(k.totalDv, p.text[D_TOTAL], 24);
  if (b && k.apsValid && k.orbValid && k.sma > 0 && k.eccentricity < 1.0f) {
    const double rA = b->radius + k.apoapsis;
    const float c = fabsf((float)(sqrt(b->mu / rA) - visViva(b->mu, rA, k.sma)));
    fSpeed(c, p.text[D_CIRC], 24);
    fSpeed(k.totalDv - c, p.text[D_AFTER_CIRC], 24, true);
  }
  if (k.nodeValid) { fSpeed(k.nodeDv, p.text[D_NODE], 24); fSpeed(k.totalDv - k.nodeDv, p.text[D_AFTER_NODE], 24, true); }
  else snprintf(p.text[D_NODE], 24, "NO NODE");
  if (b && k.altValid && k.velValid) {
    const double esc = sqrt(2.0 * b->mu / (b->radius + k.altitude)) - k.orbitalVel;
    if (esc > 0) fSpeed((float)esc, p.text[D_ESCAPE], 24); else snprintf(p.text[D_ESCAPE], 24, "ESCAPING");
  }
}

/* P42 PLANE CHANGE, two references (owner, 2026-12-26):
   REF EQUATOR: to TGT INC, at the equatorial AN (argument of latitude 0) or DN (180°),
   from the orbit's elements.
   REF TARGET: into the target's plane, at the relative AN or DN. Simpit sends no target
   orbit, so its plane comes from what it does send, all in the vessel's local frame
   (east, north, up, kept in that order so the cross products are right-handed): the target's direction and distance, and the relative velocity
   (the vessel's less the target's, KSP ship_tgtVelocity), with the vessel's own orbital
   velocity and altitude. r × v for each gives the two orbit normals; their cross
   product is the line of nodes. Good while both orbit the same body.
   Either way: the time to each node from the mean anomalies; the burn rotates the
   horizontal velocity there, h / r, by the change: Δv = 2 (h / r) sin(|Δi| / 2); its
   direction is the normal component of (new − old velocity). Elliptic orbits only. */
static void v3(double x, double y, double z, double *o) { o[0] = x; o[1] = y; o[2] = z; }
static double dot3(const double *a, const double *b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static void cross3(const double *a, const double *b, double *o) { v3(a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0], o); }
static double unit3(double *a) { double n = sqrt(dot3(a, a)); if (n > 0) for (int i = 0; i < 3; i++) a[i] /= n; return n; }
static void navDir(float hdgDeg, float pitchDeg, double *o) {     // (east, north, up): right-handed
  const double h = hdgDeg * M_PI / 180.0, p = pitchDeg * M_PI / 180.0;
  v3(cos(p) * sin(h), cos(p) * cos(h), sin(p), o);
}

static void computePlane(Prog &p, const KspData &k, const BodyInfo *b) {
  g_pl.ok = false;
  setAll(p, I_N, "---");
  snprintf(p.text[I_REF], 24, "%s", g_planeTgt ? "TARGET" : "EQUATOR");
  if (!g_planeTgt) snprintf(p.text[I_TGT], 24, "%.1f\xB0", (double)g_tgtInc);
  p.has = k.orbValid;
  if (!p.has) return;
  if (!b || k.eccentricity >= 1.0f || k.sma <= 0) { if (!g_planeTgt) fDeg(k.inclination, p.text[I_INC], 24); return; }
  const double e = k.eccentricity, a = k.sma, mu = b->mu, pp = a * (1.0 - e * e), n = meanMotion(mu, a);
  const double mNow = meanFromTrue(k.trueAnomaly, e);
  double nuNode[2], di, normalSign[2];          // the two nodes' true anomalies; the change, deg; +1 NORMAL
  const char *name[2];
  if (!g_planeTgt) {
    di = g_tgtInc - k.inclination;
    fDeg(k.inclination, p.text[I_INC], 24);
    const double w = k.argPe * M_PI / 180.0;
    nuNode[0] = -w; nuNode[1] = M_PI - w; name[0] = "AN"; name[1] = "DN";
    normalSign[0] = di > 0 ? 1 : -1; normalSign[1] = -normalSign[0];   // raising: NORMAL at the AN
  } else {
    if (!k.hasTarget) { snprintf(p.text[I_NODE], 24, "NO TARGET"); return; }
    if (!(k.tgtValid && k.rotValid && k.velValid && k.altValid)) return;
    double rv[3], vv[3], d[3], vr[3], rt[3], vt[3], hv[3], ht[3], nl[3];
    v3(0, 0, b->radius + k.altitude, rv);
    navDir(k.obtVelHeading, k.obtVelPitch, vv); for (double &c : vv) c *= k.orbitalVel;
    navDir(k.tgtHeading, k.tgtPitch, d);
    navDir(k.tgtVelHeading, k.tgtVelPitch, vr);
    for (int i = 0; i < 3; i++) { rt[i] = rv[i] + k.tgtDistance * d[i]; vt[i] = vv[i] - k.tgtSpeed * vr[i]; }
    cross3(rv, vv, hv); cross3(rt, vt, ht);
    if (unit3(hv) == 0 || unit3(ht) == 0) return;
    double c = dot3(hv, ht); if (c > 1) c = 1; if (c < -1) c = -1;
    di = -acos(c) * 180.0 / M_PI;                 // to zero the relative inclination
    snprintf(p.text[I_INC], 24, "%.2f\xB0 REL", -di);
    cross3(hv, ht, nl);
    if (unit3(nl) < 1e-6) { snprintf(p.text[I_CHANGE], 24, "%+.1f\xB0", di); snprintf(p.text[I_BURN], 24, "NONE"); return; }
    double rh[3] = { rv[0], rv[1], rv[2] }; unit3(rh);
    for (int s = 0; s < 2; s++) {
      double nd[3] = { nl[0] * (s ? -1 : 1), nl[1] * (s ? -1 : 1), nl[2] * (s ? -1 : 1) }, x[3], vdir[3];
      cross3(rh, nd, x);
      nuNode[s] = k.trueAnomaly + atan2(dot3(hv, x), dot3(rh, nd));   // the angle ahead, in the direction of motion
      cross3(hv, nd, vdir);
      name[s] = dot3(vdir, ht) > 0 ? "AN" : "DN";                     // crossing the target's plane upward
      double hx[3]; cross3(hv, ht, hx);
      normalSign[s] = dot3(nd, hx) > 0 ? 1 : -1;
    }
  }
  snprintf(p.text[I_CHANGE], 24, "%+.1f\xB0", di);
  double t[2], dv[2];
  for (int i = 0; i < 2; i++) {
    t[i] = wrap2pi(meanFromTrue(wrap2pi(nuNode[i] + M_PI) - M_PI, e) - mNow) / n;
    const double r = pp / (1.0 + e * cos(nuNode[i]));
    dv[i] = 2.0 * sqrt(mu * pp) / r * sin(fabs(di) * M_PI / 360.0);
  }
  const int nx = t[0] <= t[1] ? 0 : 1;
  snprintf(p.text[I_NODE], 24, "%s%s", name[nx], g_planeTgt ? " (TGT)" : "");
  g_pl.ok = true; g_pl.change = (float)di; g_pl.next = (uint8_t)nx; g_pl.tNext = (float)t[nx];
  for (int i = 0; i < 2; i++) { g_pl.nuNode[i] = (float)nuNode[i]; g_pl.name[i] = name[i]; }
  g_pl.dir = fabs(di) < 0.05 ? 0 : (normalSign[nx] > 0 ? 1 : -1);
  fCount((float)t[nx], p.text[I_IN], 24);
  { const double r = pp / (1.0 + e * cos(nuNode[nx])); fSpeed((float)(sqrt(mu * pp) / r), p.text[I_SPEED], 24); }
  fSpeed((float)dv[nx], p.text[I_DV], 24);
  if (fabs(di) < 0.05) snprintf(p.text[I_BURN], 24, "NONE");
  else snprintf(p.text[I_BURN], 24, "%s", normalSign[nx] > 0 ? "NORMAL" : "ANTI-NORMAL");
  char o[24]; fSpeed((float)dv[1 - nx], o, sizeof o);
  snprintf(p.text[I_OTHER], 24, "%s %s", name[1 - nx], o);
}

static void computeTransfer(Prog &p, const KspData &k, const BodyInfo *b) {
  g_tx.ok = false;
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
    g_tx = { true, false, r1, r2, b->radius, NAN, "", "" };
    snprintf(g_tx.centre, sizeof g_tx.centre, "%s", b->name);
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
    g_tx = { true, false, r1, d.sma, b->radius, (float)phaseAngle(b->mu, r1, d.sma), "", "" };
    snprintf(g_tx.centre, sizeof g_tx.centre, "%s", b->name); snprintf(g_tx.dest, sizeof g_tx.dest, "%s", d.name);
  } else {                                           // another planet: ejection from this orbit
    const BodyInfo *sun = &BODIES[0];
    double R1 = b->sma, R2 = d.sma;
    double vinf = fabs(hohmannDv1(sun->mu, R1, R2));
    double dv = sqrt(vinf * vinf + 2 * b->mu / r1) - sqrt(b->mu / r1);
    fSpeed((float)dv, p.text[T_BURN1], 24, true);
    fSpeed((float)dv, p.text[T_TOTAL], 24);
    fDur((float)hohmannTime(sun->mu, R1, R2), p.text[T_TIME], 24);
    fDeg((float)phaseAngle(sun->mu, R1, R2), p.text[T_PHASE], 24);
    g_tx = { true, true, R1, R2, sun->radius, (float)phaseAngle(sun->mu, R1, R2), "", "" };
    snprintf(g_tx.centre, sizeof g_tx.centre, "%s", b->name); snprintf(g_tx.dest, sizeof g_tx.dest, "%s", d.name);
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
    case 22: computeEntry(p, k, b); break;
    case 23: computeSurface(p, k, b); break;
    case 24: computeDeltaV(p, k, b); break;
    case 40: computeTransfer(p, k, live ? b : nullptr); break;
    case 41: computeTarget(p, k); break;
    case 42: computePlane(p, k, b); break;
  }
}


/* The rendezvous rows (0.10.0). CIRC: §2.2's rule, as the master's bpCircRule. MATCH:
   the target's plane as P42 REF TARGET finds it, its two nodes, the sooner one, and the
   burn at each. KILL REL: the straight-line closest approach, the target's offset r and
   its velocity relative to the vessel v (the opposite of KSP's ship_tgtVelocity):
   t = −(r·v)/|v|², d = |r + v t|; FAR past 1/8 of the period, OPENING at t ≤ 0. */
static ProgRdv g_rdv;
const ProgRdv &progRdv() { return g_rdv; }

static void computeRdv(const KspData &k, const BodyInfo *b) {
  ProgRdv &g = g_rdv;
  memset(&g, 0, sizeof g);
  g.tCa = g.dCa = NAN;
  if (!(k.connected && k.flightScene) || !b) return;
  g.safeAlt = progSafeAlt(b->name);
  if (k.apsValid && k.orbValid) {
    const bool hyper = k.eccentricity >= 1.0f || k.sma <= 0;
    g.circOk = true;
    g.apOk = !hyper; g.peOk = k.periapsis >= g.safeAlt;
    g.circRule = hyper ? 2 : !g.peOk ? 1 : (k.timeToAp <= k.timeToPe ? 1 : 2);
    g.circAlt[1] = k.apoapsis; g.circAlt[2] = k.periapsis;
  }
  if (!(k.hasTarget && k.tgtValid && k.rotValid && k.velValid && k.altValid)) return;
  double d[3], vr[3], rel[3];
  navDir(k.tgtHeading, k.tgtPitch, d);
  navDir(k.tgtVelHeading, k.tgtVelPitch, vr);
  for (int i = 0; i < 3; i++) rel[i] = -k.tgtSpeed * vr[i];
  // KILL REL
  const double v2 = dot3(rel, rel);
  if (v2 > 1e-6) {
    double r[3]; for (int i = 0; i < 3; i++) r[i] = k.tgtDistance * d[i];
    const double t = -dot3(r, rel) / v2;
    double m[3]; for (int i = 0; i < 3; i++) m[i] = r[i] + rel[i] * t;
    g.killOk = true; g.tCa = (float)t; g.dCa = (float)sqrt(dot3(m, m));
    g.killOpening = t <= 0;
    g.killFar = k.orbValid && k.period > 0 && t > k.period / 8.0f;
  }
  // MATCH: the two planes
  if (!k.orbValid || k.eccentricity >= 1.0f || k.sma <= 0) return;
  double rv[3], vv[3], rt[3], vt[3], hv[3], ht[3], nl[3];
  v3(0, 0, b->radius + k.altitude, rv);
  navDir(k.obtVelHeading, k.obtVelPitch, vv); for (double &c : vv) c *= k.orbitalVel;
  for (int i = 0; i < 3; i++) { rt[i] = rv[i] + k.tgtDistance * d[i]; vt[i] = vv[i] + rel[i]; }
  cross3(rv, vv, hv); cross3(rt, vt, ht);
  if (unit3(hv) == 0 || unit3(ht) == 0) return;
  {
    const double rt2 = sqrt(dot3(rt, rt)), en = dot3(vt, vt) / 2 - b->mu / rt2;
    if (en >= 0) return;                                // the target not in a closed orbit here
    double c[3]; cross3(rv, rt, c);
    g.r1 = (float)sqrt(dot3(rv, rv)); g.tgtSma = (float)(-b->mu / (2 * en));
    g.phase = (float)(wrap2pi(atan2(dot3(c, hv), dot3(rv, rt))) * 180.0 / M_PI);
  }
  cross3(hv, ht, nl);
  const double sn = unit3(nl);
  g.relInc = (float)(atan2(sn, dot3(hv, ht)) * 180.0 / M_PI);
  g.planeOk = true;
  const double e = k.eccentricity, a = k.sma, mu = b->mu, pp = a * (1.0 - e * e), n = meanMotion(mu, a);
  const double mNow = meanFromTrue(k.trueAnomaly, e);
  double rh[3] = { rv[0], rv[1], rv[2] }; unit3(rh);
  if (sn < 1e-9) { g.nearNode = 1; return; }
  for (int s = 0; s < 2; s++) {
    double nd[3] = { nl[0] * (s ? -1 : 1), nl[1] * (s ? -1 : 1), nl[2] * (s ? -1 : 1) }, x[3], vdir[3];
    cross3(rh, nd, x);
    const double nu = k.trueAnomaly + atan2(dot3(hv, x), dot3(rh, nd));
    cross3(hv, nd, vdir);
    const int which = dot3(vdir, ht) > 0 ? 1 : 2;       // crossing the target's plane upward: the AN
    const double t = wrap2pi(meanFromTrue(wrap2pi(nu + M_PI) - M_PI, e) - mNow) / n;
    const double r = pp / (1.0 + e * cos(nu));
    g.nodeNu[which] = (float)wrap2pi(nu);
    g.nodeT[which] = (float)t;
    g.nodeDv[which] = (float)(2.0 * sqrt(mu * pp) / r * sin(g.relInc * M_PI / 360.0));
  }
  g.nearNode = g.nodeT[1] <= g.nodeT[2] ? 1 : 2;
}

void progService() {
  uint32_t now = millis();
  if (!g_first && now - g_lastMs < PROG_REFRESH_MS) return;
  g_first = false; g_lastMs = now;
  for (uint8_t i = 0; i < NPROGS; i++) if (!g_p[i].held) compute(i);
  computeRdv(ksp(), body(ksp().soi));               // the rendezvous rows: never held (autopilot pages)
}

/*-------------------------------------------------------------------------------------
  Keys
-------------------------------------------------------------------------------------*/
RowState progRowState(uint8_t program, uint8_t row) {
  RowState s{}; s.engaged = -1;
  if (program == 40) {
    if (row == T_MODE) { s.engaged = g_toBody; s.text = g_toBody ? "BODY" : "ALT"; }
    if (row == T_ALT)  { s.hasValue = true; s.value = g_tgtAlt; }
    if (row == T_BODY) { s.engaged = g_dest >= 0; s.text = g_toBody ? (g_dest >= 0 ? BODIES[g_dest].name : "NONE") : "-"; }
  }
  if (program == 22 && row == E_TGT_PE) { s.hasValue = true; s.value = g_tgtPe; }
  if (program == 42 && row == I_TGT && !g_planeTgt) { s.hasValue = true; s.value = g_tgtInc; }
  if (program == 42 && row == I_REF) { s.engaged = g_planeTgt; s.text = g_planeTgt ? "TARGET" : "EQUATOR"; }
  return s;
}

void progSet(uint8_t program, uint8_t row, float v) {
  if (program == 40 && row == T_ALT) { g_tgtAlt = v; g_toBody = false; }
  if (program == 22 && row == E_TGT_PE) g_tgtPe = v;
  if (program == 42 && row == I_TGT)    g_tgtInc = v;
  int8_t i = idx(program);
  if (i >= 0) compute((uint8_t)i);                  // at once, held or not: the pilot asked
}

void progPro(uint8_t program, uint8_t row) {
  if (program == 42 && row == I_REF) { g_planeTgt = !g_planeTgt; compute((uint8_t)idx(42)); return; }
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
