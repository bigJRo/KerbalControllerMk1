/***************************************************************************************
   sequencer.cpp — the event sequencer (sequencer.h; Expansion_Autopilot_Modes.md §12).
****************************************************************************************/
#include "sequencer.h"
#include "config.h"
#include "state.h"
#include "debug.h"
#include "ksp_out.h"
#include "ksp_frame.h"
#include "lever.h"
#include "interlocks.h"
#include "switches.h"
#include "hold_autopilot.h"
#include "infodisp_link.h"
#include "simpit_link.h"
#include <KerbalSimpit.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>

/***************************************************************************************
   Telemetry: the sequencer's own copy, each with the time it came
****************************************************************************************/
enum : uint8_t { SRC_ALT = 0, SRC_VEL, SRC_APS, SRC_APST, SRC_NODE, SRC_AIR, SRC_ATMO, SRC_STATUS, SRC_SOI,
                 SRC_LF_STAGE, SRC_OX_STAGE, SRC_SF_STAGE, SRC_LF_TOTAL, SRC_MONO, SRC_EC, SRC_COUNT };

static struct {
  float alt, radar, orb, srf, vs, ap, pe, tAp, tPe, tNode, mach, rho;
  float res[6];                                    // LF stage, OX stage, SF stage, LF total, MONO, EC: %
  uint8_t situation;
  bool inAtmo;
  uint32_t soiHash;
  uint32_t rxMs[SRC_COUNT];
  bool seen[SRC_COUNT];
} T;

static const byte kResChannel[6] = { LF_STAGE_MESSAGE, OX_STAGE_MESSAGE, SF_STAGE_MESSAGE, LF_MESSAGE,
                                     MONO_MESSAGE, ELECTRIC_MESSAGE };

/***************************************************************************************
   The list
****************************************************************************************/
static SeqRule  g_rules[SEQ_RULES];
static uint8_t  g_count;
static uint16_t g_have;                            // rules with all three parts received
static uint8_t  g_parts[SEQ_RULES];                // bit 0 A, 1 B, 2 C
static int8_t   g_lastA = -1;                      // the rule B and C go to
static bool     g_armed, g_done, g_error, g_refused;
static uint16_t g_sum;                             // the armed list's checksum
static uint16_t g_fired, g_blocked;
static uint8_t  g_lastFired = 0xFF;
static uint32_t g_lastTickMs, g_changeMs;

static struct {                                    // per rule, while armed
  int8_t   side;                                   // the crossings: −1 below, +1 above, 0 not seen
  uint8_t  seenOther;                              // BECOMES, ENTERS, LEAVES, CHANGES: seen the other state
  bool     latched;                                // the condition held: the delay runs, then the action
  uint32_t sinceMs;                                // when it latched
  uint32_t triedMs;                                // a BLOCKED rule's last try
} R[SEQ_RULES];

static uint32_t g_armSoi;                          // the SOI at arming (CHANGES)

// SWITCH ERR looks away from a switch a rule moved until the switch agrees (the gear's is
// hold_autopilot's own, as TOGA's and LAND's)
static const uint8_t SUPP_SEQ = 0x40;
static int8_t g_swWant[4] = { -1, -1, -1, -1 };     // lights, brakes, RCS, SAS: −1 none, else on
static const SwitchId kSw[4] = { SW_EXTLT, SW_BRAKE, SW_RCS, SW_SAS };

/***************************************************************************************
   Shared helpers
****************************************************************************************/
void seqRecord(const SeqRule &r, uint8_t *out) {
  memset(out, 0, SEQ_REC_LEN);
  out[0] = r.trig; out[1] = r.cmp; out[2] = r.act; out[3] = r.arg; out[4] = r.delay;
  memcpy(out + 8, &r.value, 4);                    // little-endian
}

uint16_t seqChecksum(const SeqRule *rules, uint8_t n) {   // Fletcher-16 over the records
  uint16_t a = 0, b = 0;
  for (uint8_t i = 0; i < n; i++) {
    uint8_t rec[SEQ_REC_LEN];
    seqRecord(rules[i], rec);
    for (uint8_t k = 0; k < SEQ_REC_LEN; k++) { a = (uint16_t)((a + rec[k]) % 255); b = (uint16_t)((b + a) % 255); }
  }
  return (uint16_t)((b << 8) | a);
}

static bool numeric(uint8_t t) { return t < ST_SITUATION; }

