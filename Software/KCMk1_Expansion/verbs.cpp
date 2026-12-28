/***************************************************************************************
   verbs.cpp — the VERB key (verbs.h; Expansion_Verbs.md 0.5).

   The verbs built (expansion 0.11.0):
     V05 N09  the alarm history, newest first, three at a time; ENC steps back
     V06 Nnn  a noun once, frozen          V16 Nnn  a noun live, once a second
     V32      recycle a request            V33      yes to a request (as PRO)
     V34      no to a request; end the verb or monitor; else the page before
     V35      lamp test                    V36      restart the expansion (a request)
     V37 nn   change program               V64      CommNet (V16 N93)
     V82      orbit (V16 N44)              V83      rendezvous (V16 N54)
     V90      out of plane (V16 N90)       V91      firmware versions; ENC steps
   Through the master (0.19.0, opcodes 0x63–0x66):
     V26      an action group by its own number, 1–255
     V38      an action group in the control group, 1–40
     V27      a KSP key, named or by its code with a modifier
     V28      set the camera               V29      next camera mode
     V55      warp to an event or a typed time
   And the requests (§5): V50 N54 FAR and V50 N90 MATCH FIRST (asked by dsky.cpp in
   place of the second PRO), V50 N25 a checklist for the flight phase, V36 restart,
   V27 LOAD and LOAD AS.
****************************************************************************************/
#include "verbs.h"
#include "dsky.h"
#include "keys.h"
#include "config.h"
#include "ap_frames.h"
#include "ext_target.h"
#include "simpit_link.h"
#include "programs.h"
#include "checklist.h"
#include "recorder.h"
#include <KerbalDisplayCommon.h>   // kdcChuteSafeSpeed: the shared chute rule (N64)
#include <math.h>
#include <stdio.h>
#include <string.h>

static const uint32_t MONITOR_MS     = 1000;     // V16: once a second (Apollo's monitor rate)
static const uint32_t COMP_ACTY_MS   = 200;
static const uint32_t LAMP_ALL_MS    = 5000;     // V35: everything white, then each key in turn
static const uint32_t LAMP_STEP_MS   = 120;
static const uint32_t RECYCLE_MS     = 300000;   // V32 on a checklist prompt: ask again in 5 minutes
static const uint8_t  ALARMS         = 12;

// The master's opcodes for the verbs (0.19.0; Mission_Autopilot.md §8)
static const uint8_t OP_WARP_TO = 0x63, OP_CAMERA = 0x64, OP_ACTION_GROUP = 0x65, OP_KEY = 0x66;

// KSP's situation bits (Simpit flight status)
static const uint8_t SIT_LANDED = 0x01, SIT_SPLASHED = 0x02, SIT_PRELAUNCH = 0x04, SIT_FLYING = 0x08,
                     SIT_SUBORBITAL = 0x10, SIT_ORBITING = 0x20, SIT_ESCAPING = 0x40;

static VerbView g_v;
static VbAlarm  g_alarm[ALARMS];
static uint8_t  g_alarmN;
static bool     g_alarmRead = true;          // the history read with V05 N09 since the newest alarm
static uint32_t g_monMs;
static uint8_t  g_monVerb, g_monNoun;        // the monitor behind a request (V16 Nnn), 0 none
static bool     g_frozen;                    // V06: the registers stay as taken
static uint32_t g_ackSeen, g_compMs;
static uint32_t g_lampMs;
static bool     g_lamp;
static uint32_t g_restarts;

// The owning verbs' own state
static uint8_t  g_scroll;                    // V05, V91: the first line shown
static uint32_t g_num;  static uint8_t g_numN;   // digits typed into R1 (or R2 for V27's modifier)
static uint8_t  g_field;                     // V27: 0 the key, 1 the modifier
static uint8_t  g_pick;                      // V27, V28, V55: the encoder's choice
static int32_t  g_group;                     // V26 1–255, V38 1–40 (0 none yet)
static uint8_t  g_keyMod;
static float    g_warpMin;                   // V55 a typed time, minutes (0 none)
static bool     g_sent;

// The checklist prompt (V50 N25)
static int8_t   g_clPrompt = -1;             // the list it asked about
static uint8_t  g_clPhase;                   // the flight phase it asked in (0 none)
static uint8_t  g_clDismissed;               // V34: not again in this phase
static uint32_t g_clRecycleMs;               // V32: ask again then (0 none)
static uint8_t  g_lastSit;
static bool     g_lastInAtmo, g_lastNear;

// The versions (0xA2, master 0.19.0): master, Information Display 1 and 2, Annunciator,
// Resource Display, System Info Display; 0xFF a unit the master does not know
static uint8_t  g_ver[6][3];
static bool     g_verValid;

const VerbView &vbView() { return g_v; }
bool vbTyping() { return g_v.verbOpen || g_v.nounOpen; }
bool vbLampTest() { return g_lamp; }
uint8_t vbAlarmCount() { return g_alarmN; }
const VbAlarm &vbAlarmAt(uint8_t i) { return g_alarm[i < g_alarmN ? i : 0]; }
#if defined(KCM_HOST)
uint32_t vbRestarts() { return g_restarts; }
#endif

int8_t vbLampKey() {
  if (!g_lamp) return -2;
  uint32_t t = millis() - g_lampMs;
  if (t < LAMP_ALL_MS) return -1;
  return (int8_t)((t - LAMP_ALL_MS) / LAMP_STEP_MS);
}

