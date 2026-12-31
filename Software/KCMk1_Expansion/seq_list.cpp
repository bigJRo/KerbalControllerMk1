/***************************************************************************************
   seq_list.cpp — OPS 3 SEQUENCER (seq_list.h).
****************************************************************************************/
#include "seq_list.h"
#include "config.h"
#include "programs.h"
#include "ext_target.h"
#include "simpit_link.h"
#include "specs.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const uint32_t SEQ_FRESH_MS = 3000;          // the frame counts this long
static const uint32_t SEQ_LOAD_MS = 4000;           // LOADING gives up after this, once all is sent
static const uint32_t SEQ_NOTICE_MS = 3000;
static const uint32_t SEQ_SAVE_SETTLE_MS = 2000;
static const uint8_t  SEQ_PUMP_ROOM = 12;           // commands left in the queue while uploading

/*-------------------------------------------------------------------------------------
  Names and limits
-------------------------------------------------------------------------------------*/
static const char *const kTrig[ST_COUNT] = { "ALT", "RADAR", "SRF SPD", "ORB SPD", "V/S", "Ap", "Pe", "T-Ap", "T-Pe",
  "T-NODE", "LF STAGE", "OX STAGE", "SF STAGE", "LF TOTAL", "MONO", "EC", "Q", "MACH", "SITUATION", "ATMO", "SOI" };
static const char *const kCmp[SC_COUNT] = { "ABOVE", "BELOW", "RISES THRU", "FALLS THRU", "BECOMES", "ENTERS", "LEAVES", "CHANGES" };
static const char *const kCmpShort[SC_COUNT] = { "ABOVE", "BELOW", "RISES", "FALLS", "BECOMES", "ENTERS", "LEAVES", "CHANGES" };
static const char *const kAct[SA_COUNT] = { "CAG", "STAGE", "GEAR", "LIGHTS", "BRAKES", "RCS", "SAS", "SAS MODE",
  "THROTTLE", "STOP WARP", "AUTOPILOT" };
static const char *const kSit[SEQ_SITUATIONS] = { "LANDED", "SPLASHED", "FLYING", "SUB-ORBIT", "ORBIT", "ESCAPE" };
static const char *const kSas[10] = { "STABILITY", "PROGRADE", "RETROGRADE", "NORMAL", "ANTI-NORMAL", "RADIAL IN",
  "RADIAL OUT", "TARGET", "ANTI-TARGET", "MANEUVER" };
static const char *const kAp[SAP_COUNT] = { "", "CIRC AP", "CIRC PE", "AUTO CHUTE", "AUTO GEAR", "HOVR", "DESC" };

struct Lim { float lo, hi; uint8_t dec; bool sign; float step; const char *units; };
static Lim limOf(uint8_t t) {
  switch (t) {
    case ST_ALT:     return { 0, 9999999.0f, 0, false, 1000, "m" };
    case ST_RADAR:   return { 0, 99999, 0, false, 100, "m" };
    case ST_SRF_SPD: case ST_ORB_SPD: return { 0, 9999, 0, false, 10, "m/s" };
    case ST_VS:      return { -9999, 9999, 0, true, 10, "m/s" };
    case ST_AP:      return { 0, 99999999.0f, 0, false, 1000, "m" };
    case ST_PE:      return { -999999, 99999999.0f, 0, true, 1000, "m" };
    case ST_T_AP: case ST_T_PE: case ST_T_NODE: return { 0, 999999, 0, false, 10, "s" };
    case ST_Q:       return { 0, 200, 1, false, 1, "kPa" };
    case ST_MACH:    return { 0, 30, 2, false, 0.1f, "" };
    default:         return { 0, 100, 1, false, 1, "%" };   // the resources
  }
}
static bool numeric(uint8_t t) { return t < ST_SITUATION; }
static bool cmpFits(uint8_t t, uint8_t c) {
  if (numeric(t)) return c <= SC_FALLS;
  if (t == ST_SITUATION) return c == SC_BECOMES;
  if (t == ST_ATMO) return c == SC_ENTERS || c == SC_LEAVES;
  return c == SC_CHANGES;
}