bool seqRuleValid(const SeqRule &r) {
  uint8_t c = r.cmp & SC_MASK;
  if (r.trig >= ST_COUNT || c >= SC_COUNT || r.act >= SA_COUNT || r.delay > 60) return false;
  if (numeric(r.trig) && c > SC_FALLS) return false;
  if (r.trig == ST_SITUATION && (c != SC_BECOMES || r.value < 0 || r.value >= SEQ_SITUATIONS)) return false;
  if (r.trig == ST_ATMO && c != SC_ENTERS && c != SC_LEAVES) return false;
  if (r.trig == ST_SOI && c != SC_CHANGES) return false;
  if (!isfinite(r.value)) return false;
  switch (r.act) {
    case SA_CAG:      return r.arg >= 1 && r.arg <= 10;
    case SA_GEAR: case SA_LIGHTS: case SA_BRAKES: case SA_RCS: case SA_SAS: return r.arg <= 1;
    case SA_SAS_MODE: return r.arg <= AP_MANEUVER;
    case SA_THROTTLE: return r.arg <= 100;
    case SA_AUTOPILOT: return r.arg >= 1 && r.arg < SAP_COUNT;
  }
  return true;
}

static const char *const kTrig[ST_COUNT] = { "ALT", "RADAR", "SRF SPD", "ORB SPD", "V/S", "Ap", "Pe", "T-Ap", "T-Pe",
  "T-NODE", "LF STAGE", "OX STAGE", "SF STAGE", "LF TOTAL", "MONO", "EC", "Q", "MACH", "SITUATION", "ATMO", "SOI" };
static const char *const kAct[SA_COUNT] = { "CAG", "STAGE", "GEAR", "LIGHTS", "BRAKES", "RCS", "SAS", "SAS MODE",
  "THROTTLE", "STOP WARP", "AUTOPILOT" };

static uint32_t hashName(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }

/***************************************************************************************
   Arming
****************************************************************************************/
static bool needsChannel(uint8_t k) {
  for (uint8_t i = 0; i < g_count; i++)
    if (!(g_rules[i].cmp & SC_OFF) && g_rules[i].trig == ST_LF_STAGE + k) return true;
  return false;
}

static void channels(bool on) {
  if (!kspAllowed()) return;
  for (uint8_t k = 0; k < 6; k++) {
    if (!needsChannel(k)) continue;
    if (on) simpitClient().registerChannel(kResChannel[k]);
    else    simpitClient().deregisterChannel(kResChannel[k]);
  }
}

void seqChannels(void (*reg)(byte channel)) {
  if (!g_armed) return;
  for (uint8_t k = 0; k < 6; k++) if (needsChannel(k)) reg(kResChannel[k]);
}

static void changed() { g_changeMs = millis(); if (!g_changeMs) g_changeMs = 1; }

static void disarm(const char *why) {
  if (!g_armed) return;
  channels(false);
  g_armed = false;
  for (uint8_t i = 0; i < 4; i++) if (g_swWant[i] >= 0) { g_swWant[i] = -1; switchErrSuppress(kSw[i], SUPP_SEQ, false); }
  changed();
  dbg(DBG_AP, "sequencer: disarmed (%s)", why);
}

static bool arm(uint8_t n, uint16_t sum) {
  g_error = g_refused = g_done = false;
  g_fired = g_blocked = 0; g_lastFired = 0xFF;
  changed();
  if (n == 0 || n > SEQ_RULES || g_count != n || g_have != (uint16_t)((1u << n) - 1) || seqChecksum(g_rules, n) != sum) {
    g_error = true;
    dbg(DBG_AP, "sequencer: SEQ ERROR (%u rules, %u received, checksum %04X)", n, g_count, sum);
    kspPrint("SEQ ERROR: list not armed");
    return false;
  }
  for (uint8_t i = 0; i < n; i++) if (!seqRuleValid(g_rules[i])) { g_error = true; dbg(DBG_AP, "sequencer: rule %u not valid", i + 1); return false; }
  if (!g_panel.apArm) { g_refused = true; kspPrint("A/P INHIB: sequencer not armed"); return false; }
  memset(R, 0, sizeof R);
  g_armSoi = T.soiHash;
  g_sum = sum;
  g_armed = true;
  g_lastTickMs = 0;
  channels(true);
  dbg(DBG_AP, "sequencer: armed, %u rules", n);
  return true;
}

