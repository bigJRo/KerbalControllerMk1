/***************************************************************************************
   screen.cpp — the 7" panel's pages (Expansion_Module_Spec.md §8.2).

   1024 × 600, landscape (D7). Every page has the same frame:

     y   0– 40  STATUS STRIP   every engaged autopilot mode (summary 0xAA and the
                               flying autopilot's frame), and NO MASTER while silent
     y  46–146  HEADER         lamps UPLINK ACTY, COMP ACTY, RESUME, FAULT, ERR,
                               REFUSED; the page's name and state; OPS, SPEC, ITEM boxes
     y 154–546  BODY           the numbered rows 1, 2, 3 … : name, state, value, range
     y 552–600  BANNER         the softkeys A, B, C at the left; the fault message line
                               (or a request) over the scratch pad, with a hint at the right

   Colours follow the Information Display consoles (InfoDisp ConsoleShared.ino): green
   engaged, white what a key would do, cyan a PRO awaiting its echo, sky blue a value sent
   and not yet echoed, amber an entry being typed and the error lamps, red a value out of
   range.

   0.12.0 (E-47, Expansion_Interface_Design.md §4): the header's boxes are OPS, SPEC and
   ITEM, the lamps UPLINK ACTY, COMP ACTY, RESUME, FAULT, ERR, REFUSED; the banner holds
   the softkeys, the fault message line and the scratch pad. 0.11.0's registers are gone:
   what they showed has a SPEC page.

   Each element (a lamp, a box, a row, the strip, the banner) is drawn from a signature
   string of everything it shows, and redrawn only when that string changes: the
   8080 bus could repaint the whole panel each frame, but not without flicker. Flashing
   elements put the flash phase in their signature.
****************************************************************************************/
#include "screen.h"
#include "config.h"
#include "dsky.h"
#include "ap_frames.h"
#include "ext_target.h"
#include "simpit_link.h"
#include "menu.h"
#include "programs.h"
#include "checklist.h"
#include "recorder.h"
#include "settings.h"
#include "touch.h"
#include "panels.h"
#include "seq_list.h"
#include "keypad.h"
#include "key_leds.h"
#include "specs.h"
#include "keys.h"
#include <KerbalDisplayCommon.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

static KCM_TFT tft(KCM_TFT_RS, KCM_TFT_CS, KCM_TFT_RESET);

/*-------------------------------------------------------------------------------------
  Layout
-------------------------------------------------------------------------------------*/
static const int16_t SW = 1024, SH = 600;
static const int16_t STRIP_H = 40;
static const int16_t HDR_Y = 46, HDR_H = 100;
static const int16_t LAMP_X = 8, LAMP_W = 100, LAMP_H = 44, LAMP_GAP = 4, LAMP_GAP_Y = 8;   // 3 × 2 (0.11.0)
static const int16_t TITLE_X = 324, TITLE_W = 316;
static const int16_t BOX_X = 652, BOX_W = 116, BOX_GAP = 8, BOX_LBL_H = 24;
static const int16_t BODY_Y = 154, BODY_H = 392;
static const int16_t COLHDR_H = 22;
static const int16_t ROW_Y0 = BODY_Y + COLHDR_H + 4;
static const int16_t ROW_H = 33;                       // 11 rows (P81) fit: 180 + 363 = 543
static const int16_t C_N = 8, C_N_W = 70;
static const int16_t C_NAME = 86, C_NAME_W = 170;
static const int16_t C_STATE = 262, C_STATE_W = 140;
static const int16_t C_VAL = 410, C_VAL_W = 230;
static const int16_t C_NOW = 648, C_NOW_W = 160;       // the vessel's own value, from Simpit
static const int16_t C_RANGE = 818, C_RANGE_W = SW - 8 - C_RANGE;
static const int16_t INFO_X = 682;                     // INFO covers NOW and RANGE
static const int16_t BAN_Y = 552, BAN_H = SH - BAN_Y;
static const uint8_t MAX_ROWS = 11;

#define F_TITLE (&Roboto_Black_36)
#define F_DIGIT (&Roboto_Black_48)
#define F_ROW   (&Roboto_Black_24)
#define F_LAMP  (&Roboto_Black_20)
#define F_SMALL (&Roboto_Black_16)

static const uint16_t C_PENDING = TFT_CYAN, C_SENT = TFT_SKY, C_ENTRY = TFT_ORANGE, C_DIM = TFT_DARK_GREY;

/*-------------------------------------------------------------------------------------
  Signature cache
-------------------------------------------------------------------------------------*/
enum : uint8_t { E_STRIP = 0, E_LAMP0, E_TITLE = E_LAMP0 + 6, E_BOX0, E_COLHDR = E_BOX0 + 3, E_ROW0,
                 E_INFO = E_ROW0 + MAX_ROWS, E_MENU, E_BANNER, E_NOW0, E_VESSEL = E_NOW0 + MAX_ROWS,
                 E_MBTN0, E_MVAL0 = E_MBTN0 + MB_COUNT, E_MSTAT = E_MVAL0 + 2, E_REGS, E_COUNT };
static char     g_sig[E_COUNT][128];
static bool     g_full = true, g_boot = true;
static uint32_t g_lastMs, g_redraws;
static char     g_bootLine[48] = "";
static bool     g_menuWas;

static bool changed(uint8_t e, const char *sig) {
  if (!g_full && !strcmp(g_sig[e], sig)) return false;
  strncpy(g_sig[e], sig, sizeof g_sig[e] - 1);
  g_sig[e][sizeof g_sig[e] - 1] = 0;
  g_redraws++;
  return true;
}

static bool flashOn() { return (millis() / FLASH_HALF_MS) % 2 == 0; }

/*-------------------------------------------------------------------------------------
  Text helpers: fill the box, then the text on the same background
-------------------------------------------------------------------------------------*/
static void box(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t bg) { tft.fillRect(x, y, w, h, bg); }
static void outline(int16_t x, int16_t y, int16_t w, int16_t h, uint16_t c, uint8_t t = 1) {
  for (uint8_t i = 0; i < t; i++) tft.drawRect(x + i, y + i, w - 2 * i, h - 2 * i, c);
}
static void tl(const ILI9341_t3_font_t *f, int16_t x, int16_t y, int16_t w, int16_t h, const char *s, uint16_t fg, uint16_t bg) {
  if (s && *s) textLeft(tft, f, x, y, w, h, String(s), fg, bg);
}
static void tr(const ILI9341_t3_font_t *f, int16_t x, int16_t y, int16_t w, int16_t h, const char *s, uint16_t fg, uint16_t bg) {
  if (s && *s) textRight(tft, f, x, y, w, h, String(s), fg, bg);
}
static void tc(const ILI9341_t3_font_t *f, int16_t x, int16_t y, int16_t w, int16_t h, const char *s, uint16_t fg, uint16_t bg) {
  if (s && *s) textCenter(tft, f, x, y, w, h, String(s), fg, bg);
}

// The panel's fonts carry the degree sign at 0xB0
static const char *units(const RowDef *d) { return !strcmp(d->units, "deg") ? "\xB0" : !strcmp(d->units, "deg/s") ? "\xB0/s" : d->units; }

// "12 300" style thousands, the consoles' look; decimals kept
static void groupDigits(const char *in, char *out, size_t n) {
  const char *dot = strchr(in, '.');
  const char *digits = in + ((in[0] == '-' || in[0] == '+') ? 1 : 0);
  size_t intLen = (size_t)((dot ? dot : in + strlen(in)) - digits);
  size_t o = 0;
  if (digits != in && o + 1 < n) out[o++] = in[0];
  for (size_t i = 0; i < intLen && o + 2 < n; i++) {
    out[o++] = digits[i];
    size_t left = intLen - i - 1;
    if (left && left % 3 == 0) out[o++] = ',';
  }
  for (const char *p = dot; p && *p && o + 1 < n; p++) out[o++] = *p;
  out[o] = 0;
}

static void valueText(const RowDef *d, float v, char *buf, size_t n) {
  char raw[24], g[32];
  snprintf(raw, sizeof raw, d->sign ? "%+.*f" : "%.*f", d->dec, (double)v);
  groupDigits(raw, g, sizeof g);
  snprintf(buf, n, "%s%s%s", g, (d->units[0] && strcmp(d->units, "deg")) ? " " : "", units(d));
}

static void rangeText(const RowDef *d, char *buf, size_t n) {
  if (d->kind == RK_PROGRAM || d->setOp == 0) { buf[0] = 0; return; }
  char lo[24], hi[24], st[24], a[32], b[32], c[32];
  snprintf(lo, sizeof lo, "%.*f", d->dec, (double)d->lo); groupDigits(lo, a, sizeof a);
  snprintf(hi, sizeof hi, "%.*f", d->dec, (double)d->hi); groupDigits(hi, b, sizeof b);
  snprintf(st, sizeof st, "%g", (double)d->step);         groupDigits(st, c, sizeof c);
  snprintf(buf, n, "%s to %s%s%s  step %s", a, b, d->units[0] && strcmp(d->units, "deg") ? " " : "", units(d), c);
}

// The RANGE column's short form; the step is in INFO
static void rangeShort(const RowDef *d, char *buf, size_t n) {
  if (d->kind == RK_PROGRAM || d->setOp == 0) { buf[0] = 0; return; }
  char lo[24], hi[24], a[32], b[32];
  snprintf(lo, sizeof lo, "%.*f", d->dec, (double)d->lo); groupDigits(lo, a, sizeof a);
  snprintf(hi, sizeof hi, "%.*f", d->dec, (double)d->hi); groupDigits(hi, b, sizeof b);
  snprintf(buf, n, "%s to %s%s%s", a, b, d->units[0] && strcmp(d->units, "deg") ? " " : "", units(d));
}

/*-------------------------------------------------------------------------------------
  NOW: the vessel's own value for the row's target, from the expansion's Simpit link,
  so the pilot sees target and actual side by side. Blank where there is no such value
  or no flight; "---" until its channel has spoken.
-------------------------------------------------------------------------------------*/
enum NowSrc : uint8_t { NS_NONE, NS_AP, NS_PE, NS_INC, NS_ROLL, NS_G, NS_NODE_T, NS_CLOSURE, NS_TGT_DIST,
                        NS_VS, NS_RADAR, NS_PITCH, NS_AOA, NS_ALT, NS_HDG, NS_IAS, NS_MACH, NS_GSPD };
static NowSrc nowSource(uint8_t prog, uint8_t r) {
  static const NowSrc P11[] = { NS_AP, NS_INC, NS_NONE, NS_NONE, NS_ROLL, NS_G, NS_NONE };
  static const NowSrc P12[] = { NS_AP, NS_INC, NS_PITCH, NS_ALT, NS_NONE, NS_NONE, NS_GSPD, NS_PITCH };   // 0.18.0
  static const NowSrc P30[] = { NS_NODE_T, NS_AP, NS_PE, NS_INC, NS_NONE, NS_NONE, NS_NONE, NS_NONE, NS_NONE };
  static const NowSrc P35[] = { NS_NONE, NS_NONE, NS_NONE, NS_NONE, NS_CLOSURE, NS_TGT_DIST, NS_NONE, NS_NONE, NS_NONE };
  static const NowSrc P63[] = { NS_VS, NS_RADAR, NS_NONE, NS_NONE, NS_NONE, NS_NONE, NS_NONE, NS_ROLL };
  static const NowSrc P81[] = { NS_PITCH, NS_AOA, NS_VS, NS_ALT, NS_NONE, NS_ROLL, NS_HDG, NS_NONE, NS_IAS, NS_MACH, NS_NONE };
  static const NowSrc P82[] = { NS_NONE, NS_IAS, NS_PITCH, NS_VS, NS_RADAR, NS_NONE, NS_RADAR, NS_VS, NS_HDG };   // 0.17.0
  static const NowSrc P91[] = { NS_GSPD, NS_HDG, NS_NONE, NS_TGT_DIST, NS_NONE, NS_NONE, NS_NONE, NS_NONE };
  struct { uint8_t p; const NowSrc *t; uint8_t n; } tab[] = {
    { 11, P11, sizeof P11 }, { 12, P12, sizeof P12 }, { 30, P30, sizeof P30 }, { 35, P35, sizeof P35 }, { 63, P63, sizeof P63 }, { 81, P81, sizeof P81 }, { 82, P82, sizeof P82 }, { 91, P91, sizeof P91 } };
  for (auto &e : tab) if (e.p == prog) return r < e.n ? e.t[r] : NS_NONE;
  return NS_NONE;
}

static void clockText(float s, char *buf, size_t n) {   // T-1:02:03 / T-02:03, T+ once past
  long t = (long)(s < 0 ? -s : s);
  if (t >= 3600) snprintf(buf, n, "T%c%ld:%02ld:%02ld", s < 0 ? '+' : '-', t / 3600, (t / 60) % 60, t % 60);
  else snprintf(buf, n, "T%c%02ld:%02ld", s < 0 ? '+' : '-', t / 60, t % 60);
}

static bool nowText(uint8_t prog, uint8_t r, char *buf, size_t n) {
  NowSrc src = nowSource(prog, r);
  const KspData &k = ksp();
  buf[0] = 0;
  if (src == NS_NONE || !k.connected || !k.flightScene) return false;
  const RowDef *d = dskyRow(prog, r);
  bool ok = false; float v = 0;
  switch (src) {
    case NS_AP:      ok = k.apsValid; v = k.apoapsis; break;
    case NS_PE:      ok = k.apsValid; v = k.periapsis; break;
    case NS_INC:     ok = k.orbValid; v = k.inclination; break;
    case NS_ROLL:    ok = k.rotValid; v = k.roll; break;
    case NS_PITCH:   ok = k.rotValid; v = k.pitch; break;
    case NS_AOA:     ok = k.rotValid && k.velValid && k.surfaceVel > 1.0f; v = k.pitch - k.srfVelPitch; break;   // wings level
    case NS_HDG:     ok = k.rotValid; v = k.heading; break;
    case NS_G:       ok = k.airValid; v = k.gForce; break;
    case NS_VS:      ok = k.velValid; v = k.verticalVel; break;
    case NS_GSPD:    ok = k.velValid; v = k.surfaceVel; break;
    case NS_RADAR:   ok = k.altValid; v = k.radarAlt; break;
    case NS_ALT:     ok = k.altValid; v = k.altitude; break;
    case NS_IAS:     ok = k.airValid; v = k.ias; break;
    case NS_MACH:    ok = k.airValid; v = k.mach; break;
    case NS_CLOSURE: ok = k.hasTarget && k.tgtValid; v = k.tgtClosure; break;
    case NS_TGT_DIST:ok = k.hasTarget && k.tgtValid; v = k.tgtDistance; break;
    case NS_NODE_T:
      if (!k.nodeValid) { snprintf(buf, n, "NO NODE"); return true; }
      clockText(k.nodeTime, buf, n); return true;
    default: break;
  }
  if (!ok) { snprintf(buf, n, "---"); return true; }
  if (src == NS_HDG) { v = fmodf(v, 360.0f); if (v < 0) v += 360.0f; }
  if (src == NS_AP || src == NS_PE || src == NS_ALT || src == NS_RADAR || src == NS_TGT_DIST) {
    char raw[24], g[32];                               // whole metres, km past 10,000 km
    if (fabsf(v) >= 1.0e7f) { snprintf(raw, sizeof raw, "%.0f", (double)(v / 1000.0f)); groupDigits(raw, g, sizeof g); snprintf(buf, n, "%s km", g); }
    else { snprintf(raw, sizeof raw, "%.0f", (double)v); groupDigits(raw, g, sizeof g); snprintf(buf, n, "%s m", g); }
    return true;
  }
  valueText(d, v, buf, n);
  return true;
}