/*-------------------------------------------------------------------------------------
  Formats
-------------------------------------------------------------------------------------*/
static void grouped(double v, uint8_t dec, char *b, size_t n, const char *unit = "") {
  if (isnan(v) || isinf(v)) { snprintf(b, n, "---"); return; }
  char raw[24]; snprintf(raw, sizeof raw, "%.*f", dec, v);
  const char *dot = strchr(raw, '.');
  const char *dig = raw + (raw[0] == '-' ? 1 : 0);
  size_t intLen = (size_t)((dot ? dot : raw + strlen(raw)) - dig), o = 0;
  char t[32];
  if (dig != raw) t[o++] = '-';
  for (size_t i = 0; i < intLen && o + 2 < sizeof t; i++) { t[o++] = dig[i]; size_t left = intLen - i - 1; if (left && left % 3 == 0) t[o++] = ','; }
  for (const char *p = dot; p && *p && o + 1 < sizeof t; p++) t[o++] = *p;
  t[o] = 0;
  snprintf(b, n, "%s%s%s", t, unit[0] ? " " : "", unit);
}
static void dist(float m, char *b, size_t n) {           // m below 100 km, km above
  if (isnan(m)) { snprintf(b, n, "---"); return; }
  if (fabsf(m) >= 1.0e5f) grouped(m / 1000.0, 1, b, n, "km"); else grouped(m, 0, b, n, "m");
}
static void clock(float s, bool toGo, char *b, size_t n) {   // T-mm:ss / T+h:mm:ss; MET h:mm:ss
  if (!(fabsf(s) < 1.0e8f)) { snprintf(b, n, "---"); return; }
  long t = labs(lroundf(s));
  const char *sg = toGo ? (s < 0 ? "T+" : "T-") : (s < 0 ? "-" : "");
  if (t >= 86400) snprintf(b, n, "%s%ldd %02ld:%02ld:%02ld", sg, t / 86400, (t / 3600) % 24, (t / 60) % 60, t % 60);
  else if (t >= 3600 || !toGo) snprintf(b, n, "%s%ld:%02ld:%02ld", sg, t / 3600, (t / 60) % 60, t % 60);
  else snprintf(b, n, "%s%02ld:%02ld", sg, t / 60, t % 60);
}
static void reg(VbReg &r, const char *label, const char *text, uint16_t colour = 0) {
  snprintf(r.label, sizeof r.label, "%s", label);
  snprintf(r.text, sizeof r.text, "%s", text);
  r.colour = colour;
}
static void blank(VbReg r[3]) { for (uint8_t i = 0; i < 3; i++) reg(r[i], "", ""); }

static float metNow() { return recRecording() ? recMissionTime() : -1.0f; }
static bool live() { const KspData &k = ksp(); return k.connected && k.flightScene; }

// The time from the true anomaly now to another, s (an ellipse; NAN otherwise)
static float timeToNu(float nuTo) {
  const KspData &k = ksp();
  if (!k.orbValid || !(k.eccentricity < 1.0f) || !(k.period > 0)) return NAN;
  auto mean = [&](double nu) {
    double e = k.eccentricity;
    double E = 2.0 * atan(sqrt((1 - e) / (1 + e)) * tan(nu / 2));
    double M = E - e * sin(E);
    return M < 0 ? M + 2 * M_PI : M;
  };
  double dM = mean(nuTo) - mean(k.trueAnomaly);
  if (dM < 0) dM += 2 * M_PI;
  return (float)(dM / (2 * M_PI) * k.period);
}

/*-------------------------------------------------------------------------------------
  The data nouns (§3)
-------------------------------------------------------------------------------------*/
static const uint16_t C_AMBER = 0xFBE0, C_FLASH = 1;   // C_FLASH: the screen flashes the register (N92)

static const char *const LEVEL[] = { "NONE", "PARTIAL UNMANNED", "PARTIAL MANNED", "FULL" };
static const char *pageShort(uint8_t p) { static char b[6]; snprintf(b, sizeof b, "P%02u", p); return b; }

static void alarmLine(uint8_t i, VbReg &r) {
  if (i >= g_alarmN) { reg(r, "", ""); return; }
  const VbAlarm &a = g_alarm[i];
  char lbl[14], t[24], m[16];
  snprintf(lbl, sizeof lbl, "%02u %s", a.reason, pageShort(a.program));
  if (a.met >= 0) clock(a.met, false, m, sizeof m); else snprintf(m, sizeof m, "---");
  snprintf(t, sizeof t, "%.10s %s", dskyReasonLabel(a.reason), m);
  reg(r, lbl, t, C_AMBER);
}

// N34: V55's event and the time to it
static const char *const WARP_NAME[] = { "Ap", "Pe", "NODE", "SOI", "MORNING", "TIME" };
static const uint8_t WARP_N = 6;
static float warpTimeTo(uint8_t pick) {
  const KspData &k = ksp();
  switch (pick) {
    case 0: return k.apsValid ? (float)k.timeToAp : NAN;
    case 1: return k.apsValid ? (float)k.timeToPe : NAN;
    case 2: return k.nodeValid ? k.nodeTime : NAN;
    case 5: return g_warpMin > 0 ? g_warpMin * 60.0f : NAN;
    default: return NAN;                              // Simpit gives no time to the SOI change or the morning
  }
}