bool seqCommand(uint8_t op, float v) {
  if (op < SEQ_OP_CLEAR || op > SEQ_OP_ARM) return false;
  if (op != SEQ_OP_ARM && g_armed) { dbg(DBG_AP, "sequencer: op %02X refused while armed", op); return true; }
  long p = lrintf(v);
  switch (op) {
    case SEQ_OP_CLEAR:
      g_count = 0; g_have = 0; g_lastA = -1; memset(g_parts, 0, sizeof g_parts); memset(g_rules, 0, sizeof g_rules);
      break;
    case SEQ_OP_RULE_A: {
      uint8_t i = (uint8_t)(p & 0x0F);
      if (p < 0 || i >= SEQ_RULES) { g_lastA = -1; break; }
      g_rules[i].trig = (uint8_t)((p >> 4) & 0x1F);
      g_rules[i].cmp  = (uint8_t)((p >> 9) & 0xFF);
      g_rules[i].act  = (uint8_t)((p >> 17) & 0x0F);
      g_parts[i] = 0x01;
      g_have &= (uint16_t)~(1u << i);
      g_lastA = (int8_t)i;
      if (i + 1 > g_count) g_count = i + 1;
      break;
    }
    case SEQ_OP_RULE_B:
      if (g_lastA >= 0) { g_rules[g_lastA].value = v; g_parts[g_lastA] |= 0x02; }
      break;
    case SEQ_OP_RULE_C:
      if (g_lastA >= 0 && p >= 0) { g_rules[g_lastA].arg = (uint8_t)(p & 0xFF); g_rules[g_lastA].delay = (uint8_t)((p >> 8) & 0x3F); g_parts[g_lastA] |= 0x04; }
      break;
    case SEQ_OP_ARM:
      if (p <= 0) { disarm("the crew's DISARM"); g_done = false; break; }
      arm((uint8_t)(p & 0x0F), (uint16_t)((p >> 4) & 0xFFFF));
      return true;
  }
  if (g_lastA >= 0 && g_parts[g_lastA] == 0x07) g_have |= (uint16_t)(1u << g_lastA);
  return true;
}

/***************************************************************************************
   Telemetry
****************************************************************************************/
template <class M> static bool take(M &out, const byte *msg, byte size) {
  if (size != sizeof(M)) return false;
  memcpy(&out, msg, sizeof(M));
  return true;
}
static void stamp(uint8_t s) { T.rxMs[s] = millis(); T.seen[s] = true; }

void seqIngest(byte type, const byte *msg, byte size) {
  switch (type) {
    case ALTITUDE_MESSAGE:    { altitudeMessage m;   if (take(m, msg, size)) { T.alt = m.sealevel; T.radar = m.surface; stamp(SRC_ALT); } break; }
    case VELOCITY_MESSAGE:    { velocityMessage m;   if (take(m, msg, size)) { T.orb = m.orbital; T.srf = m.surface; T.vs = m.vertical; stamp(SRC_VEL); } break; }
    case APSIDES_MESSAGE:     { apsidesMessage m;    if (take(m, msg, size)) { T.ap = m.apoapsis; T.pe = m.periapsis; stamp(SRC_APS); } break; }
    case APSIDESTIME_MESSAGE: { apsidesTimeMessage m; if (take(m, msg, size)) { T.tAp = (float)m.apoapsis; T.tPe = (float)m.periapsis; stamp(SRC_APST); } break; }
    case MANEUVER_MESSAGE:    { maneuverMessage m;   if (take(m, msg, size)) { T.tNode = m.timeToNextManeuver; stamp(SRC_NODE); } break; }
    case AIRSPEED_MESSAGE:    { airspeedMessage m;   if (take(m, msg, size)) { T.mach = m.mach; stamp(SRC_AIR); } break; }
    case ATMO_CONDITIONS_MESSAGE: { atmoConditionsMessage m; if (take(m, msg, size)) { T.rho = m.airDensity; T.inAtmo = m.isVesselInAtmosphere(); stamp(SRC_ATMO); } break; }
    case FLIGHT_STATUS_MESSAGE: { flightStatusMessage m; if (take(m, msg, size)) { T.situation = m.vesselSituation; stamp(SRC_STATUS); } break; }
    case SOI_MESSAGE: {
      char body[24]; uint8_t n = 0;
      for (uint8_t i = 0; i < size && n < sizeof body - 1; i++) body[n++] = (char)msg[i];
      body[n] = '\0';
      T.soiHash = hashName(body); stamp(SRC_SOI);
      break;
    }
    default:
      for (uint8_t k = 0; k < 6; k++) {
        if (type != kResChannel[k]) continue;
        resourceMessage m;
        if (take(m, msg, size)) { T.res[k] = m.total > 0 ? 100.0f * m.available / m.total : 0.0f; stamp(SRC_LF_STAGE + k); }
      }
      break;
  }
}

