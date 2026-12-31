/***************************************************************************************
   recorder.cpp — the flight recorder (recorder.h; Expansion_Flight_Recorder.md 0.3).
****************************************************************************************/
#include "recorder.h"
#include "rec_store.h"
#include "simpit_link.h"
#include "ap_frames.h"
#include "programs.h"
#include "dsky.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <strings.h>
#if !defined(KCM_HOST)
#include <time.h>                                   // rtc_get() is the Teensy core's
#endif

// KSP's Vessel.Situations, as Simpit sends them; FLIGHT_STATUS flag bits
static const uint8_t SIT_LANDED = 0x01, SIT_SPLASHED = 0x02, SIT_PRELAUNCH = 0x04, SIT_FLYING = 0x08,
                     SIT_SUBORBITAL = 0x10, SIT_ORBITING = 0x20, SIT_ESCAPING = 0x40, SIT_DOCKED = 0x80;
static const uint8_t FS_EVA = 0x02, FS_ATMO_TW = 0x08;
static bool grounded(uint8_t s) { return s & (SIT_LANDED | SIT_SPLASHED | SIT_PRELAUNCH); }
static const char *sitName(uint8_t s) {
  if (s & SIT_LANDED) return "LANDED";
  if (s & SIT_SPLASHED) return "SPLASHED";
  if (s & SIT_PRELAUNCH) return "PRELAUNCH";
  if (s & SIT_ORBITING) return "ORBITING";
  if (s & SIT_ESCAPING) return "ESCAPING";
  if (s & SIT_SUBORBITAL) return "SUB-ORBITAL";
  if (s & SIT_FLYING) return "FLYING";
  if (s & SIT_DOCKED) return "DOCKED";
  return "?";
}

/*-------------------------------------------------------------------------------------
  RAM copies (§5): in the Teensy's second RAM bank, which is not zeroed at boot, so
  everything is cleared at the start of each flight
-------------------------------------------------------------------------------------*/
struct Pair { float mn, mx; };
static const uint16_t WHOLE_N = 512, RECENT_N = 300, RECENT_PER = 10;   // 300 pairs × 2 s = 10 minutes
static const uint16_t PROF_N = 512, EV_N = 200, TD_PRE = 100, TD_POST = 10;

struct Whole  { uint16_t n, per, acc; float t[WHOLE_N]; Pair p[L_COUNT][WHOLE_N]; };
struct Recent { uint16_t start, n, acc; float t[RECENT_N]; Pair p[L_COUNT][RECENT_N]; };
struct Prof   { uint16_t n, stride, skip; uint8_t pend; bool live; float ref; RecPoint pts[PROF_N]; };
struct TdSample { float t, vv, hs, g; };

DMAMEM static Whole    g_whole;
DMAMEM static Recent   g_recent;
DMAMEM static Prof     g_prof[RP_COUNT];
DMAMEM static RecEvent g_ev[EV_N];
DMAMEM static uint8_t  g_ring[16384];               // the card's write buffer (§7)
static const size_t RING = sizeof g_ring;

enum : uint8_t { PH_ASCENT = 0, PH_ORBIT, PH_TRANSFER, PH_DESCENT, PH_SURFACE, PH_COUNT };
static const char *const PH_NAME[PH_COUNT] = { "ASC", "ORB", "TRN", "DES", "SRF" };

struct Peaks {
  float maxAlt; char maxAltBody[16];
  float maxSrfAtmo, maxOrb, maxMach, maxG, maxGT, maxQ, maxQAlt, maxQSpd; float maxHeat;
  bool  inserted; float insAp, insPe;
  float dvUsed[PH_COUNT], phaseT[PH_COUNT];
  uint16_t stages;
  char  bodies[6][16]; uint8_t nBodies;
  bool  td; float tdVs, tdHs, tdG;
};

static struct State {
  bool     active, have, eva, switching;
  uint32_t number, ramNumber;
  uint32_t lastMs, switchMs, lastSampleMs, lastFlushMs, lastSummaryMs;
  double   tm;                                       // mission time, s (§4)
  float    tr;                                       // real time, s
  char     vessel[32], armed[32];
  uint8_t  end, card;
  uint32_t stamp, dropped, stalls;
  bool     flushSoon;
  // the previous sample
  bool     havePrev; float prevT; uint8_t prevSit; char prevSoi[16]; bool prevInAtmo; uint8_t prevStage;
  float    prevTotalDv, prevRadar; uint8_t prevAp[5], prevOrbPhase; bool prevApSeen;
  // phases
  uint16_t negVs;
  float    downE, downN, downrange;
  float    qPeak, qPeakAlt, qPeakSpd; bool qLogged;
  bool     tdPending; float tdT, tdG; uint8_t tdPost;
  TdSample tdRing[TD_PRE]; uint8_t tdHead, tdCount;
  uint16_t evStart, evCount;
  uint32_t marks;
  uint8_t  view; bool recent;
  uint32_t sceneStatusRx, sceneNameRx; bool sceneFresh;   // the counts when the scene began; both moved on
  // the write buffer
  size_t   rHead, rTail, rUsed, curLeft; uint8_t curFile; uint8_t hdrGot; uint8_t hdr[3];
} g;
static Peaks g_pk;

/*-------------------------------------------------------------------------------------
  Small things
-------------------------------------------------------------------------------------*/
void recTimeText(float t, char *buf, size_t n) {
  if (t < 0) t = 0;
  unsigned long s = (unsigned long)t, h = s / 3600, m = (s / 60) % 60, sec = s % 60;
  if (h) snprintf(buf, n, "T+%lu:%02lu:%02lu", h, m, sec);
  else snprintf(buf, n, "T+%02lu:%02lu", m, sec);
}

// 84,210 m style, the pages' look
static void grouped(float v, int dec, char *buf, size_t n) {
  if (isnan(v)) { snprintf(buf, n, "---"); return; }
  char raw[32]; snprintf(raw, sizeof raw, "%.*f", dec, (double)v);
  const char *dot = strchr(raw, '.');
  const char *d = raw + (raw[0] == '-' ? 1 : 0);
  size_t intLen = (size_t)((dot ? dot : raw + strlen(raw)) - d), o = 0;
  if (d != raw && o + 1 < n) buf[o++] = '-';
  for (size_t i = 0; i < intLen && o + 2 < n; i++) {
    buf[o++] = d[i];
    size_t left = intLen - i - 1;
    if (left && left % 3 == 0) buf[o++] = ',';
  }
  for (const char *p = dot; p && *p && o + 1 < n; p++) buf[o++] = *p;
  buf[o] = 0;
}