/*-------------------------------------------------------------------------------------
  The record and checksum (as the master's)
-------------------------------------------------------------------------------------*/
void seqRecord(const SeqRule &r, uint8_t *out) {
  memset(out, 0, SEQ_REC_LEN);
  out[0] = r.trig; out[1] = r.cmp; out[2] = r.act; out[3] = r.arg; out[4] = r.delay;
  memcpy(out + 8, &r.value, 4);
}
uint16_t seqChecksum(const SeqRule *rules, uint8_t n) {
  uint16_t a = 0, b = 0;
  for (uint8_t i = 0; i < n; i++) {
    uint8_t rec[SEQ_REC_LEN];
    seqRecord(rules[i], rec);
    for (uint8_t k = 0; k < SEQ_REC_LEN; k++) { a = (uint16_t)((a + rec[k]) % 255); b = (uint16_t)((b + a) % 255); }
  }
  return (uint16_t)((b << 8) | a);
}

/*-------------------------------------------------------------------------------------
  The store: /SEQ/<hash>.SEQ, "KCSQ", layout 1, the name (32), the count, the records, XOR
-------------------------------------------------------------------------------------*/
static const uint8_t NAME_LEN = 32;
static const size_t  REC_MAX = 4 + 1 + NAME_LEN + 1 + SEQ_RULES * SEQ_REC_LEN + 1;

static size_t build(uint8_t *r, const char *name, const SeqRule *rules, uint8_t n) {
  size_t o = 0;
  memcpy(r, "KCSQ", 4); o = 4;
  r[o++] = 1;
  memset(r + o, 0, NAME_LEN); strncpy((char *)r + o, name, NAME_LEN - 1); o += NAME_LEN;
  r[o++] = n;
  for (uint8_t i = 0; i < n; i++) { seqRecord(rules[i], r + o); o += SEQ_REC_LEN; }
  uint8_t x = 0; for (size_t i = 0; i < o; i++) x ^= r[i];
  r[o++] = x;
  return o;
}
static bool parse(const uint8_t *r, size_t len, const char *name, SeqRule *rules, uint8_t &n) {
  if (len < 4 + 1 + NAME_LEN + 2 || memcmp(r, "KCSQ", 4) || r[4] != 1) return false;
  char nm[NAME_LEN + 1]; memcpy(nm, r + 5, NAME_LEN); nm[NAME_LEN] = 0;
  if (strncmp(nm, name, NAME_LEN - 1)) return false;
  uint8_t cnt = r[5 + NAME_LEN];
  if (cnt > SEQ_RULES || len != 4 + 1 + NAME_LEN + 1 + (size_t)cnt * SEQ_REC_LEN + 1) return false;
  uint8_t x = 0; for (size_t i = 0; i + 1 < len; i++) x ^= r[i];
  if (x != r[len - 1]) return false;
  const uint8_t *p = r + 6 + NAME_LEN;
  for (uint8_t i = 0; i < cnt; i++, p += SEQ_REC_LEN) {
    SeqRule &q = rules[i];
    q.trig = p[0]; q.cmp = p[1]; q.act = p[2]; q.arg = p[3]; q.delay = p[4]; memcpy(&q.value, p + 8, 4);
    if (q.trig >= ST_COUNT || q.act >= SA_COUNT || (q.cmp & SC_MASK) >= SC_COUNT) return false;
  }
  n = cnt;
  return true;
}
static uint32_t nameHash(const char *s) { uint32_t h = 2166136261u; while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }

#if defined(KCM_HOST)
#include <map>
#include <vector>
static std::map<uint32_t, std::vector<uint8_t>> g_files;
void seqStoreHostReset() { g_files.clear(); }
int  seqStoreHostFiles() { return (int)g_files.size(); }
static bool storeLoad(const char *name, SeqRule *rules, uint8_t &n) {
  auto it = g_files.find(nameHash(name));
  return it != g_files.end() && parse(it->second.data(), it->second.size(), name, rules, n);
}
static bool storeSave(const char *name, const SeqRule *rules, uint8_t n) {
  if (!n) { g_files.erase(nameHash(name)); return true; }
  uint8_t r[REC_MAX]; size_t len = build(r, name, rules, n);
  g_files[nameHash(name)] = std::vector<uint8_t>(r, r + len);
  return true;
}
static bool storeBegin() { return true; }
#else
#include <SD.h>
static void path(char *p, size_t n, const char *name) { snprintf(p, n, "/SEQ/%08lX.SEQ", (unsigned long)nameHash(name)); }
static bool storeBegin() {
  if (!SD.begin(BUILTIN_SDCARD)) return false;
  if (!SD.exists("/SEQ")) SD.mkdir("/SEQ");
  return true;
}
static bool storeLoad(const char *name, SeqRule *rules, uint8_t &n) {
  char p[24]; path(p, sizeof p, name);
  File f = SD.open(p, FILE_READ);
  if (!f) return false;
  uint8_t r[REC_MAX]; size_t len = f.read(r, sizeof r);
  f.close();
  return parse(r, len, name, rules, n);
}
static bool storeSave(const char *name, const SeqRule *rules, uint8_t n) {
  char p[24]; path(p, sizeof p, name);
  if (SD.exists(p)) SD.remove(p);
  if (!n) return true;
  File f = SD.open(p, FILE_WRITE);
  if (!f) return false;
  uint8_t r[REC_MAX]; size_t len = build(r, name, rules, n);
  bool ok = f.write(r, len) == len;
  f.close();
  return ok;
}
#endif

/*-------------------------------------------------------------------------------------
  State
-------------------------------------------------------------------------------------*/
static SeqRule  g_rules[SEQ_RULES];
static uint8_t  g_count;
static char     g_vessel[NAME_LEN];
static bool     g_card, g_dirty, g_inFlight;
static uint32_t g_dirtyMs;
static int8_t   g_edit = -1;                         // the rule open, −1 the list
static int8_t   g_wantHl = -1;                       // a highlight for dsky to take
// the master's frame
static struct { bool seen; uint32_t ms; uint8_t flags, count, last; uint16_t fired, blocked, sum; } F;
static uint16_t g_shownFired;                        // the firings already noticed
// the upload
struct PumpCmd { uint8_t op; float v; };
static PumpCmd  g_pump[2 + 3 * SEQ_RULES];
static uint8_t  g_pumpN, g_pumpAt;
static bool     g_loading;
static uint16_t g_loadSum;
static uint32_t g_sentMs;                            // all sent and acknowledged at (0: not yet)
// the notice
static char     g_notice[32];
static uint32_t g_noticeMs;

uint8_t seqCount() { return g_count; }
const SeqRule &seqRule(uint8_t i) { return g_rules[i < SEQ_RULES ? i : 0]; }
static bool fresh() { return F.seen && millis() - F.ms < SEQ_FRESH_MS; }
bool seqLoading() { return g_loading; }
bool seqArmed() { return g_loading || (fresh() && (F.flags & SEQF_ARMED)); }
bool seqEditing() { return g_edit >= 0; }
int8_t seqEditIndex() { return g_edit; }

static void dirty() { g_dirty = true; g_dirtyMs = millis(); F.fired = F.blocked = 0; F.flags &= (uint8_t)~SEQF_DONE; }
static void save() {
  if (g_vessel[0] && g_card) g_card = storeSave(g_vessel, g_rules, g_count);
  g_dirty = false;
}

/*-------------------------------------------------------------------------------------
  Text
-------------------------------------------------------------------------------------*/
static void numText(uint8_t t, float v, char *b, size_t n) {
  Lim l = limOf(t);
  if (!strcmp(l.units, "m") && fabsf(v) >= 10000) snprintf(b, n, fmodf(v, 1000) == 0 ? "%.0f km" : "%.1f km", (double)(v / 1000));
  else if (!l.units[0]) snprintf(b, n, "%.2f", (double)v);
  else if (l.dec) snprintf(b, n, "%.*f %s", l.dec, (double)v, l.units);
  else snprintf(b, n, "%.0f %s", (double)v, l.units);
}