/*-------------------------------------------------------------------------------------
  Status strip: every engaged autopilot mode, on every page (§7.6.1)
-------------------------------------------------------------------------------------*/
static const char *pitchName(uint8_t m) { static const char *const n[] = { "", "ATT", "AOA", "V/S", "ALT", "GS" }; return m < 6 ? n[m] : ""; }
static const char *latName(uint8_t m)   { static const char *const n[] = { "", "ROLL", "HDG", "NAV", "RWY" }; return m < 5 ? n[m] : ""; }
static const char *thrName(uint8_t m)   { static const char *const n[] = { "", "IAS", "MACH", "TOGA" }; return m < 4 ? n[m] : ""; }
static const char *burnName(uint8_t m, uint8_t sub = 0) { return dskyBurnName(m, sub); }

struct StripItem { const char *tag; char modes[40]; };

static uint8_t stripItems(StripItem *it) {
  const ApFrames &f = apFrames();
  const SummaryFrame &s = f.summary;
  uint32_t now = millis();
  uint8_t n = 0;
  if (s.ascent & ASC_ARMED) {
    const bool fresh = f.ascent.valid && now - f.lastMs[0] < 3000;
    const bool wait = fresh && f.ascent.phase == AP_PHASE_WAIT;   // the launch window (0.16.0)
    if (fresh && ascSpaceplane(f.ascent.prof)) {                   // the spaceplane (0.18.0): its phase
      it[n].tag = "SPL"; snprintf(it[n].modes, 40, "%s", apfAscentPhaseName(f.ascent.phase)); n++;
    } else {
      it[n].tag = "ASC"; snprintf(it[n].modes, 40, "%s%s", wait ? "WAIT" : "ARMED", (s.ascent & ASC_ROLL) ? " ROLL" : ""); n++;
    }
  }
  if (s.orbital & (ORB_ARMED | ORB_APPR)) {
    it[n].tag = "ORB"; it[n].modes[0] = 0;
    if (s.orbital & ORB_ARMED) {
      bool fresh = f.orbital.valid && now - f.lastMs[3] < 3000;
      snprintf(it[n].modes, 40, "%s %s", fresh ? burnName(f.orbital.mode, f.orbital.sub) : "BURN", fresh ? dskyPhaseName(f.orbital.phase) : "ARMED");
    }
    if (s.orbital & ORB_APPR) strncat(it[n].modes, it[n].modes[0] ? "  APPR" : "APPR", 39 - strlen(it[n].modes));
    n++;
  }
  // 0.14.0 (E-39): AUTO CHUTE and AUTO GEAR while armed, from a fresh landing frame (the master sends it while they are)
  uint8_t lo = (f.landing.valid && now - f.lastMs[SYNC_LANDING - SYNC_ASCENT] < 3000) ? (uint8_t)(f.landing.opts & (LO_CHUTE_ARMED | LO_GEAR_ARMED)) : 0;
  uint8_t tg = (f.landing.valid && now - f.lastMs[SYNC_LANDING - SYNC_ASCENT] < 3000) ? f.landing.tgt : 0;   // TGT (0.15.0)
  if ((s.landing & (LND_ENGAGED | LND_BRAKE_ARMED)) || s.landingEntry || lo) {
    static const char *const lm[] = { "", "DESC", "HOVR", "BRAKE" };
    it[n].tag = "LDG"; it[n].modes[0] = 0;
    if (s.landing & LND_ENGAGED) strncat(it[n].modes, s.landingMode < 4 ? lm[s.landingMode] : "ON", 39);
    if ((s.landing & LND_BRAKE_ARMED) && !((s.landing & LND_ENGAGED) && s.landingMode == LP_MODE_BRAKE))
      strncat(it[n].modes, it[n].modes[0] ? "  BRAKE ARMED" : "BRAKE ARMED", 39 - strlen(it[n].modes));
    if (s.landingEntry) strncat(it[n].modes, it[n].modes[0] ? "  ENTRY" : "ENTRY", 39 - strlen(it[n].modes));
    if (lo & LO_CHUTE_ARMED) strncat(it[n].modes, it[n].modes[0] ? "  CHUTE" : "CHUTE", 39 - strlen(it[n].modes));
    if (lo & LO_GEAR_ARMED) strncat(it[n].modes, it[n].modes[0] ? "  GEAR" : "GEAR", 39 - strlen(it[n].modes));
    if (tg & LT_ON) strncat(it[n].modes, (tg & LT_BESIDE) ? "  TGT BESIDE" : "  TGT", 39 - strlen(it[n].modes));   // 0.15.0 (E-36)
    n++;
  }
  if (s.aircraft & ACF_ANY) {
    const AircraftFrame &a = f.aircraft;
    it[n].tag = "ACFT";
    if (a.valid && now - f.lastMs[1] < 3000) {
      it[n].modes[0] = 0;
      static const char *const TG[] = { "", "TOGA ROLL", "TOGA ROTATE", "TOGA CLIMB", "TOGA" };       // 0.17.0: TOGA and LAND first
      static const char *const LD[] = { "", "LAND", "LAND FLARE", "LAND ROLLOUT", "" };
      if ((a.tl & 0x07) && (a.tl & 0x07) < 5) snprintf(it[n].modes, 40, "%s", TG[a.tl & 0x07]);
      else if (((a.tl >> 4) & 0x07) && ((a.tl >> 4) & 0x07) < 4) snprintf(it[n].modes, 40, "%s", LD[(a.tl >> 4) & 0x07]);
      for (const char *m : { pitchName(a.pitchMode), latName(a.latMode), (a.tl & 0x77) ? "" : thrName(a.thrMode) })   // TOGA's throttle: named once
        if (*m) { if (it[n].modes[0]) strncat(it[n].modes, "  ", 39 - strlen(it[n].modes)); strncat(it[n].modes, m, 39 - strlen(it[n].modes)); }
    } else snprintf(it[n].modes, 40, "ON");
    n++;
  }
  if (s.rover & (ROV_CRUISE | ROV_RHDG | ROV_RTGT | ROV_FOLLOW)) {
    it[n].tag = "ROVER"; it[n].modes[0] = 0;
    const struct { uint8_t bit; const char *name; } rm[] = { { ROV_CRUISE, "CRUISE" }, { ROV_RHDG, "HDG" }, { ROV_RTGT, "TGT" }, { ROV_FOLLOW, "FOLLOW" } };
    for (auto &r : rm) if (s.rover & r.bit) { if (it[n].modes[0]) strncat(it[n].modes, "  ", 39 - strlen(it[n].modes)); strncat(it[n].modes, r.name, 39 - strlen(it[n].modes)); }
    n++;
  }
  // 0.13.0 (E-48): POINT while it holds; DAP B while B is in use (A, the default, needs no note)
  const OptionsFrame &op = f.options;
  if ((s.orbital & SUM_ORB_POINT) || (apfOptionsFresh() && (op.flags & OPT_POINT))) {
    it[n].tag = "POINT";
    if (apfOptionsFresh()) snprintf(it[n].modes, 40, "HOLD %.1f\xB0", (double)op.error); else snprintf(it[n].modes, 40, "HOLD");
    n++;
  }
  if (apfOptionsFresh() && (op.flags & OPT_DAP_B)) { it[n].tag = "DAP"; snprintf(it[n].modes, 40, "B"); n++; }
  return n;
}

// The strip as text, "TAG modes | TAG modes" (for the selftest)
void screenStripText(char *buf, size_t n) {
  StripItem it[7]; uint8_t k = stripItems(it);
  buf[0] = 0;
  for (uint8_t i = 0; i < k; i++) {
    size_t l = strlen(buf);
    snprintf(buf + l, n - l, "%s%s %s", i ? " | " : "", it[i].tag, it[i].modes);
  }
}

static void drawStrip(const DskyView &v) {
  StripItem it[7];
  uint8_t n = stripItems(it);
  const KspData &k = ksp();
  char vessel[56];                                     // right of the strip: the vessel, or why none
  if (!k.connected) snprintf(vessel, sizeof vessel, "NO KSP LINK");
  else if (!k.flightScene) snprintf(vessel, sizeof vessel, "KSP: NOT IN FLIGHT");
  else snprintf(vessel, sizeof vessel, "%s%s%s", k.vesselName, k.soi[0] ? "  \xB7  " : "", k.soi);
  uint8_t cau = clCautions();
  const char *ctexts[3]; uint8_t nc = 0;               // more than one: each in turn, a second each
  if (cau & CAU_CHUTE) ctexts[nc++] = "CHECK CHUTE";
  if (cau & CAU_CHUTE_FAST) ctexts[nc++] = "CHUTE FAST";
  if (cau & CAU_GEAR) ctexts[nc++] = "CHECK GEAR";
  const char *ctext = nc ? ctexts[(millis() / 1000) % nc] : "";
  char sig[128]; int o = snprintf(sig, sizeof sig, "%d|%s|%s|", v.masterSilent, ctext, vessel);
  for (uint8_t i = 0; i < n && o < (int)sizeof sig; i++) o += snprintf(sig + o, sizeof sig - o, "%s:%s|", it[i].tag, it[i].modes);
  if (!changed(E_STRIP, sig)) return;
  box(0, 0, SW, STRIP_H, TFT_BLACK);
  tft.drawFastHLine(0, STRIP_H + 1, SW, TFT_GREY);
  int16_t x = 8;
  if (ctext[0]) {                                     // a checklist caution, ahead of the modes (E-42 §6)
    int16_t cw = getFontStringWidth(F_LAMP, ctext) + 24;
    box(x, 5, cw, STRIP_H - 10, TFT_ORANGE);
    tc(F_LAMP, x, 5, cw, STRIP_H - 10, ctext, TFT_BLACK, TFT_ORANGE);
    x += cw + 12;
  }
  if (!n) tl(F_ROW, x - TEXT_BORDER, 0, 400, STRIP_H, "NO AUTOPILOT ENGAGED", C_DIM, TFT_BLACK);
  for (uint8_t i = 0; i < n; i++) {
    int16_t tw = getFontStringWidth(F_SMALL, it[i].tag) + 12;
    box(x, 8, tw, STRIP_H - 16, TFT_DARK_GREY);
    tc(F_SMALL, x, 8, tw, STRIP_H - 16, it[i].tag, TFT_WHITE, TFT_DARK_GREY);
    x += tw + 6;
    int16_t mw = getFontStringWidth(F_ROW, it[i].modes);
    tl(F_ROW, x - TEXT_BORDER, 0, mw + 16, STRIP_H, it[i].modes, TFT_GREEN, TFT_BLACK);
    x += mw + 22;
  }
  int16_t right = SW - 8;
  if (v.masterSilent) {
    const int16_t w = 170;
    box(SW - 8 - w, 6, w, STRIP_H - 12, TFT_ORANGE);
    tc(F_LAMP, SW - 8 - w, 6, w, STRIP_H - 12, "NO MASTER", TFT_BLACK, TFT_ORANGE);
    right -= w + 12;
  }
  int16_t vw = getFontStringWidth(F_SMALL, vessel);
  if (right - vw >= x)                                 // only where the modes leave room
    tr(F_SMALL, right - vw - 16, 0, vw + 16 + TEXT_BORDER, STRIP_H, vessel, k.connected && k.flightScene ? TFT_LIGHT_GREY : C_DIM, TFT_BLACK);
}

/*-------------------------------------------------------------------------------------
  Header: lamps, title, OPS / SPEC / ITEM
-------------------------------------------------------------------------------------*/
// A lamp: one line, or two where the label is wider than the lamp ("UPLINK" over "ACTY")
static void lampText(int16_t x, int16_t y, const char *label, uint16_t fg, uint16_t bg) {
  if (getFontStringWidth(F_SMALL, label) <= LAMP_W - 8) { tc(F_SMALL, x, y, LAMP_W, LAMP_H, label, fg, bg); return; }
  char a[16]; snprintf(a, sizeof a, "%s", label);
  char *sp = strchr(a, ' ');
  if (!sp) { tc(F_SMALL, x, y, LAMP_W, LAMP_H, label, fg, bg); return; }
  *sp = 0;
  tc(F_SMALL, x, y + 2, LAMP_W, LAMP_H / 2 - 2, a, fg, bg);
  tc(F_SMALL, x, y + LAMP_H / 2, LAMP_W, LAMP_H / 2 - 2, sp + 1, fg, bg);
}
static void drawLamp(uint8_t i, const char *label, bool lit, uint16_t litColour) {
  char sig[8]; snprintf(sig, sizeof sig, "%d", lit);
  if (!changed(E_LAMP0 + i, sig)) return;
  int16_t x = LAMP_X + (i % 3) * (LAMP_W + LAMP_GAP), y = HDR_Y + 2 + (i / 3) * (LAMP_H + LAMP_GAP_Y);
  if (lit) { box(x, y, LAMP_W, LAMP_H, litColour); lampText(x, y, label, TFT_BLACK, litColour); }
  else { box(x, y, LAMP_W, LAMP_H, TFT_OFF_BLACK); lampText(x, y, label, C_DIM, TFT_OFF_BLACK); outline(x, y, LAMP_W, LAMP_H, C_DIM); }
}

