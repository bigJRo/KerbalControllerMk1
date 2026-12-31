/***************************************************************************************
   checklist.cpp — P01 CHECKLIST: the manual's lists, what is sensed, hand ticks, N/A
   per vessel on the microSD card, and the two cautions (Expansion_Checklists.md).

     Items     worked out afresh whenever asked (the screen asks every frame), so a done
               item opens again the moment it is undone. A sensed item whose source is
               missing (no panel frame, CAGs not reported, a display not answering)
               reads "---" and counts as open.
     Ticks     PRO on an item that cannot be sensed; in RAM until RESET LIST, a vessel
               change or leaving the flight scene.
     N/A       PRO on a sensed item that is open; again clears it. Per vessel (FNV-1a
               of its name), one 64-bit mask per list, in /CHECK/<hash>.NA on the card,
               written CL_SAVE_SETTLE_MS after the last change (cl_store.cpp). Without a
               card they last for the session.
     Cautions  CHECK CHUTE and CHECK GEAR (§6): raised from the panel frame and the
               expansion's own telemetry; RSET silences the PROG light until the caution
               clears and comes back; an N/A on the matching switch item in any list of
               this vessel silences it altogether. None in demo, outside a flight scene,
               or without the panel frame.
****************************************************************************************/
#include "checklist.h"
#include "ap_frames.h"
#include "checklists_data.h"
#include "cl_store.h"
#include "config.h"
#include "ext_target.h"
#include "programs.h"
#include "simpit_link.h"
#include <KerbalSimpit.h>          // GEAR_ACTION
#include <KerbalDisplayCommon.h>   // kdcChuteEnvelope: the shared chute rule
#include <stdio.h>
#include <string.h>

static const uint32_t CL_SAVE_SETTLE_MS = 2000;
static const uint8_t  SW_CHUTE = 9, SW_GEAR = 10;
static const float    CHUTE_BELOW_M = 20000.0f, GEAR_BELOW_M = 200.0f;
static const uint8_t  KSP_TYPE_ROVER = 5, KSP_TYPE_PLANE = 8;
static const uint8_t  KSP_SIT_LANDED = 0x01, KSP_SIT_SPLASHED = 0x02, KSP_SIT_PRELAUNCH = 0x04;

static PanelFrame g_pf;
static int8_t     g_open = -1;
static uint64_t   g_tick[CL_LIST_COUNT], g_na[CL_LIST_COUNT];
static char       g_vessel[32];
static bool       g_inFlight;
static bool       g_dirty;
static uint32_t   g_dirtyMs;
static uint8_t    g_ack;                       // cautions silenced by RSET
static bool       g_card;

/*-------------------------------------------------------------------------------------
  The panel-state frame
-------------------------------------------------------------------------------------*/
bool clIngestPanel(const uint8_t *b, uint8_t n) {
  if (n != LEN_PANEL_STATE || b[0] != SYNC_PANEL_STATE) return false;
  PanelFrame f = {};
  f.valid = true; f.ms = millis();
  f.sw[0] = b[1]; f.sw[1] = b[2]; f.known = b[3]; f.modeGrp = b[4];
  memcpy(&f.cags, b + 5, 4);
  f.sas = b[9]; f.warp = b[10]; f.gpws = b[11];
  memcpy(&f.gpwsThr, b + 12, 2);
  memcpy(&f.prewarp, b + 14, 2);
  f.actions = b[16]; f.id1 = b[17]; f.id2 = b[18]; f.disp = b[19]; f.preset = b[20];
  g_pf = f;
  return true;
}
const PanelFrame &clPanel() { return g_pf; }
bool clPanelLive() { return g_pf.valid && millis() - g_pf.ms < PANEL_STALE_MS; }

static bool swOn(uint8_t id) { return id >= 1 && id <= 16 && ((g_pf.sw[(id - 1) / 8] >> ((id - 1) % 8)) & 1); }
static bool cagOn(uint8_t n) { return n >= 13 && n <= 39 && ((g_pf.cags >> (n - 13)) & 1); }