bool vbNoun(uint8_t noun, VbReg r[3], const char **name) {
  const KspData &k = ksp();
  const OrbitalFrame &o = apFrames().orbital;
  const bool L = live();
  char a[24], b[24], c[24];
  const char *nm = "";
  blank(r);
  switch (noun) {
    case 9:  nm = "ALARMS";
      for (uint8_t i = 0; i < 3; i++) alarmLine((uint8_t)(g_scroll + i), r[i]);
      if (!g_alarmN) reg(r[0], "", "NO ALARMS");
      break;
    case 25: { nm = "CHECKLIST";
      int8_t l = g_clPrompt >= 0 ? g_clPrompt : clOpenList();
      if (l < 0) { reg(r[0], "LIST", "---"); break; }
      uint8_t done, cnt; clCounts((uint8_t)l, done, cnt);
      reg(r[0], "LIST", clList((uint8_t)l)->name);
      snprintf(a, sizeof a, "%u", (unsigned)(cnt - done)); reg(r[1], "OPEN", a, cnt > done ? C_AMBER : 0);
      reg(r[2], "SECTION", clList((uint8_t)l)->section);
      break;
    }
    case 33: { nm = "IGNITION";
      bool armed = (o.flags & ORB_ARMED) && o.valid && o.phase >= BP_PHASE_PLANNED && o.phase < BP_PHASE_BURN;
      float met = metNow();
      if (armed && met >= 0) clock(met + o.tIgnition, false, a, sizeof a); else snprintf(a, sizeof a, "---");
      if (armed) clock(o.tIgnition, true, b, sizeof b); else snprintf(b, sizeof b, "---");
      reg(r[0], "TIG MET", a); reg(r[1], "TIME TO", b); reg(r[2], "BURN", armed ? dskyBurnName(o.mode, o.sub) : "---");
      break;
    }
    case 34: { nm = "NEXT EVENT";
      reg(r[0], "EVENT", WARP_NAME[g_pick < WARP_N ? g_pick : 0]);
      clock(warpTimeTo(g_pick), true, a, sizeof a); reg(r[1], "TIME TO", a);
      reg(r[2], "WARP", g_sent && g_v.verb == 55 ? "SENT" : "PRO SENDS");
      break;
    }
    case 36: { nm = "MISSION TIME";
      float met = metNow();
      if (met >= 0) clock(met, false, a, sizeof a); else snprintf(a, sizeof a, "---");
      reg(r[0], "MET", a);
      if (recRecording()) { clock(recRealTime(), false, b, sizeof b); reg(r[1], "REAL", b); }
      break;
    }
    case 40: { nm = "BURN";
      bool armed = (o.flags & ORB_ARMED) && o.valid && o.dvTotal > 0;
      if (armed) clock(o.tIgnition, true, a, sizeof a); else snprintf(a, sizeof a, "---");
      reg(r[0], o.phase >= BP_PHASE_BURN ? "BURNING" : "TO IGNITION", a);
      if (armed) grouped(o.dvRemaining, 1, b, sizeof b, "m/s"); else snprintf(b, sizeof b, "---");
      if (armed) grouped(o.dvTotal - o.dvRemaining, 1, c, sizeof c, "m/s"); else snprintf(c, sizeof c, "---");
      reg(r[1], "dV TO GO", b); reg(r[2], "dV BURNED", c);
      break;
    }
    case 42: case 44: { nm = noun == 42 ? "ORBIT AND BURN" : "ORBIT";
      if (L && k.apsValid) { dist(k.apoapsis, a, sizeof a); dist(k.periapsis, b, sizeof b); }
      else { snprintf(a, sizeof a, "---"); snprintf(b, sizeof b, "---"); }
      reg(r[0], "Ap", a); reg(r[1], "Pe", b);
      if (noun == 42) {
        if ((o.flags & ORB_ARMED) && o.valid && o.dvTotal > 0) grouped(o.dvTotal, 1, c, sizeof c, "m/s"); else snprintf(c, sizeof c, "---");
        reg(r[2], "dV ARMED", c);
      } else {
        bool apFirst = k.timeToAp >= 0 && (k.timeToPe < 0 || k.timeToAp <= k.timeToPe || k.eccentricity >= 1);
        float t = !(L && k.apsValid) ? NAN : apFirst ? (float)k.timeToAp : (float)k.timeToPe;
        clock(t, true, c, sizeof c); reg(r[2], apFirst ? "TO Ap" : "TO Pe", c);
      }
      break;
    }
    case 45: { nm = "PLANE";
      if (L && k.orbValid) snprintf(a, sizeof a, "%.2f\xB0", (double)k.inclination); else snprintf(a, sizeof a, "---");
      reg(r[0], "INC", a);
      float argPe = k.argPe * (float)DEG_TO_RAD;
      clock(L ? timeToNu(-argPe) : NAN, true, b, sizeof b); reg(r[1], "TO AN", b);
      clock(L ? timeToNu((float)M_PI - argPe) : NAN, true, c, sizeof c); reg(r[2], "TO DN", c);
      break;
    }
    case 47: { nm = "DELTA-V";
      bool ok = L && k.dvValid;
      if (ok) grouped(k.stageDv, 0, a, sizeof a, "m/s"); else snprintf(a, sizeof a, "---");
      if (ok) grouped(k.totalDv, 0, b, sizeof b, "m/s"); else snprintf(b, sizeof b, "---");
      if (L && k.burnValid) clock(k.stageBurn, false, c, sizeof c); else snprintf(c, sizeof c, "---");
      reg(r[0], "STAGE", a); reg(r[1], "VESSEL", b); reg(r[2], "STAGE BURN", c);
      break;
    }
    case 54: { nm = "TARGET";
      const ProgRdv &g = progRdv();
      bool ok = L && k.hasTarget && k.tgtValid;
      if (ok) dist(k.tgtDistance, a, sizeof a); else snprintf(a, sizeof a, "---");
      if (ok) grouped(k.tgtClosure, 1, b, sizeof b, "m/s"); else snprintf(b, sizeof b, "---");
      if (ok && g.killOk && !g.killOpening) dist(g.dCa, c, sizeof c); else snprintf(c, sizeof c, ok && g.killOpening ? "OPENING" : "---");
      reg(r[0], "RANGE", a); reg(r[1], "RATE", b); reg(r[2], "CLOSEST", c);
      break;
    }
    case 60: case 62: { nm = noun == 60 ? "DESCENT" : "SURFACE";
      bool ok = L && k.velValid;
      float h = ok ? sqrtf(fmaxf(k.surfaceVel * k.surfaceVel - k.verticalVel * k.verticalVel, 0)) : NAN;
      grouped(noun == 60 ? h : (ok ? k.surfaceVel : NAN), 1, a, sizeof a, "m/s");
      grouped(ok ? k.verticalVel : NAN, 1, b, sizeof b, "m/s");
      if (L && k.altValid) dist(noun == 60 ? k.radarAlt : k.altitude, c, sizeof c); else snprintf(c, sizeof c, "---");
      reg(r[0], noun == 60 ? "H SPEED" : "SRF SPEED", a); reg(r[1], "V SPEED", b); reg(r[2], noun == 60 ? "RADAR ALT" : "ALTITUDE", c);
      break;
    }
    case 63: { nm = "IMPACT";                          // P23's own cells (programs.cpp)
      progValueText(23, 5, a, sizeof a); progValueText(23, 7, b, sizeof b); progValueText(23, 6, c, sizeof c);
      reg(r[0], "IMPACT IN", a[0] ? a : "---"); reg(r[1], "IMPACT SPD", b[0] ? b : "---"); reg(r[2], "FREE FALL", c[0] ? c : "---");
      break;
    }
    case 64: { nm = "AIR";
      bool ok = L && k.atmoValid && k.inAtmo && k.velValid;
      grouped(ok ? kdcDynPressure(k.airDensity, k.surfaceVel) / 1000.0f : NAN, 2, a, sizeof a, "kPa");
      grouped(L && k.airValid ? k.mach : NAN, 2, b, sizeof b);
      float m = ok ? kdcChuteSafeSpeed(KCM_CHUTE_MAIN_MAX_Q, k.airDensity) - k.surfaceVel : NAN;
      grouped(m, 0, c, sizeof c, "m/s");
      reg(r[0], "Q", a); reg(r[1], "MACH", b); reg(r[2], "CHUTE MARGIN", c, ok && m < 0 ? C_AMBER : 0);
      break;
    }
    case 90: { nm = "OUT OF PLANE";
      const ProgRdv &g = progRdv();
      bool ok = L && g.planeOk;
      uint8_t at = g.nearNode ? g.nearNode : 1;
      if (ok) snprintf(a, sizeof a, "%.2f\xB0", (double)g.relInc); else snprintf(a, sizeof a, "---");
      clock(ok ? g.nodeT[at] : NAN, true, b, sizeof b);
      grouped(ok ? g.nodeDv[at] : NAN, 1, c, sizeof c, "m/s");
      reg(r[0], "REL INC", a); reg(r[1], at == 2 ? "TO DN" : "TO AN", b); reg(r[2], "dV TO MATCH", c);
      break;
    }
    case 91: { nm = "THRUST";
      const ApFrames &f = apFrames();
      float thr = NAN;
      if (f.summary.ascent & ASC_ARMED) thr = f.ascent.cmdThrottle;
      else if (f.orbital.flags & ORB_EXEC) thr = f.orbital.cmdThrottle;
      else if (f.landing.flags & LND_ENGAGED) thr = f.landing.cmdThrottle;
      else if (f.aircraft.thrMode != HP_THR_OFF && (f.summary.aircraft & ACF_ANY)) thr = f.aircraft.cmdThrottle;
      grouped(L && k.airValid ? k.gForce : NAN, 2, a, sizeof a, "g");
      grouped(isnan(thr) ? NAN : thr * 100.0f, 0, b, sizeof b, "%");
      grouped(o.valid && o.accelEst > 0 ? o.accelEst : NAN, 2, c, sizeof c, "m/s2");
      reg(r[0], "G LOAD", a); reg(r[1], "A/P THROTTLE", b); reg(r[2], "BURN ACCEL", c);
      break;
    }
    case 92: { nm = "VESSEL";
      if (!L) { reg(r[0], "CREW", "---"); break; }
      snprintf(a, sizeof a, "%u", k.crewCount); reg(r[0], k.recoverable ? "CREW RECOVER" : "CREW", a, k.recoverable ? C_FLASH : 0);
      snprintf(b, sizeof b, "%u", k.crewCapacity); reg(r[1], "CAPACITY", b);
      snprintf(c, sizeof c, "%u", k.stage); reg(r[2], "STAGE", c);
      break;
    }
    case 93: { nm = "COMMNET";
      if (!L) { reg(r[0], "SIGNAL", "---"); break; }
      snprintf(a, sizeof a, "%u %%", k.commNet); reg(r[0], "SIGNAL", a, k.commNet < 10 ? C_AMBER : 0);
      reg(r[1], "CONTROL", LEVEL[k.controlLevel & 3], k.controlLevel == 0 ? C_AMBER : 0);
      break;
    }
    default: return false;                            // N43 (no position from Simpit), N68 (E-36), and the rest
  }
  if (name) *name = nm;
  return true;
}