static void titleState(const DskyView &v, char *txt, size_t n, uint16_t &col) {
  const ApFrames &f = apFrames();
  col = TFT_GREY; snprintf(txt, n, "OFF");
  switch (v.program) {
    case 0:  snprintf(txt, n, "PROGRAMS"); break;
    case 1: {
      int8_t l = clOpenList();
      if (l < 0) { snprintf(txt, n, "%u LISTS%s", clListCount(), clCardPresent() ? "" : "  NO CARD"); col = TFT_LIGHT_GREY; break; }
      uint8_t done, cnt; clCounts((uint8_t)l, done, cnt);
      snprintf(txt, n, "%s  %u OF %u DONE", clList((uint8_t)l)->section, done, cnt);
      col = done == cnt ? TFT_GREEN : TFT_WHITE;
      break;
    }
    case 2: {
      static const char *const CARD[] = { "", "  NO CARD", "  CARD FULL", "  CARD FAILED" };
      char tt[20]; recTimeText(recMissionTime(), tt, sizeof tt);
      const char *cd = recHasFlight() ? CARD[recCard() < 4 ? recCard() : 0] : "";
      if (recRecording()) { snprintf(txt, n, "REC  %s%s", tt, cd); col = TFT_RED; }
      else if (recHasFlight()) { snprintf(txt, n, "ENDED  %s%s", recEndName(recEndReason()), cd); col = TFT_LIGHT_GREY; }
      else snprintf(txt, n, "NO FLIGHT");
      break;
    }
    case 20: case 21: case 22: case 23: case 24: case 40: case 41: case 42:
      if (progHeld(v.program)) { snprintf(txt, n, "HELD"); col = TFT_ORANGE; }
      else if (v.program == 40) { snprintf(txt, n, progRowState(40, 0).engaged == 1 ? "TO %s" : "TO AN ALTITUDE", progBodyName()); col = TFT_GREEN; }
      else if (progHasData(v.program)) { snprintf(txt, n, "LIVE"); col = TFT_GREEN; }
      else snprintf(txt, n, "NO DATA");
      break;
    case 11:
      if ((f.summary.ascent & ASC_ARMED) && f.ascent.valid && f.ascent.phase == AP_PHASE_WAIT) {   // 0.16.0
        long t = lroundf(f.ascent.dynPressure); snprintf(txt, n, "WAIT T-%ld:%02ld", t / 60, labs(t) % 60); col = TFT_GREEN;
      } else if (apfWindowFresh() && !isnan(f.window.insertion) && f.ascent.phase == 5) {   // COMPLETE after a windowed launch
        snprintf(txt, n, "TGT %+.1f AHEAD", (double)f.window.insertion); col = TFT_CYAN;     // the target's angle at insertion
      } else if (f.summary.ascent & ASC_ARMED) { snprintf(txt, n, "ARMED"); col = TFT_GREEN; }
      else if (f.ascent.valid && (f.ascent.flags & ASC_WINDOW)) { snprintf(txt, n, "WINDOW"); col = TFT_CYAN; }
      break;
    case 3:                            // 0.19.0: the rule open, or the list's state
      if (seqEditing()) { snprintf(txt, n, "RULE %d", seqEditIndex() + 1); col = TFT_WHITE; }
      else if (seqLoading()) { snprintf(txt, n, "LOADING"); col = TFT_CYAN; }
      else if (seqArmed()) { snprintf(txt, n, "ARMED"); col = TFT_GREEN; }
      break;
    case 12:                           // 0.18.0: the spaceplane's phase and loop
      if ((f.summary.ascent & ASC_ARMED) && f.ascent.valid && ascSpaceplane(f.ascent.prof)) {
        static const char *const LOOP[] = { "AIR", "BLEND", "ROCKET", "" };
        snprintf(txt, n, "%s  %s", apfAscentPhaseName(f.ascent.phase), LOOP[(f.ascent.prof >> 1) & 3]); col = TFT_GREEN;
      } else if (f.summary.ascent & ASC_ARMED) { snprintf(txt, n, "ASCENT ON OPS 11"); col = TFT_CYAN; }
      break;
    case 30: case 35: {                // 0.10.0: a burn armed on the other page says so
      uint8_t page = dskyBurnPage(f.orbital.mode);
      if ((f.orbital.flags & ORB_ARMED) && page && page != v.program) {
        snprintf(txt, n, "%s ARMED ON OPS %u", burnName(f.orbital.mode, f.orbital.sub), page); col = TFT_CYAN;
      } else if (f.orbital.flags & ORB_ARMED) { snprintf(txt, n, "%s %s", burnName(f.orbital.mode, f.orbital.sub), dskyPhaseName(f.orbital.phase)); col = TFT_GREEN; }
      else if (f.orbital.flags & ORB_APPR) { snprintf(txt, n, v.program == 35 ? "APPR" : "APPR ON OPS 35"); col = v.program == 35 ? TFT_GREEN : TFT_CYAN; }
      break;
    }
    case 63: if ((f.landing.flags & (LND_ENGAGED | LND_BRAKE_ARMED)) || f.landing.entry) { snprintf(txt, n, "ENGAGED"); col = TFT_GREEN; } break;
    case 81: if (f.summary.aircraft & ACF_ANY) { snprintf(txt, n, "ENGAGED"); col = TFT_GREEN; } break;
    case 82: {                         // 0.17.0: TOGA's or LAND's phase
      static const char *const TG[] = { "", "TOGA ROLL", "TOGA ROTATE", "TOGA CLIMB", "TOGA HANDOVER" };
      static const char *const LD[] = { "", "LAND APPROACH", "LAND FLARE", "LAND ROLLOUT", "LANDED" };
      const uint8_t tl = f.aircraft.valid ? f.aircraft.tl : 0, tg = tl & 0x07, ld = (tl >> 4) & 0x07;
      if (tl & 0x80) { snprintf(txt, n, "UNSTABLE"); col = TFT_ORANGE; }
      else if (tg && tg < 5) { snprintf(txt, n, "%s", TG[tg]); col = TFT_GREEN; }
      else if (ld && ld < 5) { snprintf(txt, n, "%s", LD[ld]); col = ld == 4 ? TFT_CYAN : TFT_GREEN; }
      else if (f.summary.aircraft & ACF_ANY) { snprintf(txt, n, "HOLD ENGAGED"); col = TFT_CYAN; }
      break;
    }
    case 91: if (f.summary.rover & (ROV_CRUISE | ROV_RHDG | ROV_RTGT | ROV_FOLLOW)) { snprintf(txt, n, "ENGAGED"); col = TFT_GREEN; } break;
    case SPEC_BASE + 99: snprintf(txt, n, "%u MESSAGES%s", spFaultCount(), spFaultNew() ? ", NEW" : ""); col = spFaultNew() ? TFT_ORANGE : TFT_LIGHT_GREY; break;
    case SPEC_BASE + 98: { const KspData &k = ksp(); bool L = k.connected && k.flightScene;
      snprintf(txt, n, !L ? "NO DATA" : spView().sysWarn ? "CHECK" : "NOMINAL"); col = !L ? TFT_GREY : spView().sysWarn ? TFT_ORANGE : TFT_GREEN; break; }
    case SPEC_BASE + 26: case SPEC_BASE + 27: case SPEC_BASE + 28: case SPEC_BASE + 55:
      snprintf(txt, n, v.masterSilent ? "NO MASTER" : "EXEC SENDS"); col = v.masterSilent ? TFT_ORANGE : TFT_LIGHT_GREY; break;
    case SPEC_BASE + 91: snprintf(txt, n, "FIRMWARE"); col = TFT_LIGHT_GREY; break;
    case 31: if (apfOptionsFresh() && (f.options.flags & OPT_POINT)) { snprintf(txt, n, "HOLDING"); col = TFT_GREEN; } break;
    case SPEC_BASE + 25:
      if (!apfOptionsFresh()) { snprintf(txt, n, v.masterSilent ? "NO MASTER" : "NO DATA"); col = TFT_ORANGE; }
      else { snprintf(txt, n, "IN USE  %s", (f.options.flags & OPT_DAP_B) ? "B" : "A"); col = (f.options.flags & OPT_DAP_B) ? TFT_ORANGE : TFT_GREEN; }
      break;
  }
}

static void drawTitle(const DskyView &v) {
  char st[40]; uint16_t col;
  titleState(v, st, sizeof st, col);
  const char *name = dskyPageName(v.program);
  if (v.program == 1 && clOpenList() >= 0) name = clList((uint8_t)clOpenList())->name;
  if (v.program == 2 && recHasFlight() && recVessel()[0]) name = recVessel();
  if (v.menu) { name = "MENU"; snprintf(st, sizeof st, "TOUCH TO CHOOSE"); col = TFT_LIGHT_GREY; }
  char sig[96]; snprintf(sig, sizeof sig, "%u|%s|%s|%u", v.program, name ? name : "", st, col);
  if (!changed(E_TITLE, sig)) return;
  box(TITLE_X, HDR_Y, TITLE_W, HDR_H, TFT_BLACK);
  bool wide = name && getFontStringWidth(F_TITLE, name) > TITLE_W - 8;   // a long list or vessel name
  bool wider = name && getFontStringWidth(F_ROW, name) > TITLE_W - 8;
  tc(wider ? F_LAMP : wide ? F_ROW : F_TITLE, TITLE_X, HDR_Y + 4, TITLE_W, 48, name ? name : "", TFT_WHITE, TFT_BLACK);
  tc(getFontStringWidth(F_ROW, st) > TITLE_W - 8 ? F_LAMP : F_ROW, TITLE_X, HDR_Y + 56, TITLE_W, 36, st, col, TFT_BLACK);
}

// A DSKY box: a lit label over two digits. While typed, the digits flash amber; a
// request (0.11.0) flashes them in their own colour; a verb running shows white
static void drawBox(uint8_t i, const char *label, const char *digits, bool typing, bool lit, bool flash = false, bool white = false) {
  bool on = !(typing || flash) || flashOn();
  char sig[32]; snprintf(sig, sizeof sig, "%s|%d|%d|%d|%d|%d", digits, typing, on, lit, flash, white);
  if (!changed(E_BOX0 + i, sig)) return;
  int16_t x = BOX_X + i * (BOX_W + BOX_GAP), y = HDR_Y + 2;
  uint16_t lbg = lit ? TFT_DARK_GREEN : TFT_OFF_BLACK;
  box(x, y, BOX_W, BOX_LBL_H, lbg);
  tc(F_LAMP, x, y, BOX_W, BOX_LBL_H, label, lit ? TFT_BLACK : C_DIM, lbg);
  int16_t vy = y + BOX_LBL_H + 4, vh = HDR_H - BOX_LBL_H - 8;
  box(x, vy, BOX_W, vh, TFT_BLACK);
  if (on) tc(F_DIGIT, x, vy, BOX_W, vh, digits, typing ? C_ENTRY : white ? TFT_WHITE : TFT_GREEN, TFT_BLACK);
  outline(x, vy, BOX_W, vh, typing ? C_ENTRY : C_DIM);
}

static void drawHeader(const DskyView &v) {
  const SpecView &sp = spView();
  bool lt = menuLampTest();                             // the lamp test: every lamp and box lit
  bool uplink = extQueued() > 0 || v.pendingRow >= 0;
  float sv; if (!uplink) for (uint8_t r = 0; r < v.rowCount && !uplink; r++) uplink = dskySentValue(v.program, r, sv);
  bool lineNew = sp.line >= 0 && !spFaultAt((uint8_t)sp.line).ack;
  drawLamp(0, "UPLINK ACTY", lt || uplink, TFT_WHITE);
  drawLamp(1, "COMP ACTY", lt || sp.compActy, TFT_WHITE);
  drawLamp(2, "RESUME", lt || v.spec, TFT_WHITE);
  drawLamp(3, "FAULT", lt || (sp.line >= 0 && (!lineNew || flashOn())), TFT_ORANGE);
  drawLamp(4, "ERR", lt || v.err, TFT_ORANGE);
  drawLamp(5, "REFUSED", lt || v.refused, TFT_ORANGE);
  drawTitle(v);
  if (lt) { drawBox(0, "OPS", "88", false, true); drawBox(1, "SPEC", "88", false, true); drawBox(2, "ITEM", "88", false, true); return; }
  char d[6];
  if (v.keying == KY_OPS) drawBox(0, "OPS", v.boxDigits, true, true);
  else { snprintf(d, sizeof d, "%u", v.ops); drawBox(0, "OPS", d, false, true); }
  if (v.keying == KY_SPEC) drawBox(1, "SPEC", v.boxDigits, true, true);
  else if (v.spec) { snprintf(d, sizeof d, "%u", v.spec); drawBox(1, "SPEC", d, false, true); }
  else drawBox(1, "SPEC", "", false, false);
  if (v.keying == KY_ITEM && v.entryRow < 0) drawBox(2, "ITEM", v.boxDigits, true, true);
  else if (v.rowCount) { snprintf(d, sizeof d, "%u", (unsigned)((v.keying == KY_ITEM ? v.entryRow : v.highlight) + 1)); drawBox(2, "ITEM", d, false, true); }
  else drawBox(2, "ITEM", "", false, false);
}

static bool rightTaken(const DskyView &v) { return panelShown(v); }

/*-------------------------------------------------------------------------------------
  Body: the numbered rows
-------------------------------------------------------------------------------------*/
static const char *const P00_TEXT[] = { "Ascent to orbit", "From the runway to orbit", "Burns: node, apsides, inclination, circle",
                                        "Match planes, transfer, kill, approach", "Descent, hover, braking, entry",
                                        "Hold modes", "Cruise, heading, target, follow",
                                        "Hold a pitch, heading and roll",
                                        "The manual's configuration checklists", "The flight: summary, events, graphs", "Rules that act on events",
                                        "Apsides, period, circularising", "The node, the burn, the stage's dV",
                                        "The atmosphere: when, how fast, how steep", "Impact time and speed, gravity",
                                        "dV and burn time against the orbit", "Autopilot limits A and B",
                                        "Toggle an action group",
                                        "Send KSP a key", "Camera mode",
                                        "Hohmann to an altitude, a moon, a planet", "Distance, closure, time to",
                                        "To an inclination at the next node", "Warp to an event or a time",
                                        "Every unit's firmware; restart", "EC, fuels, heat, comms, crew",
                                        "The last 15 messages" };
#define P00_PROG(r) dskyIndexProgram(r)