/*-------------------------------------------------------------------------------------
  Words for the NOW column
-------------------------------------------------------------------------------------*/
static const char *const SW_OFF[17] = { "", "OPER", "OPER", "NORM", "INHIB", "NORM", "INHIB", "SAFE", "STD",
                                        "SAFE", "UP", "REL", "OFF", "OFF", "OFF", "NORM", "MUTE" };
static const char *const SW_ON[17]  = { "", "RST",   "CLR", "AUX", "XMIT", "TEST", "ENAB", "ARM", "FINE",
                                        "ARM", "DOWN", "LOCK", "ILLUM", "ENAB", "ENAB", "PREC", "LIVE" };
static const char *sasName(uint8_t m) {
  static const char *const n[] = { "STAB ASSIST", "PROGRADE", "RETROGRADE", "NORMAL", "ANTINORMAL",
                                   "RADIAL IN", "RADIAL OUT", "TARGET", "ANTI-TARGET", "MANEUVER" };
  return m < 10 ? n[m] : "SAS OFF";
}
static const char *screenName(uint8_t s) {
  static const char *const n[] = { "LAUNCH", "ORBIT", "SPACECRAFT", "MANEUVER", "TARGET", "DOCKING", "LANDING",
                                   "VEHICLE", "AIRCRAFT", "ROVER", "ORBIT ADV", "RE-ENTRY", "ASCENT A/P",
                                   "NAVIGATION", "ACFT A/P", "ROVER A/P", "ORBITAL A/P", "LANDING A/P", "MAP" };
  return s < 19 ? n[s] : "?";
}
static const char *presetName(uint8_t p) {
  static const char *const n[] = { "CUSTOM", "SPC", "XPD", "SRF", "ACFT", "LSP", "ADV" };
  return p < 7 ? n[p] : "?";
}