/*-------------------------------------------------------------------------------------
  The registers
-------------------------------------------------------------------------------------*/
static VbReg g_monR[3];                      // the monitor's registers, kept while a request shows its own
static char  g_monTitle[28];
static void takeNoun() {
  const char *nm = "";
  vbNoun(g_monNoun, g_monR, &nm);
  snprintf(g_monTitle, sizeof g_monTitle, "V%02u N%02u  %s", g_monVerb, g_monNoun, nm);
}

static void endVerb() {
  g_v.verb = g_v.noun = 0; g_v.owns = false; g_v.hint = "";
  g_monVerb = g_monNoun = 0; g_frozen = false; g_v.regs = false; g_v.title[0] = 0;
  g_numN = 0; g_num = 0; g_field = 0; g_sent = false;
}

static void oprErr() { dskyOprErr(); }

static bool send(uint8_t op, float v) {
  if (dskyView().masterSilent || !extQueueCommand(op, v)) { oprErr(); return false; }
  return true;
}

/*-------------------------------------------------------------------------------------
  The owning verbs: what each shows, and their keys
-------------------------------------------------------------------------------------*/
// V27's named keys (§4.4): KSP's default bindings, from general knowledge; to be checked
struct NamedKey { const char *name; uint8_t vk, mod; bool hold, ask; };
static const NamedKey KEYS[] = {
  { "PRECISION", 0x14, 0, false, false },   // Caps Lock: fine control
  { "THR CUT",   0x58, 0, false, false },   // X
  { "THR FULL",  0x5A, 0, false, false },   // Z
  { "TRIM ZERO", 0x58, 4, false, false },   // Alt+X
  { "CAM VIEW",  0x56, 0, false, false },   // V
  { "FLT LOG",   0x72, 0, false, false },   // F3
  { "SAVE AS",   0x74, 4, false, false },   // Alt+F5
  { "LOAD AS",   0x78, 4, false, true  },   // Alt+F9: loses the flight since the save
  { "LOAD",      0x78, 0, true,  true  },   // F9 held 1 s
};
static const uint8_t KEY_N = sizeof KEYS / sizeof KEYS[0];
static const uint8_t PICK_TYPED = 0xFF;      // V27: a typed code
static const char *const CAM[] = { "AUTO", "FREE", "ORBITAL", "CHASE", "LOCKED" };
static const uint8_t CAM_CODE[] = { 2, 3, 4, 5, 6 };   // Simpit's CAMERA_CONTROL_MODE (FLIGHT_CAMERA_*)
static uint8_t g_camSet = 0xFF;              // the last camera mode V28 sent

static bool cagOn(uint16_t n) { const KspData &k = ksp(); return k.cagValid && n < 256 && ((k.cag[n / 8] >> (n % 8)) & 1); }
static uint8_t ctrlGroup() {
  const PanelFrame &p = clPanel();
  uint8_t g = clPanelLive() ? (uint8_t)(p.modeGrp >> 4) : 0;
  return g >= 1 && g <= 6 ? g : 0;
}
static bool throttleHeld() {                  // an autopilot holds the throttle (Mission_Autopilot.md §7.6)
  const ApFrames &f = apFrames();
  return (f.summary.ascent & ASC_ARMED) || (f.orbital.flags & ORB_EXEC) || (f.summary.landing & LND_ENGAGED) ||
         ((f.summary.aircraft & ACF_ANY) && f.aircraft.thrMode != HP_THR_OFF);
}