static bool fresh(uint8_t s, uint32_t now) { return T.seen[s] && now - T.rxMs[s] <= SEQ_STALE_MS; }

// The trigger's value; false while its data is stale
static bool sample(uint8_t trig, uint32_t now, float &v) {
  switch (trig) {
    case ST_ALT:     v = T.alt;   return fresh(SRC_ALT, now);
    case ST_RADAR:   v = T.radar; return fresh(SRC_ALT, now);
    case ST_SRF_SPD: v = T.srf;   return fresh(SRC_VEL, now);
    case ST_ORB_SPD: v = T.orb;   return fresh(SRC_VEL, now);
    case ST_VS:      v = T.vs;    return fresh(SRC_VEL, now);
    case ST_AP:      v = T.ap;    return fresh(SRC_APS, now);
    case ST_PE:      v = T.pe;    return fresh(SRC_APS, now);
    case ST_T_AP:    v = T.tAp;   return fresh(SRC_APST, now);
    case ST_T_PE:    v = T.tPe;   return fresh(SRC_APST, now);
    case ST_T_NODE:  v = T.tNode; return fresh(SRC_NODE, now);
    case ST_Q:       v = 0.5f * T.rho * T.srf * T.srf / 1000.0f; return fresh(SRC_ATMO, now) && fresh(SRC_VEL, now);   // kPa
    case ST_MACH:    v = T.mach;  return fresh(SRC_AIR, now);
    default:
      if (trig >= ST_LF_STAGE && trig <= ST_EC) { v = T.res[trig - ST_LF_STAGE]; return fresh(SRC_LF_STAGE + trig - ST_LF_STAGE, now); }
      return false;
  }
}

static uint8_t situationBits(uint8_t k) {
  static const uint8_t B[SEQ_SITUATIONS] = { 0x01 | 0x04, 0x02, 0x08, 0x10, 0x20, 0x40 };   // LANDED counts PRELAUNCH
  return k < SEQ_SITUATIONS ? B[k] : 0;
}

// The condition, sampled once a tick. Crossings and changes keep their memory in R[i].
static bool condition(uint8_t i, uint32_t now) {
  const SeqRule &r = g_rules[i];
  uint8_t c = r.cmp & SC_MASK;
  switch (r.trig) {
    case ST_SITUATION: {
      if (!fresh(SRC_STATUS, now)) return false;
      bool is = (T.situation & situationBits((uint8_t)lrintf(r.value))) != 0;
      if (!is) R[i].seenOther = 1;
      return is && R[i].seenOther;
    }
    case ST_ATMO: {
      if (!fresh(SRC_ATMO, now)) return false;
      bool want = c == SC_ENTERS;
      if (T.inAtmo != want) R[i].seenOther = 1;
      return T.inAtmo == want && R[i].seenOther;
    }
    case ST_SOI:
      return fresh(SRC_SOI, now) && T.soiHash != g_armSoi;
  }
  float v;
  if (!sample(r.trig, now, v)) return false;
  int8_t side = v > r.value ? 1 : v < r.value ? -1 : R[i].side;   // on the value: no change of side
  int8_t was = R[i].side;
  R[i].side = side;
  switch (c) {
    case SC_ABOVE: return v > r.value;
    case SC_BELOW: return v < r.value;
    case SC_RISES: return was < 0 && v >= r.value;
    case SC_FALLS: return was > 0 && v <= r.value;
  }
  return false;
}

/***************************************************************************************
   Actions
****************************************************************************************/
static void wantSwitch(uint8_t k, bool on) {
  g_swWant[k] = on ? 1 : 0;
  switchErrSuppress(kSw[k], SUPP_SEQ, true);
}

static void switchService() {
  for (uint8_t k = 0; k < 4; k++) {
    if (g_swWant[k] < 0) continue;
    if (!switchKnown(kSw[k]) || switchOn(kSw[k]) == (g_swWant[k] == 1)) { g_swWant[k] = -1; switchErrSuppress(kSw[k], SUPP_SEQ, false); }
  }
}

