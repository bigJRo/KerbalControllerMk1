/***************************************************************************************
   specs.cpp — SPEC 26, 27, 28, 55, 91, 98 and 99, the requests and the fault messages
   (specs.h; Expansion_Interface_Design.md §3.3, §3.6, §4.4, §4.5). Expansion 0.12.0.

   What each SPEC does is what its verb did in 0.11.0 (design §5), as rows: the pilot
   picks a row with ITEM or the encoder, types a number where the row takes one, and
   EXEC sends. Nothing here flies the vessel except what the verb already did.
****************************************************************************************/
#include "specs.h"
#include "seq_list.h"
#include "dsky.h"
#include "config.h"
#include "ap_frames.h"
#include "ext_target.h"
#include "simpit_link.h"
#include "programs.h"
#include "checklist.h"
#include "recorder.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const uint32_t COMP_ACTY_MS = 200;

// The master's opcodes for these pages (0.19.0; Mission_Autopilot.md §8)
static const uint8_t OP_WARP_TO = 0x63, OP_CAMERA = 0x64, OP_ACTION_GROUP = 0x65, OP_KEY = 0x66;
// 0.13.0 (master 0.20.0; Expansion_Master_Options_Design.md §5.4)
static const uint8_t OP_FINISH = 0x67, OP_DAP_SELECT = 0x68;

// KSP's situation bits (Simpit flight status)
static const uint8_t SIT_LANDED = 0x01, SIT_SPLASHED = 0x02, SIT_FLYING = 0x08,
                     SIT_SUBORBITAL = 0x10, SIT_ORBITING = 0x20, SIT_ESCAPING = 0x40;

static SpecView g_v;
static uint32_t g_ackSeen, g_compMs;
static uint32_t g_restarts;

static float metNow() { return recRecording() ? recMissionTime() : -1.0f; }
static bool live() { const KspData &k = ksp(); return k.connected && k.flightScene; }
const SpecView &spView() { return g_v; }
#if defined(KCM_HOST)
uint32_t spRestarts() { return g_restarts; }
#endif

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
static void clock(float s, bool toGo, char *b, size_t n) {   // T-mm:ss / T+h:mm:ss; MET h:mm:ss
  if (!(fabsf(s) < 1.0e8f)) { snprintf(b, n, "---"); return; }
  long t = labs(lroundf(s));
  const char *sg = toGo ? (s < 0 ? "T+" : "T-") : (s < 0 ? "-" : "");
  if (t >= 86400) snprintf(b, n, "%s%ldd %02ld:%02ld:%02ld", sg, t / 86400, (t / 3600) % 24, (t / 60) % 60, t % 60);
  else if (t >= 3600 || !toGo) snprintf(b, n, "%s%ld:%02ld:%02ld", sg, t / 3600, (t / 60) % 60, t % 60);
  else snprintf(b, n, "%s%02ld:%02ld", sg, t / 60, t % 60);
}

static RowState st(int8_t e, bool hv = false, float v = 0, const char *t = nullptr) {
  RowState s{}; s.engaged = e; s.hasValue = hv; s.value = v; s.text = t; return s;
}

static bool send(uint8_t op, float v) {
  if (dskyView().masterSilent || !extQueueCommand(op, v)) return false;
  return true;
}

/*-------------------------------------------------------------------------------------
  The pages' rows
-------------------------------------------------------------------------------------*/
#define ACT(n)       { n, RK_ACTION, 0, 0, 0, false, 0, OP_LOCAL, 0, "", false }
#define DATA(n)      { n, RK_DATA, 0, 0, 0, false, 0, 0, 0, "", false }

// SPEC 25 DAP (V46, V48; 0.13.0): IN USE, then each limit of A, then of B. The values are
// the master's (the 0xB6 frame); ITEM n +v EXEC sends 0x70–0x77 (dsky.cpp)
static const RowDef S25[] = {
  { "IN USE",  RK_TOGGLE,  0, 0,     0, false, 0,    OP_DAP_SELECT, 0, "", false },
  { "AUTH A",  RK_SETTING, 10, 100,  0, false, 5,    0, 0x70, "%",     false },
  { "RATE A",  RK_SETTING, 0.5f, 20, 1, false, 0.5f, 0, 0x71, "deg/s", false },
  { "MAX-G A", RK_SETTING, 0, 20,    1, false, 0.1f, 0, 0x72, "g",     false },
  { "BANK A",  RK_SETTING, 5, 60,    0, false, 1,    0, 0x73, "deg",   false },
  { "AUTH B",  RK_SETTING, 10, 100,  0, false, 5,    0, 0x74, "%",     false },
  { "RATE B",  RK_SETTING, 0.5f, 20, 1, false, 0.5f, 0, 0x75, "deg/s", false },
  { "MAX-G B", RK_SETTING, 0, 20,    1, false, 0.1f, 0, 0x76, "g",     false },
  { "BANK B",  RK_SETTING, 5, 60,    0, false, 1,    0, 0x77, "deg",   false },
};
static uint8_t dapInUse() { return apfOptionsFresh() && (apFrames().options.flags & OPT_DAP_B) ? 1 : 0; }