/*-------------------------------------------------------------------------------------
  One item: sensed, and against what the manual wants. 1 matches, 0 does not, −1 no data
-------------------------------------------------------------------------------------*/
static int8_t sense(const ClItem &it, char *now, size_t n) {
  char tmp[2]; if (!now) { now = tmp; n = sizeof tmp; }
  now[0] = 0;
  const KspData &k = ksp();
  bool live = clPanelLive();
  auto none = [&]() -> int8_t { snprintf(now, n, "---"); return -1; };
  switch (it.test) {
    case CT_NONE: case CT_HAND: return -1;
    case CT_SWITCH: {
      if (!live || !(g_pf.known & 0x01)) return none();
      bool on = swOn(it.a);
      snprintf(now, n, "%s", on ? SW_ON[it.a] : SW_OFF[it.a]);
      return on == (it.b != 0);
    }
    case CT_GEAR_200: {
      if (!live || !(g_pf.known & 0x01) || !k.connected || !k.flightScene || !k.altValid) return none();
      bool down = swOn(it.a);
      snprintf(now, n, "%s", down ? "DOWN" : "UP");
      return down == (k.radarAlt < GEAR_BELOW_M);
    }
    case CT_CAG: {
      if (!live || !(g_pf.known & 0x02)) return none();
      bool on = cagOn(it.a);
      if (it.a == 35 || it.a == 36) {                    // control point: PRI or ALT
        bool pri = cagOn(35), alt = cagOn(36);
        snprintf(now, n, "%s", pri ? "PRI" : alt ? "ALT" : "NONE");
        return on;
      }
      snprintf(now, n, "%s", on ? "ON" : "OFF");
      return on == (it.b != 0);
    }
    case CT_SM: {
      if (!live || !(g_pf.known & 0x02)) return none();
      uint8_t cut = (uint8_t)(it.b & 0xFF), want = (uint8_t)(it.b >> 8);
      uint8_t st = cagOn(cut) ? 2 : cagOn(it.a) ? 1 : 0;
      bool chute = it.a != 19;
      snprintf(now, n, "%s", st == 2 ? (chute ? "CUT" : "RELEASED") : st == 1 ? "DEPLOYED" : "READY");
      return st == want;
    }
    case CT_SAS:
      if (!live || !(g_pf.known & 0x08)) return none();
      snprintf(now, n, "%s", sasName(g_pf.sas));
      return g_pf.sas == it.a;
    case CT_MODE: {
      if (!live || !(g_pf.known & 0x01)) return none();
      static const char *const m[] = { "RVR", "PLN", "SPC", "?" };
      snprintf(now, n, "%s", m[g_pf.modeGrp & 3]);
      return (g_pf.modeGrp & 3) == it.a;
    }
    case CT_GROUP: {
      if (!live) return none();
      uint8_t g = (g_pf.modeGrp >> 4) & 7;
      snprintf(now, n, "%u", g);
      return (it.b >> g) & 1;
    }
    case CT_WARP:
      if (!live) return none();
      if (g_pf.warp) snprintf(now, n, "WARP %u", g_pf.warp); else snprintf(now, n, "1x");
      return g_pf.warp == 0;
    case CT_PREWARP:
      if (!live || !(g_pf.known & 0x20)) return none();
      snprintf(now, n, "%u MIN", g_pf.prewarp);
      return g_pf.prewarp == it.b;
    case CT_TRIM: {
      if (!live) return none();
      bool set = g_pf.known & 0x80;
      snprintf(now, n, "%s", set ? "SET" : "CLEAR");
      return !set;
    }
    case CT_GPWS: {
      if (!live || !(g_pf.known & 0x10)) return none();
      uint8_t m = g_pf.gpws & 3; bool radar = g_pf.gpws & 0x08;
      snprintf(now, n, "%s%s", m == 0 ? "OFF" : m == 1 ? "FULL" : "CALLOUTS", radar ? "+RNDZ" : "");
      return m == it.a && (!it.b || radar);
    }
    case CT_GPWS_THR:
      if (!live || !(g_pf.known & 0x10)) return none();
      snprintf(now, n, "%d m", g_pf.gpwsThr);
      return g_pf.gpwsThr == (int16_t)it.b;
    case CT_ID: {
      bool two = it.a == 2;
      if (!live || !(g_pf.disp & (two ? 0x08 : 0x04))) return none();
      uint8_t s = two ? g_pf.id2 : g_pf.id1;
      bool aut = g_pf.disp & (two ? 0x02 : 0x01);
      if (!two && s == 18) { snprintf(now, n, "INPUT TEST"); return 0; }   // unit 1's 18 is its input test
      snprintf(now, n, "%s %s", aut ? "AUTO" : "HAND", s == 0xFF ? "?" : screenName(s));
      return aut && s < 32 && (it.b == 0 || ((it.b >> s) & 1));
    }
    case CT_RD:
      if (!live || !(g_pf.disp & 0x10)) return none();
      snprintf(now, n, "%s", presetName(g_pf.preset));
      return g_pf.preset == it.a;
  }
  return -1;
}

ClState clItemState(uint8_t list, uint8_t i, char *now, size_t n) {
  if (now && n) now[0] = 0;
  if (list >= CL_LIST_COUNT || i >= CL_LISTS[list].count) return CS_NOTCHECKED;
  const ClItem &it = CL_LISTS[list].items[i];
  if (it.test == CT_NONE) return (it.flags & CLF_ASREQ) ? CS_ASREQ : CS_NOTCHECKED;
  if ((g_na[list] >> i) & 1) { sense(it, now, n); return CS_NA; }
  if (it.test == CT_HAND) return ((g_tick[list] >> i) & 1) ? CS_TICKED : CS_CHECK;
  int8_t m = sense(it, now, n);
  if (m == 1) return CS_DONE;
  return (it.flags & CLF_ASREQ) ? CS_ASREQ : CS_OPEN;
}

void clCounts(uint8_t list, uint8_t &done, uint8_t &counted) {
  done = counted = 0;
  if (list >= CL_LIST_COUNT) return;
  for (uint8_t i = 0; i < CL_LISTS[list].count; i++) {
    ClState s = clItemState(list, i);
    if (s == CS_ASREQ || s == CS_NOTCHECKED) continue;
    counted++;
    if (s == CS_DONE || s == CS_TICKED || s == CS_NA) done++;
  }
}