// Fire rule i's action. False: BLOCKED (tried again later); `why` says why.
static bool act(const SeqRule &r, const char *&why) {
  why = "";
  bool on = r.arg != 0;
  switch (r.act) {
    case SA_CAG:      return kspCag(CAG_TOGGLE, r.arg) || (why = "not sent", false);
    case SA_STAGE:
      if (!interlockThrottleLive()) { why = "ENGINE SAFE"; return false; }
      return kspActionGroup(STAGE_ACTION, true) || (why = "not sent", false);
    case SA_GEAR:     hpGearByAutopilot(on); return true;
    case SA_LIGHTS:   wantSwitch(0, on); return kspActionGroup(LIGHT_ACTION, on) || (why = "not sent", false);
    case SA_BRAKES:   wantSwitch(1, on); return kspActionGroup(BRAKES_ACTION, on) || (why = "not sent", false);
    case SA_RCS:      wantSwitch(2, on); return kspActionGroup(RCS_ACTION, on) || (why = "not sent", false);
    case SA_SAS:      wantSwitch(3, on); return kspActionGroup(SAS_ACTION, on) || (why = "not sent", false);
    case SA_SAS_MODE: return kspSasMode(r.arg) || (why = "not sent", false);
    case SA_THROTTLE:
      if (!interlockThrottleLive()) { why = "ENGINE SAFE"; return false; }
      if (thrAutoOwned()) { why = "OTHER AP"; return false; }
      return leverCommand((uint16_t)((uint32_t)LEVER_FULL * r.arg / 100)) || (why = "lever not sent", false);
    case SA_STOP_WARP:
      kspTimewarp(TIMEWARP_CANCEL_AUTOWARP);
      return kspTimewarp(TIMEWARP_X1) || (why = "not sent", false);
    case SA_AUTOPILOT: {
      static const uint8_t OP[SAP_COUNT] = { 0, 0x45, 0x45, 0x54, 0x55, 0x51, 0x50 };   // the consoles' opcodes
      bool throttle = r.arg == SAP_CIRC_AP || r.arg == SAP_CIRC_PE || r.arg >= SAP_HOVR;
      if (!g_panel.apArm) { why = "A/P INHIB"; return false; }
      if (throttle && !interlockThrottleLive()) { why = "ENGINE SAFE"; return false; }
      idlApply(OP[r.arg], r.arg == SAP_CIRC_PE ? 2.0f : 1.0f);
      return true;
    }
  }
  return false;
}

static void describe(const SeqRule &r, char *buf, size_t n) {
  switch (r.act) {
    case SA_CAG: case SA_SAS_MODE: snprintf(buf, n, "%s %u", kAct[r.act], r.arg); break;
    case SA_THROTTLE: snprintf(buf, n, "THROTTLE %u%%", r.arg); break;
    case SA_GEAR: snprintf(buf, n, "GEAR %s", r.arg ? "DOWN" : "UP"); break;
    case SA_LIGHTS: case SA_BRAKES: case SA_RCS: case SA_SAS: snprintf(buf, n, "%s %s", kAct[r.act], r.arg ? "ON" : "OFF"); break;
    case SA_AUTOPILOT: { static const char *const M[SAP_COUNT] = { "", "CIRC AP", "CIRC PE", "AUTO CHUTE", "AUTO GEAR", "HOVR", "DESC" };
                         snprintf(buf, n, "%s", r.arg < SAP_COUNT ? M[r.arg] : "?"); break; }
    default: snprintf(buf, n, "%s", kAct[r.act]); break;
  }
}

/***************************************************************************************
   The tick
****************************************************************************************/
static bool live(uint8_t i) { return !(g_rules[i].cmp & SC_OFF); }