static void drawColHeader(const DskyView &v) {
  const bool gfx = rightTaken(v);                      // the instruments (0.9.0) take the right side
  char sig[24]; snprintf(sig, sizeof sig, "%u|%d|%d|%d|%d", v.program, v.info, settings().showNow, gfx, v.program == 3 && seqEditing());
  if (!changed(E_COLHDR, sig)) return;
  box(0, BODY_Y, gfx ? PANEL_X0 - 4 : SW, ROW_Y0 - BODY_Y, TFT_BLACK);
  uint16_t c = TFT_GREY;
  tc(F_SMALL, C_N, BODY_Y, C_N_W, COLHDR_H, "ITEM", c, TFT_BLACK);
  tl(F_SMALL, C_NAME, BODY_Y, C_NAME_W, COLHDR_H, v.program == 0 ? "PAGE" : v.program == SPEC_BASE + 99 ? "SOURCE" : v.program == 3 ? (seqEditing() ? "PART" : "WHEN") : "NAME", c, TFT_BLACK);
  tl(F_SMALL, C_STATE, BODY_Y, C_STATE_W, COLHDR_H, "STATE", c, TFT_BLACK);
  if (v.program == 3) {                                // OPS 3 (0.19.0)
    tr(F_SMALL, C_VAL, BODY_Y, C_VAL_W, COLHDR_H, seqEditing() ? "VALUE" : "THEN", c, TFT_BLACK);
    return;
  }
  if (spIsPage(v.program)) {                           // specs.cpp's pages (0.12.0)
    tr(F_SMALL, C_VAL, BODY_Y, C_VAL_W, COLHDR_H, v.program == SPEC_BASE + 99 ? "MESSAGE" : "VALUE", c, TFT_BLACK);
    if (!v.info) tl(F_SMALL, C_RANGE, BODY_Y, C_RANGE_W, COLHDR_H, v.program == SPEC_BASE + 99 ? "MET" : "", c, TFT_BLACK);
    return;
  }
  if (progIs(v.program)) {                             // an expansion program
    tr(F_SMALL, C_VAL, BODY_Y, C_VAL_W, COLHDR_H, "VALUE", c, TFT_BLACK);
    if (gfx) return;
    if (!v.info && v.program == 20) {
      tr(F_SMALL, C_NOW, BODY_Y, C_NOW_W, COLHDR_H, "MARK", c, TFT_BLACK);
      tl(F_SMALL, C_RANGE, BODY_Y, C_RANGE_W, COLHDR_H, "CHANGE", c, TFT_BLACK);
    }
    if (!v.info && v.program == 40) tl(F_SMALL, C_RANGE, BODY_Y, C_RANGE_W, COLHDR_H, "RANGE", c, TFT_BLACK);
    return;
  }
  if (v.program) tr(F_SMALL, C_VAL, BODY_Y, C_VAL_W, COLHDR_H, "TARGET", c, TFT_BLACK);
  if (v.program && !v.info && !gfx) {
    if (settings().showNow) tr(F_SMALL, C_NOW, BODY_Y, C_NOW_W, COLHDR_H, "NOW", c, TFT_BLACK);
    tl(F_SMALL, C_RANGE, BODY_Y, C_RANGE_W, COLHDR_H, "RANGE", c, TFT_BLACK);
  }
}

static void drawRow(const DskyView &v, uint8_t slot) {
  const uint8_t r = (uint8_t)(v.top + slot);           // the row in this slot (a long page scrolls)
  const RowDef *d = dskyRow(v.program, r);
  int16_t y = ROW_Y0 + slot * ROW_H;
  const bool gfx = rightTaken(v);
  const int16_t w = gfx ? PANEL_X0 - 4 : v.info ? INFO_X : SW;   // the rows' width: up to the panel or the registers, or INFO
  if (!d) {
    if (changed(E_ROW0 + slot, gfx ? "-g" : v.info ? "-i" : "-")) box(0, y, w, ROW_H, TFT_BLACK);
    return;
  }
  RowState s = dskyRowState(v.program, r);
  bool hl = r == v.highlight;
  bool pending = v.pendingRow == (int8_t)r && v.pendingProg == v.program;
  float sentV; bool sent = dskySentValue(v.program, r, sentV);
  bool entry = v.keying == KY_ITEM && v.entryRow == (int8_t)r;
  bool bad = entry && v.err;
  bool on = !bad || flashOn();

  // state chip
  char chip[16] = ""; uint16_t chipFg = TFT_GREY, chipBg = TFT_BLACK, chipLine = C_DIM;
  if (pending) { snprintf(chip, sizeof chip, "PENDING"); chipFg = C_PENDING; chipLine = C_PENDING; }
  else switch (d->kind) {
    case RK_PROGRAM:
      if (v.program == 0 && (progIs(P00_PROG(r)) || P00_PROG(r) <= 3)) {   // an expansion program: HELD, else nothing
        if (s.text) { snprintf(chip, sizeof chip, "%s", s.text); chipFg = TFT_ORANGE; chipLine = TFT_ORANGE; }
        break;
      }
      /* fall through */
    case RK_MODE:
      if (s.text && v.program != 0) {                  // 0.14.0: a mode with words of its own (AUTO CHUTE, AUTO GEAR)
        snprintf(chip, sizeof chip, "%s", s.text);
        if (s.engaged == 1) { chipFg = s.warn ? TFT_ORANGE : TFT_BLACK; chipBg = s.warn ? TFT_BLACK : TFT_DARK_GREEN; chipLine = s.warn ? TFT_ORANGE : TFT_DARK_GREEN; }
        else { chipFg = TFT_WHITE; chipLine = TFT_GREY; }
        break;
      }
      if (s.engaged == 1) { snprintf(chip, sizeof chip, v.program == 0 && P00_PROG(r) == 11 ? "ARMED" : "ON"); chipFg = TFT_BLACK; chipBg = TFT_DARK_GREEN; chipLine = TFT_DARK_GREEN; }
      else snprintf(chip, sizeof chip, "OFF");
      break;
    case RK_ARM:                       // 0.10.0: a word in place of SAFE (FAR, MATCH FIRST, KILL NOW), amber when a warning
      if (s.engaged == 1) { snprintf(chip, sizeof chip, "%s", s.text ? s.text : "ARMED"); chipFg = s.warn ? TFT_ORANGE : TFT_BLACK; chipBg = TFT_DARK_GREEN; chipLine = TFT_DARK_GREEN; }
      else if (s.text) { snprintf(chip, sizeof chip, "%s", s.text); chipFg = s.warn ? TFT_ORANGE : TFT_WHITE; chipLine = chipFg; }
      else snprintf(chip, sizeof chip, "SAFE");
      if (v.confirmRow == (int8_t)r && v.confirmProg == v.program) { chipFg = TFT_BLACK; chipBg = flashOn() ? TFT_ORANGE : TFT_BLACK; chipLine = TFT_ORANGE; if (!flashOn()) chipFg = TFT_ORANGE; }
      break;
    case RK_TOGGLE:
      snprintf(chip, sizeof chip, "%s", s.text ? s.text : "");
      chipFg = s.warn ? TFT_ORANGE : TFT_WHITE; chipLine = s.warn ? TFT_ORANGE : TFT_GREY;   // a rule's pick, not yet chosen
      break;
    case RK_ACTION:
      if (s.engaged == 1) { snprintf(chip, sizeof chip, "ARMED"); chipFg = TFT_BLACK; chipBg = TFT_DARK_GREEN; chipLine = TFT_DARK_GREEN; }
      else snprintf(chip, sizeof chip, "%s", s.text ? s.text : "ACTION");
      if (s.engaged != 1 && s.text) { chipFg = TFT_WHITE; chipLine = TFT_WHITE; }
      break;
    case RK_DATA:                                      // 0.12.0: SYS SUMM's states, FAULT SUMM's NEW / ACK
      if (s.text) { snprintf(chip, sizeof chip, "%s", s.text); chipFg = s.warn ? TFT_ORANGE : TFT_GREEN; chipLine = chipFg; }
      break;
    default: break;                                    // a setting has no action
  }

  // value
  char val[40] = ""; uint16_t valFg = TFT_WHITE;
  if (v.program == 0) { uint8_t sp = dskySpecOf(P00_PROG(r)); snprintf(val, sizeof val, "%s %u", sp ? "SPEC" : "OPS", sp ? sp : P00_PROG(r)); }
  else if (d->kind == RK_DATA && spIsPage(v.program)) { spValueText(v.program, r, val, sizeof val); valFg = !strcmp(val, "---") ? C_DIM : TFT_WHITE; }
  else if (d->kind == RK_DATA) { progValueText(v.program, r, val, sizeof val); valFg = progHeld(v.program) ? TFT_ORANGE : TFT_WHITE; }
  else if (entry) { char g[32]; groupDigits(v.entryText, g, sizeof g); snprintf(val, sizeof val, "%s%s%s", g, d->units[0] && strcmp(d->units, "deg") ? " " : "", units(d)); valFg = bad ? TFT_RED : C_ENTRY; }
  else if (sent) { valueText(d, sentV, val, sizeof val); valFg = C_SENT; }
  else if (d->setOp && s.hasValue) { valueText(d, s.value, val, sizeof val); valFg = ((d->kind == RK_MODE || d->kind == RK_SETTING) && s.engaged == 1) ? TFT_GREEN : TFT_LIGHT_GREY; }   // a setting engaged: SPEC 25's set in use
  else if (s.note[0]) { snprintf(val, sizeof val, "%s", s.note); valFg = s.engaged == 1 ? TFT_GREEN : TFT_LIGHT_GREY; }   // 0.10.0
  else if (s.hasValue && d->kind == RK_ARM && v.program == 30 && r == 0) { snprintf(val, sizeof val, "%.1f m/s", (double)s.value); valFg = TFT_LIGHT_GREY; }   // NODE: its dV
  else if (s.hasValue && v.program == 63 && r == 2) { snprintf(val, sizeof val, "IGN %.0f m", (double)s.value); valFg = TFT_LIGHT_GREY; }
  else if (s.hasValue && v.program == 11 && r == 3) {   // WINDOW (0.16.0): the time to the window
    long t = labs(lroundf(s.value));
    if (t >= 3600) snprintf(val, sizeof val, "T-%ld:%02ld:%02ld", t / 3600, (t / 60) % 60, t % 60); else snprintf(val, sizeof val, "T-%02ld:%02ld", t / 60, t % 60);
    valFg = TFT_LIGHT_GREY;
  }
  else if (d->setOp) { snprintf(val, sizeof val, "---"); valFg = C_DIM; }

  char range[64] = "";
  if (v.program == 0) snprintf(range, sizeof range, "%s", P00_TEXT[r]);
  else if (v.program == 20) progChangeText(r, range, sizeof range);
  else if (v.program == 3) seqRangeText(r, range, sizeof range);
  else if (spIsPage(v.program)) spRangeText(v.program, r, range, sizeof range);
  else rangeShort(d, range, sizeof range);

  char sig[128];
  if (gfx && v.program != 0) range[0] = 0;
  snprintf(sig, sizeof sig, "%u|%u|%d|%s|%u|%u|%s|%u|%d|%d|%d|%s", v.program, r, hl, chip, chipFg, chipBg, val, valFg, on, v.info, gfx, range);
  if (!changed(E_ROW0 + slot, sig)) return;

  box(0, y, w, ROW_H, TFT_BLACK);
  int16_t ih = ROW_H - 4, iy = y + 2;
  // N box: inverted on the highlighted row
  char n[8]; snprintf(n, sizeof n, "%u", (unsigned)(r + 1));
  if (hl) { box(C_N, iy, C_N_W, ih, TFT_WHITE); tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_BLACK, TFT_WHITE); }
  else tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_GREY, TFT_BLACK);
  tl(getFontStringWidth(F_ROW, d->name) <= C_NAME_W - 12 ? F_ROW : getFontStringWidth(F_LAMP, d->name) <= C_NAME_W - 12 ? F_LAMP : F_SMALL, C_NAME, iy, C_NAME_W, ih, d->name, hl ? TFT_WHITE : TFT_LIGHT_GREY, TFT_BLACK);
  if (chip[0]) {
    if (chipBg != TFT_BLACK) box(C_STATE, iy, C_STATE_W, ih, chipBg);
    tc(getFontStringWidth(F_ROW, chip) > C_STATE_W - 8 ? F_LAMP : F_ROW, C_STATE, iy, C_STATE_W, ih, chip, chipFg, chipBg);
    outline(C_STATE, iy, C_STATE_W, ih, chipLine, pending ? 2 : 1);   // after the text: its box would cut the line
  }
  if (d->setOp || v.program == 0 || val[0] || s.note[0]) {
    if (on && val[0]) (v.program == 0 ? tl : tr)(v.program && getFontStringWidth(F_ROW, val) > C_VAL_W - 8 ? F_LAMP : F_ROW, C_VAL, iy, C_VAL_W, ih, val, valFg, TFT_BLACK);
    if (v.program != 0 && d->kind != RK_DATA) outline(C_VAL, iy, C_VAL_W, ih, entry ? C_ENTRY : sent ? C_SENT : C_DIM, entry ? 2 : 1);
  }
  g_sig[E_NOW0 + slot][0] = 1;                         // the NOW cell is redrawn on the cleared row
  if (!v.info && !gfx) {
    if (v.program == 0) tl(F_SMALL, C_NOW, iy, SW - 8 - C_NOW, ih, range, TFT_GREY, TFT_BLACK);   // P00: the description
    else tl(F_SMALL, C_RANGE, iy, C_RANGE_W, ih, range, v.program == 20 ? TFT_LIGHT_GREY : TFT_GREY, TFT_BLACK);
  }
  if (hl) outline(2, y, w - 4, ROW_H, TFT_WHITE);
}

// The NOW cell on its own, at most every NOW_REFRESH_MS, so live values do not redraw
// the whole row (and flicker it) on every frame
static const uint32_t NOW_REFRESH_MS = 250;
static char g_now[MAX_ROWS][24];
static uint32_t g_nowMs;

static void drawNow(const DskyView &v, uint8_t slot) {
  if (!v.program || v.info || rightTaken(v) || !dskyRow(v.program, (uint8_t)(v.top + slot))) return;
  const char *now = g_now[slot];
  if (!changed(E_NOW0 + slot, now)) return;
  int16_t y = ROW_Y0 + slot * ROW_H + 3, h = ROW_H - 6;
  box(C_NOW, y, C_NOW_W, h, TFT_BLACK);
  if (now[0]) tr(F_LAMP, C_NOW, y, C_NOW_W, h, now, !strcmp(now, "---") ? C_DIM : TFT_WHITE, TFT_BLACK);
}

/*-------------------------------------------------------------------------------------
  P01 CHECKLIST (checklist.h): the index, and a list with its own columns
-------------------------------------------------------------------------------------*/
static const int16_t K_LOC = 86, K_LOC_W = 140, K_CTL = 232, K_CTL_W = 210, K_WANT = 448, K_WANT_W = 236,
                     K_NOW = 690, K_NOW_W = 160, K_ST = 858, K_ST_W = SW - 8 - 858;
static const int16_t X_NAME = 86, X_NAME_W = 260, X_ST = 352, X_ST_W = 160, X_RANGE = 520;

// Text cut to a width, so a long manual position never runs into the next column
static void fit(const ILI9341_t3_font_t *f, const char *in, int16_t w, char *out, size_t n) {
  snprintf(out, n, "%s", in);
  size_t len = strlen(out);
  while (len > 1 && getFontStringWidth(f, out) > w - 2 * TEXT_BORDER) { out[--len] = 0; if (len > 1) out[len - 1] = '.'; }
}