static void ownedRegs() {
  VbReg *r = g_v.r;
  char a[24], b[24];
  blank(r);
  const char *nm = "";
  switch (g_v.verb) {
    case 5:  vbNoun(9, r, &nm); break;
    case 37:
      snprintf(a, sizeof a, "P%c%c", g_numN > 0 ? '0' + (int)(g_num / (g_numN > 1 ? 10 : 1)) % 10 : '_', g_numN > 1 ? '0' + (int)(g_num % 10) : '_');
      reg(r[0], "PROGRAM", a, C_AMBER); nm = "CHANGE PROGRAM";
      break;
    case 91: {
      nm = "VERSIONS";
      static const char *const U[] = { "EXPANSION", "MASTER", "INFO DISP 1", "INFO DISP 2", "ANNUNCIATOR", "RESOURCE DISP", "SYS INFO" };
      for (uint8_t i = 0; i < 3; i++) {
        uint8_t u = (uint8_t)(g_scroll + i);
        if (u >= 7) break;
        if (u == 0) snprintf(a, sizeof a, "%s", KCM_EXP_VERSION);
        else if (!g_verValid || g_ver[u - 1][0] == 0xFF) snprintf(a, sizeof a, "---");
        else snprintf(a, sizeof a, "%u.%u.%u", g_ver[u - 1][0], g_ver[u - 1][1], g_ver[u - 1][2]);
        reg(r[i], U[u], a);
      }
      break;
    }
    case 26: case 38: {
      nm = "ACTION GROUP";
      uint8_t cg = ctrlGroup();
      if (g_numN) { snprintf(a, sizeof a, "%lu", (unsigned long)g_num); reg(r[0], "GROUP", a, C_AMBER); }
      else if (g_group) { snprintf(a, sizeof a, "%ld", (long)g_group); reg(r[0], "GROUP", a); }
      else reg(r[0], "GROUP", "---");
      long abs = g_v.verb == 26 ? g_group : (g_group && cg ? g_group + (cg - 1) * 40 : 0);
      if (abs > 0) { snprintf(b, sizeof b, "%ld %s", abs, !ksp().cagValid ? "---" : cagOn((uint16_t)abs) ? "ON" : "OFF"); reg(r[1], g_v.verb == 26 ? "STATE" : "KSP GROUP", b); }
      else reg(r[1], g_v.verb == 26 ? "STATE" : "KSP GROUP", "---");
      if (g_v.verb == 38) { snprintf(a, sizeof a, "%u", cg); reg(r[2], "CONTROL GROUP", cg ? a : "---"); }
      break;
    }
    case 27: {
      nm = "KEY";
      if (g_pick == PICK_TYPED || g_numN) {
        if (g_field == 0 && g_numN) { snprintf(a, sizeof a, "%lu", (unsigned long)g_num); reg(r[0], "KEY CODE", a, C_AMBER); }
        else { snprintf(a, sizeof a, "%u (0x%02X)", (unsigned)(g_group & 0xFF), (unsigned)(g_group & 0xFF)); reg(r[0], "KEY CODE", a); }
        if (g_field == 1 && g_numN) { snprintf(b, sizeof b, "%lu", (unsigned long)g_num); reg(r[1], "MODIFIER", b, C_AMBER); }
        else { snprintf(b, sizeof b, "%u%s%s%s", g_keyMod, g_keyMod & 1 ? " SHIFT" : "", g_keyMod & 2 ? " CTRL" : "", g_keyMod & 4 ? " ALT" : ""); reg(r[1], "MODIFIER", b); }
      } else reg(r[0], "KEY", KEYS[g_pick].name);
      reg(r[2], "", g_sent ? "SENT" : "PRO SENDS");
      break;
    }
    case 28:
      nm = "CAMERA";
      reg(r[0], "MODE", CAM[g_pick < 5 ? g_pick : 0]);
      reg(r[1], "LAST SET", g_camSet < 5 ? CAM[g_camSet] : "---");
      reg(r[2], "", "PRO SETS");
      break;
    case 29:
      nm = "NEXT CAMERA";
      reg(r[0], "", g_sent ? "STEPPED" : "---"); reg(r[2], "", "PRO STEPS AGAIN");
      break;
    case 55:
      vbNoun(34, r, &nm);
      if (g_pick == 5) {
        if (g_numN) { snprintf(a, sizeof a, "%lu MIN", (unsigned long)g_num); reg(r[0], "TIME", a, C_AMBER); }
        else { grouped(g_warpMin, 0, a, sizeof a, "MIN"); reg(r[0], "TIME", g_warpMin > 0 ? a : "DIGITS: MIN"); }
      }
      break;
  }
  snprintf(g_v.title, sizeof g_v.title, "V%02u  %s", g_v.verb, nm);
  g_v.regs = true;
}

static void startOwned(uint8_t verb, const char *hint) {
  endVerb();
  g_v.verb = verb; g_v.owns = true; g_v.hint = hint;
  g_scroll = 0; g_pick = 0; g_group = 0; g_keyMod = 0; g_sent = false; g_field = 0;
  if (verb == 5) { g_alarmRead = true; g_v.prog = false; }
  ownedRegs();
}

// PRO on an owning verb
static void ownedPro() {
  switch (g_v.verb) {
    case 26: case 38:
      if (!g_group) { oprErr(); return; }
      if (send(OP_ACTION_GROUP, g_v.verb == 26 ? (float)g_group : -(float)g_group)) g_sent = true;
      return;
    case 27: {
      bool typed = g_pick == PICK_TYPED;
      if (typed && !(g_group > 0)) { oprErr(); return; }
      const NamedKey *nk = typed ? nullptr : &KEYS[g_pick];
      if (nk && (!strcmp(nk->name, "THR CUT") || !strcmp(nk->name, "THR FULL")) && throttleHeld()) { oprErr(); return; }
      if (nk && nk->ask) { if (!vbRequest(RQ_LOAD, dskyProgram(), -1)) oprErr(); return; }
      uint32_t code = typed ? ((uint32_t)g_group | ((uint32_t)(g_keyMod & 7) << 8)) : (nk->vk | ((uint32_t)nk->mod << 8) | (nk->hold ? 0x800u : 0));
      if (send(OP_KEY, (float)code)) g_sent = true;
      return;
    }
    case 28:
      if (send(OP_CAMERA, (float)CAM_CODE[g_pick])) { g_camSet = g_pick; g_sent = true; }
      return;
    case 29:
      if (send(OP_CAMERA, 0.0f)) g_sent = true;
      return;
    case 55: {
      if (g_pick == 3 || g_pick == 4 || g_pick < 3) {
        if (!send(OP_WARP_TO, (float)(g_pick + 1))) return;    // 1 Ap, 2 Pe, 3 node, 4 SOI, 5 morning
      } else {
        if (!(g_warpMin > 0)) { oprErr(); return; }
        if (!send(OP_WARP_TO, -g_warpMin * 60.0f)) return;      // negative: seconds from now
      }
      g_sent = true;
      return;
    }
  }
  oprErr();
}