static void actText(const SeqRule &r, char *b, size_t n) {
  switch (r.act) {
    case SA_CAG:       snprintf(b, n, "CAG %u", r.arg); break;
    case SA_GEAR:      snprintf(b, n, "GEAR %s", r.arg ? "DOWN" : "UP"); break;
    case SA_LIGHTS: case SA_BRAKES: case SA_RCS: case SA_SAS: snprintf(b, n, "%s %s", kAct[r.act], r.arg ? "ON" : "OFF"); break;
    case SA_SAS_MODE:  snprintf(b, n, "SAS %s", r.arg < 10 ? kSas[r.arg] : "?"); break;
    case SA_THROTTLE:  snprintf(b, n, "THROTTLE %u %%", r.arg); break;
    case SA_AUTOPILOT: snprintf(b, n, "%s", r.arg < SAP_COUNT ? kAp[r.arg] : "?"); break;
    default:           snprintf(b, n, "%s", kAct[r.act < SA_COUNT ? r.act : 0]); break;
  }
}

void seqText(const SeqRule &r, char *when, size_t nw, char *then, size_t nt) {
  uint8_t c = r.cmp & SC_MASK;
  if (r.trig == ST_SITUATION) snprintf(when, nw, "BECOMES %s", kSit[(uint8_t)r.value < SEQ_SITUATIONS ? (uint8_t)r.value : 0]);
  else if (r.trig == ST_ATMO) snprintf(when, nw, "ATMO %s", kCmpShort[c]);
  else if (r.trig == ST_SOI) snprintf(when, nw, "SOI CHANGES");
  else { char v[20]; numText(r.trig, r.value, v, sizeof v); snprintf(when, nw, "%s %s %s", kTrig[r.trig], kCmpShort[c < SC_COUNT ? c : 0], v); }
  actText(r, then, nt);
}

/*-------------------------------------------------------------------------------------
  The rows
-------------------------------------------------------------------------------------*/
static RowDef g_defs[11];
static char   g_names[SEQ_RULES][32];

uint8_t seqRows() { return g_edit >= 0 ? 8 : 11; }

const RowDef *seqRow(uint8_t row) {
  if (row >= seqRows()) return nullptr;
  RowDef &d = g_defs[row];
  d = { "", RK_SETTING, 0, 0, 0, false, 0, 0, 0, "", false };
  if (g_edit < 0) {
    if (row == SEQ_ROW_ARM) { d.name = "ARM"; d.kind = RK_ARM; d.proOp = OP_LOCAL; return &d; }
    if (row < g_count) {
      char then[24]; seqText(g_rules[row], g_names[row], sizeof g_names[row], then, sizeof then);
      d.name = g_names[row]; d.kind = RK_MODE; d.proOp = OP_LOCAL;
    } else if (row == g_count) d.name = "-";
    return &d;
  }
  const SeqRule &r = g_rules[g_edit];
  switch (row) {
    case 0: d.name = "WHEN"; d.kind = RK_TOGGLE; d.proOp = OP_LOCAL; break;
    case 1: d.name = "IS";   d.kind = RK_TOGGLE; d.proOp = OP_LOCAL; break;
    case 2:
      d.name = "VALUE";
      if (numeric(r.trig)) { Lim l = limOf(r.trig); d.lo = l.lo; d.hi = l.hi; d.dec = l.dec; d.sign = l.sign; d.step = l.step; d.setOp = OP_LOCAL; d.units = l.units; }
      else if (r.trig == ST_SITUATION) { d.kind = RK_TOGGLE; d.proOp = OP_LOCAL; }
      break;
    case 3: d.name = "THEN"; d.kind = RK_TOGGLE; d.proOp = OP_LOCAL; break;
    case 4:
      d.name = "WITH";
      if (r.act == SA_CAG) { d.lo = 1; d.hi = 10; d.step = 1; d.setOp = OP_LOCAL; }
      else if (r.act == SA_THROTTLE) { d.lo = 0; d.hi = 100; d.step = 5; d.setOp = OP_LOCAL; d.units = "%"; }
      else if (r.act != SA_STAGE && r.act != SA_STOP_WARP) { d.kind = RK_TOGGLE; d.proOp = OP_LOCAL; }
      break;
    case 5: d.name = "AFTER"; d.lo = 0; d.hi = 60; d.step = 1; d.setOp = OP_LOCAL; d.units = "s"; break;
    case 6: d.name = "THEN NEXT"; d.kind = RK_TOGGLE; d.proOp = OP_LOCAL; break;
    case 7: d.name = "DELETE"; d.kind = RK_ACTION; d.proOp = OP_LOCAL; break;
  }
  return &d;
}