const char *clSourceText(const ClItem &it) {
  switch (it.test) {
    case CT_NONE:     return "Not checked (as required)";
    case CT_HAND:     return "Not sensed: PRO ticks it";
    case CT_SWITCH:   return "The switch, from the master";
    case CT_GEAR_200: return "GEAR switch and radar altitude";
    case CT_CAG:      return "Its action group, as KSP reports";
    case CT_SM:       return "Its action groups, as KSP reports";
    case CT_SAS:      return "SAS mode, as KSP reports";
    case CT_MODE:     return "The mode selector";
    case CT_GROUP:    return "The control group (ENC1)";
    case CT_WARP:     return "Time warp, as KSP reports";
    case CT_PREWARP:  return "The Pre-Warp display";
    case CT_TRIM:     return "The master's trim";
    case CT_GPWS: case CT_GPWS_THR: return "The GPWS panel";
    case CT_ID:       return "The display's screen and AUTO bit";
    case CT_RD:       return "The Resource Display's preset";
  }
  return "";
}

/*-------------------------------------------------------------------------------------
  The view
-------------------------------------------------------------------------------------*/
uint8_t clListCount() { return CL_LIST_COUNT; }
const ClList *clList(uint8_t i) { return i < CL_LIST_COUNT ? &CL_LISTS[i] : nullptr; }
int8_t clOpenList() { return g_open; }
void clOpen(uint8_t i) { if (i < CL_LIST_COUNT) g_open = (int8_t)i; }
void clClose() { g_open = -1; }
uint8_t clRows() { return g_open < 0 ? CL_LIST_COUNT : (uint8_t)(CL_LISTS[g_open].count + 1); }

static void markDirty() { g_dirty = true; g_dirtyMs = millis(); }

bool clPro(uint8_t row) {
  if (g_open < 0) { if (row >= CL_LIST_COUNT) return false; clOpen(row); return true; }
  const ClList &l = CL_LISTS[g_open];
  if (row >= l.count) return false;                       // RESET LIST: ENTR
  const ClItem &it = l.items[row];
  uint64_t bit = 1ull << row;
  if (it.test == CT_NONE) return false;
  if (g_na[g_open] & bit) { g_na[g_open] &= ~bit; markDirty(); return true; }
  if (it.test == CT_HAND) { g_tick[g_open] ^= bit; return true; }
  ClState s = clItemState((uint8_t)g_open, row);
  if (s != CS_OPEN) return false;                         // done: nothing to mark
  g_na[g_open] |= bit; markDirty();
  return true;
}

bool clEntr(uint8_t row) {
  if (g_open < 0) return clPro(row);
  const ClList &l = CL_LISTS[g_open];
  if (row != l.count) return false;
  g_tick[g_open] = 0;
  if (g_na[g_open]) { g_na[g_open] = 0; markDirty(); }
  return true;
}

/*-------------------------------------------------------------------------------------
  Cautions (§6)
-------------------------------------------------------------------------------------*/
static bool naOnSwitch(uint8_t sw) {
  for (uint8_t l = 0; l < CL_LIST_COUNT; l++) {
    if (!g_na[l]) continue;
    for (uint8_t i = 0; i < CL_LISTS[l].count; i++) {
      const ClItem &it = CL_LISTS[l].items[i];
      if ((it.test == CT_SWITCH || it.test == CT_GEAR_200) && it.a == sw && ((g_na[l] >> i) & 1)) return true;
    }
  }
  return false;
}