static void drawClHeader(const DskyView &v) {
  int8_t l = clOpenList();
  char sig[16]; snprintf(sig, sizeof sig, "cl|%d|%d", l, v.info);
  if (!changed(E_COLHDR, sig)) return;
  box(0, BODY_Y, SW, ROW_Y0 - BODY_Y, TFT_BLACK);
  uint16_t c = TFT_GREY;
  tc(F_SMALL, C_N, BODY_Y, C_N_W, COLHDR_H, "ITEM", c, TFT_BLACK);
  if (l < 0) {
    tl(F_SMALL, X_NAME, BODY_Y, X_NAME_W, COLHDR_H, "LIST", c, TFT_BLACK);
    tl(F_SMALL, X_ST, BODY_Y, X_ST_W, COLHDR_H, "STATE", c, TFT_BLACK);
    if (!v.info) tl(F_SMALL, X_RANGE, BODY_Y, SW - 8 - X_RANGE, COLHDR_H, "MANUAL", c, TFT_BLACK);
    return;
  }
  tl(F_SMALL, K_LOC, BODY_Y, K_LOC_W, COLHDR_H, "LOC", c, TFT_BLACK);
  tl(F_SMALL, K_CTL, BODY_Y, K_CTL_W, COLHDR_H, "CONTROL", c, TFT_BLACK);
  tl(F_SMALL, K_WANT, BODY_Y, K_WANT_W, COLHDR_H, "WANTED", c, TFT_BLACK);
  if (!v.info) {
    tl(F_SMALL, K_NOW, BODY_Y, K_NOW_W, COLHDR_H, "NOW", c, TFT_BLACK);
    tl(F_SMALL, K_ST, BODY_Y, K_ST_W, COLHDR_H, "STATE", c, TFT_BLACK);
  }
}

static void clChip(ClState st, char *chip, size_t n, uint16_t &fg, uint16_t &bg, uint16_t &line) {
  static const char *const T[] = { "DONE", "OPEN", "AS REQ", "CHECK", "TICKED", "N/A", "" };
  snprintf(chip, n, "%s", T[st]);
  fg = TFT_GREY; bg = TFT_BLACK; line = C_DIM;
  switch (st) {
    case CS_DONE:   fg = TFT_BLACK; bg = TFT_DARK_GREEN; line = TFT_DARK_GREEN; break;
    case CS_OPEN:   fg = TFT_WHITE; line = TFT_WHITE; break;
    case CS_CHECK:  fg = TFT_ORANGE; line = TFT_ORANGE; break;
    case CS_TICKED: fg = TFT_GREEN; line = TFT_GREEN; break;
    default: break;
  }
}

static void drawClRow(const DskyView &v, uint8_t slot) {
  const uint8_t r = (uint8_t)(v.top + slot);
  int16_t y = ROW_Y0 + slot * ROW_H, ih = ROW_H - 4, iy = y + 2;
  int16_t w = v.info ? INFO_X : SW;
  g_sig[E_NOW0 + slot][0] = 1;                         // the NOW cell belongs to the autopilot pages
  if (r >= clRows()) { if (changed(E_ROW0 + slot, v.info ? "cl-i" : "cl-")) box(0, y, w, ROW_H, TFT_BLACK); return; }
  bool hl = r == v.highlight;
  int8_t l = clOpenList();
  char sig[128], n[8];
  snprintf(n, sizeof n, "%u", (unsigned)(r + 1));
  if (l < 0) {                                          // the index
    const ClList *c = clList(r);
    uint8_t done, cnt; clCounts(r, done, cnt);
    char st[16]; bool all = done == cnt;
    if (all) snprintf(st, sizeof st, "DONE"); else snprintf(st, sizeof st, "%u OPEN", cnt - done);
    char rng[48]; snprintf(rng, sizeof rng, "%s  %s%s", c->section, c->follows[0] ? "after " : "", c->follows);
    snprintf(sig, sizeof sig, "cli|%u|%d|%s|%s|%d", r, hl, st, rng, v.info);
    if (!changed(E_ROW0 + slot, sig)) return;
    box(0, y, w, ROW_H, TFT_BLACK);
    if (hl) { box(C_N, iy, C_N_W, ih, TFT_WHITE); tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_BLACK, TFT_WHITE); }
    else tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_GREY, TFT_BLACK);
    tl(F_ROW, X_NAME, iy, X_NAME_W, ih, c->name, hl ? TFT_WHITE : TFT_LIGHT_GREY, TFT_BLACK);
    uint16_t bg = all ? TFT_DARK_GREEN : TFT_BLACK;
    if (all) box(X_ST, iy, X_ST_W, ih, bg);
    tc(F_ROW, X_ST, iy, X_ST_W, ih, st, all ? TFT_BLACK : TFT_WHITE, bg);
    outline(X_ST, iy, X_ST_W, ih, all ? TFT_DARK_GREEN : TFT_GREY);
    if (!v.info) tl(F_SMALL, X_RANGE, iy, SW - 8 - X_RANGE, ih, rng, TFT_GREY, TFT_BLACK);
    if (hl) outline(2, y, w - 4, ROW_H, TFT_WHITE);
    return;
  }
  const ClList *c = clList((uint8_t)l);
  if (r == c->count) {                                  // RESET LIST
    snprintf(sig, sizeof sig, "clr|%u|%d|%d", r, hl, v.info);
    if (!changed(E_ROW0 + slot, sig)) return;
    box(0, y, w, ROW_H, TFT_BLACK);
    if (hl) { box(C_N, iy, C_N_W, ih, TFT_WHITE); tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_BLACK, TFT_WHITE); }
    else tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_GREY, TFT_BLACK);
    tl(F_ROW, K_CTL, iy, K_CTL_W + K_WANT_W, ih, "RESET LIST", hl ? TFT_WHITE : TFT_LIGHT_GREY, TFT_BLACK);
    tl(F_SMALL, K_WANT + 40, iy, K_WANT_W + K_NOW_W, ih, "Clears this list's ticks and N/A", TFT_GREY, TFT_BLACK);
    if (hl) outline(2, y, w - 4, ROW_H, TFT_WHITE);
    return;
  }
  const ClItem &it = c->items[r];
  char now[24]; ClState st = clItemState((uint8_t)l, r, now, sizeof now);
  char chip[12]; uint16_t fg, bg, line; clChip(st, chip, sizeof chip, fg, bg, line);
  bool prev = it.flags & CLF_PREV;
  snprintf(sig, sizeof sig, "clx|%d|%u|%d|%u|%s|%d", l, r, hl, st, now, v.info);
  if (!changed(E_ROW0 + slot, sig)) return;
  box(0, y, w, ROW_H, TFT_BLACK);
  if (hl) { box(C_N, iy, C_N_W, ih, TFT_WHITE); tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_BLACK, TFT_WHITE); }
  else tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_GREY, TFT_BLACK);
  bool grey = st == CS_NA || st == CS_NOTCHECKED;
  tl(F_LAMP, K_LOC, iy, 96, ih, it.loc, TFT_GREY, TFT_BLACK);
  if (prev) tl(F_SMALL, K_LOC + 92, iy, K_LOC_W - 92, ih, "PREV", C_DIM, TFT_BLACK);
  char t[48];
  fit(F_LAMP, it.control, K_CTL_W, t, sizeof t);
  tl(F_LAMP, K_CTL, iy, K_CTL_W, ih, t, grey ? C_DIM : hl ? TFT_WHITE : TFT_LIGHT_GREY, TFT_BLACK);
  fit(F_LAMP, it.wantShort, K_WANT_W, t, sizeof t);
  tl(F_LAMP, K_WANT, iy, K_WANT_W, ih, t, grey ? C_DIM : TFT_WHITE, TFT_BLACK);
  if (!v.info) {
    fit(F_LAMP, now, K_NOW_W, t, sizeof t);
    uint16_t nc = !strcmp(now, "---") ? C_DIM : st == CS_DONE ? TFT_GREEN : st == CS_OPEN ? TFT_ORANGE : TFT_LIGHT_GREY;
    tl(F_LAMP, K_NOW, iy, K_NOW_W, ih, t, nc, TFT_BLACK);
    if (chip[0]) {
      if (bg != TFT_BLACK) box(K_ST, iy, K_ST_W, ih, bg);
      tc(F_LAMP, K_ST, iy, K_ST_W, ih, chip, fg, bg);
      outline(K_ST, iy, K_ST_W, ih, line);
    }
  }
  if (hl) outline(2, y, w - 4, ROW_H, TFT_WHITE);
}

/*-------------------------------------------------------------------------------------
  P02 RECORDER (recorder.h): SUMMARY and EVENTS as rows; GRAPHS and PROFILES drawn
  across the body, redrawn at most once a second while a flight records
-------------------------------------------------------------------------------------*/
static bool recPlotView(const DskyView &v) { return v.program == 2 && recView() >= RV_GRAPHS; }

// Axis numbers: thousands as k, millions as M, with as many decimals as the step needs
static void axisText(float v, float step, float big, char *b, size_t n) {
  float div = 1; const char *suf = "";
  if (big >= 1e6f) { div = 1e6f; suf = "M"; } else if (big >= 1e4f) { div = 1e3f; suf = "k"; }
  float s = step / div;
  int dec = s >= 1 ? 0 : s >= 0.1f ? 1 : 2;
  if (fabsf(v) < step * 1e-3f) { snprintf(b, n, "0"); return; }
  snprintf(b, n, "%.*f%s", dec, (double)(v / div), suf);
}
static float niceStep(float span) {
  if (!(span > 0)) return 1;
  float e = powf(10, floorf(log10f(span))), f = span / e;
  return (f <= 1 ? 1 : f <= 2 ? 2 : f <= 5 ? 5 : 10) * e;
}
struct Axis { float lo, hi, step; };
static Axis niceAxis(float lo, float hi, int ticks = 4) {
  if (!(hi > lo)) { float c = isnan(lo) ? 0 : lo; float d = fabsf(c) * 0.1f + 1; lo = c - d; hi = c + d; }
  float st = niceStep((hi - lo) / ticks);
  return { floorf(lo / st) * st, ceilf(hi / st) * st, st };
}

static const int16_t PL_X0 = 100, PL_Y0 = ROW_Y0 + 8, PL_Y1 = 508;
static int16_t plotX1(const DskyView &v) { return v.info ? INFO_X - 70 : SW - 70; }

// The frame: grid, the left axis's numbers, and an optional right axis
static void plotFrame(int16_t x0, int16_t y0, int16_t x1, int16_t y1, const Axis &ay, const Axis *ay2) {
  outline(x0, y0, x1 - x0 + 1, y1 - y0 + 1, TFT_GREY);
  float big = fmaxf(fabsf(ay.lo), fabsf(ay.hi));
  for (float t = ay.lo; t <= ay.hi + ay.step * 0.01f; t += ay.step) {
    int16_t y = (int16_t)(y1 - (t - ay.lo) / (ay.hi - ay.lo) * (y1 - y0));
    if (y > y0 && y < y1) tft.drawFastHLine(x0 + 1, y, x1 - x0 - 1, TFT_OFF_BLACK + 0x0841);
    char b[16]; axisText(t, ay.step, big, b, sizeof b);
    tr(F_SMALL, 4, y - 10, x0 - 10, 20, b, TFT_LIGHT_GREY, TFT_BLACK);
  }
  if (ay2) {
    float big2 = fmaxf(fabsf(ay2->lo), fabsf(ay2->hi));
    for (float t = ay2->lo; t <= ay2->hi + ay2->step * 0.01f; t += ay2->step) {
      int16_t y = (int16_t)(y1 - (t - ay2->lo) / (ay2->hi - ay2->lo) * (y1 - y0));
      char b[16]; axisText(t, ay2->step, big2, b, sizeof b);
      tl(F_SMALL, x1 + 8, y - 10, 60, 20, b, TFT_YELLOW, TFT_BLACK);
    }
  }
}
static int16_t mapY(float v, const Axis &a, int16_t y0, int16_t y1) {
  float f = (v - a.lo) / (a.hi - a.lo);
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  return (int16_t)(y1 - f * (y1 - y0));
}
static int16_t mapX(float v, float lo, float hi, int16_t x0, int16_t x1) {
  float f = hi > lo ? (v - lo) / (hi - lo) : 0;
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  return (int16_t)(x0 + f * (x1 - x0));
}
static void legend(int16_t x, const char *const *names, const uint16_t *cols, uint8_t n) {
  for (uint8_t i = 0; i < n; i++) {
    if (!names[i]) continue;
    box(x, BODY_Y + 7, 14, 8, cols[i]);
    x += 18;
    int16_t w = getFontStringWidth(F_SMALL, names[i]);
    tl(F_SMALL, x, BODY_Y, w + 8, COLHDR_H, names[i], TFT_LIGHT_GREY, TFT_BLACK);
    x += w + 16;
  }
}

struct GLine { uint8_t line; uint16_t col; const char *name; bool dashed; };
struct GDef { const char *name, *units; uint8_t n; GLine l[5]; };
static const GDef GRAPHS[RG_COUNT] = {
  { "ALTITUDE", "m", 2, { { L_ALT, TFT_WHITE, "ALT", false }, { L_RADAR, TFT_ORANGE, "RADAR < 5 km", true } } },
  { "SPEED", "m/s", 2, { { L_VSRF, TFT_WHITE, "SURFACE", false }, { L_VORB, TFT_CYAN, "ORBITAL", false } } },
  { "VERT SPEED", "m/s", 1, { { L_VVERT, TFT_WHITE, "V/S", false } } },
  { "Ap / Pe", "m", 2, { { L_AP, TFT_GREEN, "Ap", false }, { L_PE, TFT_ORANGE, "Pe", false } } },
  { "MACH", "", 1, { { L_MACH, TFT_WHITE, "MACH", false } } },
  { "PITCH", "deg", 2, { { L_PITCH, TFT_WHITE, "PITCH", false }, { L_CMDPITCH, TFT_CYAN, "ASCENT A/P", false } } },
  { "g", "g", 1, { { L_G, TFT_WHITE, "g", false } } },
  { "Q", "kPa", 1, { { L_Q, TFT_WHITE, "Q", false } } },
  { "HEAT", "%", 1, { { L_HEAT, TFT_ORANGE, "HOTTEST PART", false } } },
  { "FUEL", "%", 5, { { L_LF, TFT_ORANGE, "LF", false }, { L_OX, TFT_SKY, "OX", false }, { L_SF, TFT_YELLOW, "SF", false },
                      { L_MONO, TFT_MAGENTA, "MONO", false }, { L_EC, TFT_GREEN, "EC", false } } },
  { "dV", "m/s", 2, { { L_DVSTG, TFT_CYAN, "STAGE", false }, { L_DVTOT, TFT_WHITE, "TOTAL", false } } },
};
static const char *const PROFILE_NAME[RP_COUNT] = { "ASCENT", "ALT / SPEED", "LANDING", "RE-ENTRY", "TOUCHDOWN" };