static RowState rs(int8_t e, const char *t = nullptr, bool warn = false) {
  RowState s; memset(&s, 0, sizeof s); s.engaged = e; s.text = t; s.warn = warn; return s;
}

static uint8_t liveCount() { uint8_t n = 0; for (uint8_t i = 0; i < g_count; i++) if (!(g_rules[i].cmp & SC_OFF)) n++; return n; }
static uint8_t bits(uint16_t m) { uint8_t n = 0; while (m) { n += m & 1; m >>= 1; } return n; }

RowState seqRowState(uint8_t row) {
  if (g_edit < 0) {
    if (row == SEQ_ROW_ARM) {
      RowState s;
      bool armed = fresh() && (F.flags & SEQF_ARMED);
      if (g_loading) s = rs(0, "LOADING");
      else if (armed) s = rs(1, "ARMED");
      else if (F.flags & SEQF_ERROR) s = rs(0, "SEQ ERROR", true);
      else if (F.flags & SEQF_REFUSED) s = rs(0, "A/P INHIB", true);
      else if (F.flags & SEQF_DONE) s = rs(0, "DONE");
      else s = rs(0, "OFF");
      if (armed || (F.flags & SEQF_DONE)) snprintf(s.note, sizeof s.note, "%u / %u", bits(F.fired), liveCount());
      else snprintf(s.note, sizeof s.note, g_count == 1 ? "%u RULE" : "%u RULES", g_count);
      return s;
    }
    if (row > g_count) return rs(-1);
    if (row == g_count) { RowState s = rs(-1); if (g_count < SEQ_RULES) snprintf(s.note, sizeof s.note, "EXEC: new"); return s; }
    const SeqRule &r = g_rules[row];
    RowState s;
    uint16_t bit = (uint16_t)(1u << row);
    bool armed = fresh() && (F.flags & SEQF_ARMED);
    if (r.cmp & SC_OFF) s = rs(0, "OFF");
    else if (F.fired & bit) s = rs(1, "FIRED");
    else if (armed && (F.blocked & bit)) s = rs(1, "BLOCKED", true);
    else if (armed && (r.cmp & SC_CHAIN) && row > 0 && !(F.fired & (bit >> 1))) s = rs(0, "WAIT");
    else if (armed) s = rs(0, "ARMED");
    else s = rs(0, "READY");
    char when[32]; seqText(r, when, sizeof when, s.note, sizeof s.note);
    return s;
  }
  const SeqRule &r = g_rules[g_edit];
  RowState s = rs(-1);
  switch (row) {
    case 0: s.text = kTrig[r.trig]; break;
    case 1: s.text = kCmp[r.cmp & SC_MASK]; break;
    case 2:
      if (numeric(r.trig)) { s.hasValue = true; s.value = r.value; }
      else if (r.trig == ST_SITUATION) s.text = kSit[(uint8_t)r.value < SEQ_SITUATIONS ? (uint8_t)r.value : 0];
      else snprintf(s.note, sizeof s.note, "-");
      break;
    case 3: s.text = kAct[r.act]; break;
    case 4:
      if (r.act == SA_CAG || r.act == SA_THROTTLE) { s.hasValue = true; s.value = r.arg; }
      else if (r.act == SA_GEAR) s.text = r.arg ? "DOWN" : "UP";
      else if (r.act == SA_SAS_MODE) s.text = kSas[r.arg < 10 ? r.arg : 0];
      else if (r.act == SA_AUTOPILOT) s.text = kAp[r.arg < SAP_COUNT ? r.arg : 1];
      else if (r.act >= SA_LIGHTS && r.act <= SA_SAS) s.text = r.arg ? "ON" : "OFF";
      else snprintf(s.note, sizeof s.note, "-");
      break;
    case 5: s.hasValue = true; s.value = r.delay; break;
    case 6: s.text = (r.cmp & SC_CHAIN) ? "YES" : "NO"; break;
    case 7: s.text = "DELETE"; break;
  }
  return s;
}