static float warpRate(const KspData &k) {
  static const float RAILS[] = { 1, 5, 10, 50, 100, 1000, 10000, 100000 }, PHYS[] = { 1, 2, 3, 4 };
  if (k.flightFlags & FS_ATMO_TW) return PHYS[k.warp < 4 ? k.warp : 3];
  return RAILS[k.warp < 8 ? k.warp : 7];
}

float recAtmoTop() { float a = progAtmosphere(ksp().soi); return a > 0 ? a : 0; }

/*-------------------------------------------------------------------------------------
  The card's write buffer (§7): records of [file, length lo, length hi, text], written
  from loop() in pieces of at most 512 bytes
-------------------------------------------------------------------------------------*/
static void ringByte(uint8_t b) { g_ring[g.rHead] = b; g.rHead = (g.rHead + 1) % RING; g.rUsed++; }
static bool ringPut(uint8_t file, const char *s) {
  if (g.card != RCARD_OK) return false;
  size_t n = strlen(s);
  if (n + 3 > RING - g.rUsed) return false;
  ringByte(file); ringByte((uint8_t)(n & 0xFF)); ringByte((uint8_t)(n >> 8));
  for (size_t i = 0; i < n; i++) ringByte((uint8_t)s[i]);
  return true;
}
static void ringDrain(size_t budget) {
  size_t done = 0;
  while (done < budget && g.card == RCARD_OK && (g.curLeft || g.rUsed)) {
    if (!g.curLeft) {                                // the next record's header
      uint8_t h[3];
      for (uint8_t i = 0; i < 3; i++) { h[i] = g_ring[g.rTail]; g.rTail = (g.rTail + 1) % RING; g.rUsed--; }
      g.curFile = h[0]; g.curLeft = (size_t)h[1] | ((size_t)h[2] << 8);
      continue;
    }
    size_t run = g.curLeft;
    if (run > budget - done) run = budget - done;
    if (run > RING - g.rTail) run = RING - g.rTail;
    size_t w = rsWrite(g.curFile, g_ring + g.rTail, run);
    g.rTail = (g.rTail + w) % RING; g.rUsed -= w; g.curLeft -= w; done += w;
    if (w == 0) { if (++g.stalls > 200) g.card = RCARD_FAILED; return; }
    g.stalls = 0;
    if (w < run) return;                             // a slow card: the rest next loop
  }
}