static void plotHeader(const char *title, const char *sub) {
  box(0, BODY_Y, SW, COLHDR_H, TFT_BLACK);
  tl(F_SMALL, C_N, BODY_Y, 360, COLHDR_H, title, TFT_WHITE, TFT_BLACK);
  tl(F_SMALL, 300, BODY_Y, 200, COLHDR_H, sub, TFT_GREY, TFT_BLACK);
}

static void drawGraph(const DskyView &v, uint8_t gi) {
  const GDef &d = GRAPHS[gi];
  const bool recent = recRecent();
  const int16_t x0 = PL_X0, x1 = plotX1(v), y0 = PL_Y0, y1 = PL_Y1;
  char t[48]; snprintf(t, sizeof t, "%u  %s%s%s%s", gi + 1, d.name, d.units[0] ? "  (" : "", d.units[0] ? (strcmp(d.units, "deg") ? d.units : "\xB0") : "", d.units[0] ? ")" : "");
  plotHeader(t, recent ? "LAST 10 MINUTES" : "WHOLE FLIGHT");
  const char *names[5]; uint16_t cols[5];
  for (uint8_t i = 0; i < d.n; i++) { names[i] = d.l[i].name; cols[i] = d.l[i].col; }
  if (!v.info) legend(520, names, cols, d.n);
  uint16_t n = recPairs(recent);
  float lo = NAN, hi = NAN;
  for (uint16_t i = 0; i < n; i++) for (uint8_t k = 0; k < d.n; k++) {
    float mn, mx;
    if (!recPair(recent, d.l[k].line, i, mn, mx)) continue;
    if (isnan(lo) || mn < lo) lo = mn;
    if (isnan(hi) || mx > hi) hi = mx;
  }
  float ref = NAN; uint16_t refCol = TFT_GREY;
  if (gi == RG_VS) ref = 0;
  else if (gi == RG_MACH) ref = 1;
  else if (gi == RG_HEAT) ref = 100;
  else if (gi == RG_APPE && recAtmoTop() > 0) { ref = recAtmoTop(); refCol = TFT_SKY; }
  if (isnan(lo)) {
    plotFrame(x0, y0, x1, y1, niceAxis(0, 1), nullptr);
    tc(F_ROW, x0, y0, x1 - x0, y1 - y0, recHasFlight() ? "NO DATA" : "NO FLIGHT", C_DIM, TFT_BLACK);
    return;
  }
  if (gi == RG_FUEL) { lo = 0; hi = 100; }
  if (!isnan(ref) && gi != RG_APPE) { lo = fminf(lo, ref); hi = fmaxf(hi, ref); }
  if (gi == RG_HEAT) lo = 0;
  Axis ay = niceAxis(lo, hi);
  plotFrame(x0, y0, x1, y1, ay, nullptr);
  float t0 = recPairT(recent, 0), t1 = recPairT(recent, (uint16_t)(n - 1));
  if (!(t1 > t0)) t1 = t0 + 1;
  if (!isnan(ref) && ref >= ay.lo && ref <= ay.hi) {
    int16_t y = mapY(ref, ay, y0, y1);
    for (int16_t x = x0 + 1; x < x1; x += 8) tft.drawFastHLine(x, y, 4, refCol);
  }
  // events as ticks along the time axis
  for (uint16_t e = 0; e < recEventCount(); e++) {
    float et = recEvent(e).t;
    if (et < t0 || et > t1) continue;
    tft.drawFastVLine(mapX(et, t0, t1, x0, x1), y1 + 1, 6, TFT_LIGHT_GREY);
  }
  for (uint8_t k = 0; k < d.n; k++) {
    int16_t px = -1, py = 0;
    for (uint16_t i = 0; i < n; i++) {
      float mn, mx;
      if (!recPair(recent, d.l[k].line, i, mn, mx)) { px = -1; continue; }
      int16_t x = mapX(recPairT(recent, i), t0, t1, x0 + 1, x1 - 1);
      int16_t ya = mapY(mx, ay, y0 + 1, y1 - 1), yb = mapY(mn, ay, y0 + 1, y1 - 1), ym = (int16_t)((ya + yb) / 2);
      bool ink = !d.l[k].dashed || (i / 4) % 2 == 0;
      if (ink) {
        if (yb > ya) tft.drawFastVLine(x, ya, yb - ya + 1, d.l[k].col);
        if (px >= 0) tft.drawLine(px, py, x, ym, d.l[k].col);
      }
      px = x; py = ym;
    }
  }
  // the time axis
  for (uint8_t i = 0; i <= 4; i++) {
    float tt = t0 + (t1 - t0) * i / 4;
    char b[20]; recTimeText(tt, b, sizeof b);
    int16_t x = mapX(tt, t0, t1, x0, x1);
    tc(F_SMALL, x - 60, y1 + 8, 120, 20, b, TFT_LIGHT_GREY, TFT_BLACK);
  }
}

// One profile: points against two axes, with its own colours and marks
static void drawProfile(const DskyView &v, uint8_t p) {
  const int16_t x0 = PL_X0, x1 = plotX1(v), y0 = PL_Y0, y1 = PL_Y1;
  uint16_t n; const RecPoint *pt = recProfile(p, n);
  char t[48]; snprintf(t, sizeof t, "%u  %s", p + 1, PROFILE_NAME[p]);
  plotHeader(t, recProfileLive(p) ? "RECORDING" : n ? "THE LAST ONE" : "");
  static const char *const LG[RP_COUNT][3] = { { "ALTITUDE vs DOWNRANGE", nullptr, nullptr }, { "CLIMBING", "DESCENDING", nullptr },
                                               { "V/S vs RADAR ALT", "1 g STOP", nullptr }, { "HEAT %", "g (right)", nullptr },
                                               { "V/S", "HORIZONTAL", "g (right)" } };
  static const uint16_t LC[RP_COUNT][3] = { { TFT_WHITE, 0, 0 }, { TFT_WHITE, TFT_ORANGE, 0 }, { TFT_WHITE, TFT_GREY, 0 },
                                            { TFT_ORANGE, TFT_YELLOW, 0 }, { TFT_WHITE, TFT_SKY, TFT_YELLOW } };
  if (!v.info) legend(520, LG[p], LC[p], 3);
  if (!n) {
    plotFrame(x0, y0, x1, y1, niceAxis(0, 1), nullptr);
    tc(F_ROW, x0, y0, x1 - x0, y1 - y0, "NOT FLOWN", C_DIM, TFT_BLACK);
    return;
  }
  float xl = pt[0].x, xh = pt[0].x, yl = pt[0].y, yh = pt[0].y, y2h = 0;
  for (uint16_t i = 0; i < n; i++) {
    xl = fminf(xl, pt[i].x); xh = fmaxf(xh, pt[i].x);
    float a = pt[i].y, b = p == RP_TOUCHDOWN ? pt[i].y2 : a;
    yl = fminf(yl, fminf(a, b)); yh = fmaxf(yh, fmaxf(a, b));
    float g2 = p == RP_TOUCHDOWN ? pt[i].y3 : pt[i].y2;
    y2h = fmaxf(y2h, g2);
  }
  const char *xu = "";
  bool rev = false;
  switch (p) {
    case RP_ASCENT: xl = 0; yl = 0; xu = "DOWNRANGE (m)"; break;
    case RP_ALTSPD: xl = 0; yl = 0; xu = "SURFACE SPEED (m/s)"; break;
    case RP_LANDING: xl = 0; yh = fmaxf(yh, 0); xu = "RADAR ALTITUDE (m)"; break;
    case RP_REENTRY: xl = 0; xh = fmaxf(xh, recProfileRef(p)); rev = true; yl = 0; yh = fmaxf(yh, 100); xu = "ALTITUDE (m), the atmosphere's top on the left"; break;
    case RP_TOUCHDOWN: xu = "SECONDS FROM TOUCHDOWN"; yh = fmaxf(yh, 0); break;
  }
  Axis ay = niceAxis(yl, yh), ax = niceAxis(xl, xh, 5), ay2 = niceAxis(0, fmaxf(y2h, 1));
  bool two = p == RP_REENTRY || p == RP_TOUCHDOWN;
  plotFrame(x0, y0, x1, y1, ay, two ? &ay2 : nullptr);
  auto X = [&](float x) { return rev ? mapX(ax.hi - (x - ax.lo), ax.lo, ax.hi, x0 + 1, x1 - 1) : mapX(x, ax.lo, ax.hi, x0 + 1, x1 - 1); };
  // the x axis's numbers
  float bigx = fmaxf(fabsf(ax.lo), fabsf(ax.hi));
  for (float xv = ax.lo; xv <= ax.hi + ax.step * 0.01f; xv += ax.step) {
    char b[16]; axisText(xv, ax.step, bigx, b, sizeof b);
    tc(F_SMALL, X(xv) - 40, y1 + 6, 80, 18, b, TFT_LIGHT_GREY, TFT_BLACK);
  }
  tc(F_SMALL, x0, y1 + 22, x1 - x0, 18, xu, TFT_GREY, TFT_BLACK);
  if (p == RP_LANDING && recProfileRef(p) > 0) {          // v² = 2 g h: a stop at 1 g just reaching the ground
    float gs = recProfileRef(p); int16_t px = -1, py = 0;
    for (int16_t x = x0 + 1; x < x1; x += 3) {
      float h = ax.lo + (float)(x - x0) / (x1 - x0) * (ax.hi - ax.lo);
      float vv = -sqrtf(2 * gs * fmaxf(h, 0));
      if (vv < ay.lo) { px = -1; continue; }           // off the scale: not drawn along its edge
      int16_t y = mapY(vv, ay, y0 + 1, y1 - 1);
      if (px >= 0 && ((x - x0) / 12) % 2 == 0) tft.drawLine(px, py, x, y, TFT_GREY);
      px = x; py = y;
    }
  }
  if (p == RP_TOUCHDOWN) { int16_t zx = X(0); for (int16_t y = y0 + 1; y < y1; y += 8) tft.drawFastVLine(zx, y, 4, TFT_GREY); }
  if (p == RP_LANDING || p == RP_TOUCHDOWN) { int16_t zy = mapY(0, ay, y0 + 1, y1 - 1); tft.drawFastHLine(x0 + 1, zy, x1 - x0 - 1, TFT_DARK_GREY); }
  // the lines
  for (uint8_t series = 0; series < (p == RP_TOUCHDOWN ? 3 : two ? 2 : 1); series++) {
    int16_t px = -1, py = 0;
    for (uint16_t i = 0; i < n; i++) {
      float yv = series == 0 ? pt[i].y : series == 1 ? (p == RP_TOUCHDOWN ? pt[i].y2 : pt[i].y2) : pt[i].y3;
      bool right = (p == RP_REENTRY && series == 1) || (p == RP_TOUCHDOWN && series == 2);
      int16_t x = X(pt[i].x), y = mapY(yv, right ? ay2 : ay, y0 + 1, y1 - 1);
      uint16_t c = LC[p][series];
      if (p == RP_ALTSPD) c = (pt[i].flags & RPF_DESC) ? TFT_ORANGE : TFT_WHITE;
      if (px >= 0) tft.drawLine(px, py, x, y, c);
      else tft.drawPixel(x, y, c);
      px = x; py = y;
    }
  }
  // events on the curve: S a staging, Q max Q, A the atmosphere's top, T touchdown
  for (uint16_t i = 0; i < n; i++) {
    uint8_t f = pt[i].flags & 0xF0;
    if (!f) continue;
    int16_t x = X(pt[i].x), y = mapY(pt[i].y, ay, y0 + 1, y1 - 1);
    char m[8] = ""; uint16_t c = TFT_CYAN;
    if (f & RPF_EV_STAGE) strcat(m, "S");
    if (f & RPF_EV_MAXQ) { strcat(m, "Q"); c = TFT_ORANGE; }
    if (f & RPF_EV_ATMO) { strcat(m, "A"); c = TFT_SKY; }
    if (f & RPF_EV_TOUCH) { strcat(m, "T"); c = TFT_GREEN; }
    box(x - 3 < x0 ? x0 : x - 3, y - 3 < y0 ? y0 : y - 3, 7, 7, c);
    int16_t lx = x + 6, ly = y - 22;
    if (lx > x1 - 30) lx = x - 36;
    if (ly < y0 + 2) ly = y + 6;
    tl(F_SMALL, lx, ly, 30, 18, m, c, TFT_BLACK);
  }
}

static uint32_t g_plotVer, g_plotStamp, g_plotMs;
static void drawRecPlot(const DskyView &v) {
  uint32_t ms = millis();
  if (recStamp() != g_plotStamp && ms - g_plotMs >= 1000) { g_plotStamp = recStamp(); g_plotMs = ms; g_plotVer++; }
  char sig[64]; snprintf(sig, sizeof sig, "plot|%u|%u|%d|%d|%lu", recView(), v.highlight, recRecent(), v.info, (unsigned long)g_plotVer);
  if (!changed(E_ROW0, sig)) return;
  box(0, BODY_Y, v.info ? INFO_X : SW, BAN_Y - 4 - BODY_Y, TFT_BLACK);
  if (recView() == RV_GRAPHS) drawGraph(v, v.highlight < RG_COUNT ? v.highlight : 0);
  else drawProfile(v, v.highlight < RP_COUNT ? v.highlight : 0);
}

static void drawRecHeader(const DskyView &v) {
  char sig[16]; snprintf(sig, sizeof sig, "rh|%u|%d", recView(), v.info);
  if (!changed(E_COLHDR, sig)) return;
  box(0, BODY_Y, SW, ROW_Y0 - BODY_Y, TFT_BLACK);
  uint16_t c = TFT_GREY;
  tc(F_SMALL, C_N, BODY_Y, C_N_W, COLHDR_H, "ITEM", c, TFT_BLACK);
  bool ev = recView() == RV_EVENTS;
  tl(F_SMALL, C_NAME, BODY_Y, C_NAME_W, COLHDR_H, ev ? "TIME" : "SUMMARY", c, TFT_BLACK);
  tl(F_SMALL, C_STATE, BODY_Y, 300, COLHDR_H, ev ? "EVENT" : "", c, TFT_BLACK);
}