static void ownedEnc(int dir) {
  switch (g_v.verb) {
    case 5: { int s = (int)g_scroll + dir; if (s < 0) s = 0; if (g_alarmN > 3 && s > g_alarmN - 3) s = g_alarmN - 3; if (g_alarmN <= 3) s = 0; g_scroll = (uint8_t)s; break; }
    case 91: { int s = (int)g_scroll + dir; if (s < 0) s = 0; if (s > 4) s = 4; g_scroll = (uint8_t)s; break; }
    case 27: if (g_pick == PICK_TYPED) g_pick = 0; else g_pick = (uint8_t)((g_pick + KEY_N + dir) % KEY_N); g_numN = 0; g_sent = false; break;
    case 28: g_pick = (uint8_t)((g_pick + 5 + dir) % 5); break;
    case 55: g_pick = (uint8_t)((g_pick + WARP_N + dir) % WARP_N); g_numN = 0; g_sent = false; break;
    default: return;
  }
}

static void ownedDigit(int d) {
  uint8_t maxN = g_v.verb == 37 ? 2 : g_v.verb == 26 ? 3 : g_v.verb == 38 ? 2 : g_v.verb == 27 ? (g_field ? 1 : 3) : g_v.verb == 55 ? 5 : 0;
  if (!maxN || (g_v.verb == 55 && g_pick != 5)) { oprErr(); return; }
  if (g_numN >= maxN) { oprErr(); return; }
  g_num = g_num * 10 + (uint32_t)d; g_numN++;
  if (g_v.verb == 27 && g_field == 0) g_pick = PICK_TYPED;
}

static void ownedEntr() {
  switch (g_v.verb) {
    case 37: {
      if (g_numN != 2 || !dskyPageName((uint8_t)g_num)) { g_num = 0; g_numN = 0; oprErr(); return; }
      uint8_t p = (uint8_t)g_num; endVerb(); dskyGoProgram(p); return;
    }
    case 26: case 38: {
      long hi = g_v.verb == 26 ? 255 : 40;
      if (!g_numN || g_num < 1 || (long)g_num > hi) { g_num = 0; g_numN = 0; oprErr(); return; }
      g_group = (int32_t)g_num; g_num = 0; g_numN = 0; g_sent = false; return;
    }
    case 27:
      if (!g_numN) { if (g_pick == PICK_TYPED && g_field == 0) { g_field = 1; return; } oprErr(); return; }
      if (g_field == 0) {
        if (g_num < 1 || g_num > 254) { g_num = 0; g_numN = 0; oprErr(); return; }
        g_group = (int32_t)g_num; g_field = 1;
      } else {
        if (g_num > 7) { g_num = 0; g_numN = 0; oprErr(); return; }
        g_keyMod = (uint8_t)g_num; g_field = 0;
      }
      g_num = 0; g_numN = 0; g_sent = false; return;
    case 55:
      if (g_pick != 5 || !g_numN || g_num < 1) { oprErr(); return; }
      g_warpMin = (float)g_num; g_num = 0; g_numN = 0; g_sent = false; return;
    case 29: ownedPro(); return;
  }
  oprErr();
}

/*-------------------------------------------------------------------------------------
  Requests (§5)
-------------------------------------------------------------------------------------*/
static const struct { uint8_t verb, noun; const char *text; bool recycle; } RQ[] = {
  { 0, 0, "", false },
  { 50, 54, "FAR: PRO ARMS KILL REL, V34 DOES NOT", false },
  { 50, 90, "MATCH FIRST: PRO ARMS TRANSFER, V34 DOES NOT", false },
  { 50, 25, "CHECKLIST: PRO OPENS, V34 DISMISSES, V32 LATER", true },
  { 36, 0,  "RESTART: PRO RESTARTS THE EXPANSION, V34 CANCELS", false },
  { 27, 0,  "LOAD: PRO LOADS THE SAVE, V34 CANCELS", false },
};

bool vbRequest(uint8_t rq, uint8_t prog, int8_t row) {
  if (g_v.request && g_v.request != rq) return false;
  g_v.request = rq; g_v.rqVerb = RQ[rq].verb; g_v.rqNoun = RQ[rq].noun; g_v.rqText = RQ[rq].text;
  g_v.rqProg = prog; g_v.rqRow = row; g_v.keyRel = false;
  return true;
}
void vbCancel(uint8_t rq) {
  if (!g_v.request || (rq && g_v.request != rq)) return;
  g_v.request = RQ_NONE; g_v.rqText = nullptr; g_v.rqRow = -1; g_v.keyRel = false;
}

static void restart() {
  g_restarts++;
#if !defined(KCM_HOST)
  SCB_AIRCR = 0x05FA0004;                    // the Teensy's system reset
#endif
}

static void answer(bool yes) {
  uint8_t rq = g_v.request;
  uint8_t prog = g_v.rqProg; int8_t row = g_v.rqRow;
  vbCancel(0);
  switch (rq) {
    case RQ_FAR: case RQ_MATCH_FIRST: dskyAnswer(rq, yes, prog, row); break;
    case RQ_CHECKLIST:
      if (yes && g_clPrompt >= 0) dskyOpenChecklist((uint8_t)g_clPrompt);
      else g_clDismissed = g_clPhase;
      g_clRecycleMs = 0;
      break;
    case RQ_RESTART: if (yes) restart(); break;
    case RQ_LOAD:
      if (yes && g_v.verb == 27 && g_pick < KEY_N) {
        const NamedKey &nk = KEYS[g_pick];
        if (send(OP_KEY, (float)(nk.vk | ((uint32_t)nk.mod << 8) | (nk.hold ? 0x800u : 0)))) g_sent = true;
      }
      break;
  }
}

static void recycle() {
  if (!g_v.request || !RQ[g_v.request].recycle) { oprErr(); return; }
  if (g_v.request == RQ_CHECKLIST) { g_clRecycleMs = millis() + RECYCLE_MS; if (!g_clRecycleMs) g_clRecycleMs = 1; }
  vbCancel(0);
}

/*-------------------------------------------------------------------------------------
  Running a verb (ENTR)
-------------------------------------------------------------------------------------*/
static void monitor(uint8_t verb, uint8_t noun, bool frozen) {
  VbReg probe[3];
  if (!vbNoun(noun, probe, nullptr)) { oprErr(); return; }
  endVerb();
  g_v.verb = verb; g_v.noun = noun; g_monVerb = verb; g_monNoun = noun; g_frozen = frozen;
  takeNoun();
  memcpy(g_v.r, g_monR, sizeof g_v.r); snprintf(g_v.title, sizeof g_v.title, "%s", g_monTitle); g_v.regs = true;
  g_monMs = millis();
}