uint8_t clCautions() {
  const KspData &k = ksp();
  if (extControl().demo || !k.connected || !k.flightScene || !clPanelLive() || !(g_pf.known & 0x01)) return 0;
  uint8_t c = 0;
  bool grounded = k.situation & (KSP_SIT_LANDED | KSP_SIT_SPLASHED | KSP_SIT_PRELAUNCH);
  float atmo = progAtmosphere(k.soi);
  if (atmo > 0 && k.altValid && k.velValid && k.apsValid && !swOn(SW_CHUTE) &&
      k.vesselType != KSP_TYPE_PLANE && k.vesselType != KSP_TYPE_ROVER &&
      k.altitude < atmo && k.altitude < CHUTE_BELOW_M && k.verticalVel < 0 && k.periapsis < atmo && !grounded &&
      !naOnSwitch(SW_CHUTE))
    c |= CAU_CHUTE;
  // 0.14.0 (E-39): the gear down in KSP satisfies it as well as the switch (ACTIONSTATUS, the panel frame's byte 16), and
  // with AUTO GEAR armed it does not show: the gear is in hand.
  const LandingFrame &lf = apFrames().landing;
  bool gearDown = g_pf.actions & GEAR_ACTION;
  bool autoGear = lf.valid && millis() - apFrames().lastMs[SYNC_LANDING - SYNC_ASCENT] < 3000 && (lf.opts & LO_GEAR_ARMED);
  if (k.altValid && k.velValid && !swOn(SW_GEAR) && !gearDown && !autoGear && k.radarAlt < GEAR_BELOW_M && k.verticalVel < -1.0f &&
      !grounded && !naOnSwitch(SW_GEAR))
    c |= CAU_GEAR;
  // CHUTE FAST (0.9.0, Expansion_Page_Graphics.md §6.2): CHUTE at ARM, descending in the
  // air, the dynamic pressure past the main chute's limit. The rule is the Annunciator's
  // CHUTE ENV (KerbalDisplayCommon kdcChuteEnvelope): GREEN is safe for the mains.
  if (swOn(SW_CHUTE) && k.atmoValid && k.inAtmo && k.velValid && k.verticalVel < 0 && !grounded &&
      kdcChuteEnvelope(true, k.airDensity, k.surfaceVel) != KDC_CHUTE_GREEN)
    c |= CAU_CHUTE_FAST;
  return c;
}

bool clCautionLit() { return (clCautions() & ~g_ack) != 0; }
void clRset() { g_ack = clCautions(); }

/*-------------------------------------------------------------------------------------
  N/A per vessel, and the service
-------------------------------------------------------------------------------------*/
uint32_t clVesselHash(const char *name) {
  uint32_t h = 2166136261u;
  for (const char *p = name; *p; p++) { h ^= (uint8_t)*p; h *= 16777619u; }
  return h;
}

static void save() {
  if (!g_vessel[0]) { g_dirty = false; return; }
  if (g_card) g_card = clStoreSave(clVesselHash(g_vessel), g_vessel, g_na, CL_LIST_COUNT);
  g_dirty = false;
}

static void load(const char *name) {
  memset(g_na, 0, sizeof g_na);
  memset(g_tick, 0, sizeof g_tick);
  snprintf(g_vessel, sizeof g_vessel, "%s", name);
  if (g_card && name[0]) clStoreLoad(clVesselHash(name), name, g_na, CL_LIST_COUNT);
}

void clService() {
  const KspData &k = ksp();
  bool fl = k.connected && k.flightScene;
  const char *name = fl ? k.vesselName : "";
  if (fl != g_inFlight || strcmp(name, g_vessel) != 0) {
    if (g_dirty) save();
    g_inFlight = fl;
    load(name);
  }
  if (g_dirty && millis() - g_dirtyMs >= CL_SAVE_SETTLE_MS) save();
  g_ack &= clCautions();                                  // a caution that cleared is armed again
}

bool clCardPresent() { return g_card; }
bool clNaDirty() { return g_dirty; }

void clInit() {
  memset(&g_pf, 0, sizeof g_pf);
  memset(g_tick, 0, sizeof g_tick);
  memset(g_na, 0, sizeof g_na);
  g_vessel[0] = 0; g_inFlight = false; g_dirty = false; g_ack = 0; g_open = -1;
  g_card = clStoreBegin();
}