void seqRangeText(uint8_t row, char *b, size_t n) {
  b[0] = 0;
  if (g_edit < 0) {
    if (row == SEQ_ROW_ARM) { snprintf(b, n, "EXEC arms / disarms"); return; }
    if (row >= g_count) return;
    const SeqRule &r = g_rules[row];
    if (r.delay && (r.cmp & SC_CHAIN)) snprintf(b, n, "after %u s, then next", r.delay);
    else if (r.delay) snprintf(b, n, "after %u s", r.delay);
    else if (r.cmp & SC_CHAIN) snprintf(b, n, "then next");
    return;
  }
  const SeqRule &r = g_rules[g_edit];
  switch (row) {
    case 0: case 1: case 3: snprintf(b, n, "EXEC steps"); break;
    case 2:
      if (numeric(r.trig)) { Lim l = limOf(r.trig); if (l.hi >= 100000) snprintf(b, n, "in %s", l.units); else snprintf(b, n, "%.*f - %.*f %s", l.dec, (double)l.lo, l.dec, (double)l.hi, l.units); }
      else if (r.trig == ST_SITUATION) snprintf(b, n, "EXEC steps");
      break;
    case 4:
      if (r.act == SA_CAG) snprintf(b, n, "1 - 10");
      else if (r.act == SA_THROTTLE) snprintf(b, n, "0 - 100 %%");
      else if (r.act != SA_STAGE && r.act != SA_STOP_WARP) snprintf(b, n, "EXEC steps");
      break;
    case 5: snprintf(b, n, "0 - 60 s"); break;
    case 6: if (g_edit > 0) snprintf(b, n, "waits for rule %d", g_edit); break;
    case 7: snprintf(b, n, "PRO confirms"); break;
  }
}

/*-------------------------------------------------------------------------------------
  Editing
-------------------------------------------------------------------------------------*/
static void fitRule(SeqRule &r) {
  uint8_t c = r.cmp & SC_MASK;
  if (!cmpFits(r.trig, c)) {
    c = numeric(r.trig) ? SC_ABOVE : r.trig == ST_SITUATION ? SC_BECOMES : r.trig == ST_ATMO ? SC_ENTERS : SC_CHANGES;
    r.cmp = (uint8_t)((r.cmp & (SC_CHAIN | SC_OFF)) | c);
  }
  if (numeric(r.trig)) { Lim l = limOf(r.trig); if (r.value < l.lo) r.value = l.lo; if (r.value > l.hi) r.value = l.hi; }
  else if (r.trig == ST_SITUATION) { if (r.value < 0 || r.value >= SEQ_SITUATIONS) r.value = 4; r.value = floorf(r.value); }
  else r.value = 0;
}

static uint8_t defaultArg(uint8_t a) {
  switch (a) {
    case SA_CAG: case SA_GEAR: case SA_LIGHTS: case SA_BRAKES: case SA_RCS: case SA_SAS: case SA_SAS_MODE: case SA_AUTOPILOT: return 1;
    default: return 0;
  }
}

static void openRule(int8_t i) { g_edit = i; g_wantHl = 0; }
static void closeRule() { g_wantHl = g_edit; g_edit = -1; }

int8_t seqTakeHighlight() { int8_t h = g_wantHl; g_wantHl = -1; return h; }

static bool newRule() {
  if (g_count >= SEQ_RULES) return false;
  SeqRule &r = g_rules[g_count];
  r = {}; r.trig = ST_ALT; r.cmp = SC_ABOVE; r.value = 0; r.act = SA_CAG; r.arg = 1; r.delay = 0;
  openRule((int8_t)g_count++);
  dirty();
  return true;
}

static void startUpload();
static void disarm();