static void run(uint8_t verb, int noun) {
  bool hasNoun = noun >= 0;
  if (hasNoun && verb != 5 && verb != 6 && verb != 16) { oprErr(); return; }
  switch (verb) {
    case 5:  if (hasNoun && noun != 9) { oprErr(); return; }
             startOwned(5, "ENC: OLDER / NEWER.  V34 ENDS"); return;
    case 6:  if (!hasNoun) { oprErr(); return; } monitor(6, (uint8_t)noun, true); return;
    case 16: if (!hasNoun) { oprErr(); return; } monitor(16, (uint8_t)noun, false); return;
    case 32: recycle(); return;
    case 33: if (!g_v.request) { oprErr(); return; } answer(true); return;
    case 34:
      if (g_v.request) { answer(false); return; }
      if (g_v.verb) { endVerb(); return; }
      dskyBack();
      return;
    case 35: g_lamp = true; g_lampMs = millis(); return;
    case 36: if (!vbRequest(RQ_RESTART, dskyProgram(), -1)) oprErr(); return;
    case 37: startOwned(37, "TWO DIGITS, ENTR.  V34 ENDS"); g_num = 0; g_numN = 0; ownedRegs(); return;
    case 64: monitor(64, 93, false); return;
    case 82: monitor(82, 44, false); return;
    case 83: monitor(83, 54, false); return;
    case 90: monitor(90, 90, false); return;
    case 91: startOwned(91, "ENC: MORE.  V34 ENDS"); return;
    case 26: startOwned(26, "GROUP 1-255, ENTR.  PRO TOGGLES.  V34 ENDS"); return;
    case 38: startOwned(38, "GROUP 1-40, ENTR.  PRO TOGGLES.  V34 ENDS"); return;
    case 27: startOwned(27, "ENC: A KEY, OR DIGITS: CODE, ENTR, MODIFIER.  PRO SENDS"); return;
    case 28: startOwned(28, "ENC: THE MODE.  PRO SETS.  V34 ENDS"); return;
    case 29: startOwned(29, "PRO STEPS AGAIN.  V34 ENDS"); ownedPro(); ownedRegs(); return;
    case 55: startOwned(55, "ENC: THE EVENT (TIME: DIGITS, MIN).  PRO WARPS"); return;
  }
  oprErr();                                       // a verb not built (§4.3), or not yet (§4.2's master options)
}

/*-------------------------------------------------------------------------------------
  Keys
-------------------------------------------------------------------------------------*/
bool vbKey(uint8_t k) {
  int dg = keyDigit(k);
  // A lamp test runs to its end; any key but VERB is ignored meanwhile (Apollo's V35)
  if (g_lamp) return true;
  // Typing a verb or its noun
  if (g_v.verbOpen || g_v.nounOpen) {
    if (dg >= 0) {
      if (g_v.nounOpen) { if (g_v.nounN >= 2) oprErr(); else g_v.nounDigits[g_v.nounN++] = (uint8_t)dg; }
      else { if (g_v.verbN >= 2) oprErr(); else g_v.verbDigits[g_v.verbN++] = (uint8_t)dg; }
      return true;
    }
    switch (k) {
      case K_NOUN:
        if (g_v.nounOpen || g_v.verbN != 2) { oprErr(); return true; }
        g_v.nounOpen = true; g_v.nounN = 0; return true;
      case K_CLR:
        if (g_v.nounOpen) g_v.nounN = 0; else g_v.verbN = 0;
        return true;
      case K_KEYREL: g_v.verbOpen = g_v.nounOpen = false; return true;
      case K_VERB: g_v.verbOpen = true; g_v.verbN = 0; g_v.nounOpen = false; return true;
      case K_ENTR: {
        bool ok = g_v.verbN == 2 && (!g_v.nounOpen || g_v.nounN == 2);
        uint8_t verb = (uint8_t)(g_v.verbDigits[0] * 10 + g_v.verbDigits[1]);
        int noun = g_v.nounOpen ? g_v.nounDigits[0] * 10 + g_v.nounDigits[1] : -1;
        g_v.verbOpen = g_v.nounOpen = false;
        if (!ok) { oprErr(); return true; }
        run(verb, noun);
        return true;
      }
      case K_PRO: case K_PLUS: case K_MINUS: oprErr(); return true;
      case K_ENC_CW: case K_ENC_CCW: case K_ENC_PUSH: return true;
      default:                                    // PROG, MENU and the rest abandon the verb, then act
        g_v.verbOpen = g_v.nounOpen = false;
        return false;
    }
  }
  if (k == K_VERB) {
    if (dskyBusy()) { oprErr(); return true; }    // an entry, PROG or NOUN being typed
    g_v.verbOpen = true; g_v.verbN = 0; g_v.nounOpen = false; g_v.nounN = 0;
    return true;
  }
  // A request: PRO answers it, whatever row is highlighted (§2)
  if (g_v.request && k == K_PRO) { answer(true); return true; }
  if (g_v.request && k == K_KEYREL && g_monNoun) { g_v.keyRel = !g_v.keyRel; return true; }
  // A verb owning the keys
  if (g_v.owns) {
    if (dg >= 0) { ownedDigit(dg); return true; }
    switch (k) {
      case K_ENTR: case K_ENC_PUSH: ownedEntr(); return true;
      case K_PRO: ownedPro(); return true;
      case K_ENC_CW: ownedEnc(1); return true;
      case K_ENC_CCW: ownedEnc(-1); return true;
      case K_CLR: g_num = 0; g_numN = 0; return true;
      case K_KEYREL: endVerb(); return true;
      case K_PLUS: case K_MINUS: oprErr(); return true;
      default: return false;                      // PROG, RSET, MENU, INFO, PAGE, HOLD, MARK, NOUN: as ever
    }
  }
  return false;
}

/*-------------------------------------------------------------------------------------
  Alarms, versions, RSET
-------------------------------------------------------------------------------------*/
void vbAlarm(uint8_t reason, uint8_t program) {
  if (!reason) return;
  if (g_alarmN < ALARMS) g_alarmN++;
  memmove(&g_alarm[1], &g_alarm[0], sizeof g_alarm[0] * (g_alarmN - 1));
  g_alarm[0] = { reason, program, metNow() };
  g_alarmRead = g_v.verb == 5;                    // read at once if the history is on show
  g_v.prog = !g_alarmRead;
}
void vbRset() { if (g_alarmRead) g_v.prog = false; }

bool vbIngestVersions(const uint8_t *b, uint8_t n) {
  if (n != 19 || b[0] != SYNC_VERSIONS) return false;
  memcpy(g_ver, b + 1, 18);
  g_verValid = true;
  return true;
}