static void drawRecRow(const DskyView &v, uint8_t slot) {
  const uint8_t r = (uint8_t)(v.top + slot);
  int16_t y = ROW_Y0 + slot * ROW_H, ih = ROW_H - 4, iy = y + 2, w = v.info ? INFO_X : SW;
  g_sig[E_NOW0 + slot][0] = 1;
  char name[24] = "", val[96] = "";
  bool ev = recView() == RV_EVENTS;
  bool any = r < v.rowCount;
  if (ev) {
    if (r < recEventCount()) { recTimeText(recEvent(r).t, name, sizeof name); snprintf(val, sizeof val, "%s", recEvent(r).text); }
    else if (r == 0) snprintf(val, sizeof val, recHasFlight() ? "NO EVENTS" : "NO FLIGHT YET");
    else any = false;
  } else if (any) recSummaryRow(r, name, sizeof name, val, sizeof val);
  bool hl = any && r == v.highlight;
  char sig[160]; snprintf(sig, sizeof sig, "rr|%d|%u|%d|%s|%s|%d", ev, r, hl, name, val, v.info);
  if (!changed(E_ROW0 + slot, sig)) return;
  box(0, y, w, ROW_H, TFT_BLACK);
  if (!any) return;
  char n[8]; snprintf(n, sizeof n, "%u", (unsigned)(r + 1));
  if (hl) { box(C_N, iy, C_N_W, ih, TFT_WHITE); tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_BLACK, TFT_WHITE); }
  else tc(F_ROW, C_N, iy, C_N_W, ih, n, TFT_GREY, TFT_BLACK);
  tl(ev ? F_LAMP : F_LAMP, C_NAME, iy, C_NAME_W, ih, name, ev ? TFT_LIGHT_GREY : (hl ? TFT_WHITE : TFT_LIGHT_GREY), TFT_BLACK);
  char t[96]; fit(F_LAMP, val, w - 8 - C_STATE, t, sizeof t);
  uint16_t vc = !strcmp(val, "---") || !strncmp(val, "NO ", 3) ? C_DIM : TFT_WHITE;
  if (ev && (strstr(val, "OFF") || !strncmp(val, "END", 3))) vc = TFT_ORANGE;
  tl(F_LAMP, C_STATE, iy, w - 8 - C_STATE, ih, t, vc, TFT_BLACK);
  if (hl) outline(2, y, w - 4, ROW_H, TFT_WHITE);
}

static bool g_panelClear;
static uint8_t g_bodyMode = 0xFF;                      // 0 rows, 1 a P02 plot, 2 rows and a panel: a change clears the body
static void bodyMode(const DskyView &v) {
  uint8_t m = (uint8_t)(recPlotView(v) ? 1 : panelShown(v) ? 2 : 0);
  if (m == g_bodyMode) return;
  g_bodyMode = m;
  box(0, BODY_Y, SW, BAN_Y - 4 - BODY_Y, TFT_BLACK);
  g_sig[E_COLHDR][0] = 1; g_sig[E_INFO][0] = 1; g_sig[E_REGS][0] = 1; g_panelClear = true;
  for (uint8_t i = 0; i < MAX_ROWS; i++) { g_sig[E_ROW0 + i][0] = 1; g_sig[E_NOW0 + i][0] = 1; }
}

static void drawBody(const DskyView &v) {
  bodyMode(v);
  if (v.program == 2) {
    if (recPlotView(v)) { drawRecPlot(v); return; }
    drawRecHeader(v);
    for (uint8_t r = 0; r < MAX_ROWS; r++) drawRecRow(v, r);
    return;
  }
  if (v.program == 1) {
    drawClHeader(v);
    for (uint8_t r = 0; r < MAX_ROWS; r++) drawClRow(v, r);
    return;
  }
  drawColHeader(v);
  uint32_t ms = millis();
  static uint8_t prog = 0xFF;
  static uint8_t top = 0xFF;
  if (g_full || ms - g_nowMs >= NOW_REFRESH_MS || v.program != prog || v.top != top) {
    g_nowMs = ms; prog = v.program; top = v.top;
    for (uint8_t i = 0; i < MAX_ROWS; i++) {
      const uint8_t r = (uint8_t)(v.top + i);
      if (v.program == 20) progMarkText(r, g_now[i], sizeof g_now[i]);   // P20: the MARK column
      else if (progIs(v.program) || spIsPage(v.program) || v.program == 3) g_now[i][0] = 0;
      else if (settings().showNow) nowText(v.program, r, g_now[i], sizeof g_now[i]);
      else g_now[i][0] = 0;
    }
  }
  for (uint8_t r = 0; r < MAX_ROWS; r++) { drawRow(v, r); drawNow(v, r); }
  panelClipTop(0);
  panelDraw(v, g_full || g_panelClear);
  g_panelClear = false;
}

/*-------------------------------------------------------------------------------------
  INFO (§7.6.3): the highlighted row's range, step, units, command, and the last
  refusal or disconnect in full. Over the RANGE column.
-------------------------------------------------------------------------------------*/
static void drawInfo(const DskyView &v) {
  const RowDef *d = dskyRow(v.program, v.highlight);
  char sig[96];
  snprintf(sig, sizeof sig, "%d|%u|%u|%u|%d|%d|%u", v.info, v.program, v.highlight, spFaultCount() ? (unsigned)spFaultAt(0).reason + spFaultCount() * 256u : 0u, v.refused,
           clOpenList(), v.program == 1 && clOpenList() >= 0 ? (unsigned)clItemState((uint8_t)clOpenList(), v.highlight)
                         : v.program == 2 ? (unsigned)(recStamp() / 25) : 0u);
  if (!changed(E_INFO, sig) || !v.info) return;
  const int16_t x = INFO_X, y = BODY_Y, w = SW - 4 - x, h = ROW_Y0 + MAX_ROWS * ROW_H - BODY_Y;
  box(x, y, w, h, TFT_OFF_BLACK);
  outline(x, y, w, h, TFT_GREY);
  int16_t ly = y + 8;
  auto line = [&](const char *t, uint16_t c, const ILI9341_t3_font_t *f) { tl(f, x + 4, ly, w - 8, 28, t, c, TFT_OFF_BLACK); ly += 30; };
  char b[64];
  line("INFO", TFT_WHITE, F_ROW);
  if (v.program == 2) {
    static const char *const CARD[] = { "OK", "NO CARD", "FULL", "FAILED" };
    if (recHasFlight()) { snprintf(b, sizeof b, "FLIGHT %04lu", (unsigned long)recNumber()); line(b, TFT_WHITE, F_LAMP); line(recVessel(), TFT_LIGHT_GREY, F_SMALL); }
    else line("No flight yet", TFT_LIGHT_GREY, F_SMALL);
    snprintf(b, sizeof b, "Card: %s", CARD[recCard() < 4 ? recCard() : 0]); line(b, TFT_LIGHT_GREY, F_SMALL);
    snprintf(b, sizeof b, "Events: %u   Rows lost: %lu", recEventCount(), (unsigned long)recDropped()); line(b, TFT_LIGHT_GREY, F_SMALL);
    char t[20]; recTimeText(recMissionTime(), t, sizeof t);
    unsigned long rs = (unsigned long)recRealTime();
    snprintf(b, sizeof b, "Mission %s, real %lu:%02lu", t, rs / 60, rs % 60); line(b, TFT_LIGHT_GREY, F_SMALL);
    line("Mission time is estimated", TFT_GREY, F_SMALL);
    line("under warp (design 4)", TFT_GREY, F_SMALL);
    line("Console: flights, flight N", TFT_GREY, F_SMALL);
  } else if (v.program == 1) {
    int8_t l = clOpenList();
    if (l < 0 && v.highlight < clListCount()) {
      const ClList *c = clList(v.highlight);
      snprintf(b, sizeof b, "%s %s", c->section, c->title); line(b, TFT_WHITE, F_LAMP);
      snprintf(b, sizeof b, "%s", c->follows[0] ? "Follows:" : "Starts from the manual's"); line(b, TFT_LIGHT_GREY, F_SMALL);
      snprintf(b, sizeof b, "  %s", c->follows[0] ? c->follows : "baseline, or stands alone"); line(b, TFT_LIGHT_GREY, F_SMALL);
      snprintf(b, sizeof b, "%u items", c->count); line(b, TFT_LIGHT_GREY, F_SMALL);
    } else if (l >= 0 && v.highlight < clList((uint8_t)l)->count) {
      const ClItem &it = clList((uint8_t)l)->items[v.highlight];
      char now[24]; ClState st = clItemState((uint8_t)l, v.highlight, now, sizeof now);
      snprintf(b, sizeof b, "%s  %s", it.loc, it.control); line(b, TFT_WHITE, F_LAMP);
      char t[64]; fit(F_SMALL, it.want, SW - 4 - INFO_X - 8, t, sizeof t);
      line(t, TFT_WHITE, F_SMALL);
      line(clSourceText(it), TFT_LIGHT_GREY, F_SMALL);
      if (now[0]) { snprintf(b, sizeof b, "Now: %s", now); line(b, TFT_LIGHT_GREY, F_SMALL); }
      static const char *const T[] = { "Done", "Open", "As required", "To check", "Ticked", "N/A", "Not checked" };
      snprintf(b, sizeof b, "State: %s%s", T[st], (it.flags & CLF_PREV) ? ", from before" : ""); line(b, TFT_LIGHT_GREY, F_SMALL);
    }
  } else if (d) {
    snprintf(b, sizeof b, "ITEM %u %s", v.highlight + 1, d->name); line(b, TFT_WHITE, F_LAMP);
    static const char *const kinds[] = { "Mode", "Mode (arm)", "Setting", "Toggle", "Action", "Program", "Computed" };
    snprintf(b, sizeof b, "Kind: %s", d->kind < 7 ? kinds[d->kind] : "?"); line(b, TFT_LIGHT_GREY, F_SMALL);
    if (d->setOp) {
      char r[64]; rangeText(d, r, sizeof r); snprintf(b, sizeof b, "Range: %s", r); line(b, TFT_LIGHT_GREY, F_SMALL);
      snprintf(b, sizeof b, "Decimals: %u%s", d->dec, d->sign ? ", signed" : ""); line(b, TFT_LIGHT_GREY, F_SMALL);
    }
    if (spIsPage(v.program) && d->kind == RK_ACTION) line("EXEC: here, through the master", TFT_LIGHT_GREY, F_SMALL);
    else if (d->proOp == OP_LOCAL) line("EXEC: kept here, not sent", TFT_LIGHT_GREY, F_SMALL);
    else if (d->proOp && d->proOp < 0xFE) { snprintf(b, sizeof b, "EXEC sends 0x%02X", d->proOp); line(b, TFT_LIGHT_GREY, F_SMALL); }
    if (d->setOp == OP_LOCAL) line("ITEM: kept here, not sent", TFT_LIGHT_GREY, F_SMALL);
    else if (d->setOp) { snprintf(b, sizeof b, "ITEM sends 0x%02X", d->setOp); line(b, TFT_LIGHT_GREY, F_SMALL); }
    if (v.program == 40) line("Coplanar, circular orbits", TFT_GREY, F_SMALL);
  }
  ly += 10;
  line("NEWEST MESSAGE", TFT_WHITE, F_LAMP);
  if (spFaultCount()) {
    const SpFault &f = spFaultAt(0);
    char src[16]; spFaultSource(f, src, sizeof src);
    snprintf(b, sizeof b, "%s  %s", src, f.text); line(b, TFT_ORANGE, F_SMALL);
    if (f.reason == HP_REASON_REFUSED) line("No echo from the master in 3 s", TFT_LIGHT_GREY, F_SMALL);
    line(f.ack ? "Acknowledged" : "ACK acknowledges", TFT_GREY, F_SMALL);
  } else line("None", TFT_GREY, F_SMALL);
}

/*-------------------------------------------------------------------------------------
  MENU (§8.3): the frame once, then each button, value and the status on their own
-------------------------------------------------------------------------------------*/
static void menuButton(uint8_t b, const char *big, const char *small, bool on, bool lit) {
  const MenuRect &r = menuRect(b);
  bool pressed = menuPressed() == (int8_t)b;
  char sig[64]; snprintf(sig, sizeof sig, "%s|%s|%d|%d|%d", big, small ? small : "", on, lit, pressed);
  if (!changed(E_MBTN0 + b, sig)) return;
  uint16_t bg = pressed ? TFT_WHITE : lit ? TFT_DARK_GREEN : TFT_OFF_BLACK;
  uint16_t fg = pressed ? TFT_BLACK : lit ? TFT_BLACK : on ? TFT_WHITE : TFT_LIGHT_GREY;
  box(r.x, r.y, r.w, r.h, bg);
  if (small) {
    tc(F_TITLE, r.x, r.y + 2, r.w, 46, big, fg, bg);
    tc(F_SMALL, r.x, r.y + r.h - 32, r.w, 26, small, pressed || lit ? TFT_BLACK : TFT_GREY, bg);
  } else tc(F_ROW, r.x, r.y, r.w, r.h, big, fg, bg);
  outline(r.x, r.y, r.w, r.h, pressed ? TFT_WHITE : lit ? TFT_DARK_GREEN : TFT_GREY, 2);
}

static void menuValue(uint8_t i, uint8_t pct) {
  char t[8]; snprintf(t, sizeof t, "%u %%", pct);
  if (!changed(E_MVAL0 + i, t)) return;
  const MenuRect &l = menuRect(i ? MB_PANEL_DN : MB_KEY_DN);
  box(l.x + l.w, l.y, 70, l.h, TFT_BLACK);
  tc(F_LAMP, l.x + l.w, l.y, 70, l.h, t, TFT_WHITE, TFT_BLACK);
}