bool seqExec(uint8_t row) {
  if (g_edit < 0) {
    if (row == SEQ_ROW_ARM) {
      if (g_loading) return false;
      if (seqArmed()) { disarm(); return true; }
      if (!liveCount()) return false;
      startUpload();
      return true;
    }
    if (seqArmed()) return false;
    if (row == g_count) return newRule();
    if (row > g_count) return false;
    g_rules[row].cmp ^= SC_OFF;
    dirty();
    return true;
  }
  if (seqArmed()) return false;
  SeqRule &r = g_rules[g_edit];
  switch (row) {
    case 0: r.trig = (uint8_t)((r.trig + 1) % ST_COUNT); if (r.trig == ST_SITUATION) r.value = 4; fitRule(r); break;   // SITUATION from ORBIT
    case 1: {
      uint8_t c = r.cmp & SC_MASK;
      for (uint8_t k = 1; k <= SC_COUNT; k++) { uint8_t n = (uint8_t)((c + k) % SC_COUNT); if (cmpFits(r.trig, n)) { c = n; break; } }
      r.cmp = (uint8_t)((r.cmp & (SC_CHAIN | SC_OFF)) | c);
      break;
    }
    case 2:
      if (r.trig != ST_SITUATION) return false;
      r.value = (float)(((uint8_t)r.value + 1) % SEQ_SITUATIONS);
      break;
    case 3: r.act = (uint8_t)((r.act + 1) % SA_COUNT); r.arg = defaultArg(r.act); break;
    case 4:
      if (r.act == SA_GEAR || (r.act >= SA_LIGHTS && r.act <= SA_SAS)) r.arg = r.arg ? 0 : 1;
      else if (r.act == SA_SAS_MODE) r.arg = (uint8_t)((r.arg + 1) % 10);
      else if (r.act == SA_AUTOPILOT) r.arg = (uint8_t)(r.arg % (SAP_COUNT - 1) + 1);
      else return false;
      break;
    case 6: if (g_edit == 0) return false; r.cmp ^= SC_CHAIN; break;
    case 7: return spRequest(RQ_SEQ_DELETE, 3, g_edit);
    default: return false;
  }
  dirty();
  return true;
}

bool seqSet(uint8_t row, float v) {
  if (g_edit < 0 || seqArmed()) return false;
  SeqRule &r = g_rules[g_edit];
  const RowDef *d = seqRow(row);
  if (!d || d->setOp != OP_LOCAL || v < d->lo || v > d->hi) return false;
  switch (row) {
    case 2: r.value = v; break;
    case 4: r.arg = (uint8_t)lroundf(v); break;
    case 5: r.delay = (uint8_t)lroundf(v); break;
    default: return false;
  }
  dirty();
  return true;
}

bool seqPage(uint8_t row) {
  if (g_edit >= 0) { closeRule(); return true; }
  if (row < g_count) { openRule((int8_t)row); return true; }
  if (row == g_count && !seqArmed()) return newRule();
  return false;
}

void seqDeleteAnswer(bool yes, int8_t rule) {
  if (!yes || rule < 0 || rule >= g_count || seqArmed()) return;
  for (uint8_t i = (uint8_t)rule; i + 1 < g_count; i++) g_rules[i] = g_rules[i + 1];
  g_count--;
  if (rule < g_count && rule == 0) g_rules[0].cmp &= (uint8_t)~SC_CHAIN;   // the new first rule waits for nothing
  g_edit = -1; g_wantHl = rule;
  dirty();
}

/*-------------------------------------------------------------------------------------
  Upload, arming, the frame
-------------------------------------------------------------------------------------*/
static void startUpload() {
  g_pumpN = g_pumpAt = 0;
  g_pump[g_pumpN++] = { SEQ_OP_CLEAR, 0 };
  for (uint8_t i = 0; i < g_count; i++) {
    const SeqRule &r = g_rules[i];
    g_pump[g_pumpN++] = { SEQ_OP_RULE_A, (float)(i | (r.trig << 4) | (r.cmp << 9) | ((uint32_t)r.act << 17)) };
    g_pump[g_pumpN++] = { SEQ_OP_RULE_B, r.value };
    g_pump[g_pumpN++] = { SEQ_OP_RULE_C, (float)(r.arg | (r.delay << 8)) };
  }
  g_loadSum = seqChecksum(g_rules, g_count);
  g_pump[g_pumpN++] = { SEQ_OP_ARM, (float)(g_count | ((uint32_t)g_loadSum << 4)) };
  g_loading = true; g_sentMs = 0;
  F.fired = F.blocked = 0; F.flags = 0; g_shownFired = 0;
}