static void tick(uint32_t now) {
  for (uint8_t i = 0; i < g_count; i++) {
    uint16_t bit = (uint16_t)(1u << i);
    if (!live(i) || (g_fired & bit)) continue;
    const SeqRule &r = g_rules[i];
    if ((r.cmp & SC_CHAIN) && i > 0 && !(g_fired & (1u << (i - 1)))) continue;   // WAIT for the rule above
    uint8_t c = r.cmp & SC_MASK;
    bool level = c == SC_ABOVE || c == SC_BELOW;
    bool holds = condition(i, now);
    if (!R[i].latched) {
      if (!holds) continue;
      R[i].latched = true; R[i].sinceMs = now; R[i].triedMs = 0;
    } else if ((g_blocked & bit) && level && !holds) {   // BLOCKED and the condition went: wait for it again
      R[i].latched = false; g_blocked &= (uint16_t)~bit; changed();
      continue;
    }
    if (now - R[i].sinceMs < (uint32_t)r.delay * 1000u) continue;
    if ((g_blocked & bit) && now - R[i].triedMs < SEQ_RETRY_MS) continue;
    R[i].triedMs = now;
    const char *why;
    char what[24];
    describe(r, what, sizeof what);
    if (!act(r, why)) {
      if (!(g_blocked & bit)) { g_blocked |= bit; changed(); dbg(DBG_AP, "sequencer: rule %u %s BLOCKED (%s)", i + 1, what, why); }
      continue;
    }
    g_fired |= bit; g_blocked &= (uint16_t)~bit; g_lastFired = i;
    changed();
    char msg[40];
    snprintf(msg, sizeof msg, "SEQ %u: %s", i + 1, what);
    kspPrint(msg);
    dbg(DBG_AP, "sequencer: %s (%s)", msg, kTrig[r.trig]);
  }
  bool all = true;
  for (uint8_t i = 0; i < g_count; i++) if (live(i) && !(g_fired & (1u << i))) all = false;
  if (all) { g_done = true; disarm("DONE"); }
}

void seqUpdate() {
  switchService();
  if (!g_armed) return;
  uint32_t now = millis();
  if (g_lastTickMs && now - g_lastTickMs < SEQ_TICK_MS) return;
  g_lastTickMs = now ? now : 1;
  tick(now);
}

void seqVesselChanged() { disarm("vessel or scene change"); memset(&T, 0, sizeof T); }
void seqApInhib()       { disarm("A/P INHIB"); }
bool seqArmed()         { return g_armed; }
bool seqWantsFrame()    { return g_armed || (g_changeMs && millis() - g_changeMs < 2000); }

uint8_t seqBuildFrame(uint8_t *f) {
  memset(f, 0, SEQ_FRAME_LEN);
  f[0] = SYNC_SEQUENCER;
  f[1] = (uint8_t)((g_armed ? SEQF_ARMED : 0) | (g_done ? SEQF_DONE : 0) | (g_error ? SEQF_ERROR : 0) | (g_refused ? SEQF_REFUSED : 0));
  f[2] = g_count;
  memcpy(f + 3, &g_fired, 2);
  memcpy(f + 5, &g_blocked, 2);
  f[7] = g_lastFired;
  memcpy(f + 8, &g_sum, 2);
  return SEQ_FRAME_LEN;
}

void seqInit() {
  memset(&T, 0, sizeof T);
  memset(g_rules, 0, sizeof g_rules);
  memset(g_parts, 0, sizeof g_parts);
  g_count = 0; g_have = 0; g_lastA = -1;
  g_armed = g_done = g_error = g_refused = false;
  g_fired = g_blocked = 0; g_lastFired = 0xFF; g_sum = 0;
  g_lastTickMs = g_changeMs = 0;
  for (uint8_t k = 0; k < 4; k++) g_swWant[k] = -1;
}

/***************************************************************************************
   Console: seq | seq OFF
****************************************************************************************/
bool seqConsoleLine(const char *a) {
  if (!strncasecmp(a, "OFF", 3)) { disarm("console"); return true; }
  if (*a && strncasecmp(a, "STATUS", 6)) return false;
  conPrintf("sequencer: %s%s%s, %u rules, fired %03X, blocked %03X", g_armed ? "ARMED" : "off", g_done ? " DONE" : "",
            g_error ? " SEQ ERROR" : "", g_count, g_fired, g_blocked);
  for (uint8_t i = 0; i < g_count; i++) {
    const SeqRule &r = g_rules[i];
    char what[24];
    describe(r, what, sizeof what);
    conPrintf("  %2u %-9s %u %s -> %s after %u s%s%s", i + 1, r.trig < ST_COUNT ? kTrig[r.trig] : "?", r.cmp & SC_MASK,
              fstr(r.value, 1), what, r.delay, r.cmp & SC_CHAIN ? " NEXT" : "", r.cmp & SC_OFF ? " OFF" : "");
  }
  return true;
}