/*-------------------------------------------------------------------------------------
  Events (§6)
-------------------------------------------------------------------------------------*/
static void event(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void event(const char *fmt, ...) {
  char t[44];
  va_list ap; va_start(ap, fmt); vsnprintf(t, sizeof t, fmt, ap); va_end(ap);
  for (char *c = t; *c; c++) if (*c == ',') *c = ' ';   // the CSV's separator
  uint16_t i;
  if (g.evCount < EV_N) i = (uint16_t)((g.evStart + g.evCount++) % EV_N);
  else { i = g.evStart; g.evStart = (uint16_t)((g.evStart + 1) % EV_N); }   // RAM keeps the newest; the card has all
  g_ev[i].t = (float)g.tm;
  snprintf(g_ev[i].text, sizeof g_ev[i].text, "%s", t);
  char line[80]; snprintf(line, sizeof line, "%.1f,%.1f,%s\n", g.tm, (double)g.tr, t);
  if (!ringPut(RS_EVENTS, line) && g.card == RCARD_OK) g.dropped++;
  g.flushSoon = true;
  g.stamp++;
}
uint16_t recEventCount() { return g.evCount; }
const RecEvent &recEvent(uint16_t i) { return g_ev[(g.evStart + i) % EV_N]; }

/*-------------------------------------------------------------------------------------
  Graphs and profiles in RAM
-------------------------------------------------------------------------------------*/
static void pairMerge(Pair &p, float v) {
  if (isnan(v)) return;
  if (isnan(p.mn)) { p.mn = p.mx = v; return; }
  if (v < p.mn) p.mn = v;
  if (v > p.mx) p.mx = v;
}
static void wholeAdd(float t, const float *v) {
  Whole &w = g_whole;
  if (w.acc == 0) {
    if (w.n == WHOLE_N) {                            // full: neighbours merged, the time per pair doubles
      for (uint16_t i = 0; i < WHOLE_N / 2; i++) {
        w.t[i] = w.t[2 * i];
        for (uint8_t l = 0; l < L_COUNT; l++) {
          Pair a = w.p[l][2 * i];
          const Pair &b = w.p[l][2 * i + 1];
          if (!isnan(b.mn)) { pairMerge(a, b.mn); pairMerge(a, b.mx); }
          w.p[l][i] = a;
        }
      }
      w.n = WHOLE_N / 2; w.per *= 2;
    }
    w.t[w.n] = t;
    for (uint8_t l = 0; l < L_COUNT; l++) w.p[l][w.n] = { NAN, NAN };
  }
  for (uint8_t l = 0; l < L_COUNT; l++) pairMerge(w.p[l][w.n], v[l]);
  if (++w.acc >= w.per) { w.n++; w.acc = 0; }
}
static void recentAdd(float t, const float *v) {
  Recent &r = g_recent;
  if (r.acc == 0) {
    if (r.n == RECENT_N) { r.start = (uint16_t)((r.start + 1) % RECENT_N); r.n--; }
    uint16_t i = (uint16_t)((r.start + r.n) % RECENT_N);
    r.t[i] = t;
    for (uint8_t l = 0; l < L_COUNT; l++) r.p[l][i] = { NAN, NAN };
    r.n++;
  }
  uint16_t i = (uint16_t)((r.start + r.n - 1) % RECENT_N);
  for (uint8_t l = 0; l < L_COUNT; l++) pairMerge(r.p[l][i], v[l]);
  if (++r.acc >= RECENT_PER) r.acc = 0;
}

uint16_t recPairs(bool recent) { return recent ? g_recent.n : (uint16_t)(g_whole.n + (g_whole.acc ? 1 : 0)); }
float recPairT(bool recent, uint16_t i) { return recent ? g_recent.t[(g_recent.start + i) % RECENT_N] : g_whole.t[i]; }
bool recPair(bool recent, uint8_t line, uint16_t i, float &mn, float &mx) {
  const Pair &p = recent ? g_recent.p[line][(g_recent.start + i) % RECENT_N] : g_whole.p[line][i];
  mn = p.mn; mx = p.mx;
  return !isnan(p.mn);
}

static void profStart(uint8_t p, float ref) { Prof &f = g_prof[p]; f.n = 0; f.stride = 1; f.skip = 0; f.pend = 0; f.live = true; f.ref = ref; }
static void profFlag(uint8_t p, uint8_t ev) { if (g_prof[p].live) g_prof[p].pend |= ev; }
static void profAdd(uint8_t p, RecPoint pt) {
  Prof &f = g_prof[p];
  if (!f.live) return;
  if (f.skip) { f.skip--; f.pend |= pt.flags & 0xF0; return; }
  if (f.n == PROF_N) {                               // full: every other point dropped, taken half as often
    for (uint16_t i = 0; i < PROF_N / 2; i++) {
      RecPoint a = f.pts[2 * i];
      a.flags |= f.pts[2 * i + 1].flags & 0xF0;      // an event is never dropped
      f.pts[i] = a;
    }
    f.n = PROF_N / 2; f.stride *= 2;
  }
  pt.flags |= f.pend; f.pend = 0;
  f.pts[f.n++] = pt;
  f.skip = (uint16_t)(f.stride - 1);
}
const RecPoint *recProfile(uint8_t p, uint16_t &n) { n = p < RP_COUNT ? g_prof[p].n : 0; return p < RP_COUNT ? g_prof[p].pts : nullptr; }
bool  recProfileLive(uint8_t p) { return p < RP_COUNT && g_prof[p].live; }
float recProfileRef(uint8_t p) { return p < RP_COUNT ? g_prof[p].ref : 0; }

/*-------------------------------------------------------------------------------------
  The summary file
-------------------------------------------------------------------------------------*/
static void dateText(char *b, size_t n) {
#if defined(KCM_HOST)
  snprintf(b, n, "unknown");
#else
  time_t t = (time_t)rtc_get();
  if (t < 1600000000) { snprintf(b, n, "unknown"); return; }   // the clock was never set
  struct tm tmv; gmtime_r(&t, &tmv);
  snprintf(b, n, "%04d-%02d-%02d %02d:%02d", tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min);
#endif
}
static char g_date[24];

static void indexLine(char *b, size_t n) {
  char v[32]; snprintf(v, sizeof v, "%s", g.vessel);
  for (char *c = v; *c; c++) if (*c == ',') *c = ' ';
  snprintf(b, n, "%lu,%s,%s,%.0f,%.0f,%s", (unsigned long)g.number, v, g_date, g.tm, (double)g.tr,
           g.active ? "RECORDING" : recEndName(g.end));
}

static void writeSummary() {
  if (g.card != RCARD_OK) return;
  static char s[1600];
  int o = 0;
  auto kv = [&](const char *k, const char *fmt, ...) {
    if (o >= (int)sizeof s - 80) return;
    o += snprintf(s + o, sizeof s - o, "%s = ", k);
    va_list ap; va_start(ap, fmt); o += vsnprintf(s + o, sizeof s - o, fmt, ap); va_end(ap);
    o += snprintf(s + o, sizeof s - o, "\n");
  };
  kv("flight", "%lu", (unsigned long)g.number);
  kv("vessel", "%s", g.vessel);
  kv("date", "%s", g_date);
  kv("mission_s", "%.1f", g.tm);
  kv("real_s", "%.1f", (double)g.tr);
  kv("end", "%s", g.active ? "RECORDING" : recEndName(g.end));
  kv("max_alt_m", "%.0f", (double)g_pk.maxAlt);
  kv("max_alt_body", "%s", g_pk.maxAltBody);
  kv("max_srf_speed_atmo", "%.1f", (double)g_pk.maxSrfAtmo);
  kv("max_orb_speed", "%.1f", (double)g_pk.maxOrb);
  kv("max_mach", "%.2f", (double)g_pk.maxMach);
  kv("max_g", "%.2f", (double)g_pk.maxG);
  kv("max_g_t", "%.1f", (double)g_pk.maxGT);
  kv("max_q_kpa", "%.2f", (double)g_pk.maxQ);
  kv("max_q_alt", "%.0f", (double)g_pk.maxQAlt);
  kv("max_q_speed", "%.1f", (double)g_pk.maxQSpd);
  kv("max_heat_pct", "%.0f", (double)g_pk.maxHeat);
  if (g_pk.inserted) { kv("insertion_ap", "%.0f", (double)g_pk.insAp); kv("insertion_pe", "%.0f", (double)g_pk.insPe); }
  float dv = 0; for (uint8_t i = 0; i < PH_COUNT; i++) dv += g_pk.dvUsed[i];
  kv("dv_used", "%.1f", (double)dv);
  kv("dv_ascent", "%.1f", (double)g_pk.dvUsed[PH_ASCENT]); kv("dv_orbit", "%.1f", (double)g_pk.dvUsed[PH_ORBIT]);
  kv("dv_transfer", "%.1f", (double)g_pk.dvUsed[PH_TRANSFER]); kv("dv_descent", "%.1f", (double)g_pk.dvUsed[PH_DESCENT]);
  kv("stages", "%u", g_pk.stages);
  char b[110] = ""; for (uint8_t i = 0; i < g_pk.nBodies; i++) { strncat(b, i ? ";" : "", sizeof b - strlen(b) - 1); strncat(b, g_pk.bodies[i], sizeof b - strlen(b) - 1); }
  kv("bodies", "%s", b);
  if (g_pk.td) { kv("touchdown_vs", "%.2f", (double)g_pk.tdVs); kv("touchdown_hs", "%.2f", (double)g_pk.tdHs); kv("touchdown_g", "%.2f", (double)g_pk.tdG); }
  kv("t_ascent", "%.1f", (double)g_pk.phaseT[PH_ASCENT]); kv("t_orbit", "%.1f", (double)g_pk.phaseT[PH_ORBIT]);
  kv("t_transfer", "%.1f", (double)g_pk.phaseT[PH_TRANSFER]); kv("t_descent", "%.1f", (double)g_pk.phaseT[PH_DESCENT]);
  kv("t_surface", "%.1f", (double)g_pk.phaseT[PH_SURFACE]);
  kv("marks", "%lu", (unsigned long)g.marks);
  kv("rows_dropped", "%lu", (unsigned long)g.dropped);
  if (!rsWriteSummary(g.number, s)) g.card = RCARD_FAILED;
}

/*-------------------------------------------------------------------------------------
  A flight's span (§3)
-------------------------------------------------------------------------------------*/
static const char *TRACK_HEADER =
  "t_mission,t_real,warp,situation,soi,alt,radar,v_srf,v_orb,v_vert,ias,mach,g,q,heat_pct,ap,pe,inc,ecc,"
  "stage_dv,total_dv,heading,pitch,roll,cmd_pitch,downrange,lf_pct,ox_pct,sf_pct,mono_pct,ec_pct,ap_flags\n";
static const char *EVENTS_HEADER = "t_mission,t_real,event\n";

static void startAscent() {
  profStart(RP_ASCENT, 0);
  g.downE = g.downN = g.downrange = 0;
  g.negVs = 0;
  g.qPeak = 0; g.qLogged = false;
}

static void startFlight(bool launch) {
  const KspData &k = ksp();
  memset(&g_pk, 0, sizeof g_pk);
  memset(&g_whole, 0, sizeof g_whole); g_whole.per = 1;
  memset(&g_recent, 0, sizeof g_recent);
  for (uint8_t p = 0; p < RP_COUNT; p++) { g_prof[p].n = 0; g_prof[p].live = false; g_prof[p].pend = 0; }
  g.evStart = g.evCount = 0;
  g.active = g.have = true; g.eva = g.switching = false;
  g.end = RE_NONE;
  snprintf(g.vessel, sizeof g.vessel, "%s", k.vesselName);
  g.tm = 0; g.tr = 0;
  g.lastSampleMs = millis() - REC_SAMPLE_MS;          // the first row at once
  g.lastFlushMs = g.lastSummaryMs = millis();
  g.havePrev = false; g.prevApSeen = false; g.prevOrbPhase = 0; g.tdPending = false; g.tdCount = g.tdHead = 0;
  g.marks = 0; g.dropped = 0; g.stalls = 0;
  g.rHead = g.rTail = g.rUsed = g.curLeft = 0;
  g_pk.maxQ = 0; g_pk.maxHeat = 0;
  dateText(g_date, sizeof g_date);
  // The card: room for the flight, its folder and files (§7)
  g.card = RCARD_NONE;
  if (rsBegin()) {
    g.card = RCARD_OK;
    while (rsFreeBytes() < REC_KEEP_FREE) {
      uint32_t old = rsOldest();
      if (!old) { g.card = RCARD_FULL; break; }
      rsDelete(old);
    }
  }
  if (g.card == RCARD_OK) {
    g.number = rsNextNumber();
    if (!rsOpenFlight(g.number, EVENTS_HEADER, TRACK_HEADER)) g.card = RCARD_FAILED;
    else { char l[120]; indexLine(l, sizeof l); rsIndexSet(g.number, l); }
  } else g.number = ++g.ramNumber;
  if (g.number > g.ramNumber) g.ramNumber = g.number;
  profStart(RP_ALTSPD, 0);
  if (launch) { startAscent(); event("LAUNCH"); }
  else event("RECORDING  IN FLIGHT");
}

static void endFlight(uint8_t reason) {
  g.end = reason;
  event("END  %s", recEndName(reason));
  g.active = false;
  for (uint8_t p = 0; p < RP_COUNT; p++) g_prof[p].live = false;
  if (g.card == RCARD_OK) {
    for (int i = 0; i < 2000 && (g.rUsed || g.curLeft) && g.card == RCARD_OK; i++) ringDrain(RING);
    rsFlush();
    rsCloseFlight();
    writeSummary();
    char l[120]; indexLine(l, sizeof l); rsIndexSet(g.number, l);
  }
  g.stamp++;
}

/*-------------------------------------------------------------------------------------
  One row (§5) and everything it feeds
-------------------------------------------------------------------------------------*/
static void addBody(const char *b) {
  if (!b[0]) return;
  for (uint8_t i = 0; i < g_pk.nBodies; i++) if (!strcmp(g_pk.bodies[i], b)) return;
  if (g_pk.nBodies < 6) snprintf(g_pk.bodies[g_pk.nBodies++], 16, "%s", b);
}

static void csvNum(char *&o, const char *end, float v, int dec) {
  if (o >= end - 1) return;
  int k = isnan(v) ? snprintf(o, (size_t)(end - o), ",") : snprintf(o, (size_t)(end - o), ",%.*f", dec, (double)v);
  if (k > 0) o += (k < end - o ? k : end - o - 1);
}

static void sample(uint32_t now) {
  (void)now;
  const KspData &k = ksp();
  const ApFrames &f = apFrames();
  const float tm = (float)g.tm;
  const uint8_t sit = k.situation;
  const bool gr = grounded(sit);
  const float alt = k.altValid ? k.altitude : NAN, radar = k.altValid ? k.radarAlt : NAN;
  const float vsrf = k.velValid ? k.surfaceVel : NAN, vorb = k.velValid ? k.orbitalVel : NAN, vv = k.velValid ? k.verticalVel : NAN;
  const float ias = k.airValid ? k.ias : NAN, mach = k.airValid ? k.mach : NAN, gf = k.airValid ? k.gForce : NAN;
  const float q = (k.atmoValid && k.velValid) ? 0.5f * k.airDensity * vsrf * vsrf / 1000.0f : NAN;
  const float heat = k.heatValid ? (float)k.heatPct : NAN;
  const float ap = k.apsValid ? k.apoapsis : NAN, pe = k.apsValid ? k.periapsis : NAN;
  const float inc = k.orbValid ? k.inclination : NAN, ecc = k.orbValid ? k.eccentricity : NAN;
  const float dvs = k.dvValid ? k.stageDv : NAN, dvt = k.dvValid ? k.totalDv : NAN;
  const float hdg = k.rotValid ? k.heading : NAN, pit = k.rotValid ? k.pitch : NAN, roll = k.rotValid ? k.roll : NAN;
  const bool ascFresh = f.ascent.valid && millis() - f.lastMs[0] < 1500;
  const float cmdPitch = (ascFresh && f.ascent.phase >= 1 && f.ascent.phase <= 4) ? f.ascent.cmdPitch : NAN;
  float res[KspData::RES_COUNT];
  for (uint8_t i = 0; i < KspData::RES_COUNT; i++)
    res[i] = ((k.resValid >> i) & 1) && k.resTotal[i] > 0 ? 100.0f * k.resAvail[i] / k.resTotal[i] : NAN;
  const float top = recAtmoTop();
  const bool inAtmo = top > 0 && !isnan(alt) && alt < top;
  const float hs = (k.velValid && vsrf * vsrf > vv * vv) ? sqrtf(vsrf * vsrf - vv * vv) : 0.0f;
  const float dtm = g.havePrev ? tm - g.prevT : 0.0f;

  // Downrange (§5a): the surface velocity's horizontal part along its heading, from liftoff
  if (!gr && k.rotValid && dtm > 0) {
    float h = k.srfVelHeading * (float)DEG_TO_RAD;
    g.downE += hs * sinf(h) * dtm; g.downN += hs * cosf(h) * dtm;
    g.downrange = sqrtf(g.downE * g.downE + g.downN * g.downN);
  }

  /*-- events and phases (§6) --*/
  if (g.havePrev) {
    if (strcmp(sitName(sit), sitName(g.prevSit))) {
      if (grounded(g.prevSit) && !gr) { event("LIFTOFF"); startAscent(); }
      else if ((sit & SIT_ORBITING) && !g_pk.inserted) {
        g_pk.inserted = true; g_pk.insAp = ap; g_pk.insPe = pe;
        char a[20], p[20]; grouped(ap, 0, a, sizeof a); grouped(pe, 0, p, sizeof p);
        event("ORBIT  Ap %s m  Pe %s m", a, p);
      } else event("%s", sitName(sit));
      if (gr && !grounded(g.prevSit)) {               // touchdown: the figures follow a second later
        g.tdPending = true; g.tdT = tm; g.tdPost = 0; g.tdG = isnan(gf) ? 0 : gf;
        float mvs = isnan(vv) ? 0 : vv, mhs = hs;
        for (uint8_t i = 0; i < g.tdCount; i++) {
          const TdSample &s = g.tdRing[(g.tdHead + TD_PRE - 1 - i) % TD_PRE];
          if (tm - s.t > 0.65f) break;
          if (s.vv < mvs) mvs = s.vv;
          if (s.hs > mhs) mhs = s.hs;
        }
        g_pk.tdVs = mvs; g_pk.tdHs = mhs;
        profStart(RP_TOUCHDOWN, 0);
        for (uint8_t i = 0; i < g.tdCount; i++) {
          const TdSample &s = g.tdRing[(g.tdHead + TD_PRE - g.tdCount + i) % TD_PRE];
          profAdd(RP_TOUCHDOWN, { s.t - tm, s.vv, s.hs, s.g, 0 });
        }
        profFlag(RP_LANDING, RPF_EV_TOUCH);
        if (g_prof[RP_LANDING].live) profAdd(RP_LANDING, { isnan(radar) ? 0 : radar, isnan(vv) ? 0 : vv, 0, 0, RPF_EV_TOUCH });
        g_prof[RP_LANDING].live = false;
        g_prof[RP_REENTRY].live = false;
        g_prof[RP_ASCENT].live = false;
      }
    }
    if (strcmp(k.soi, g.prevSoi)) { event("SOI %s", k.soi); addBody(k.soi); }
    else if (top > 0 && inAtmo != g.prevInAtmo) {
      if (inAtmo) {
        event("ATMO ENTRY");
        if (!isnan(vsrf) && vsrf > 1000) profStart(RP_REENTRY, top);
      } else { event("ATMO EXIT"); profFlag(RP_ASCENT, RPF_EV_ATMO); }
    }
    if (k.stage < g.prevStage) { g_pk.stages++; event("STAGE %u", k.stage); profFlag(RP_ASCENT, RPF_EV_STAGE); }
    // A/P (the summary frame): each autopilot's engage and disconnect, with the reason
    if (f.summary.valid && millis() - f.lastMs[5] < 1500) {
      static const char *const AP[] = { "ASCENT", "AIRCRAFT", "ROVER", "ORBITAL", "LANDING" };
      const uint8_t cur[5] = { f.summary.ascent, f.summary.aircraft, f.summary.rover, f.summary.orbital, f.summary.landing };
      const struct { bool valid; uint8_t reason, age; } why[5] = {
        { false, 0, 0 }, { f.aircraft.valid, f.aircraft.reason, f.aircraft.reasonAge }, { f.rover.valid, f.rover.reason, f.rover.reasonAge },
        { f.orbital.valid, f.orbital.reason, f.orbital.reasonAge }, { f.landing.valid, f.landing.reason, f.landing.reasonAge } };
      for (uint8_t i = 0; i < 5; i++) {
        bool on = cur[i] != 0, was = g.prevApSeen && g.prevAp[i] != 0;
        if (on && !was) event("%s A/P ON", AP[i]);
        else if (!on && was) {
          bool r = why[i].valid && why[i].reason && why[i].reason != HP_REASON_PILOT && why[i].age <= 3;
          if (r) event("%s A/P OFF  %s", AP[i], dskyReasonLabel(why[i].reason));
          else event("%s A/P OFF", AP[i]);
        }
        g.prevAp[i] = cur[i];
      }
      g.prevApSeen = true;
    }
    // P30's burns
    if (f.orbital.valid && millis() - f.lastMs[3] < 1500) {
      char d[20];
      if (f.orbital.phase == BP_PHASE_BURN && g.prevOrbPhase != BP_PHASE_BURN) { grouped(f.orbital.dvTotal, 1, d, sizeof d); event("BURN START  %s m/s", d); }
      if (g.prevOrbPhase == BP_PHASE_BURN && f.orbital.phase != BP_PHASE_BURN) { grouped(f.orbital.dvRemaining, 1, d, sizeof d); event("BURN END  %s m/s LEFT", d); }
      g.prevOrbPhase = f.orbital.phase;
    }
  } else {
    addBody(k.soi);
    if (f.orbital.valid) g.prevOrbPhase = f.orbital.phase;
  }
  // MAX Q, once an ascent: logged when Q falls below 80 % of a peak over 5 kPa
  if (!isnan(q) && !g.qLogged && g_prof[RP_ASCENT].live) {
    if (q > g.qPeak) { g.qPeak = q; g.qPeakAlt = alt; g.qPeakSpd = vsrf; }
    if (g.qPeak > 5.0f && q < 0.8f * g.qPeak) {
      char a[20]; grouped(g.qPeakAlt, 0, a, sizeof a);
      event("MAX Q %.1f kPa  %s m  %.0f m/s", (double)g.qPeak, a, (double)g.qPeakSpd);
      g.qLogged = true; profFlag(RP_ASCENT, RPF_EV_MAXQ);
    }
  }
  // Touchdown's figures, a second on; its profile, two seconds on
  if (g.tdPending && g.tdPost < TD_POST) {
    if (g.tdPost > 0) profAdd(RP_TOUCHDOWN, { tm - g.tdT, isnan(vv) ? 0 : vv, hs, isnan(gf) ? 0 : gf, 0 });
    else profAdd(RP_TOUCHDOWN, { 0, isnan(vv) ? 0 : vv, hs, isnan(gf) ? 0 : gf, RPF_EV_TOUCH });
    if (!isnan(gf) && gf > g.tdG) g.tdG = gf;
    g.tdPost++;
    if (g.tdPost == 5) {
      g_pk.td = true; g_pk.tdG = g.tdG;
      event("TOUCHDOWN  V/S %.1f  H %.1f m/s  %.1f g", (double)g_pk.tdVs, (double)g_pk.tdHs, (double)g_pk.tdG);
    }
    if (g.tdPost == TD_POST) { g.tdPending = false; g_prof[RP_TOUCHDOWN].live = false; }
  }
  // The ascent ends in orbit, after 10 s of descent, or back on the ground
  if (g_prof[RP_ASCENT].live) {
    g.negVs = (!isnan(vv) && vv < 0) ? (uint16_t)(g.negVs + 1) : 0;
    if ((sit & SIT_ORBITING) || g.negVs >= 10000 / REC_SAMPLE_MS || gr) {
      profAdd(RP_ASCENT, { g.downrange, isnan(alt) ? 0 : alt, 0, 0, 0 });
      g_prof[RP_ASCENT].live = false;
    }
  }
  // LANDING: from descending through 5 km radar altitude; back above 5 km ends it (a wave-off)
  if (!gr && !isnan(radar) && g.havePrev) {
    if (!g_prof[RP_LANDING].live && g.prevRadar >= 5000 && radar < 5000 && !isnan(vv) && vv < 0)
      profStart(RP_LANDING, progSurfaceGravity(k.soi));
    else if (g_prof[RP_LANDING].live && radar > 5000) g_prof[RP_LANDING].live = false;
  }
  if (g_prof[RP_REENTRY].live && !isnan(vsrf) && vsrf < 250) g_prof[RP_REENTRY].live = false;

  /*-- peaks and phases --*/
  if (!isnan(alt) && alt > g_pk.maxAlt) { g_pk.maxAlt = alt; snprintf(g_pk.maxAltBody, sizeof g_pk.maxAltBody, "%s", k.soi); }
  if (inAtmo && !isnan(vsrf) && vsrf > g_pk.maxSrfAtmo) g_pk.maxSrfAtmo = vsrf;
  if (!isnan(vorb) && vorb > g_pk.maxOrb) g_pk.maxOrb = vorb;
  if (!isnan(mach) && mach > g_pk.maxMach) g_pk.maxMach = mach;
  if (!isnan(gf) && gf > g_pk.maxG) { g_pk.maxG = gf; g_pk.maxGT = tm; }
  if (!isnan(q) && q > g_pk.maxQ) { g_pk.maxQ = q; g_pk.maxQAlt = alt; g_pk.maxQSpd = vsrf; }
  if (!isnan(heat) && heat > g_pk.maxHeat) g_pk.maxHeat = heat;
  uint8_t ph = gr ? PH_SURFACE : (sit & SIT_ORBITING) ? PH_ORBIT : (sit & SIT_ESCAPING) ? PH_TRANSFER
             : g_prof[RP_ASCENT].live ? PH_ASCENT : PH_DESCENT;
  g_pk.phaseT[ph] += dtm;
  if (g.havePrev && !isnan(dvt) && !isnan(g.prevTotalDv)) {
    float used = g.prevTotalDv - dvt;
    if (used > 0.05f && used < 3000.0f) g_pk.dvUsed[ph] += used;
  }

  /*-- the RAM copies --*/
  float v[L_COUNT];
  v[L_ALT] = alt; v[L_RADAR] = (!isnan(radar) && radar < 5000) ? radar : NAN;
  v[L_VSRF] = vsrf; v[L_VORB] = vorb; v[L_VVERT] = vv; v[L_AP] = ap; v[L_PE] = pe; v[L_MACH] = mach;
  v[L_PITCH] = pit; v[L_CMDPITCH] = cmdPitch; v[L_G] = gf; v[L_Q] = q; v[L_HEAT] = heat;
  v[L_LF] = res[KspData::RES_LF]; v[L_OX] = res[KspData::RES_OX]; v[L_SF] = res[KspData::RES_SF];
  v[L_MONO] = res[KspData::RES_MONO]; v[L_EC] = res[KspData::RES_EC]; v[L_DVSTG] = dvs; v[L_DVTOT] = dvt;
  wholeAdd(tm, v);
  recentAdd(tm, v);
  if (g_prof[RP_ASCENT].live) profAdd(RP_ASCENT, { g.downrange, isnan(alt) ? 0 : alt, 0, 0, 0 });
  if (!gr && !isnan(alt) && !isnan(vsrf) && (top > 0 ? alt < top : alt < 20000))
    profAdd(RP_ALTSPD, { vsrf, alt, 0, 0, (uint8_t)((!isnan(vv) && vv < 0) ? RPF_DESC : 0) });
  if (g_prof[RP_LANDING].live && !isnan(radar)) profAdd(RP_LANDING, { radar, isnan(vv) ? 0 : vv, 0, 0, 0 });
  if (g_prof[RP_REENTRY].live && !isnan(alt)) profAdd(RP_REENTRY, { alt, isnan(heat) ? 0 : heat, isnan(gf) ? 0 : gf, 0, 0 });
  if (!gr) {                                          // the running 20 s before a touchdown
    g.tdRing[g.tdHead] = { tm, isnan(vv) ? 0 : vv, hs, isnan(gf) ? 0 : gf };
    g.tdHead = (uint8_t)((g.tdHead + 1) % TD_PRE);
    if (g.tdCount < TD_PRE) g.tdCount++;
  } else g.tdCount = 0;

  /*-- the row on the card --*/
  if (g.card == RCARD_OK) {
    char row[400]; char *o = row; const char *end = row + sizeof row;
    o += snprintf(o, sizeof row, "%.1f,%.1f,%u,%u,%s", g.tm, (double)g.tr, k.warp, sit, k.soi);
    csvNum(o, end, alt, 0); csvNum(o, end, radar, 0); csvNum(o, end, vsrf, 1); csvNum(o, end, vorb, 1); csvNum(o, end, vv, 1);
    csvNum(o, end, ias, 1); csvNum(o, end, mach, 2); csvNum(o, end, gf, 2); csvNum(o, end, q, 2); csvNum(o, end, heat, 0);
    csvNum(o, end, ap, 0); csvNum(o, end, pe, 0); csvNum(o, end, inc, 2); csvNum(o, end, ecc, 4);
    csvNum(o, end, dvs, 1); csvNum(o, end, dvt, 1); csvNum(o, end, hdg, 1); csvNum(o, end, pit, 1); csvNum(o, end, roll, 1);
    csvNum(o, end, cmdPitch, 1); csvNum(o, end, g.downrange, 0);
    for (uint8_t i = 0; i < KspData::RES_COUNT; i++) csvNum(o, end, res[i], 1);
    snprintf(o, (size_t)(end - o), ",%02X%02X%02X%02X%02X\n", f.summary.ascent, f.summary.aircraft, f.summary.rover,
             f.summary.orbital, f.summary.landing);
    if (!ringPut(RS_TRACK, row)) g.dropped++;
  }

  g.havePrev = true; g.prevT = tm; g.prevSit = sit; snprintf(g.prevSoi, sizeof g.prevSoi, "%s", k.soi);
  g.prevInAtmo = inAtmo; g.prevStage = k.stage; g.prevTotalDv = dvt; g.prevRadar = isnan(radar) ? 1e9f : radar;
  g.stamp++;
}

/*-------------------------------------------------------------------------------------
  Service
-------------------------------------------------------------------------------------*/
void recInit() {
  memset(&g, 0, sizeof g);
  memset(&g_pk, 0, sizeof g_pk);
  memset(&g_whole, 0, sizeof g_whole); g_whole.per = 1;
  memset(&g_recent, 0, sizeof g_recent);
  for (uint8_t p = 0; p < RP_COUNT; p++) { g_prof[p].n = 0; g_prof[p].live = false; }
  g.lastMs = millis();
  g.card = RCARD_NONE;
  g.sceneStatusRx = ksp().statusRx; g.sceneNameRx = ksp().nameRx;   // what came before this is not a scene's own
}

void recMark() { if (g.active && !g.switching) { g.marks++; event("MARK %lu", (unsigned long)g.marks); } }

void recService() {
  uint32_t now = millis();
  uint32_t dt = now - g.lastMs;
  g.lastMs = now;
  if (g.active && g.card == RCARD_OK) ringDrain(512);
  const KspData &k = ksp();
  if (!k.connected || !k.flightScene) {
    if (g.active) endFlight(!k.connected ? RE_LOST : grounded(g.prevSit) ? RE_RECOVERED : RE_SCENE_EXIT);
    g.armed[0] = 0;
    g.sceneStatusRx = k.statusRx; g.sceneNameRx = k.nameRx; g.sceneFresh = false;
    return;
  }
  // A new scene's vessel is known once its own FLIGHT_STATUS and name have come: until
  // then the last scene's are still in KspData
  if (!g.sceneFresh) {
    if (k.statusRx == g.sceneStatusRx || k.nameRx == g.sceneNameRx) return;
    g.sceneFresh = true;
  }
  if (!k.vesselName[0] || !k.situation) return;
  const bool eva = k.flightFlags & FS_EVA;
  if (g.active) {
    g.tm += dt / 1000.0 * warpRate(k);
    g.tr += dt / 1000.0f;
    bool same = !strcmp(k.vesselName, g.vessel);
    if (!same && eva && !g.switching) { if (!g.eva) { g.eva = true; event("EVA  %s", k.vesselName); } }
    else if (!same) {                                // another vessel: the flight waits 60 s for it to come back
      if (!g.switching) { g.switching = true; g.switchMs = now; g.eva = false; }
      else if (now - g.switchMs >= REC_SWITCH_MS) endFlight(RE_VESSEL_CHANGE);
    } else {
      g.switching = false;
      if (g.eva) { g.eva = false; event("EVA END"); }
    }
  }
  if (!g.active) {
    if (eva) return;
    const bool gr = grounded(k.situation);
    if (strcmp(k.vesselName, g.armed)) {             // first seen in this scene
      snprintf(g.armed, sizeof g.armed, "%s", k.vesselName);
      if (!gr) startFlight(false);
      return;
    }
    if (!gr && k.velValid && fabsf(k.verticalVel) > 0.1f) startFlight(true);   // off the pad or runway
    return;
  }
  if (g.switching || g.eva) return;
  if (now - g.lastSampleMs >= REC_SAMPLE_MS) {
    g.lastSampleMs = (now - g.lastSampleMs >= 2 * REC_SAMPLE_MS) ? now : g.lastSampleMs + REC_SAMPLE_MS;
    sample(now);
  }
  if (g.card == RCARD_OK) {
    if ((g.flushSoon && !g.rUsed && !g.curLeft) || now - g.lastFlushMs >= 5000) { rsFlush(); g.flushSoon = false; g.lastFlushMs = now; }
    if (now - g.lastSummaryMs >= 30000) { g.lastSummaryMs = now; writeSummary(); }
  }
}

/*-------------------------------------------------------------------------------------
  The page
-------------------------------------------------------------------------------------*/
bool        recRecording() { return g.active; }
bool        recHasFlight() { return g.have; }
uint32_t    recNumber() { return g.number; }
const char *recVessel() { return g.vessel; }
float       recMissionTime() { return (float)g.tm; }
float       recRealTime() { return g.tr; }
uint8_t     recEndReason() { return g.end; }
uint8_t     recCard() { return g.card; }
uint32_t    recStamp() { return g.stamp; }
uint32_t    recDropped() { return g.dropped; }
const char *recEndName(uint8_t r) {
  static const char *const N[] = { "", "RECOVERED", "SCENE EXIT", "VESSEL CHANGE", "LOST" };
  return r < 5 ? N[r] : "";
}
uint8_t recView() { return g.view; }
void    recNextView() { g.view = (uint8_t)((g.view + 1) % RV_COUNT); }
bool    recRecent() { return g.recent; }
void    recToggleRecent() { g.recent = !g.recent; }
uint8_t recRows() {
  switch (g.view) {
    case RV_SUMMARY: return REC_SUMMARY_ROWS;
    case RV_EVENTS:  return g.evCount ? (uint8_t)(g.evCount > 99 ? 99 : g.evCount) : 1;
    case RV_GRAPHS:  return RG_COUNT;
    default:         return RP_COUNT;
  }
}
#if defined(KCM_HOST)
float recDownrange() { return g.downrange; }
#endif

void recSummaryRow(uint8_t r, char *name, size_t nn, char *val, size_t nv) {
  static const char *const N[REC_SUMMARY_ROWS] = { "DURATION", "MAX ALT", "MAX SPEED", "MAX MACH", "MAX G", "MAX Q", "MAX HEAT",
                                                   "INSERTION", "dV USED", "STAGES", "BODIES", "TOUCHDOWN", "PHASE TIMES" };
  snprintf(name, nn, "%s", r < REC_SUMMARY_ROWS ? N[r] : "");
  val[0] = 0;
  if (!g.have) { snprintf(val, nv, "---"); return; }
  char a[24], b[24], t[24];
  switch (r) {
    case 0: {
      recTimeText((float)g.tm, t, sizeof t);
      unsigned long s = (unsigned long)g.tr;
      snprintf(val, nv, "%s  (real %lu:%02lu:%02lu)", t, s / 3600, (s / 60) % 60, s % 60);
      break;
    }
    case 1: grouped(g_pk.maxAlt, 0, a, sizeof a); snprintf(val, nv, "%s m  %s", a, g_pk.maxAltBody); break;
    case 2: grouped(g_pk.maxSrfAtmo, 0, a, sizeof a); grouped(g_pk.maxOrb, 0, b, sizeof b);
            snprintf(val, nv, "%s m/s in the air   %s m/s orbital", a, b); break;
    case 3: snprintf(val, nv, "%.2f", (double)g_pk.maxMach); break;
    case 4: recTimeText(g_pk.maxGT, t, sizeof t); snprintf(val, nv, "%.1f g at %s", (double)g_pk.maxG, t); break;
    case 5: grouped(g_pk.maxQAlt, 0, a, sizeof a);
            if (g_pk.maxQ > 0) snprintf(val, nv, "%.1f kPa at %s m, %.0f m/s", (double)g_pk.maxQ, a, (double)g_pk.maxQSpd);
            else snprintf(val, nv, "---");
            break;
    case 6: snprintf(val, nv, "%.0f %%", (double)g_pk.maxHeat); break;
    case 7: if (g_pk.inserted) { grouped(g_pk.insAp, 0, a, sizeof a); grouped(g_pk.insPe, 0, b, sizeof b); snprintf(val, nv, "Ap %s m   Pe %s m", a, b); }
            else snprintf(val, nv, "---");
            break;
    case 8: {
      float tot = 0; for (uint8_t i = 0; i < PH_COUNT; i++) tot += g_pk.dvUsed[i];
      grouped(tot, 0, a, sizeof a);
      snprintf(val, nv, "%s m/s:  ASC %.0f  ORB %.0f  TRN %.0f  DES %.0f", a, (double)g_pk.dvUsed[PH_ASCENT], (double)g_pk.dvUsed[PH_ORBIT],
               (double)g_pk.dvUsed[PH_TRANSFER], (double)(g_pk.dvUsed[PH_DESCENT] + g_pk.dvUsed[PH_SURFACE]));
      break;
    }
    case 9: snprintf(val, nv, "%u", g_pk.stages); break;
    case 10: for (uint8_t i = 0; i < g_pk.nBodies; i++) { if (i) strncat(val, ", ", nv - strlen(val) - 1); strncat(val, g_pk.bodies[i], nv - strlen(val) - 1); } break;
    case 11: if (g_pk.td) snprintf(val, nv, "V/S %.1f   H %.1f m/s   %.1f g", (double)g_pk.tdVs, (double)g_pk.tdHs, (double)g_pk.tdG);
             else snprintf(val, nv, "---");
             break;
    case 12: {
      size_t o = 0;
      for (uint8_t i = 0; i < PH_COUNT && o < nv; i++) {
        unsigned long s = (unsigned long)g_pk.phaseT[i];
        o += (size_t)snprintf(val + o, nv - o, "%s%s %lu:%02lu", i ? "  " : "", PH_NAME[i], s / 60, s % 60);
      }
      break;
    }
  }
}

/*-------------------------------------------------------------------------------------
  The console (§7)
-------------------------------------------------------------------------------------*/
static void (*g_line)(const char *);
static void passLine(const char *s) { g_line(s); }

void recConsole(char *s, void (*line)(const char *)) {
  g_line = line;
  char *cmd = strtok(s, " ");
  if (!cmd) return;
  char b[96];
  if (!strcasecmp(cmd, "flights")) {
    if (g.active) { snprintf(b, sizeof b, "recording flight %lu, %s", (unsigned long)g.number, g.vessel); line(b); }
    if (!rsBegin()) { line("no card"); return; }
    line("--- BEGIN INDEX.CSV");
    rsEachIndexLine(passLine);
    line("--- END");
    return;
  }
  char *ns = strtok(nullptr, " "), *what = strtok(nullptr, " ");
  uint32_t n = ns ? (uint32_t)strtoul(ns, nullptr, 10) : 0;
  if (!n || !what) { line("flight N summary|events|track|delete"); return; }
  if (!rsBegin()) { line("no card"); return; }
  if (!strcasecmp(what, "delete")) {
    if (g.active && n == g.number) { line("flight in progress: not deleted"); return; }
    line(rsDelete(n) ? "deleted" : "no such flight");
    return;
  }
  uint8_t which = !strcasecmp(what, "summary") ? RS_SUMMARY : !strcasecmp(what, "events") ? RS_EVENTS_FILE
                : !strcasecmp(what, "track") ? RS_TRACK_FILE : 0xFF;
  if (which == 0xFF) { line("flight N summary|events|track|delete"); return; }
  if (g.active && n == g.number && g.card == RCARD_OK) {   // the flight in progress: what is buffered goes first
    for (int i = 0; i < 2000 && (g.rUsed || g.curLeft) && g.card == RCARD_OK; i++) ringDrain(RING);
    if (which == RS_SUMMARY) writeSummary();
  }
  static const char *const F[] = { "SUMMARY.TXT", "EVENTS.CSV", "TRACK.CSV" };
  snprintf(b, sizeof b, "--- BEGIN FLIGHT %04lu %s", (unsigned long)n, F[which]);
  line(b);
  bool ok = rsEachLine(n, which, passLine);
  line(ok ? "--- END" : "--- END (no such file)");
}

void recDump(void (*line)(const char *)) {
  static const char *const V[] = { "SUMMARY", "EVENTS", "GRAPHS", "PROFILES" };
  char b[120], t[20];
  recTimeText((float)g.tm, t, sizeof t);
  snprintf(b, sizeof b, "P02 RECORDER %s  flight %lu %s  %s%s", V[g.view], (unsigned long)g.number, g.vessel,
           g.active ? "REC " : g.have ? "ENDED " : "NO FLIGHT", g.active ? t : recEndName(g.end));
  line(b);
  if (g.view == RV_SUMMARY) {
    char n[20], v[90];
    for (uint8_t r = 0; r < REC_SUMMARY_ROWS; r++) { recSummaryRow(r, n, sizeof n, v, sizeof v); snprintf(b, sizeof b, "  %-12s %s", n, v); line(b); }
  } else if (g.view == RV_EVENTS) {
    for (uint16_t i = 0; i < g.evCount; i++) { recTimeText(recEvent(i).t, t, sizeof t); snprintf(b, sizeof b, "  %s  %s", t, recEvent(i).text); line(b); }
  }
}