// SPEC 26 ACTION GROUPS (V26, V38)
static const RowDef S26[] = {
  { "GROUP",      RK_ACTION, 1, 255, 0, false, 1, OP_LOCAL, OP_LOCAL, "", false },
  { "CTRL GROUP", RK_ACTION, 1, 40,  0, false, 1, OP_LOCAL, OP_LOCAL, "", false },
  DATA("CONTROL GRP"),
};
// SPEC 27 KEYS (V27): KSP's default bindings, from general knowledge; to be checked
struct NamedKey { const char *name; uint8_t vk, mod; bool hold, ask; const char *bind; };
static const NamedKey KEYS[] = {
  { "PRECISION", 0x14, 0, false, false, "Caps Lock" },
  { "THR CUT",   0x58, 0, false, false, "X" },
  { "THR FULL",  0x5A, 0, false, false, "Z" },
  { "TRIM ZERO", 0x58, 4, false, false, "Alt+X" },
  { "CAM VIEW",  0x56, 0, false, false, "V" },
  { "FLT LOG",   0x72, 0, false, false, "F3" },
  { "SAVE AS",   0x74, 4, false, false, "Alt+F5" },
  { "LOAD AS",   0x78, 4, false, true,  "Alt+F9, asks" },
  { "LOAD",      0x78, 0, true,  true,  "F9 held, asks" },
};
static const uint8_t KEY_N = sizeof KEYS / sizeof KEYS[0];
static const RowDef S27[] = {
  ACT("PRECISION"), ACT("THR CUT"), ACT("THR FULL"), ACT("TRIM ZERO"), ACT("CAM VIEW"), ACT("FLT LOG"),
  ACT("SAVE AS"), ACT("LOAD AS"), ACT("LOAD"),
  { "CODE",     RK_SETTING, 1, 254, 0, false, 1, 0, OP_LOCAL, "", false },
  { "MODIFIER", RK_SETTING, 0, 7,   0, false, 1, 0, OP_LOCAL, "", false },
  ACT("SEND CODE"),
};
// SPEC 28 CAMERA (V28, V29)
static const char *const CAM[] = { "AUTO", "FREE", "ORBITAL", "CHASE", "LOCKED" };
static const uint8_t CAM_CODE[] = { 2, 3, 4, 5, 6 };   // Simpit's CAMERA_CONTROL_MODE (FLIGHT_CAMERA_*)
static const RowDef S28[] = { ACT("AUTO"), ACT("FREE"), ACT("ORBITAL"), ACT("CHASE"), ACT("LOCKED"), ACT("NEXT") };
// SPEC 55 WARP (V55 N34)
static const RowDef S55[] = {
  ACT("TO Ap"), ACT("TO Pe"), ACT("TO NODE"), ACT("TO SOI"), ACT("TO MORNING"),
  { "FOR TIME", RK_ACTION, 1, 99999, 0, false, 10, OP_LOCAL, OP_LOCAL, "min", false },
};
// SPEC 91 VERSIONS (V91, V36)
static const char *const UNIT[] = { "EXPANSION", "MASTER", "INFO DISP 1", "INFO DISP 2", "ANNUNCIATOR", "RESOURCE", "SYS INFO" };
static const RowDef S91[] = {
  DATA("EXPANSION"), DATA("MASTER"), DATA("INFO DISP 1"), DATA("INFO DISP 2"), DATA("ANNUNCIATOR"), DATA("RESOURCE"),
  DATA("SYS INFO"), ACT("RESTART"),
};
// SPEC 98 SYS SUMM (§4.5): a fuel's row is left out when the vessel carries none
enum : uint8_t { SY_EC = 0, SY_LF, SY_OX, SY_MONO, SY_SF, SY_HEAT, SY_COMM, SY_CTRL, SY_CREW, SY_STAGE, SY_SDV, SY_VDV, SY_COUNT };
static const RowDef S98[SY_COUNT] = {
  DATA("EC"), DATA("LIQ FUEL"), DATA("OXIDIZER"), DATA("MONOPROP"), DATA("SOLID"), DATA("HEAT"), DATA("COMM"),
  DATA("CONTROL"), DATA("CREW"), DATA("STAGE"), DATA("STAGE dV"), DATA("VESSEL dV"),
};
static const uint8_t SY_RES[SY_COUNT] = { KspData::RES_EC, KspData::RES_LF, KspData::RES_OX, KspData::RES_MONO, KspData::RES_SF,
                                          0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
// SPEC 99 FAULT SUMM: a row per message, named by its source
static SpFault g_fault[SP_FAULTS];
static uint8_t g_faultN;
static char    g_fSrc[SP_FAULTS][12];
static RowDef  S99[SP_FAULTS];
#undef ACT
#undef DATA

struct SpPage { uint8_t id; const char *name; const RowDef *rows; uint8_t count; };
static const SpPage PAGES[] = {
  { SPEC_BASE + 25, "DAP", S25, 9 },
  { SPEC_BASE + 26, "ACTION GROUPS", S26, 3 }, { SPEC_BASE + 27, "KEYS", S27, 12 }, { SPEC_BASE + 28, "CAMERA", S28, 6 },
  { SPEC_BASE + 55, "WARP", S55, 6 }, { SPEC_BASE + 91, "VERSIONS", S91, 8 }, { SPEC_BASE + 98, "SYS SUMM", S98, SY_COUNT },
  { SPEC_BASE + 99, "FAULT SUMM", S99, 0 },
};
static const SpPage *page(uint8_t id) { for (auto &p : PAGES) if (p.id == id) return &p; return nullptr; }
bool spIsPage(uint8_t id) { return page(id) != nullptr; }
const char *spPageName(uint8_t id) { const SpPage *p = page(id); return p ? p->name : nullptr; }

// SYS SUMM's rows shown: all but the fuels the vessel carries none of
static uint8_t sysRows(uint8_t *map) {
  const KspData &k = ksp();
  uint8_t n = 0;
  for (uint8_t i = 0; i < SY_COUNT; i++) {
    uint8_t r = SY_RES[i];
    if (r != 0xFF && i != SY_EC && live() && (k.resValid & (1u << r)) && !(k.resTotal[r] > 0)) continue;
    map[n++] = i;
  }
  return n;
}

uint8_t spRows(uint8_t id) {
  if (id == SPEC_BASE + 99) return g_faultN ? g_faultN : 1;
  if (id == SPEC_BASE + 98) { uint8_t m[SY_COUNT]; return sysRows(m); }
  const SpPage *p = page(id); return p ? p->count : 0;
}

static const RowDef NO_FAULTS = { "NONE", RK_DATA, 0, 0, 0, false, 0, 0, 0, "", false };
const RowDef *spRow(uint8_t id, uint8_t row) {
  if (row >= spRows(id)) return nullptr;
  if (id == SPEC_BASE + 99) return g_faultN ? &S99[row] : &NO_FAULTS;
  if (id == SPEC_BASE + 98) { uint8_t m[SY_COUNT]; sysRows(m); return &S98[m[row]]; }
  return &page(id)->rows[row];
}
static uint8_t sysRowAt(uint8_t row) { uint8_t m[SY_COUNT]; uint8_t n = sysRows(m); return row < n ? m[row] : (uint8_t)SY_COUNT; }

/*-------------------------------------------------------------------------------------
  The pages' own state
-------------------------------------------------------------------------------------*/
static int32_t g_group, g_ctrlGroup;         // SPEC 26 (0 none yet)
static int8_t  g_groupSent = -1;             // the row last sent
static uint8_t g_keyCode, g_keyMod;          // SPEC 27 CODE and MODIFIER
static int8_t  g_keySent = -1;
static uint8_t g_camSet = 0xFF;              // SPEC 28: the last mode set
static bool    g_camNext;
static uint32_t g_warpMin;                   // SPEC 55 FOR TIME, minutes (0 none)
static int8_t  g_warpSent = -1;
static uint8_t g_loadPick;                   // the key a LOAD request is about

// The versions (0xB5, master 0.19.0): master, Information Display 1 and 2, Annunciator,
// Resource Display, System Info Display; 0xFF a unit the master does not know
static uint8_t g_ver[6][3];
static bool    g_verValid;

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
static float warpTimeTo(uint8_t row) {
  const KspData &k = ksp();
  if (!live()) return NAN;
  switch (row) {
    case 0: return k.apsValid ? (float)k.timeToAp : NAN;
    case 1: return k.apsValid ? (float)k.timeToPe : NAN;
    case 2: return k.nodeValid ? k.nodeTime : NAN;
    default: return NAN;                     // Simpit gives no time to the SOI change or the morning
  }
}

// SYS SUMM: a fraction's state
static const char *resState(float avail, float total, bool &warn) {
  warn = false;
  if (!(total > 0)) return nullptr;
  if (avail / total < 0.10f) { warn = true; return "LOW"; }
  return "OK";
}

RowState spRowState(uint8_t id, uint8_t row) {
  static char t[3][24];
  const KspData &k = ksp();
  const bool L = live();
  switch (id) {
    case SPEC_BASE + 25: {
      bool fr = apfOptionsFresh();
      if (row == 0) return st(-1, false, 0, fr ? (dapInUse() ? "B" : "A") : nullptr);
      uint8_t set = (uint8_t)((row - 1) / 4), fld = (uint8_t)((row - 1) % 4);
      return st(fr && set == dapInUse() ? 1 : -1, fr, apFrames().options.set[set][fld]);
    }
    case SPEC_BASE + 26:
      if (row == 0) {
        RowState s = st(-1, g_group > 0, (float)g_group);
        if (g_group > 0 && k.cagValid) s.text = cagOn((uint16_t)g_group) ? "ON" : "OFF";
        if (g_groupSent == 0) snprintf(s.note, sizeof s.note, "SENT");
        return s;
      }
      if (row == 1) {
        RowState s = st(-1, g_ctrlGroup > 0, (float)g_ctrlGroup);
        uint8_t cg = ctrlGroup();
        if (g_ctrlGroup > 0 && cg) {
          long abs = g_ctrlGroup + (cg - 1) * 40;
          snprintf(t[0], sizeof t[0], "%ld %s", abs, !k.cagValid ? "" : cagOn((uint16_t)abs) ? "ON" : "OFF");
          s.text = t[0];
        }
        return s;
      }
      return st(-1);
    case SPEC_BASE + 27:
      if (row < KEY_N) return st(-1, false, 0, g_keySent == (int8_t)row ? "SENT" : nullptr);
      if (row == KEY_N) return st(-1, g_keyCode > 0, g_keyCode);
      if (row == KEY_N + 1) return st(-1, true, g_keyMod);
      return st(-1, false, 0, g_keySent == (int8_t)row ? "SENT" : nullptr);
    case SPEC_BASE + 28:
      if (row < 5) return st(-1, false, 0, g_camSet == row ? "SET" : nullptr);
      return st(-1, false, 0, g_camNext ? "STEPPED" : nullptr);
    case SPEC_BASE + 55: {
      RowState s = st(-1, row == 5 && g_warpMin > 0, (float)g_warpMin, g_warpSent == (int8_t)row ? "SENT" : nullptr);
      if (row < 5) clock(warpTimeTo(row), true, s.note, sizeof s.note);
      return s;
    }
    case SPEC_BASE + 91: return st(-1);
    case SPEC_BASE + 98: {
      RowState s = st(-1);
      uint8_t i = sysRowAt(row);
      if (!L) return s;
      if (i <= SY_SF) {
        uint8_t r = SY_RES[i];
        if (k.resValid & (1u << r)) s.text = resState(k.resAvail[r], k.resTotal[r], s.warn);
      } else if (i == SY_HEAT && k.heatValid) { s.warn = k.heatPct > 80; s.text = s.warn ? "HOT" : "OK"; }
      else if (i == SY_COMM) { s.warn = k.commNet < 25; s.text = s.warn ? "WEAK" : "OK"; }
      else if (i == SY_CTRL) { s.warn = k.controlLevel == 0; s.text = s.warn ? "NO CONTROL" : "OK"; }
      else if (i == SY_CREW && k.recoverable) s.text = "RECOVER";
      return s;
    }
    case SPEC_BASE + 99: {
      if (!g_faultN || row >= g_faultN) return st(-1);
      RowState s = st(-1, false, 0, g_fault[row].ack ? "ACK" : "NEW");
      s.warn = !g_fault[row].ack;
      return s;
    }
  }
  return st(-1);
}

void spValueText(uint8_t id, uint8_t row, char *b, size_t n) {
  const KspData &k = ksp();
  const bool L = live();
  b[0] = 0;
  switch (id) {
    case SPEC_BASE + 26: if (row == 2) { uint8_t cg = ctrlGroup(); if (cg) snprintf(b, n, "%u", cg); else snprintf(b, n, "---"); } return;
    case SPEC_BASE + 91:
      if (row == 0) snprintf(b, n, "%s", KCM_EXP_VERSION);
      else if (row < 7) {
        if (!g_verValid || g_ver[row - 1][0] == 0xFF) snprintf(b, n, "---");
        else snprintf(b, n, "%u.%u.%u", g_ver[row - 1][0], g_ver[row - 1][1], g_ver[row - 1][2]);
      }
      return;
    case SPEC_BASE + 98: {
      uint8_t i = sysRowAt(row);
      if (!L) { snprintf(b, n, "---"); return; }
      if (i <= SY_SF) {
        uint8_t r = SY_RES[i];
        if (!(k.resValid & (1u << r))) { snprintf(b, n, "---"); return; }
        char a[16], c[16]; grouped(k.resAvail[r], 0, a, sizeof a); grouped(k.resTotal[r], 0, c, sizeof c);
        snprintf(b, n, "%s / %s", a, c);
        return;
      }
      switch (i) {
        case SY_HEAT:  if (k.heatValid) snprintf(b, n, "%u %%", k.heatPct); else snprintf(b, n, "---"); return;
        case SY_COMM:  snprintf(b, n, "%u %%", k.commNet); return;
        case SY_CTRL: { static const char *const LV[] = { "NONE", "PARTIAL UNMANNED", "PARTIAL MANNED", "FULL" }; snprintf(b, n, "%s", LV[k.controlLevel & 3]); return; }
        case SY_CREW:  snprintf(b, n, "%u / %u", k.crewCount, k.crewCapacity); return;
        case SY_STAGE: snprintf(b, n, "%u", k.stage); return;
        case SY_SDV:   grouped(k.dvValid ? k.stageDv : NAN, 0, b, n, "m/s"); return;
        case SY_VDV:   grouped(k.dvValid ? k.totalDv : NAN, 0, b, n, "m/s"); return;
      }
      return;
    }
    case SPEC_BASE + 99:
      if (!g_faultN) snprintf(b, n, "No messages");
      else if (row < g_faultN) snprintf(b, n, "%s", g_fault[row].text);
      return;
  }
}

void spRangeText(uint8_t id, uint8_t row, char *b, size_t n) {
  b[0] = 0;
  switch (id) {
    case SPEC_BASE + 25: {
      static const char *const R[] = { "10-100 %", "0.5-20 deg/s", "0-20 g, 0 off", "5-60 deg" };
      if (row == 0) snprintf(b, n, "EXEC or softkey C");
      else snprintf(b, n, "%s", R[(row - 1) % 4]);
      return;
    }
    case SPEC_BASE + 26:
      if (row == 0) snprintf(b, n, "KSP's own number");
      else if (row == 1) snprintf(b, n, "In the control group");
      else snprintf(b, n, "From the master's panel");
      return;
    case SPEC_BASE + 27:
      if (row < KEY_N) snprintf(b, n, "%s", KEYS[row].bind);
      else if (row == KEY_N) snprintf(b, n, "Windows key code 1-254");
      else if (row == KEY_N + 1) snprintf(b, n, "1 SHIFT, 2 CTRL, 4 ALT");
      else snprintf(b, n, "CODE with MODIFIER");
      return;
    case SPEC_BASE + 28: if (g_camSet < 5 && row == g_camSet) snprintf(b, n, "Last set"); return;
    case SPEC_BASE + 55: if (row == 3 || row == 4) snprintf(b, n, "KSP finds the time"); else if (row == 5) snprintf(b, n, "Minutes from now"); return;
    case SPEC_BASE + 91: if (row == 7) snprintf(b, n, "Asks first"); return;
    case SPEC_BASE + 98: {
      uint8_t i = sysRowAt(row);
      if (i <= SY_SF) {
        const KspData &k = ksp(); uint8_t r = SY_RES[i];
        if (live() && (k.resValid & (1u << r)) && k.resTotal[r] > 0) snprintf(b, n, "%.0f %%", (double)(100.0f * k.resAvail[r] / k.resTotal[r]));
      }
      return;
    }
    case SPEC_BASE + 99:
      if (row < g_faultN) { if (g_fault[row].met >= 0) clock(g_fault[row].met, false, b, n); else snprintf(b, n, "---"); }
      return;
  }
}

/*-------------------------------------------------------------------------------------
  EXEC and ITEM on these pages
-------------------------------------------------------------------------------------*/
static bool sendKey(uint8_t i) {
  const NamedKey &nk = KEYS[i];
  return send(OP_KEY, (float)(nk.vk | ((uint32_t)nk.mod << 8) | (nk.hold ? 0x800u : 0)));
}

bool spExec(uint8_t id, uint8_t row) {
  switch (id) {
    case SPEC_BASE + 25:
      if (row != 0 || !apfOptionsFresh()) return false;
      return send(OP_DAP_SELECT, dapInUse() ? 0.0f : 1.0f);
    case SPEC_BASE + 26: {
      if (row == 0) { if (!(g_group > 0) || !send(OP_ACTION_GROUP, (float)g_group)) return false; }
      else if (row == 1) { if (!(g_ctrlGroup > 0) || !send(OP_ACTION_GROUP, -(float)g_ctrlGroup)) return false; }
      else return false;
      g_groupSent = (int8_t)row;
      return true;
    }
    case SPEC_BASE + 27:
      if (row < KEY_N) {
        const NamedKey &nk = KEYS[row];
        if ((!strcmp(nk.name, "THR CUT") || !strcmp(nk.name, "THR FULL")) && throttleHeld()) return false;
        if (nk.ask) { g_loadPick = row; return spRequest(RQ_LOAD, id, (int8_t)row); }
        if (!sendKey(row)) return false;
        g_keySent = (int8_t)row;
        return true;
      }
      if (row == KEY_N + 2) {
        if (!g_keyCode || !send(OP_KEY, (float)(g_keyCode | ((uint32_t)(g_keyMod & 7) << 8)))) return false;
        g_keySent = (int8_t)row;
        return true;
      }
      return false;
    case SPEC_BASE + 28:
      if (row < 5) { if (!send(OP_CAMERA, (float)CAM_CODE[row])) return false; g_camSet = row; g_camNext = false; return true; }
      if (!send(OP_CAMERA, 0.0f)) return false;
      g_camNext = true;
      return true;
    case SPEC_BASE + 55:
      if (row < 5) { if (!send(OP_WARP_TO, (float)(row + 1))) return false; }      // 1 Ap, 2 Pe, 3 node, 4 SOI, 5 morning
      else { if (!g_warpMin || !send(OP_WARP_TO, -(float)g_warpMin * 60.0f)) return false; }   // negative: seconds from now
      g_warpSent = (int8_t)row;
      return true;
    case SPEC_BASE + 91:
      if (row == 7) return spRequest(RQ_RESTART, id, (int8_t)row);
      return false;
  }
  return false;
}

bool spSet(uint8_t id, uint8_t row, float v) {
  long n = lroundf(v);
  switch (id) {
    case SPEC_BASE + 26: if (row == 0) g_group = n; else if (row == 1) g_ctrlGroup = n; else return false; g_groupSent = -1; return true;
    case SPEC_BASE + 27: if (row == KEY_N) g_keyCode = (uint8_t)n; else if (row == KEY_N + 1) g_keyMod = (uint8_t)n; else return false; g_keySent = -1; return true;
    case SPEC_BASE + 55: if (row != 5) return false; g_warpMin = (uint32_t)n; g_warpSent = -1; return true;
  }
  return false;
}

void spOpened(uint8_t id) { (void)id; }

/*-------------------------------------------------------------------------------------
  Faults (§4.4)
-------------------------------------------------------------------------------------*/
uint8_t spFaultCount() { return g_faultN; }
const SpFault &spFaultAt(uint8_t i) { return g_fault[i < g_faultN ? i : 0]; }
bool spFaultNew() { for (uint8_t i = 0; i < g_faultN; i++) if (!g_fault[i].ack) return true; return false; }

void spFaultSource(const SpFault &f, char *b, size_t n) {
  switch (f.src) {
    case FS_LINK: snprintf(b, n, "MASTER"); break;
    case FS_KSP: snprintf(b, n, "KSP"); break;
    case FS_CHECKLIST: snprintf(b, n, "CHECKLIST"); break;
    case FS_CARD: snprintf(b, n, "CARD"); break;
    default:
      if (f.src >= SPEC_BASE) snprintf(b, n, "SPEC %u", f.src - SPEC_BASE);
      else snprintf(b, n, "P%02u", f.src);
  }
}

static void rebuildRows() {
  for (uint8_t i = 0; i < g_faultN; i++) {
    spFaultSource(g_fault[i], g_fSrc[i], sizeof g_fSrc[i]);
    S99[i] = { g_fSrc[i], RK_DATA, 0, 0, 0, false, 0, 0, 0, "", false };
  }
}

void spFault(uint8_t reason, uint8_t src, const char *text) {
  if (g_faultN < SP_FAULTS) g_faultN++;
  memmove(&g_fault[1], &g_fault[0], sizeof g_fault[0] * (g_faultN - 1));
  SpFault &f = g_fault[0];
  f.reason = reason; f.src = src; f.met = metNow(); f.ack = false;
  snprintf(f.text, sizeof f.text, "%s", text);
  g_v.line = 0;                               // the newest takes the line
  rebuildRows();
}

void spAck() {
  if (g_v.line >= 0 && !g_fault[g_v.line].ack) { g_fault[g_v.line].ack = true; return; }
  for (int8_t i = (int8_t)g_faultN - 1; i >= 0; i--)          // the oldest not yet acknowledged
    if (!g_fault[i].ack) { g_v.line = i; return; }
}
void spMsgReset() { g_v.line = -1; }

/*-------------------------------------------------------------------------------------
  Requests (§3.6)
-------------------------------------------------------------------------------------*/
static int8_t g_clPrompt = -1;               // the list the checklist request asks about
static bool   g_finSeen, g_finDeclined, g_finArmedSeen;   // ENG FAIL (0.13.0): the offer as last seen; answered
static uint8_t g_clPhase, g_clDismissed;

bool spRequest(uint8_t rq, uint8_t prog, int8_t row) {
  if (g_v.request && g_v.request != rq) return false;
  g_v.request = rq; g_v.rqProg = prog; g_v.rqRow = row;
  switch (rq) {
    case RQ_FAR:         snprintf(g_v.rqText, sizeof g_v.rqText, "KILL REL FAR?  PRO arm"); break;
    case RQ_MATCH_FIRST: snprintf(g_v.rqText, sizeof g_v.rqText, "MATCH FIRST?  PRO arm"); break;
    case RQ_TGT_FAR:     snprintf(g_v.rqText, sizeof g_v.rqText, "TGT FAR?  PRO engage"); break;
    case RQ_WINDOW:      snprintf(g_v.rqText, sizeof g_v.rqText, (apFrames().ascent.flags & ASC_NOPASS) ? "NO PASS?  PRO arm" : "NO PHASE?  PRO arm"); break;
    case RQ_CHECKLIST:   snprintf(g_v.rqText, sizeof g_v.rqText, "CHECKLIST %s OPEN  PRO open",
                                  g_clPrompt >= 0 ? clList((uint8_t)g_clPrompt)->section : ""); break;
    case RQ_RESTART:     snprintf(g_v.rqText, sizeof g_v.rqText, "RESTART?  PRO"); break;
    case RQ_LOAD:        snprintf(g_v.rqText, sizeof g_v.rqText, "%s?  PRO send", KEYS[g_loadPick].name); break;
    case RQ_FINISH:      snprintf(g_v.rqText, sizeof g_v.rqText, "ENG FAIL  PRO stage + finish"); break;
    case RQ_SEQ_DELETE:  snprintf(g_v.rqText, sizeof g_v.rqText, "DELETE RULE %d?  PRO", row + 1); break;
  }
  return true;
}
void spCancel(uint8_t rq) {
  if (!g_v.request || (rq && g_v.request != rq)) return;
  g_v.request = RQ_NONE; g_v.rqText[0] = 0; g_v.rqRow = -1;
}

static void restart() {
  g_restarts++;
#if !defined(KCM_HOST)
  SCB_AIRCR = 0x05FA0004;                    // the Teensy's system reset
#endif
}

void spAnswer(bool yes) {
  uint8_t rq = g_v.request, prog = g_v.rqProg; int8_t row = g_v.rqRow;
  spCancel(0);
  switch (rq) {
    case RQ_FAR: case RQ_MATCH_FIRST: case RQ_TGT_FAR: case RQ_WINDOW: dskyAnswer(rq, yes, prog, row); break;
    case RQ_CHECKLIST:
      if (yes && g_clPrompt >= 0) dskyOpenChecklist((uint8_t)g_clPrompt);
      else g_clDismissed = g_clPhase;         // RESUME: not again in this phase (question 4)
      break;
    case RQ_RESTART: if (yes) restart(); break;
    case RQ_SEQ_DELETE: seqDeleteAnswer(yes, row); break;
    case RQ_LOAD: if (yes && sendKey(g_loadPick)) g_keySent = (int8_t)g_loadPick; break;
    case RQ_FINISH:                           // answered either way: not asked again while this offer stands
      g_finDeclined = true;
      if (yes && !send(OP_FINISH, 0.0f)) spFault(HP_REASON_REFUSED, prog, "REFUSED");
      break;
  }
}

/*-------------------------------------------------------------------------------------
  The checklist request: a list for the flight phase now, with open items
-------------------------------------------------------------------------------------*/
// The phases asked about, each on its event: orbit reached, a target within 2.3 km (KSP's
// physics range), into the atmosphere from orbit, touchdown. Never while the pilot is on
// OPS 1, or while an autopilot is armed or flying: the question waits until it is free.
enum : uint8_t { PHASE_NONE = 0, PHASE_ORBIT, PHASE_RNDZ, PHASE_REENTRY, PHASE_LANDED };
static const char *const PHASE_LIST[] = { "", "ORBIT", "RNDZ & DOCK", "RE-ENTRY", "LANDED" };
static uint8_t g_clWaiting, g_lastSit;
static bool    g_lastInAtmo, g_lastNear;
static bool    g_prompts = true;
#if defined(KCM_HOST)
void spHostPrompts(bool on) { g_prompts = on; }
#endif

static bool apBusy() {
  const SummaryFrame &s = apFrames().summary;
  return s.valid && ((s.ascent & ASC_ARMED) || (s.orbital & (ORB_ARMED | ORB_EXEC | ORB_APPR)) || (s.landing & (LND_ENGAGED | LND_BRAKE_ARMED)) ||
                     (s.aircraft & ACF_ANY) || (s.rover & (ROV_CRUISE | ROV_RHDG | ROV_RTGT | ROV_FOLLOW)));
}
static int8_t listNamed(const char *n) { for (uint8_t i = 0; i < clListCount(); i++) if (!strcmp(clList(i)->name, n)) return (int8_t)i; return -1; }

static void askPhase(uint8_t phase) {
  if (!g_prompts) return;
  if (dskyView().ops == 1 || apBusy() || (g_v.request && g_v.request != RQ_CHECKLIST)) { g_clWaiting = phase; return; }
  g_clWaiting = PHASE_NONE;
  int8_t l = listNamed(PHASE_LIST[phase]);
  if (l < 0) return;
  uint8_t done, cnt; clCounts((uint8_t)l, done, cnt);
  if (done >= cnt || g_clDismissed == phase) return;
  g_clPrompt = l; g_clPhase = phase;
  spRequest(RQ_CHECKLIST, 1, -1);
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
  if (phase) { g_clDismissed = PHASE_NONE; askPhase(phase); }   // each event asks afresh; RESUME holds until the next
  else if (g_clWaiting) askPhase(g_clWaiting);
}

/*-------------------------------------------------------------------------------------
  What makes a message (§4.4), besides the reasons and REFUSED that dsky.cpp raises:
  the master and KSP links lost or back, the checklist cautions, a card error
-------------------------------------------------------------------------------------*/
static bool    g_masterSeen, g_masterWas, g_kspSeen, g_kspWas;
static uint8_t g_cauWas, g_cardWas;
static void watchFaults() {
  bool m = !extMasterSilent();
  if (g_masterSeen && m != g_masterWas) spFault(0, FS_LINK, m ? "LINK BACK" : "SILENT");
  if (m) g_masterSeen = true;
  g_masterWas = m;
  bool k = ksp().connected;
  if (g_kspSeen && k != g_kspWas) spFault(0, FS_KSP, k ? "LINK BACK" : "LINK LOST");
  if (k) g_kspSeen = true;
  g_kspWas = k;
  uint8_t c = clCautions(), up = (uint8_t)(c & ~g_cauWas);
  if (up & CAU_CHUTE) spFault(0, FS_CHECKLIST, "CHECK CHUTE");
  if (up & CAU_CHUTE_FAST) spFault(0, FS_CHECKLIST, "CHUTE FAST");
  if (up & CAU_GEAR) spFault(0, FS_CHECKLIST, "CHECK GEAR");
  g_cauWas = c;
  uint8_t card = recCard();
  if (card != g_cardWas && (card == RCARD_FULL || card == RCARD_FAILED)) spFault(0, FS_CARD, card == RCARD_FULL ? "REC CARD FULL" : "REC CARD FAILED");
  g_cardWas = card;
}

/*-------------------------------------------------------------------------------------
  Service
-------------------------------------------------------------------------------------*/
bool spIngestVersions(const uint8_t *b, uint8_t n) {
  if (n != 19 || b[0] != SYNC_VERSIONS) return false;
  memcpy(g_ver, b + 1, 18);
  g_verValid = true;
  return true;
}

// ENG FAIL (§2.2 of the options design, 0.13.0): while the master offers FINISH the request
// stands on the message line (it waits for another request to go); RESUME declines this
// offer; the offer gone, the request goes. FINISH ARMED is a message.
static void watchFinish() {
  const OptionsFrame &o = apFrames().options;
  bool fr = apfOptionsFresh(), offer = fr && (o.flags & OPT_FINISH), armed = fr && (o.flags & OPT_FINISH_ARMED);
  uint8_t page = dskyBurnPage(apFrames().orbital.mode);
  if (!page) page = 30;
  if (!offer) { if (g_v.request == RQ_FINISH) spCancel(RQ_FINISH); g_finDeclined = false; }
  else if (!g_finDeclined && !g_v.request) spRequest(RQ_FINISH, page, -1);
  if (armed && !g_finArmedSeen) spFault(0, page, "FINISH ARMED");
  g_finSeen = offer; g_finArmedSeen = armed;
}

void spService() {
  uint32_t now = millis();
  uint32_t acks = extCommandsAcked();
  if (acks != g_ackSeen) { g_ackSeen = acks; g_compMs = now; }
  g_v.compActy = g_compMs && now - g_compMs < COMP_ACTY_MS;
  if (g_v.request == RQ_FAR || g_v.request == RQ_MATCH_FIRST || g_v.request == RQ_TGT_FAR) { if (!live() || !ksp().hasTarget) spCancel(0); }
  watchPhase();
  watchFaults();
  watchFinish();
  g_v.sysWarn = false;
  for (uint8_t r = 0, n = spRows(SPEC_BASE + 98); r < n; r++) if (spRowState(SPEC_BASE + 98, r).warn) g_v.sysWarn = true;
}

void spInit() {
  memset(&g_v, 0, sizeof g_v);
  g_v.rqRow = -1; g_v.line = -1;
  g_faultN = 0;
  g_ackSeen = extCommandsAcked(); g_compMs = 0;
  g_clPrompt = -1; g_clPhase = g_clDismissed = 0; g_clWaiting = 0;
  g_lastSit = 0; g_lastInAtmo = g_lastNear = false;
  g_masterSeen = g_masterWas = g_kspSeen = g_kspWas = false; g_cauWas = 0; g_cardWas = RCARD_OK;
  g_verValid = false; memset(g_ver, 0xFF, sizeof g_ver);
  g_finSeen = g_finDeclined = g_finArmedSeen = false;
  g_group = g_ctrlGroup = 0; g_groupSent = g_keySent = g_warpSent = -1;
  g_keyCode = 0; g_keyMod = 0; g_camSet = 0xFF; g_camNext = false; g_warpMin = 0;
}