static void disarm() {
  if (extQueueCommand(SEQ_OP_ARM, 0)) F.flags &= (uint8_t)~SEQF_ARMED;
}

static void pump() {
  while (g_pumpAt < g_pumpN && extQueued() < SEQ_PUMP_ROOM) {
    if (!extQueueCommand(g_pump[g_pumpAt].op, g_pump[g_pumpAt].v)) break;
    g_pumpAt++;
  }
  if (g_pumpAt >= g_pumpN && !g_sentMs && extQueued() == 0) g_sentMs = millis() ? millis() : 1;
}

bool seqIngestFrame(const uint8_t *b, uint8_t n) {
  if (n != LEN_SEQUENCER || b[0] != SYNC_SEQUENCER) return false;
  F.seen = true; F.ms = millis();
  F.flags = b[1]; F.count = b[2];
  memcpy(&F.fired, b + 3, 2); memcpy(&F.blocked, b + 5, 2);
  F.last = b[7];
  memcpy(&F.sum, b + 8, 2);
  if (g_loading && g_sentMs && F.ms >= g_sentMs) {   // the answer to this upload
    if ((F.flags & SEQF_ARMED) && F.sum == g_loadSum) g_loading = false;
    else if (F.flags & (SEQF_ERROR | SEQF_REFUSED)) {
      g_loading = false;
      spFault(0, 3, (F.flags & SEQF_ERROR) ? "SEQ ERROR" : "A/P INHIB");
    }
  }
  uint16_t fresh_ = (uint16_t)(F.fired & ~g_shownFired);
  if (fresh_ && F.last < g_count) {
    char then[24]; actText(g_rules[F.last], then, sizeof then);
    snprintf(g_notice, sizeof g_notice, "SEQ %u: %s", F.last + 1, then);
    g_noticeMs = millis() ? millis() : 1;
  }
  g_shownFired = F.fired;
  return true;
}

bool seqNotice(char *buf, size_t n) {
  if (!g_noticeMs || millis() - g_noticeMs >= SEQ_NOTICE_MS) return false;
  snprintf(buf, n, "%s", g_notice);
  return true;
}

/*-------------------------------------------------------------------------------------
  Service
-------------------------------------------------------------------------------------*/
static void load(const char *name) {
  snprintf(g_vessel, sizeof g_vessel, "%s", name);
  g_count = 0; g_edit = -1;
  memset(g_rules, 0, sizeof g_rules);
  if (g_card && name[0]) storeLoad(name, g_rules, g_count);
  F.fired = F.blocked = 0; F.flags = 0; g_shownFired = 0;
  g_loading = false; g_pumpN = g_pumpAt = 0;
}

void seqService() {
  const KspData &k = ksp();
  bool fl = k.connected && k.flightScene;
  const char *name = fl ? k.vesselName : "";
  if (fl != g_inFlight || strcmp(name, g_vessel) != 0) {
    if (g_dirty) save();
    g_inFlight = fl;
    if (name[0] || !fl) load(name);
  }
  if (g_dirty && millis() - g_dirtyMs >= SEQ_SAVE_SETTLE_MS) save();
  if (g_loading) {
    pump();
    if (g_sentMs && millis() - g_sentMs >= SEQ_LOAD_MS) { g_loading = false; spFault(0, 3, "SEQ NOT ARMED"); }
  }
}

void seqInit() {
  memset(g_rules, 0, sizeof g_rules);
  memset(&F, 0, sizeof F);
  g_count = 0; g_vessel[0] = 0; g_dirty = false; g_inFlight = false; g_edit = -1; g_wantHl = -1;
  g_pumpN = g_pumpAt = 0; g_loading = false; g_sentMs = 0; g_shownFired = 0; g_noticeMs = 0;
  g_card = storeBegin();
}