/*-------------------------------------------------------------------------------------
  The checklist prompt (V50 N25): a list for the flight phase now, with open items
-------------------------------------------------------------------------------------*/
// The phases asked about, each on its event: orbit reached, a target within 2.3 km (KSP's
// physics range), into the atmosphere from orbit, touchdown. Not on arming a burn: PRO is
// the pilot's then. Never while the pilot is on P01, or while an autopilot is armed or
// flying: the question waits until it is free, if the phase still holds.
enum : uint8_t { PHASE_NONE = 0, PHASE_ORBIT, PHASE_RNDZ, PHASE_REENTRY, PHASE_LANDED };
static const char *const PHASE_LIST[] = { "", "ORBIT", "RNDZ & DOCK", "RE-ENTRY", "LANDED" };
static uint8_t g_clWaiting;                   // a phase whose question waits for a free moment
static bool    g_prompts = true;              // the host's tests of other parts turn the prompt off
#if defined(KCM_HOST)
void vbHostPrompts(bool on) { g_prompts = on; }
#endif

static bool apBusy() {
  const ApFrames &f = apFrames();
  const SummaryFrame &s = f.summary;
  return s.valid && ((s.ascent & ASC_ARMED) || (s.orbital & (ORB_ARMED | ORB_EXEC | ORB_APPR)) || (s.landing & (LND_ENGAGED | LND_BRAKE_ARMED)) ||
                     (s.aircraft & ACF_ANY) || (s.rover & (ROV_CRUISE | ROV_RHDG | ROV_RTGT | ROV_FOLLOW)));
}

static int8_t listNamed(const char *n) { for (uint8_t i = 0; i < clListCount(); i++) if (!strcmp(clList(i)->name, n)) return (int8_t)i; return -1; }

static void askPhase(uint8_t phase) {
  if (!g_prompts) return;
  if (dskyProgram() == 1 || apBusy() || (g_v.request && g_v.request != RQ_CHECKLIST)) { g_clWaiting = phase; return; }
  g_clWaiting = PHASE_NONE;
  int8_t l = listNamed(PHASE_LIST[phase]);
  if (l < 0) return;
  uint8_t done, cnt; clCounts((uint8_t)l, done, cnt);
  if (done >= cnt) return;                        // nothing open: nothing to ask
  if (g_clDismissed == phase) return;
  g_clPrompt = l; g_clPhase = phase;
  vbRequest(RQ_CHECKLIST, 1, -1);
}

static void watchPhase() {
  const KspData &k = ksp();
  if (!live() || !k.situation) { g_lastSit = 0; g_lastInAtmo = g_lastNear = false; g_clWaiting = PHASE_NONE; return; }
  uint8_t sit = k.situation;
  bool near = k.hasTarget && k.tgtValid && k.tgtDistance < 2300.0f;
  bool inAtmo = k.atmoValid && k.inAtmo;
  uint8_t phase = PHASE_NONE;
  if (g_lastSit && (sit & SIT_ORBITING) && (g_lastSit & (SIT_FLYING | SIT_SUBORBITAL))) phase = PHASE_ORBIT;
  if (near && !g_lastNear && g_lastSit) phase = PHASE_RNDZ;
  if (inAtmo && !g_lastInAtmo && g_lastSit && (g_lastSit & (SIT_ORBITING | SIT_SUBORBITAL | SIT_ESCAPING)) && k.verticalVel < 0) phase = PHASE_REENTRY;
  if (g_lastSit && (sit & (SIT_LANDED | SIT_SPLASHED)) && (g_lastSit & (SIT_FLYING | SIT_SUBORBITAL))) phase = PHASE_LANDED;
  g_lastSit = sit; g_lastNear = near; g_lastInAtmo = inAtmo;
  if (phase) { if (phase != g_clPhase) g_clDismissed = PHASE_NONE; askPhase(phase); }
  else if (g_clWaiting) askPhase(g_clWaiting);
  if (g_clRecycleMs && (int32_t)(millis() - g_clRecycleMs) >= 0) { g_clRecycleMs = 0; g_clDismissed = PHASE_NONE; askPhase(g_clPhase); }
  (void)SIT_PRELAUNCH;
}

/*-------------------------------------------------------------------------------------
  Service
-------------------------------------------------------------------------------------*/
void vbService() {
  uint32_t now = millis();
  // COMP ACTY: a command acknowledged by the master
  uint32_t acks = extCommandsAcked();
  if (acks != g_ackSeen) { g_ackSeen = acks; g_compMs = now; }
  g_v.compActy = g_compMs && now - g_compMs < COMP_ACTY_MS;
  // V35
  if (g_lamp && now - g_lampMs >= LAMP_ALL_MS + (uint32_t)KEY_COUNT * LAMP_STEP_MS) g_lamp = false;
  // A request whose subject went
  if (g_v.request == RQ_FAR || g_v.request == RQ_MATCH_FIRST) {
    const KspData &k = ksp();
    if (!live() || !k.hasTarget) vbCancel(0);
  }
  if (g_v.request == RQ_LOAD && g_v.verb != 27) vbCancel(0);
  watchPhase();
  // A live monitor, once a second (V06 keeps what it took)
  if (g_monNoun && !g_frozen && now - g_monMs >= MONITOR_MS) { g_monMs = now; takeNoun(); }
  // The registers: a request's noun while it flashes (unless KEY REL), else the verb's
  if (g_v.request && !g_v.keyRel && g_v.rqNoun) {
    const char *nm = "";
    vbNoun(g_v.rqNoun, g_v.r, &nm);
    snprintf(g_v.title, sizeof g_v.title, "V%02u N%02u  %s", g_v.rqVerb, g_v.rqNoun, nm);
    g_v.regs = true;
    return;
  }
  if (g_v.owns) { ownedRegs(); return; }
  if (g_monNoun) {
    memcpy(g_v.r, g_monR, sizeof g_v.r);
    snprintf(g_v.title, sizeof g_v.title, "%s", g_monTitle);
    g_v.regs = true;
    return;
  }
  g_v.regs = false;
}

void vbInit() {
  memset(&g_v, 0, sizeof g_v);
  g_v.rqRow = -1; g_v.hint = "";
  g_alarmN = 0; g_alarmRead = true;
  g_monVerb = g_monNoun = 0; g_frozen = false; g_lamp = false;
  g_ackSeen = extCommandsAcked(); g_compMs = 0;
  g_clPrompt = -1; g_clPhase = g_clDismissed = 0; g_clRecycleMs = 0;
  g_lastSit = 0; g_lastInAtmo = g_lastNear = false; g_clWaiting = 0;
  g_verValid = false; memset(g_ver, 0xFF, sizeof g_ver);
  g_camSet = 0xFF; g_warpMin = 0;
}