static void drawMenu(const DskyView &v) {
  if (changed(E_MENU, "menu")) {
    box(0, BODY_Y, SW, BAN_Y - 4 - BODY_Y, TFT_BLACK);
    tl(F_SMALL, 8, BODY_Y + 2, 300, COLHDR_H, "PROGRAMS", TFT_GREY, TFT_BLACK);
    tl(F_SMALL, 346, BODY_Y + 2, 300, COLHDR_H, "SETTINGS", TFT_GREY, TFT_BLACK);
    tl(F_SMALL, 702, BODY_Y + 2, 300, COLHDR_H, "STATUS", TFT_GREY, TFT_BLACK);
    tft.drawFastVLine(338, BODY_Y + 4, BAN_Y - 16 - BODY_Y, TFT_DARK_GREY);
    tft.drawFastVLine(694, BODY_Y + 4, BAN_Y - 16 - BODY_Y, TFT_DARK_GREY);
    static const char *const lbl[] = { "KEY LIGHTS", "PANEL", "ENCODER", "RIGHT SIDE", "TAP ROWS", "AUTO PROG" };
    static const uint8_t at[] = { MB_KEY_DN, MB_PANEL_DN, MB_ENC, MB_NOW, MB_TAP, MB_AUTO };
    for (uint8_t i = 0; i < 6; i++) { const MenuRect &r = menuRect(at[i]); tl(F_LAMP, 346, r.y, 170, r.h, lbl[i], TFT_LIGHT_GREY, TFT_BLACK); }
  }
  static const uint8_t prog[] = { 0, 11, 30, 35, 63, 81, 91 };
  for (uint8_t b = MB_P00; b <= MB_P91; b++) {
    char big[8]; snprintf(big, sizeof big, "OPS %u", prog[b]);
    menuButton(b, big, prog[b] ? dskyPageName(prog[b]) : "INDEX", true, v.program == prog[b]);
  }
  const Settings &st = settings();
  menuButton(MB_KEY_DN, "-", nullptr, true, false);   menuButton(MB_KEY_UP, "+", nullptr, true, false);
  menuButton(MB_PANEL_DN, "-", nullptr, true, false); menuButton(MB_PANEL_UP, "+", nullptr, true, false);
  menuValue(0, st.keyPct); menuValue(1, st.panelPct);
  menuButton(MB_ENC, st.encReverse ? "REVERSED" : "NORMAL", nullptr, true, st.encReverse);
  menuButton(MB_NOW, st.instruments ? "INSTRUMENTS" : st.showNow ? "NOW COLUMN" : "RANGE ONLY", nullptr, true, st.instruments || st.showNow);
  menuButton(MB_TAP, st.tapRows ? "ON" : "OFF", nullptr, true, st.tapRows);
  menuButton(MB_AUTO, st.autoProg ? "ON" : "OFF", nullptr, true, st.autoProg);
  menuButton(MB_DEFAULTS, "DEFAULTS", nullptr, false, false);
  menuButton(MB_LAMP, menuLampTest() ? "LAMP TEST ON" : "LAMP TEST", nullptr, true, menuLampTest());
  menuButton(MB_CLOSE, "CLOSE", nullptr, true, false);

  // status: refreshed with the NOW cells' rate
  static uint32_t lastMs; static char cache[6][44];
  if (g_full || millis() - lastMs >= NOW_REFRESH_MS || !cache[0][0]) {
    lastMs = millis();
    const KspData &k = ksp();
    snprintf(cache[0], 44, "Firmware %s", KCM_EXP_VERSION);
    snprintf(cache[1], 44, "Master: %s", v.masterSilent ? "SILENT" : "talking");
    if (!k.connected) snprintf(cache[2], 44, "KSP: no link");
    else snprintf(cache[2], 44, "KSP: %s", k.flightScene ? (k.vesselName[0] ? k.vesselName : "in flight") : "not in flight");
    snprintf(cache[3], 44, "Keypad: %s   Touch: %s", keypadPresent() ? "OK" : "MISSING", touchPresent() ? "OK" : "MISSING");
    snprintf(cache[4], 44, "Key lights: %.0f mA", (double)ledsLastMa());
    snprintf(cache[5], 44, "Settings: %s", settingsDirty() ? "saving" : settingsLoadedFromEeprom() ? "saved" : "defaults");
  }
  char sig[128]; int o = 0;
  for (auto &c : cache) o += snprintf(sig + o, sizeof sig - o, "%s|", c);
  if (changed(E_MSTAT, sig)) {
    const int16_t x = 702, y = BODY_Y + 30, w = SW - 8 - x;
    box(x, y, w, 6 * 30, TFT_BLACK);
    for (uint8_t i = 0; i < 6; i++) tl(F_SMALL, x - TEXT_BORDER, y + i * 30, w, 28, cache[i], i == 2 && !ksp().connected ? C_DIM : TFT_LIGHT_GREY, TFT_BLACK);
  }
}

static void hint(const DskyView &v, char *b, size_t n) {
  const RowDef *d = dskyRow(v.program, v.highlight);
  b[0] = 0;
  if (v.menu) { snprintf(b, n, "MENU closes"); return; }
  if (v.err && v.keying) { snprintf(b, n, "CLEAR the keystroke, RESUME abandons"); return; }
  if (v.keying == KY_OPS || v.keying == KY_SPEC) { snprintf(b, n, "Number, PRO"); return; }
  if (v.keying == KY_ITEM) { snprintf(b, n, v.entryRow < 0 ? "+ value, or EXEC acts" : "EXEC sends.  CLEAR, RESUME"); return; }
  if (v.err) { snprintf(b, n, "CLEAR clears ERR"); return; }
  if (v.burnWaits) { snprintf(b, n, "EXEC: enable the burn"); return; }
  if (spView().request) { snprintf(b, n, "RESUME: no"); return; }
  if (!d) return;
  if (v.program == 2) {
    static const char *const H[] = { "PAGE: EVENTS", "ENC scrolls.  PAGE: GRAPHS", "ENC: a graph, push: whole / 10 min",
                                     "ENC chooses.  PAGE: SUMMARY" };
    snprintf(b, n, "%s", H[recView() < RV_COUNT ? recView() : 0]);
    return;
  }
  if (v.program == 3) {                                // OPS 3 (0.19.0)
    if (!seqEditing()) snprintf(b, n, v.highlight == SEQ_ROW_ARM ? "EXEC arms / disarms" : v.highlight < seqCount() ? "EXEC: off / on.  PAGE edits" : "EXEC: a new rule");
    else snprintf(b, n, "%s.  PAGE: the list", d->setOp ? "ENC push sets" : v.highlight == 7 ? "EXEC deletes" : "EXEC steps");
    return;
  }
  if (v.program == 1) {
    int8_t l = clOpenList();
    if (l < 0) { snprintf(b, n, "EXEC opens the list"); return; }
    const ClList *c = clList((uint8_t)l);
    if (v.highlight >= c->count) { snprintf(b, n, "EXEC resets the list"); return; }
    ClState st = clItemState((uint8_t)l, v.highlight);
    const char *x = st == CS_CHECK ? "EXEC ticks" : st == CS_TICKED ? "EXEC unticks" : st == CS_OPEN ? "EXEC marks N/A"
                  : st == CS_NA ? "EXEC clears N/A" : "PAGE: the index";
    snprintf(b, n, "%s", x);
    return;
  }
  RowState s = dskyRowState(v.program, v.highlight);
  const char *x = "";
  switch (d->kind) {
    case RK_PROGRAM: { uint8_t sp = dskySpecOf(P00_PROG(v.highlight)); snprintf(b, n, "EXEC opens %s %u", sp ? "SPEC" : "OPS", sp ? sp : P00_PROG(v.highlight)); return; }
    case RK_DATA:    if (progIs(v.program)) snprintf(b, n, "%s", progHeld(v.program) ? "HOLD resumes" : "HOLD freezes");
                     else if (v.spec) snprintf(b, n, "RESUME: back to OPS %u", v.ops);
                     return;
    case RK_MODE:    x = s.engaged == 1 ? "EXEC disengages" : "EXEC engages"; break;
    case RK_ARM:     x = s.engaged == 1 ? "EXEC disarms" : "EXEC arms"; break;
    case RK_TOGGLE:  x = "EXEC flips"; break;
    case RK_ACTION:  x = spIsPage(v.program) ? "EXEC sends" : "EXEC acts"; break;
  }
  if (!x[0] && v.spec) { snprintf(b, n, "RESUME: back to OPS %u", v.ops); return; }
  snprintf(b, n, "%s%s%s", x, (x[0] && d->setOp) ? ".  " : "", d->setOp ? "ENC push sets" : "");
}

// The softkeys (§4.3): three boxes at the left, each above its key; the current view
// white, the others cyan, a blank box empty
static void drawSoftkeys(const DskyView &v) {
  const bool lt = menuLampTest();
  for (uint8_t i = 0; i < 3; i++) {
    const char *l = lt ? "88888" : dskySoftLabel(i);
    int16_t x = SOFT_X0 + i * (SOFT_W + SOFT_GAP), y = BAN_Y + 4, h = BAN_H - 8;
    if (!l[0]) { outline(x, y, SOFT_W, h, C_DIM); continue; }
    bool cur = lt || v.softView == i;
    uint16_t bg = cur ? TFT_WHITE : TFT_OFF_BLACK, fg = cur ? TFT_BLACK : TFT_CYAN;
    box(x, y, SOFT_W, h, bg);
    tc(getFontStringWidth(F_LAMP, l) > SOFT_W - 6 ? F_SMALL : F_LAMP, x, y, SOFT_W, h, l, fg, bg);
    outline(x, y, SOFT_W, h, cur ? TFT_WHITE : TFT_CYAN);
  }
}

static void drawBanner(const DskyView &v) {
  const SpecView &sp = spView();
  // the message line: a request, else the fault on the line
  char msg[64] = ""; bool flash = false;
  char seqMsg[32]; bool seqLine = false;
  if (sp.request) { snprintf(msg, sizeof msg, "%s", sp.rqText); flash = true; }
  else if ((seqLine = seqNotice(seqMsg, sizeof seqMsg))) snprintf(msg, sizeof msg, "%s", seqMsg);   // a firing, 3 s (0.19.0)
  else if (sp.line >= 0) {
    const SpFault &f = spFaultAt((uint8_t)sp.line);
    char src[16], t[20] = ""; spFaultSource(f, src, sizeof src);
    if (f.met >= 0) recTimeText(f.met, t, sizeof t);
    snprintf(msg, sizeof msg, "FAULT  %s %s%s%s", src, f.text, t[0] ? "  " : "", t);
    flash = !f.ack;
  }
  bool on = !flash || flashOn();
  // the scratch pad and its hint
  bool errOn = v.err && v.keying;
  char h[64]; hint(v, h, sizeof h);
  char sig[200];
  snprintf(sig, sizeof sig, "%s|%d|%s|%d|%d|%s|%s|%s|%s|%u", msg, on, v.scratch, v.scratchLive, errOn && flashOn(), h,
           dskySoftLabel(0), dskySoftLabel(1), dskySoftLabel(2), v.softView);
  if (menuLampTest()) snprintf(sig, sizeof sig, "lamp");
  if (!changed(E_BANNER, sig)) return;
  box(0, BAN_Y - 4, SW, BAN_H + 4, TFT_BLACK);
  tft.drawFastHLine(0, BAN_Y - 3, SW, TFT_GREY);
  drawSoftkeys(v);
  const int16_t x = SOFT_X0 + 3 * (SOFT_W + SOFT_GAP) + 8, w = SW - 8 - x, lh = BAN_H / 2;
  if (msg[0] && on) tl(F_LAMP, x, BAN_Y, w, lh, msg, seqLine ? TFT_GREEN : TFT_ORANGE, TFT_BLACK);
  int16_t sw = 0;
  if (v.scratch[0]) {
    tl(F_LAMP, x, BAN_Y + lh, w, lh, v.scratch, v.scratchLive ? TFT_WHITE : TFT_GREY, TFT_BLACK);
    sw = getFontStringWidth(F_LAMP, v.scratch) + 16;
  }
  if (errOn && flashOn()) tl(F_LAMP, x + sw, BAN_Y + lh, 60, lh, "ERR", TFT_RED, TFT_BLACK);
  if (h[0]) tr(F_SMALL, x + w / 2, BAN_Y + lh, w / 2, lh, h, TFT_LIGHT_GREY, TFT_BLACK);
}

/*-------------------------------------------------------------------------------------
  Boot screen (the boot hold)
-------------------------------------------------------------------------------------*/
static void drawBootScreen() {
  tft.fillScreen(TFT_BLACK);
  tc(F_TITLE, 0, 200, SW, 60, "KERBAL CONTROLLER MK1", TFT_WHITE, TFT_BLACK);
  tc(F_ROW, 0, 262, SW, 40, "EXPANSION MODULE", TFT_LIGHT_GREY, TFT_BLACK);
  char ver[32]; snprintf(ver, sizeof ver, "Firmware %u.%u.%u", KCM_EXP_VERSION_MAJOR, KCM_EXP_VERSION_MINOR, KCM_EXP_VERSION_PATCH);
  tc(F_SMALL, 0, 306, SW, 24, ver, TFT_GREY, TFT_BLACK);
  tc(F_LAMP, 0, 380, SW, 30, g_bootLine, TFT_ORANGE, TFT_BLACK);
}

/*-------------------------------------------------------------------------------------
  API
-------------------------------------------------------------------------------------*/
void screenBegin() {
  kcmDisplayBegin(tft, TFT_BLACK);
  kcmBacklightSetLevels(extBacklightPct(), extBacklightStandbyPct());
  kcmBacklightStandby(true);
  g_boot = true;
  drawBootScreen();
}

void screenBoot(const char *line) {
  if (!strcmp(line, g_bootLine)) { kcmBacklightService(); return; }
  snprintf(g_bootLine, sizeof g_bootLine, "%s", line);
  box(0, 370, SW, 50, TFT_BLACK);
  tc(F_LAMP, 0, 380, SW, 30, g_bootLine, TFT_ORANGE, TFT_BLACK);
  kcmBacklightService();
}

void screenInvalidate() { g_full = true; }
KCM_TFT &screenTft() { return tft; }
const ILI9341_t3_font_t *screenFont(uint8_t i) {
  static const ILI9341_t3_font_t *const f[] = { &Roboto_Black_12, &Roboto_Black_16, &Roboto_Black_20, &Roboto_Black_24 };
  return f[i < 4 ? i : 3];
}

void screenService() {
  kcmBacklightSetLevels((uint8_t)(extBacklightPct() * settings().panelPct / 100), extBacklightStandbyPct());
  kcmBacklightService();
  uint32_t now = millis();
  if (!g_full && now - g_lastMs < SCREEN_FRAME_MS) return;
  g_lastMs = now;
  if (g_boot) { g_boot = false; g_full = true; kcmBacklightStandby(false); }
  const DskyView &v = dskyView();
  if (v.menu != g_menuWas) { g_menuWas = v.menu; g_full = true; }   // opening or closing the menu repaints
  if (g_full) tft.fillScreen(TFT_BLACK);
  drawStrip(v);
  drawHeader(v);
  if (v.menu) drawMenu(v);
  else {
    drawBody(v);
    drawInfo(v);
  }
  drawBanner(v);
  g_full = false;
}

#if defined(KCM_HOST)
bool screenWritePPM(const char *path) { return tft.writePPM(path); }
uint32_t screenRedraws() { return g_redraws; }
const char *screenNowText(uint8_t r) { return r < MAX_ROWS ? g_now[r] : ""; }
uint16_t screenPixel(int16_t x, int16_t y) { return tft.fb[(size_t)y * SW + x]; }
#endif
