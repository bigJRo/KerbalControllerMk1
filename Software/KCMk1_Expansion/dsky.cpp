/***************************************************************************************
   dsky.cpp — the autopilot pages' keypad logic (Expansion_Module_Spec.md §7.6, decided
   by the owner on 2026-12-23).

   Programs (§7.6.1): P00 index, P11 ASCENT, P30 ORBITAL, P63 LANDING, P81 AIRCRAFT,
   P91 ROVER. PROG, two digits, ENTR changes program; PROG ENTR goes to P00; an unknown
   number is OPR ERR. The expansion never changes program by itself.

   Rows (§7.6.2, §7.6.4): each page is a list N01 upwards of modes, settings, toggles
   and actions with the consoles' ranges, decimals, steps and opcodes. The highlight
   moves with the encoder or NOUN and two digits.

   Entries (§7.6.3): digits fill from the right with the row's fixed decimals; + / −
   set the sign on signed rows; CLR clears the digits; KEY REL abandons; ENTR sends the
   row's SET command if the value is in range, else it flashes with OPR ERR until CLR
   or KEY REL. The encoder steps an open entry by the row's step; its push is ENTR, or
   on a value row with no entry open, opens one holding the current value.

   PRO (§7.6.2): engages or disengages a mode, arms or disarms a burn, flips a toggle,
   does an action; OPR ERR on a setting or while an entry is open. A PRO shows pending
   until the master's frame shows the new state; none within ECHO_TIMEOUT_MS reverts it
   and REFUSED stands until RSET. A value sent shows until echoed the same way (the
   spec gives no timeout for values; this firmware uses the same 3 s and REFUSED).
   Arming a P30 burn moves the highlight to N09 EXEC.

   0.10.0 (Expansion_Autopilot_Modes.md §2, §3, §5, §11): P30 gains CIRC and CIRC AT (N05,
   N06); APPR and HOLD AT move to the new P35 RENDEZVOUS with MATCH, MATCH AT, TRANSFER
   and KILL REL. CIRC AT and MATCH AT are kept here: they start at the rule's pick (in
   amber) and follow it until flipped, then stay until the burn is disarmed after it ran,
   the page is left or the vessel changes; arming sends the choice with the opcode. KILL
   REL past 1/8 of an orbit (FAR) and TRANSFER over 0.5° of relative inclination (MATCH
   FIRST) take a second PRO within 5 s; anything else cancels. Arming a burn on either
   page clears one armed on the other (the master has one executor).

   0.11.0 (E-46, Expansion_Verbs.md): VERB is no longer reserved; the verbs are verbs.cpp's.
   FAR and MATCH FIRST ask with a flashing request (V50 N54, V50 N90) in place of the
   second PRO: PRO answers yes, V34 no, and it waits until answered or the target goes.
   Each disconnect or refusal reason goes to the alarm history (V05 N09) and lights
   PROG. V34 with nothing to end goes back to the page before. AUTO PROG (the menu,
   off by default) lets an autopilot page follow its autopilot: P11 to P30 when the
   ascent ends with a burn armed, P63 to P23 at touchdown; never while a value, PROG,
   NOUN or a verb is being typed.

   Commands are refused (OPR ERR) while the master is silent or the queue is full.
   There is no A/P OFF (D8).
****************************************************************************************/
#include "dsky.h"
#include "menu.h"
#include "programs.h"
#include "checklist.h"
#include "recorder.h"
#include "keys.h"
#include "config.h"
#include "ap_frames.h"
#include "ext_target.h"
#include "simpit_link.h"
#include "key_leds.h"
#include "verbs.h"
#include "settings.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/*-------------------------------------------------------------------------------------
  The pages (§7.6.4)
-------------------------------------------------------------------------------------*/
static const RowDef P00[] = {
  { "ASCENT",   RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "ORBITAL",  RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "RENDEZVOUS", RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },  // 0.10.0
  { "LANDING",  RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "AIRCRAFT", RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "ROVER",    RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "ORBIT DATA", RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "MANEUVER", RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "ENTRY",    RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "SURFACE",  RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "DELTA-V",  RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "TRANSFER", RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "TARGET",   RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "PLANE CHANGE", RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },
  { "CHECKLIST", RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },   // 0.7.0 (E-42)
  { "RECORDER", RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false },    // 0.8.0 (E-43)
};
static const uint8_t P00_PROGRAM[] = { 11, 30, 35, 63, 81, 91, 20, 21, 22, 23, 24, 40, 41, 42, 1, 2 };
static const uint8_t P00_AUTOPILOTS = 6;      // the rows before the expansion programs
uint8_t dskyIndexProgram(uint8_t row) { return row < sizeof P00_PROGRAM ? P00_PROGRAM[row] : 0; }

// The expansion programs (programs.h; E-15, owner 2026-12-24): computed rows, and P40's
// inputs, kept on the expansion (OP_LOCAL), never sent
#define DATA(n, u) { n, RK_DATA, 0, 0, 0, false, 0, 0, 0, u, false }
static const RowDef P20[] = {
  DATA("Ap", "m"), DATA("Pe", "m"), DATA("TIME TO Ap", ""), DATA("TIME TO Pe", ""), DATA("PERIOD", ""), DATA("INC", "deg"),
  DATA("ECC", ""), DATA("SMA", "m"), DATA("SPEED", "m/s"), DATA("CIRC AT Ap", "m/s"), DATA("CIRC AT Pe", "m/s"),
};
static const RowDef P21[] = {
  DATA("NODE IN", ""), DATA("NODE dV", "m/s"), DATA("BURN TIME", ""), DATA("START IN", ""), DATA("STAGE dV", "m/s"),
  DATA("TOTAL dV", "m/s"), DATA("ENOUGH", ""), DATA("HEADING", "deg"), DATA("PITCH", "deg"),
};
static const RowDef P22[] = {      // 0.6.0 (owner, 2026-12-26)
  { "TGT Pe",  RK_SETTING, -100000, 9999999, 0, true, 1000, 0, OP_LOCAL, "m", false },
  DATA("Pe", "m"), DATA("ATMOSPHERE", "m"), DATA("STATUS", ""), DATA("ENTRY IN", ""), DATA("ENTRY SPEED", "m/s"),
  DATA("ENTRY ANGLE", "deg"), DATA("dV AT Ap", "m/s"),
};
static const RowDef P23[] = {
  DATA("RADAR ALT", "m"), DATA("ALTITUDE", "m"), DATA("V.VRT", "m/s"), DATA("GND SPEED", "m/s"), DATA("SRF SPEED", "m/s"),
  DATA("IMPACT IN", ""), DATA("FREE FALL", ""), DATA("IMPACT SPD", "m/s"), DATA("GRAVITY", ""), DATA("GND TRACK", "deg"),
};
static const RowDef P24[] = {
  DATA("STAGE dV", "m/s"), DATA("TOTAL dV", "m/s"), DATA("STAGE BURN", ""), DATA("TOTAL BURN", ""), DATA("CIRC AT Ap", "m/s"),
  DATA("AFTER CIRC", "m/s"), DATA("NODE dV", "m/s"), DATA("AFTER NODE", "m/s"), DATA("TO ESCAPE", "m/s"),
};
static const RowDef P42[] = {
  { "REF",     RK_TOGGLE,  0, 0,   0, false, 0,    OP_LOCAL, 0, "", false },     // EQUATOR / TARGET (owner, 2026-12-26)
  { "TGT INC", RK_SETTING, 0, 180, 1, false, 0.5f, 0, OP_LOCAL, "deg", false },
  DATA("INC", "deg"), DATA("CHANGE", "deg"), DATA("NEXT NODE", ""), DATA("NODE IN", ""), DATA("SPEED", "m/s"),
  DATA("dV", "m/s"), DATA("BURN", ""), DATA("OTHER NODE", "m/s"),
};
static const RowDef P40[] = {
  { "MODE",    RK_TOGGLE,  0, 0,      0, false, 0,    OP_LOCAL, 0,        "",  false },
  { "TGT ALT", RK_SETTING, 0, 2.0e9f, 0, false, 1000, 0,        OP_LOCAL, "m", false },
  { "BODY",    RK_TOGGLE,  0, 0,      0, false, 0,    OP_LOCAL, 0,        "",  false },
  DATA("BURN 1", "m/s"), DATA("BURN 2", "m/s"), DATA("TOTAL dV", "m/s"), DATA("TIME", ""), DATA("PHASE", "deg"), DATA("FROM ALT", "m"),
};
static const RowDef P41[] = {
  DATA("DISTANCE", "m"), DATA("CLOSURE", "m/s"), DATA("REL SPEED", "m/s"), DATA("BEARING", "deg"), DATA("ELEVATION", "deg"),
  DATA("TIME TO", ""), DATA("STOP dV", "m/s"),
};
#undef DATA

static const RowDef P11[] = {
  { "TGT Ap", RK_SETTING, 0, 2.0e9f, 0, false, 1000, 0,    0x01, "m",  false },
  { "INC",    RK_SETTING, 0, 180,    1, false, 0.5f, 0,    0x02, "deg", false },
  { "LAUNCH", RK_TOGGLE,  0, 0,      0, false, 0,    0x03, 0,    "",   false },
  { "LOFT",   RK_SETTING, 0.5f, 2.0f, 2, false, 0.05f, 0,  0x04, "",   false },
  { "ROLL",   RK_MODE,    -180, 180, 0, true,  5,    0x05, 0x05, "deg", false },
  { "MAX-G",  RK_SETTING, 0, 20,     1, false, 0.1f, 0,    0x06, "g",  false },
  { "ARM",    RK_ACTION,  0, 0,      0, false, 0,    0x10, 0,    "",   false },
};
static const uint8_t OP_CHOICE = 0xFE;      // a P30 / P35 choice kept here (CIRC AT, MATCH AT), not sent
static const RowDef P30[] = {
  { "NODE",    RK_ARM,     0, 0,      0, false, 0,    0x40, 0,    "m/s", false },
  { "Ap",      RK_ARM,     0, 2.0e9f, 0, false, 1000, 0x41, 0x48, "m",   false },
  { "Pe",      RK_ARM,     0, 2.0e9f, 0, false, 1000, 0x42, 0x49, "m",   false },
  { "INC",     RK_ARM,     0, 180,    1, false, 0.1f, 0x43, 0x4A, "deg", false },
  { "CIRC",    RK_ARM,     0, 0,      0, false, 0,    0x45, 0,    "m",   false },   // 0.10.0 (E-33)
  { "CIRC AT", RK_TOGGLE,  0, 0,      0, false, 0,    OP_CHOICE, 0, "",  false },
  { "WARP",    RK_TOGGLE,  0, 0,      0, false, 0,    0x4D, 0,    "",    false },
  { "STAGE",   RK_TOGGLE,  0, 0,      0, false, 0,    0x4E, 0,    "",    false },
  { "EXEC",    RK_ACTION,  0, 0,      0, false, 0,    0x4F, 0,    "",    false },
};
static const RowDef P35[] = {                // 0.10.0: P35 RENDEZVOUS (§3.4)
  { "MATCH",    RK_ARM,     0, 0,    0, false, 0,    0x46, 0,    "deg", false },
  { "MATCH AT", RK_TOGGLE,  0, 0,    0, false, 0,    OP_CHOICE, 0, "",  false },
  { "TRANSFER", RK_ARM,     0, 0,    0, false, 0,    0x62, 0,    "",    false },
  { "KILL REL", RK_ARM,     0, 0,    0, false, 0,    0x47, 0,    "",    false },
  { "APPR",     RK_MODE,    -20, 5,  1, true,  0.1f, 0x44, 0x4B, "m/s", false },
  { "HOLD AT",  RK_SETTING, 5, 5000, 0, false, 5,    0,    0x4C, "m",   false },
  { "WARP",     RK_TOGGLE,  0, 0,    0, false, 0,    0x4D, 0,    "",    false },
  { "STAGE",    RK_TOGGLE,  0, 0,    0, false, 0,    0x4E, 0,    "",    false },
  { "EXEC",     RK_ACTION,  0, 0,    0, false, 0,    0x4F, 0,    "",    false },
};
static const uint8_t ROW_EXEC = 8;          // N09 on both
static const RowDef P63[] = {
  { "DESC",    RK_MODE,    -50, 20,  1, true,  0.5f, 0x50, 0x58, "m/s", false },
  { "HOVR",    RK_MODE,    2, 5000,  0, false, 5,    0x51, 0x59, "m",   false },
  { "BRAKE",   RK_ARM,     0, 0,     0, false, 0,    0x52, 0,    "m",   false },
  { "ENTRY",   RK_MODE,    -30, 40,  0, true,  1,    0x53, 0x5C, "deg", false },
  { "ATT REF", RK_TOGGLE,  0, 0,     0, false, 0,    0x5E, 0,    "",    false },
  { "TWR",     RK_SETTING, 0, 20,    2, false, 0.05f, 0,   0x5A, "",    false },
  { "MARGIN",  RK_SETTING, 0, 5000,  0, false, 10,   0,    0x5B, "m",   false },
  { "ROLL",    RK_SETTING, -180, 180, 0, true, 5,    0,    0x5D, "deg", false },
};
static const RowDef P81[] = {
  { "ATT",  RK_MODE,   -45, 45,    1, true,  0.5f, 0x20, 0x28, "deg", false },
  { "AOA",  RK_MODE,   -10, 25,    1, true,  0.5f, 0x21, 0x29, "deg", false },
  { "V/S",  RK_MODE,   -100, 100,  0, true,  1,    0x22, 0x2A, "m/s", false },
  { "ALT",  RK_MODE,   0, 70000,   0, false, 100,  0x23, 0x2B, "m",   false },
  { "GS",   RK_MODE,   1, 10,      1, false, 0.1f, 0x15, 0x16, "deg", false },
  { "ROLL", RK_MODE,   -60, 60,    1, true,  1,    0x24, 0x2C, "deg", false },
  { "HDG",  RK_MODE,   0, 359,     0, false, 1,    0x25, 0x2D, "deg", true  },
  { "NAV",  RK_MODE,   0, 0,       0, false, 0,    0x14, 0,    "",    false },
  { "IAS",  RK_MODE,   20, 1500,   0, false, 5,    0x26, 0x2E, "m/s", false },
  { "MACH", RK_MODE,   0.1f, 6.0f, 2, false, 0.01f, 0x27, 0x2F, "",   false },
  { "LVL",  RK_ACTION, 0, 0,       0, false, 0,    0x13, 0,    "",    false },
};
static const RowDef P91[] = {
  { "CRUISE", RK_MODE,    -10, 60, 1, true,  0.5f, 0x30, 0x33, "m/s", false },
  { "HDG",    RK_MODE,    0, 359,  0, false, 1,    0x31, 0x34, "deg", true  },
  { "TGT",    RK_MODE,    0, 0,    0, false, 0,    0x32, 0,    "",    false },
  { "FOLLOW", RK_MODE,    5, 500,  0, false, 5,    0x38, 0x39, "m",   false },
  { "SPEED",  RK_SETTING, 1, 60,   1, false, 0.5f, 0,    0x35, "m/s", false },
  { "SLOPE",  RK_SETTING, 5, 45,   0, false, 1,    0,    0x36, "deg", false },
  { "ROLL",   RK_SETTING, 5, 60,   0, false, 1,    0,    0x37, "deg", false },
  { "STOP",   RK_SETTING, 2, 200,  0, false, 1,    0,    0x3A, "m",   false },
};

struct Page { uint8_t id; const char *name; const RowDef *rows; uint8_t count; };
static const Page PAGES[] = {
  { 0,  "INDEX",    P00, 16 },  { 1, "CHECKLIST", nullptr, 0 },  { 2, "RECORDER", nullptr, 0 },  { 11, "ASCENT",  P11, 7 }, { 30, "ORBITAL", P30, 9 },
  { 35, "RENDEZVOUS", P35, 9 },
  { 63, "LANDING",  P63, 8 },  { 81, "AIRCRAFT", P81, 11 }, { 91, "ROVER", P91, 8 },
  { 20, "ORBIT DATA", P20, 11 }, { 21, "MANEUVER", P21, 9 }, { 40, "TRANSFER", P40, 9 }, { 41, "TARGET", P41, 7 },
  { 22, "ENTRY", P22, 8 }, { 23, "SURFACE", P23, 10 }, { 24, "DELTA-V", P24, 9 }, { 42, "PLANE CHANGE", P42, 10 },
};
static const uint8_t PAGE_COUNT = sizeof PAGES / sizeof PAGES[0];
static const uint8_t OP_MARK = 0x60;
static const uint8_t OP_DISARM = 0x11;
static const float   ROLL_OFF = 1.0e9f;     // P11 ROLL off (Ascent_Autopilot_Interface.md §4)

static const Page *pageOf(uint8_t id) { for (auto &p : PAGES) if (p.id == id) return &p; return nullptr; }

// P01 CHECKLIST (checklist.h): its rows come from the list on screen, not a table. Each
// stands as a plain row here; the checklist module and screen.cpp do the rest.
static const RowDef CL_ROW = { "", RK_DATA, 0, 0, 0, false, 0, 0, 0, "", false };
static uint8_t g_clIndexHl;                 // the index's highlight while a list is open
// P02 RECORDER (recorder.h): its rows are the view's; each view keeps its highlight, and
// EVENTS follows the newest until scrolled back
static uint8_t g_recHl[RV_COUNT];
static bool    g_recFollow = true;

/*-------------------------------------------------------------------------------------
  State
-------------------------------------------------------------------------------------*/
static DskyView g_v;
static uint8_t  g_hl[PAGE_COUNT];           // each page keeps its highlight
static uint64_t g_digits;                   // the open entry's digits, as an integer
static uint8_t  g_nd;
static bool     g_neg;
static int8_t   g_pendWant;                 // the state the pending PRO asked for
static uint32_t g_pendMs, g_sentMs;
static uint8_t  g_pendProg, g_sentProg;
static bool     g_killXfer;                 // KILL REL armed by TRANSFER, last seen

static const Page *cur() { return pageOf(g_v.program); }
const char *dskyPageName(uint8_t program) { const Page *p = pageOf(program); return p ? p->name : nullptr; }

const char *dskyBurnName(uint8_t mode, uint8_t sub) {
  switch (mode) {
    case BP_MODE_NODE: return "NODE"; case BP_MODE_AP: return "Ap"; case BP_MODE_PE: return "Pe"; case BP_MODE_INC: return "INC";
    case BP_MODE_CIRC: return sub == 2 ? "CIRC Pe" : "CIRC Ap"; case BP_MODE_MATCH: return sub == 2 ? "MATCH DN" : "MATCH AN";
    case BP_MODE_KILL: return "KILL REL"; case BP_MODE_TRANSFER: return "TRANSFER"; default: return "";
  }
}
uint8_t dskyBurnPage(uint8_t mode) { return mode >= BP_MODE_MATCH && mode <= BP_MODE_TRANSFER ? 35 : mode ? 30 : 0; }

const char *dskyPhaseName(uint8_t p) {
  switch (p) {
    case BP_PHASE_PLANNED: return "PLANNED"; case BP_PHASE_ALIGN: return "ALIGNING"; case BP_PHASE_WARP_READY: return "WARP READY";
    case BP_PHASE_WARP: return "WARPING"; case BP_PHASE_BURN: return "BURNING"; case BP_PHASE_DONE: return "DONE";
    case BP_PHASE_ABORT: return "ABORT"; default: return "";
  }
}

// The consoles' labels (InfoDisp Screen_ACFT_AP.ino hpReasonLabel), by the master's codes
const char *dskyReasonLabel(uint8_t r) {
  static const char *const L[] = { "", "STICK", "A/T OFF: LEVER", "BRAKES", "AIRBORNE", "ROLL LIMIT", "NO ATMO",
    "TELEMETRY", "ASCENT ARMED", "REFUSED", "", "NO NODE", "NO TARGET", "SOI CHANGE", "FUEL", "LANDED", "OTHER AP",
    "FLARE", "ARRIVED", "ALIGN", "HANDOFF", "REPLANNED", "A/P INHIB", "ENG SAFE", "A/P DISC",
    "TOO CLOSE", "TGT SOI", "ALIGNED", "FAR", "MATCH FIRST", "NO ORBIT", "NO Ap", "Pe IN ATMOSPHERE" };   // 25–32: 0.10.0
  return r < sizeof L / sizeof L[0] ? L[r] : "";
}

// Disconnect reasons: one that appears in a frame stands until RSET (§7.6.3). The frames
// repeat a reason with its age in seconds, so an event is the reason and the time it
// was set; a repeat of the same event is not raised again.
struct ReasonSeen { uint8_t reason; uint32_t setMs; };
static ReasonSeen g_reasonSeen[4];            // aircraft, rover, orbital, landing

static void raiseReason(uint8_t reason, uint8_t prog) { g_v.reason = reason; g_v.reasonProg = prog; vbAlarm(reason, prog); }   // 0.11.0: and to V05's history

static void watchReasons(uint32_t now) {
  const ApFrames &f = apFrames();
  const struct { uint8_t prog; bool valid; uint8_t reason, age; } src[4] = {
    { 81, f.aircraft.valid, f.aircraft.reason, f.aircraft.reasonAge },
    { 91, f.rover.valid,    f.rover.reason,    f.rover.reasonAge },
    { (uint8_t)(dskyBurnPage(f.orbital.mode) == 35 || (!f.orbital.mode && g_v.program == 35) ? 35 : 30),
            f.orbital.valid,  f.orbital.reason,  f.orbital.reasonAge },
    { 63, f.landing.valid,  f.landing.reason,  f.landing.reasonAge },
  };
  for (uint8_t i = 0; i < 4; i++) {
    if (!src[i].valid || src[i].reason == HP_REASON_NONE || src[i].reason == HP_REASON_PILOT || src[i].age > 5) continue;
    uint32_t setMs = now - (uint32_t)src[i].age * 1000u;
    ReasonSeen &s = g_reasonSeen[i];
    bool same = s.reason == src[i].reason && (int32_t)(setMs - s.setMs) < 1500 && (int32_t)(s.setMs - setMs) < 1500;
    if (same) continue;
    s.reason = src[i].reason; s.setMs = setMs;
    raiseReason(src[i].reason, src[i].prog);
  }
}
static uint8_t pageIndex(uint8_t id) { for (uint8_t i = 0; i < PAGE_COUNT; i++) if (PAGES[i].id == id) return i; return 0; }

// The rows on screen: DSKY_ROWS_SHOWN from g_v.top, moved only as far as keeps the
// highlight in view (P00 has 13 rows from 0.6.0)
static void fixTop() {
  if (g_v.rowCount <= DSKY_ROWS_SHOWN) { g_v.top = 0; return; }
  if (g_v.highlight < g_v.top) g_v.top = g_v.highlight;
  else if (g_v.highlight >= g_v.top + DSKY_ROWS_SHOWN) g_v.top = (uint8_t)(g_v.highlight - DSKY_ROWS_SHOWN + 1);
  if (g_v.top + DSKY_ROWS_SHOWN > g_v.rowCount) g_v.top = (uint8_t)(g_v.rowCount - DSKY_ROWS_SHOWN);
}

static void syncRows() {
  if (g_v.program == 1) g_v.rowCount = clRows();
  else if (g_v.program == 2) {
    g_v.rowCount = recRows();
    if (recView() == RV_EVENTS && g_recFollow) g_v.highlight = (uint8_t)(g_v.rowCount - 1);
  } else return;
  if (g_v.highlight >= g_v.rowCount) g_v.highlight = (uint8_t)(g_v.rowCount - 1);
}

const DskyView &dskyView() {
  syncRows(); fixTop();
  const VerbView &vb = vbView();                 // 0.11.0: FAR and MATCH FIRST are requests (verbs.h)
  bool rq = vb.request == RQ_FAR || vb.request == RQ_MATCH_FIRST;
  g_v.confirmRow = rq ? vb.rqRow : (int8_t)-1; g_v.confirmProg = vb.rqProg; g_v.confirmText = rq ? vb.rqText : nullptr;
  return g_v;
}
uint8_t dskyProgram() { return g_v.program; }
const RowDef *dskyRow(uint8_t program, uint8_t row) {
  if (program == 1) return row < clRows() ? &CL_ROW : nullptr;
  if (program == 2) return row < recRows() ? &CL_ROW : nullptr;
  const Page *p = pageOf(program); return (p && row < p->count) ? &p->rows[row] : nullptr;
}

static void oprErr() { g_v.oprErr = true; }
void dskyOprErr() { oprErr(); }

static float pow10i(uint8_t d) { float f = 1; while (d--) f *= 10; return f; }
static uint8_t maxDigits(const RowDef *d) {
  double m = fabs((double)d->hi) > fabs((double)d->lo) ? fabs((double)d->hi) : fabs((double)d->lo);
  uint64_t v = (uint64_t)llround(m * pow10i(d->dec));
  uint8_t n = 1; while (v >= 10) { v /= 10; n++; }
  return n;
}
static bool takesValue(const RowDef *d) { return d && d->setOp != 0; }

/*-------------------------------------------------------------------------------------
  What the master says (from the frames)
-------------------------------------------------------------------------------------*/
static RowState st(int8_t e, bool hv = false, float v = 0, const char *t = nullptr) {
  RowState s{}; s.engaged = e; s.hasValue = hv; s.value = v; s.text = t; return s;
}

/* The choices kept here (0.10.0): 0 follows the rule, else the operator's 1 / 2 */
static uint8_t g_circAt, g_matchAt;
static bool    g_circRan, g_matchRan;       // the armed burn has reached BURN: disarming then resets the choice
static char    g_vesselKey[48];
static bool    burnArmed(uint8_t mode) { const OrbitalFrame &o = apFrames().orbital; return (o.flags & ORB_ARMED) && o.mode == mode; }
uint8_t dskyCircAt() {
  if (burnArmed(BP_MODE_CIRC)) return apFrames().orbital.sub == 2 ? 2 : 1;
  if (g_circAt) return g_circAt;
  return progRdv().circRule ? progRdv().circRule : 1;
}
uint8_t dskyMatchAt() {
  if (burnArmed(BP_MODE_MATCH)) return apFrames().orbital.sub == 2 ? 2 : 1;
  if (g_matchAt) return g_matchAt;
  return progRdv().nearNode ? progRdv().nearNode : 1;
}

static void fmtDist(float m, char *b, size_t n) {   // 75,214 m; 12,345 km past 10,000 km
  if (isnan(m)) { snprintf(b, n, "---"); return; }
  bool km = fabsf(m) >= 1.0e7f;
  long v = lroundf(km ? m / 1000 : m), a = labs(v);
  char t[24]; int o = 0; char d[16]; snprintf(d, sizeof d, "%ld", a);
  int L = (int)strlen(d);
  if (v < 0) t[o++] = '-';
  for (int i = 0; i < L; i++) { t[o++] = d[i]; if ((L - i - 1) % 3 == 0 && i < L - 1) t[o++] = ','; }
  t[o] = 0;
  snprintf(b, n, "%s %s", t, km ? "km" : "m");
}
static void fmtT(float s, char *b, size_t n) {       // T-mm:ss, T-h:mm:ss, T-12d 03:10 (§11.3)
  long t = (long)fabsf(s); char sg = s < 0 ? '+' : '-';
  if (t >= 86400) snprintf(b, n, "T%c%ldd %02ld:%02ld", sg, t / 86400, (t / 3600) % 24, (t / 60) % 60);
  else if (t >= 3600) snprintf(b, n, "T%c%ld:%02ld:%02ld", sg, t / 3600, (t / 60) % 60, t % 60);
  else snprintf(b, n, "T%c%02ld:%02ld", sg, t / 60, t % 60);
}
static void caNote(float d, float t, char *b, size_t n) {   // "CA 240 m  T-04:12"
  char dd[16], tt[20]; fmtDist(d, dd, sizeof dd); fmtT(t, tt, sizeof tt);
  snprintf(b, n, "CA %s  %s", dd, tt);
}

static RowState orbitalRow(uint8_t program, uint8_t row) {
  const OrbitalFrame &o = apFrames().orbital;
  const ProgRdv &g = progRdv();
  bool armed = o.flags & ORB_ARMED;
  RowState s = st(-1);
  auto onWarp = [&](uint8_t r) -> bool {               // WARP, STAGE, EXEC: the same on both pages
    if (r == 6) { s = st((o.flags & ORB_WARP) ? 1 : 0, false, 0, (o.flags & ORB_WARP) ? "AUTO" : "OFF"); return true; }
    if (r == 7) { s = st((o.flags & ORB_STAGE) ? 1 : 0, false, 0, (o.flags & ORB_STAGE) ? "AUTO" : "OFF"); return true; }
    if (r == 8) { s = st(-1, false, 0, o.phase == BP_PHASE_WARP_READY ? "WARP" : nullptr); return true; }
    return false;
  };
  if (onWarp(row)) return s;
  if (program == 30) switch (row) {
    case 0: return st(armed && o.mode == BP_MODE_NODE, o.valid, o.dvTotal);
    case 1: return st(armed && o.mode == BP_MODE_AP, o.valid, o.targetAp);
    case 2: return st(armed && o.mode == BP_MODE_PE, o.valid, o.targetPe);
    case 3: return st(armed && o.mode == BP_MODE_INC, o.valid, o.targetInc);
    case 4: {                                            // CIRC: the circle's altitude, the burn apsis's
      s = st(armed && o.mode == BP_MODE_CIRC);
      uint8_t at = dskyCircAt();
      if (g.circOk && (at == 1 ? g.apOk : true)) fmtDist(g.circAlt[at], s.note, sizeof s.note);
      else snprintf(s.note, sizeof s.note, "---");
      return s;
    }
    case 5: {                                            // CIRC AT
      uint8_t at = dskyCircAt();
      s = st(-1, false, 0, at == 2 ? "Pe" : "Ap");
      s.warn = !burnArmed(BP_MODE_CIRC) && !g_circAt;
      return s;
    }
  }
  if (program == 35) switch (row) {
    case 0: {                                            // MATCH: the relative inclination
      bool on = armed && o.mode == BP_MODE_MATCH;
      s = st(on);
      if (on) snprintf(s.note, sizeof s.note, "%.2f\xB0", (double)o.targetInc);
      else if (!ksp().hasTarget) snprintf(s.note, sizeof s.note, "NO TARGET");
      else if (g.planeOk) snprintf(s.note, sizeof s.note, "%.2f\xB0", (double)g.relInc);
      else snprintf(s.note, sizeof s.note, "---");
      return s;
    }
    case 1: {                                            // MATCH AT: the dV there
      uint8_t at = dskyMatchAt();
      s = st(-1, false, 0, at == 2 ? "DN" : "AN");
      s.warn = !burnArmed(BP_MODE_MATCH) && !g_matchAt;
      if (burnArmed(BP_MODE_MATCH) && o.dvTotal > 0) snprintf(s.note, sizeof s.note, "%.1f m/s", (double)o.dvTotal);
      else if (g.planeOk) snprintf(s.note, sizeof s.note, "%.1f m/s", (double)g.nodeDv[at]);
      return s;
    }
    case 2: {                                            // TRANSFER
      bool on = armed && o.mode == BP_MODE_TRANSFER;
      bool after = armed && o.mode == BP_MODE_KILL && (o.flags2 & ORB2_KILL_BY_XFER);
      s = st(on);
      if (on && o.phase >= BP_PHASE_BURN) caNote(o.caDist, o.caTime, s.note, sizeof s.note);
      else if (on) { char t[20], d[16]; fmtT(o.tIgnition, t, sizeof t); fmtDist(o.caDist, d, sizeof d); snprintf(s.note, sizeof s.note, "%s  CA %s", t, d); }
      else if (after) caNote(o.caDist, o.caTime, s.note, sizeof s.note);    // as flown, while KILL REL uses it
      if ((on && (o.sub & ORB_XFER_MATCH_FIRST)) || (!on && g.planeOk && g.relInc > 0.5f)) { s.text = "MATCH FIRST"; s.warn = true; }
      return s;
    }
    case 3: {                                            // KILL REL
      bool on = armed && o.mode == BP_MODE_KILL;
      s = st(on);
      if (on) {
        caNote(o.caDist, o.caTime, s.note, sizeof s.note);
        if (o.sub & ORB_KILL_FAR) { s.text = "FAR"; s.warn = true; }
        else if (o.sub & ORB_KILL_NOW) s.text = "KILL NOW";
      } else if (g.killOk) {
        caNote(g.killOpening ? NAN : g.dCa, g.killOpening ? 0 : g.tCa, s.note, sizeof s.note);
        if (g.killOpening) { snprintf(s.note, sizeof s.note, "OPENING"); s.text = "KILL NOW"; }
        else if (g.killFar) { s.text = "FAR"; s.warn = true; }
      } else snprintf(s.note, sizeof s.note, ksp().hasTarget ? "---" : "NO TARGET");
      return s;
    }
    case 4: return st((o.flags & ORB_APPR) ? 1 : 0, o.valid, o.apprRate);
    case 5: return st(-1, o.valid, o.apprDist);
  }
  return s;
}

RowState dskyRowState(uint8_t program, uint8_t row) {
  const ApFrames &f = apFrames();
  switch (program) {
    case 0: {
      const SummaryFrame &s = f.summary;
      if (row >= P00_AUTOPILOTS) return st(progHeld(P00_PROGRAM[row]) ? 1 : -1, false, 0, progHeld(P00_PROGRAM[row]) ? "HELD" : nullptr);
      // P30 and P35 share the orbital flags: the burn's page from its mode, APPR on P35
      uint8_t page = dskyBurnPage(f.orbital.mode);
      bool burn = s.orbital & (ORB_ARMED | ORB_EXEC);
      switch (row) {
        case 0: return st((s.ascent & ASC_ARMED) ? 1 : 0);
        case 1: return st(burn && page != 35 ? 1 : 0);
        case 2: return st((burn && page == 35) || (s.orbital & ORB_APPR) ? 1 : 0);
        case 3: return st((s.landing & LND_ENGAGED) ? 1 : 0);
        case 4: return st((s.aircraft & ACF_ANY) ? 1 : 0);
        default: return st((s.rover & 0x47) ? 1 : 0);
      }
    }
    case 20: case 21: case 22: case 23: case 24: case 40: case 41: case 42: return progRowState(program, row);
    case 11: {
      const AscentFrame &a = f.ascent;
      switch (row) {
        case 0: return st(-1, a.valid, a.targetAp);
        case 1: return st(-1, a.valid, a.inc);
        case 2: return st((a.flags & ASC_SOUTH) ? 1 : 0, false, 0, (a.flags & ASC_SOUTH) ? "S" : "N");
        case 3: return st(-1, a.valid, a.loft);
        case 4: return st((a.flags & ASC_ROLL) ? 1 : 0, a.valid, a.roll);
        case 5: return st(-1, a.valid, a.maxG);
        case 6: return st((a.flags & ASC_ARMED) ? 1 : 0);
      }
      break;
    }
    case 30: case 35: return orbitalRow(program, row);
    case 63: {
      const LandingFrame &l = f.landing;
      bool on = l.flags & LND_ENGAGED;
      switch (row) {
        case 0: return st(on && l.mode == LP_MODE_DESC, l.valid, l.descRate);
        case 1: return st(on && l.mode == LP_MODE_HOVR, l.valid, l.hovrAlt);
        case 2: return st(((l.flags & LND_BRAKE_ARMED) || (on && l.mode == LP_MODE_BRAKE)) ? 1 : 0, l.valid, l.ignitionAlt);
        case 3: return st(l.entry ? 1 : 0, l.valid, l.entryAoa);
        case 4: return st((l.flags & LND_ATT_VERT) ? 1 : 0, false, 0, (l.flags & LND_ATT_VERT) ? "VERT" : "RETR");
        case 5: return st(-1, l.valid, l.twr);
        case 6: return st(-1, l.valid, l.margin);
        case 7: return st(-1, l.valid, l.entryRoll);
      }
      break;
    }
    case 81: {
      const AircraftFrame &a = f.aircraft;
      switch (row) {
        case 0:  return st(a.pitchMode == HP_PITCH_ATT, a.valid, a.att);
        case 1:  return st(a.pitchMode == HP_PITCH_AOA, a.valid, a.aoa);
        case 2:  return st(a.pitchMode == HP_PITCH_VS,  a.valid, a.vs);
        case 3:  return st(a.pitchMode == HP_PITCH_ALT, a.valid, a.alt);
        case 4:  return st(a.pitchMode == HP_PITCH_GS,  a.valid, a.gs);
        case 5:  return st(a.latMode == HP_LAT_ROLL, a.valid, a.roll);
        case 6:  return st(a.latMode == HP_LAT_HDG,  a.valid, a.hdg);
        case 7:  return st(a.latMode == HP_LAT_NAV);
        case 8:  return st(a.thrMode == HP_THR_IAS,  a.valid, a.ias);
        case 9:  return st(a.thrMode == HP_THR_MACH, a.valid, a.mach);
        case 10: return st(-1);
      }
      break;
    }
    case 91: {
      const RoverFrame &r = f.rover;
      switch (row) {
        case 0: return st((r.flags & ROV_CRUISE) ? 1 : 0, r.valid, r.cruise);
        case 1: return st((r.flags & ROV_RHDG) ? 1 : 0, r.valid, r.hdg);
        case 2: return st((r.flags & ROV_RTGT) ? 1 : 0);
        case 3: return st((r.flags & ROV_FOLLOW) ? 1 : 0, r.valid, r.followRange);
        case 4: return st(-1, r.valid, r.maxSpeed);
        case 5: return st(-1, r.valid, r.maxSlope);
        case 6: return st(-1, r.valid, r.maxRoll);
        case 7: return st(-1, r.valid, r.stopDist);
      }
      break;
    }
  }
  return st(-1);
}

/*-------------------------------------------------------------------------------------
  Entries
-------------------------------------------------------------------------------------*/
static float entryValue(const RowDef *d) { return (float)((double)g_digits / pow10i(d->dec) * (g_neg ? -1 : 1)); }

void dskyFormatValue(const RowDef *d, float v, char *buf, uint8_t n) {
  if (!d) { snprintf(buf, n, "-"); return; }
  snprintf(buf, n, "%.*f", d->dec, (double)v);
}

static void refreshEntryText() {
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  if (!g_v.entryOpen || !d) { g_v.entryText[0] = 0; return; }
  char num[16];
  snprintf(num, sizeof num, "%.*f", d->dec, (double)g_digits / pow10i(d->dec));
  snprintf(g_v.entryText, sizeof g_v.entryText, "%s%s", g_neg ? "-" : (d->sign ? "+" : ""), num);
}

static void entrySet(const RowDef *d, float v) {
  g_neg = v < 0;
  g_digits = (uint64_t)llround(fabs((double)v) * pow10i(d->dec));
  g_nd = 0; for (uint64_t t = g_digits; t; t /= 10) g_nd++;
  refreshEntryText();
}

static void entryOpen(const RowDef *d) {
  g_v.entryOpen = true; g_v.entryBad = false;
  g_digits = 0; g_nd = 0; g_neg = false;
  refreshEntryText();
  (void)d;
}

static void closeEntries() {
  g_v.entryOpen = g_v.entryBad = false;
  g_v.progOpen = g_v.nounOpen = false;
  g_v.progN = g_v.nounN = 0;
  g_digits = 0; g_nd = 0; g_neg = false;
  g_v.entryText[0] = 0;
}

/*-------------------------------------------------------------------------------------
  Commands
-------------------------------------------------------------------------------------*/
static bool send(uint8_t op, float v) {
  if (g_v.masterSilent || !extQueueCommand(op, v)) { oprErr(); return false; }
  return true;
}

static uint8_t g_prevProg;                 // the page before (V34, 0.11.0)

static void setProgram(uint8_t id) {
  closeEntries();
  if (id != g_v.program) g_prevProg = g_v.program;
  if (g_v.program == 30 && id != 30) g_circAt = 0;     // leaving the page: the choice follows the rule again
  if (g_v.program == 35 && id != 35) g_matchAt = 0;
  g_hl[pageIndex(g_v.program)] = g_v.highlight;
  g_v.program = id;
  const Page *p = cur();
  g_v.rowCount = id == 1 ? clRows() : id == 2 ? recRows() : p->count;
  g_v.highlight = g_hl[pageIndex(id)];
  if (g_v.highlight >= g_v.rowCount) g_v.highlight = 0;
}

static void moveHighlight(int d) {
  int h = (int)g_v.highlight + d;
  if (h < 0) h = 0;
  if (h >= g_v.rowCount) h = g_v.rowCount - 1;
  g_v.highlight = (uint8_t)h;
}

static void pending(int8_t want) {
  g_v.pendingRow = (int8_t)g_v.highlight; g_v.pendingProg = g_pendProg = g_v.program; g_pendWant = want; g_pendMs = millis();
}

// P01: PRO or ENTR on the index opens a list; PRO on a list ticks, marks N/A or clears
// it; ENTR on its last row is RESET LIST; PAGE goes back to the index
static void clOpenRow(uint8_t row) {
  g_clIndexHl = row;
  clOpen(row);
  g_v.highlight = 0; g_v.top = 0;
  syncRows();
}
static void clBack() {
  if (clOpenList() < 0) return;
  clClose();
  syncRows();
  g_v.highlight = g_clIndexHl < g_v.rowCount ? g_clIndexHl : 0;
  g_v.top = 0;
}
static void clKey(bool entr) {
  uint8_t row = g_v.highlight;
  if (clOpenList() < 0) { if (row < clListCount()) clOpenRow(row); else oprErr(); return; }
  if (!(entr ? clEntr(row) : clPro(row))) oprErr();
}

// CIRC AT and MATCH AT (§2.2, §3.4): PRO flips, unless the burn is armed (frozen) or the
// other cannot be chosen (OPR ERR, and the banner says why)
static void flipChoice() {
  const ProgRdv &g = progRdv();
  if (g_v.program == 30) {
    if (burnArmed(BP_MODE_CIRC)) { oprErr(); return; }
    uint8_t to = dskyCircAt() == 1 ? 2 : 1;
    if (to == 2 && g.circOk && !g.peOk) { oprErr(); raiseReason(HP_REASON_PE_ATMO, 30); return; }
    if (to == 1 && g.circOk && !g.apOk) { oprErr(); raiseReason(HP_REASON_NO_AP, 30); return; }
    g_circAt = to;
  } else {
    if (burnArmed(BP_MODE_MATCH)) { oprErr(); return; }
    g_matchAt = dskyMatchAt() == 1 ? 2 : 1;
  }
}

// A burn on P30 or P35: PRO arms with the choice in the payload, or disarms (payload 0).
// FAR and MATCH FIRST ask with a flashing request (0.11.0: V50 N54, V50 N90; the answer
// comes back through dskyAnswer); over 5° TRANSFER is refused here (§11.3).
static void armBurn(const RowDef *d, const RowState &s) {
  const ProgRdv &g = progRdv();
  if (s.engaged == 1) { if (send(d->proOp, 0.0f)) pending(0); return; }
  float payload = 1.0f;
  uint8_t ask = RQ_NONE;
  switch (d->proOp) {
    case 0x45: {
      uint8_t at = dskyCircAt();
      if (g.circOk && at == 2 && !g.peOk) { oprErr(); raiseReason(HP_REASON_PE_ATMO, 30); return; }
      if (g.circOk && at == 1 && !g.apOk) { oprErr(); raiseReason(HP_REASON_NO_AP, 30); return; }
      payload = at;
      break;
    }
    case 0x46: payload = dskyMatchAt(); break;
    case 0x47: if (g.killOk && g.killFar && !g.killOpening) ask = RQ_FAR; break;
    case 0x62:
      if (g.planeOk && g.relInc > 5.0f) { oprErr(); raiseReason(HP_REASON_MATCH_FIRST, 35); return; }
      if (g.planeOk && g.relInc > 0.5f) ask = RQ_MATCH_FIRST;
      break;
  }
  if (ask) { if (!vbRequest(ask, g_v.program, (int8_t)g_v.highlight)) oprErr(); return; }
  if (!send(d->proOp, payload)) return;
  pending(1);
  g_v.highlight = ROW_EXEC;                             // to N09 EXEC
}

// The answer to FAR or MATCH FIRST (verbs.cpp): yes arms it confirmed (payload 2)
void dskyAnswer(uint8_t rq, bool yes, uint8_t prog, int8_t row) {
  if (!yes || row < 0) return;
  const RowDef *d = dskyRow(prog, (uint8_t)row);
  if (!d || (rq == RQ_FAR && d->proOp != 0x47) || (rq == RQ_MATCH_FIRST && d->proOp != 0x62)) return;
  if (!send(d->proOp, 2.0f)) return;
  g_v.pendingRow = row; g_v.pendingProg = g_pendProg = prog; g_pendWant = 1; g_pendMs = millis();
  if (g_v.program == prog && !g_v.entryOpen) g_v.highlight = ROW_EXEC;
}
bool dskyBusy() { return g_v.entryOpen || g_v.progOpen || g_v.nounOpen; }
void dskyBack() { if (pageOf(g_prevProg) && g_prevProg != g_v.program) setProgram(g_prevProg); }
void dskyOpenChecklist(uint8_t list) {
  if (g_v.program != 1) setProgram(1);
  if (clOpenList() >= 0) clBack();
  if (list < clListCount()) clOpenRow(list);
}

static void doPro() {
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  if (!d) return;
  if (g_v.entryOpen) { oprErr(); return; }
  if (g_v.program == 1) { clKey(false); return; }
  if (g_v.program == 2) return;                                  // P02: PRO does nothing (design §2)
  if (d->kind == RK_PROGRAM) { setProgram(P00_PROGRAM[g_v.highlight]); return; }
  if (d->kind == RK_DATA) { oprErr(); return; }
  if (d->proOp == OP_LOCAL) { progPro(g_v.program, g_v.highlight); return; }
  if (d->proOp == OP_CHOICE) { flipChoice(); return; }
  RowState s = dskyRowState(g_v.program, g_v.highlight);
  if ((g_v.program == 30 || g_v.program == 35) && d->kind == RK_ARM) { armBurn(d, s); return; }
  switch (d->kind) {
    case RK_SETTING:
      oprErr();
      return;
    case RK_TOGGLE:
      if (send(d->proOp, s.engaged ? 0.0f : 1.0f)) pending(s.engaged ? 0 : 1);
      return;
    case RK_ACTION:
      if (g_v.program == 11) {                            // P11 ARM: arm / disarm
        if (send(s.engaged ? OP_DISARM : d->proOp, 1.0f)) pending(s.engaged ? 0 : 1);
      } else {
        send(d->proOp, 1.0f);                              // EXEC, LVL
      }
      return;
    case RK_MODE:
    case RK_ARM: {
      if (g_v.program == 11) {                            // P11 ROLL: on at the set angle, off as 1e9
        float angle = apFrames().ascent.valid ? apFrames().ascent.roll : 0.0f;
        if (send(d->proOp, s.engaged ? ROLL_OFF : angle)) pending(s.engaged ? 0 : 1);
        return;
      }
      bool arming = !s.engaged;
      if (!send(d->proOp, arming ? 1.0f : 0.0f)) return;
      pending(arming ? 1 : 0);
      return;
    }
  }
}

static void doEntr() {
  if (g_v.progOpen) {
    uint8_t n = g_v.progN;
    uint8_t id = (uint8_t)(g_v.progDigits[0] * 10 + g_v.progDigits[1]);
    g_v.progOpen = false; g_v.progN = 0;
    if (n == 0) { setProgram(0); return; }
    if (n == 2 && pageOf(id)) { setProgram(id); return; }
    oprErr();
    return;
  }
  if (g_v.nounOpen) { oprErr(); return; }                 // NOUN takes two digits, no ENTR
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  if (!d) return;
  if (!g_v.entryOpen) {
    if (d->kind == RK_PROGRAM) setProgram(P00_PROGRAM[g_v.highlight]);
    else if (g_v.program == 1) clKey(true);
    return;
  }
  if (d->setOp == OP_LOCAL) {                           // an expansion program's input: kept here
    float lv = entryValue(d);
    float leps = 0.5f / pow10i(d->dec);
    if (lv < d->lo - leps * 0.01f || lv > d->hi + leps * 0.01f) { g_v.entryBad = true; oprErr(); return; }
    progSet(g_v.program, g_v.highlight, lv);
    g_v.entryOpen = false; g_v.entryBad = false; g_v.entryText[0] = 0;
    return;
  }
  if (g_v.masterSilent) { oprErr(); return; }
  if ((g_v.program == 30 || g_v.program == 35) && apFrames().orbital.phase == BP_PHASE_BURN) { oprErr(); return; }
  float v = entryValue(d);
  float eps = 0.5f / pow10i(d->dec);
  if (v < d->lo - eps * 0.01f || v > d->hi + eps * 0.01f) { g_v.entryBad = true; oprErr(); return; }
  if (!send(d->setOp, v)) return;
  g_v.sentRow = (int8_t)g_v.highlight; g_v.sentProg = g_sentProg = g_v.program; g_v.sentValue = v; g_sentMs = millis();
  g_v.entryOpen = false; g_v.entryBad = false; g_v.entryText[0] = 0;
}

static void doDigit(int dg) {
  if (g_v.progOpen) {
    if (g_v.progN >= 2) { oprErr(); return; }
    g_v.progDigits[g_v.progN++] = (uint8_t)dg;
    return;
  }
  if (g_v.nounOpen) {
    g_v.nounDigits[g_v.nounN++] = (uint8_t)dg;
    if (g_v.nounN == 2) {
      int row = g_v.nounDigits[0] * 10 + g_v.nounDigits[1];
      g_v.nounOpen = false; g_v.nounN = 0;
      if (row >= 1 && row <= g_v.rowCount) g_v.highlight = (uint8_t)(row - 1);
      else oprErr();
    }
    return;
  }
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  if (!takesValue(d)) { oprErr(); return; }
  if (!g_v.entryOpen) entryOpen(d);
  if (g_v.entryBad) { oprErr(); return; }                  // CLR or KEY REL first
  if (g_nd >= maxDigits(d)) { oprErr(); return; }
  g_digits = g_digits * 10 + (uint64_t)dg;
  if (g_digits) g_nd++;
  refreshEntryText();
}

static void doSign(bool neg) {
  if (g_v.progOpen || g_v.nounOpen) { oprErr(); return; }
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  if (!takesValue(d) || !d->sign) { oprErr(); return; }
  if (!g_v.entryOpen) entryOpen(d);
  g_neg = neg;
  refreshEntryText();
}

static void doEncoder(int dir) {
  if (g_v.progOpen || g_v.nounOpen) return;
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  if (!g_v.entryOpen || !d) { moveHighlight(dir); return; }
  if (g_v.entryBad) return;
  float v = entryValue(d) + dir * d->step;
  if (d->wrap) { float span = d->hi - d->lo + d->step; if (v > d->hi) v -= span; if (v < d->lo) v += span; }
  if (v > d->hi) v = d->hi;
  if (v < d->lo) v = d->lo;
  entrySet(d, v);
}

static void doEncPush() {
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  if (g_v.entryOpen || g_v.progOpen || !takesValue(d)) { doEntr(); return; }
  if (g_v.nounOpen) return;
  RowState s = dskyRowState(g_v.program, g_v.highlight);
  entryOpen(d);
  float v = s.hasValue ? s.value : 0.0f;
  if (v < d->lo) v = d->lo;
  if (v > d->hi) v = d->hi;
  entrySet(d, v);
}

void dskyGoProgram(uint8_t id) { if (pageOf(id)) setProgram(id); }
void dskyCloseMenu() { g_v.menu = false; }

void dskyTapRow(uint8_t row) {
  if (g_v.entryOpen || g_v.progOpen || g_v.nounOpen) return;   // a tap never abandons typing
  if (row < g_v.rowCount) g_v.highlight = row;
  if (g_v.program == 2 && recView() == RV_EVENTS) g_recFollow = g_v.highlight + 1 >= g_v.rowCount;
}

void dskyKey(uint8_t k) {
  // The menu covers the page: any key but MENU closes it, then does its own work
  if (g_v.menu && k != K_MENU) g_v.menu = false;
  syncRows();
  if (vbKey(k)) return;                              // 0.11.0: VERB, its noun, a request, a verb owning the keys
  int dg = keyDigit(k);
  if (dg >= 0) { doDigit(dg); return; }
  switch (k) {
    case K_PROG:   closeEntries(); g_v.progOpen = true; g_v.progN = 0; break;
    case K_NOUN:   if (g_v.entryOpen || g_v.progOpen) { oprErr(); break; }
                   g_v.nounOpen = true; g_v.nounN = 0; break;
    case K_ENTR:   doEntr(); break;
    case K_PRO:    if (g_v.progOpen || g_v.nounOpen) { oprErr(); break; }
                   doPro(); break;
    case K_PLUS:   doSign(false); break;
    case K_MINUS:  doSign(true); break;
    case K_CLR:    if (g_v.entryOpen) { g_digits = 0; g_nd = 0; g_v.entryBad = false; refreshEntryText(); }
                   else if (g_v.progOpen) g_v.progN = 0;
                   else if (g_v.nounOpen) g_v.nounN = 0;
                   break;
    case K_KEYREL: closeEntries(); break;
    case K_RSET:   g_v.oprErr = false; g_v.refused = false; g_v.reason = 0; clRset(); vbRset(); break;
    case K_MARK:   if (g_v.program == 91) { if (send(OP_MARK, 0.0f)) recMark(); }
                   else if (g_v.program == 20) progMark(20);
                   break;
    case K_INFO:   g_v.info = !g_v.info; break;
    case K_MENU:   g_v.menu = !g_v.menu; break;
    case K_PAGE:   if (g_v.program == 1 && clOpenList() >= 0) clBack();   // P01: a list back to the index
                   else if (g_v.program == 2 && !g_v.entryOpen) {      // P02: the next view
                     g_recHl[recView()] = g_v.highlight;
                     recNextView();
                     g_v.highlight = g_recHl[recView()]; g_v.top = 0;
                     if (recView() == RV_EVENTS) g_recFollow = true;
                     syncRows();
                   }
                   break;                                      // autopilot pages have one view
    case K_HOLD:   if (progIs(g_v.program)) progHold(g_v.program); break;   // freezes an expansion program's values
    case K_ENC_CW:  doEncoder(1); break;
    case K_ENC_CCW: doEncoder(-1); break;
    case K_ENC_PUSH: if (g_v.program == 2) { if (recView() == RV_GRAPHS) recToggleRecent(); }   // whole flight / last 10 min
                     else doEncPush();
                     break;
  }
  if (g_v.program == 2 && recView() == RV_EVENTS) g_recFollow = g_v.highlight + 1 >= g_v.rowCount;
}

/*-------------------------------------------------------------------------------------
  Echoes, timeouts and the key lights (§7.6.5)
-------------------------------------------------------------------------------------*/
static const Rgb OFF = { 0, 0, 0 }, WHITE = { 200, 200, 200 }, DIM = { 30, 30, 30 },
                 GREEN = { 0, 220, 0 }, CYAN = { 0, 200, 200 }, AMBER = { 255, 120, 0 };

static void lights() {
  bool flashOn = (millis() / FLASH_HALF_MS) % 2 == 0;
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  RowState s = dskyRowState(g_v.program, g_v.highlight);
  bool val = takesValue(d) && !g_v.progOpen && !g_v.nounOpen;
  bool typing = g_v.progOpen || g_v.nounOpen;
  for (uint8_t k = 0; k < KEY_COUNT; k++) ledsSet(k, OFF);
  // PRO
  Rgb pro = OFF;
  if (g_v.pendingRow == (int8_t)g_v.highlight && g_pendProg == g_v.program) pro = CYAN;
  else if (d && d->kind == RK_PROGRAM) pro = WHITE;
  else if (g_v.program == 1 && d) pro = WHITE;
  else if (d && (d->kind == RK_MODE || d->kind == RK_ARM) && s.engaged == 1) pro = GREEN;
  else if (d && d->kind != RK_SETTING && d->kind != RK_DATA) pro = WHITE;
  const VerbView &vb = vbView();
  if (vb.request) pro = flashOn ? AMBER : OFF;                 // 0.11.0: PRO answers the request
  else if (vb.owns) pro = (vb.verb == 26 || vb.verb == 27 || vb.verb == 28 || vb.verb == 29 || vb.verb == 38 || vb.verb == 55) ? WHITE : OFF;
  ledsSet(K_PRO, pro);
  if (g_v.entryOpen) ledsSet(K_ENTR, AMBER);
  if (g_v.program == 1) {
    int8_t l = clOpenList();
    if (l < 0 || g_v.highlight == clRows() - 1) ledsSet(K_ENTR, WHITE);   // opens a list, or RESET LIST
    if (l >= 0) ledsSet(K_PAGE, WHITE);
  }
  if (g_v.program == 2) ledsSet(K_PAGE, WHITE);                  // P02: the next view
  for (uint8_t k : { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 }) if (val || typing) ledsSet(k, WHITE);
  if (val && d->sign) { ledsSet(K_PLUS, WHITE); ledsSet(K_MINUS, WHITE); }
  if (g_v.entryOpen || typing) { ledsSet(K_CLR, WHITE); ledsSet(K_KEYREL, WHITE); }
  if ((g_v.oprErr || g_v.refused || g_v.reason || clCautionLit()) && flashOn) ledsSet(K_RSET, AMBER);
  if (g_v.progOpen && flashOn) ledsSet(K_PROG, WHITE);
  else if (!g_v.progOpen && clCautionLit()) ledsSet(K_PROG, AMBER);    // a checklist caution (E-42 §6)
  if (g_v.nounOpen && flashOn) ledsSet(K_NOUN, WHITE);
  // VERB (0.11.0): flashing while typed, its NOUN too; white while a verb runs; amber flashing with a request
  if (vb.verbOpen || vb.nounOpen) {
    if (flashOn) ledsSet(vb.nounOpen ? K_NOUN : K_VERB, WHITE);
    for (uint8_t k : { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 }) ledsSet(k, WHITE);
    ledsSet(K_ENTR, WHITE); ledsSet(K_CLR, WHITE); ledsSet(K_KEYREL, WHITE);
    if (!vb.nounOpen) ledsSet(K_NOUN, WHITE);
  } else if (vb.request) ledsSet(K_VERB, flashOn ? AMBER : OFF);
  else ledsSet(K_VERB, vb.verb ? WHITE : DIM);
  if (vb.owns) { ledsSet(K_KEYREL, WHITE); if (vb.verb != 5 && vb.verb != 91 && vb.verb != 28) { for (uint8_t k : { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 }) ledsSet(k, WHITE); ledsSet(K_ENTR, WHITE); ledsSet(K_CLR, WHITE); } }
  if (g_v.program == 91 || g_v.program == 20) ledsSet(K_MARK, WHITE);
  if (progIs(g_v.program)) ledsSet(K_HOLD, progHeld(g_v.program) ? GREEN : WHITE);
  ledsSet(K_MENU, g_v.menu ? WHITE : DIM);
  ledsSet(K_INFO, DIM);
  if (menuLampTest()) for (uint8_t k = 0; k < KEY_COUNT; k++) ledsSet(k, { 255, 255, 255 });
  int8_t lk = vbLampKey();                                   // V35: all white, then each key in turn
  if (lk == -1) for (uint8_t k = 0; k < KEY_COUNT; k++) ledsSet(k, { 255, 255, 255 });
  else if (lk >= 0) for (uint8_t k = 0; k < KEY_COUNT; k++) ledsSet(k, k == lk ? Rgb{ 255, 255, 255 } : OFF);
}

// The choices' lifetimes (§2.2, §3.4), the confirmation's window, and TRANSFER's hand-over
// to KILL REL (§11.4: the highlight to EXEC)
static void watchChoices(uint32_t now) {
  const OrbitalFrame &o = apFrames().orbital;
  if (burnArmed(BP_MODE_KILL)) vbCancel(RQ_FAR);         // the thing asked about went (§5)
  if (burnArmed(BP_MODE_TRANSFER) || !progRdv().planeOk) vbCancel(RQ_MATCH_FIRST);
  if (burnArmed(BP_MODE_CIRC)) { if (o.phase >= BP_PHASE_BURN) g_circRan = true; }
  else if (g_circRan) { g_circRan = false; g_circAt = 0; }
  if (burnArmed(BP_MODE_MATCH)) { if (o.phase >= BP_PHASE_BURN) g_matchRan = true; }
  else if (g_matchRan) { g_matchRan = false; g_matchAt = 0; }
  const KspData &k = ksp();
  char key[48]; snprintf(key, sizeof key, "%s|%lu", k.vesselName, (unsigned long)k.nameRx);
  if (strcmp(key, g_vesselKey)) { snprintf(g_vesselKey, sizeof g_vesselKey, "%s", key); g_circAt = g_matchAt = 0; }
  bool kx = burnArmed(BP_MODE_KILL) && (o.flags2 & ORB2_KILL_BY_XFER);
  if (kx && !g_killXfer && g_v.program == 35 && !g_v.entryOpen) g_v.highlight = ROW_EXEC;
  g_killXfer = kx;
}

// AUTO PROG (0.11.0, owner 2026-12-28; off by default): an autopilot page follows its
// autopilot, as the Shuttle's major modes did. Held while anything is being typed.
static bool    g_ascWas, g_grndWas, g_advSeen;
static uint8_t g_advance;
static void watchAdvance() {
  const ApFrames &f = apFrames();
  const KspData &k = ksp();
  bool asc = f.summary.valid && (f.summary.ascent & ASC_ARMED);
  bool grnd = k.connected && k.flightScene && (k.situation & 0x03);       // LANDED, SPLASHED
  if (g_advSeen) {
    if (g_v.program == 11 && g_ascWas && !asc && (f.orbital.flags & ORB_ARMED)) g_advance = 30;
    if (g_v.program == 63 && !g_grndWas && grnd) g_advance = 23;
  }
  g_ascWas = asc; g_grndWas = grnd; g_advSeen = true;
  if (!settings().autoProg) { g_advance = 0; return; }
  if (g_advance && !dskyBusy() && !vbTyping() && !vbView().owns) { setProgram(g_advance); g_advance = 0; }
}

void dskyService() {
  uint32_t now = millis();
  g_v.masterSilent = extMasterSilent();
  watchReasons(now);
  watchChoices(now);
  watchAdvance();
  if (g_v.pendingRow >= 0) {
    RowState s = dskyRowState(g_pendProg, (uint8_t)g_v.pendingRow);
    if (s.engaged == g_pendWant) g_v.pendingRow = -1;
    else if (now - g_pendMs >= ECHO_TIMEOUT_MS) { g_v.pendingRow = -1; g_v.refused = true; }
  }
  if (g_v.sentRow >= 0) {
    const RowDef *d = dskyRow(g_sentProg, (uint8_t)g_v.sentRow);
    RowState s = dskyRowState(g_sentProg, (uint8_t)g_v.sentRow);
    float tol = 0.5f / pow10i(d->dec) + fabsf(g_v.sentValue) * 1e-6f;
    if (s.hasValue && fabsf(s.value - g_v.sentValue) <= tol) g_v.sentRow = -1;
    else if (now - g_sentMs >= ECHO_TIMEOUT_MS) { g_v.sentRow = -1; g_v.refused = true; }
  }
  lights();
}

void dskyInit() {
  memset(&g_v, 0, sizeof g_v);
  memset(g_hl, 0, sizeof g_hl);
  memset(g_reasonSeen, 0, sizeof g_reasonSeen);
  g_v.pendingRow = g_v.sentRow = -1;
  g_v.confirmRow = -1;
  g_prevProg = 0; g_ascWas = g_grndWas = g_advSeen = false; g_advance = 0;
  g_circAt = g_matchAt = 0; g_circRan = g_matchRan = g_killXfer = false; g_vesselKey[0] = 0;
  g_v.program = 0;
  g_v.rowCount = PAGES[0].count;
  closeEntries();
}

/*-------------------------------------------------------------------------------------
  The page as text, for the console until the display pages are drawn
-------------------------------------------------------------------------------------*/
static void clDump(void (*line)(const char *)) {
  char b[128];
  int8_t l = clOpenList();
  if (l < 0) {
    snprintf(b, sizeof b, "P01 CHECKLIST  N%02u%s", g_v.highlight + 1, g_v.oprErr ? "  OPR ERR" : ""); line(b);
    for (uint8_t i = 0; i < clListCount(); i++) {
      uint8_t done, cnt; clCounts(i, done, cnt);
      const ClList *c = clList(i);
      snprintf(b, sizeof b, "%c N%02u %-15s %u/%u  %s%s%s", i == g_v.highlight ? '>' : ' ', i + 1, c->name, done, cnt, c->section,
               c->follows[0] ? "  after " : "", c->follows);
      line(b);
    }
    return;
  }
  const ClList *c = clList((uint8_t)l);
  uint8_t done, cnt; clCounts((uint8_t)l, done, cnt);
  snprintf(b, sizeof b, "P01 %s  %s  %u OF %u DONE  N%02u%s", c->name, c->section, done, cnt, g_v.highlight + 1, g_v.oprErr ? "  OPR ERR" : ""); line(b);
  static const char *const ST[] = { "DONE", "OPEN", "AS REQ", "CHECK", "TICKED", "N/A", "" };
  for (uint8_t i = 0; i < c->count; i++) {
    char now[24]; ClState s = clItemState((uint8_t)l, i, now, sizeof now);
    const ClItem &it = c->items[i];
    snprintf(b, sizeof b, "%c N%02u %-8s %-16s %-22s %-14s %s%s", i == g_v.highlight ? '>' : ' ', i + 1, it.loc, it.control,
             it.wantShort, now, ST[s], (it.flags & CLF_PREV) ? "  prev" : "");
    line(b);
  }
  snprintf(b, sizeof b, "%c N%02u RESET LIST", g_v.highlight == c->count ? '>' : ' ', c->count + 1); line(b);
}

void dskyDump(void (*line)(const char *)) {
  if (g_v.program == 1) { clDump(line); return; }
  if (g_v.program == 2) { recDump(line); return; }
  char b[112];
  const Page *p = cur();
  char prog[8], noun[8];
  if (g_v.progOpen) snprintf(prog, sizeof prog, "P%c%c_", g_v.progN > 0 ? '0' + g_v.progDigits[0] : '_', g_v.progN > 1 ? '0' + g_v.progDigits[1] : '_');
  else snprintf(prog, sizeof prog, "P%02u", p->id);
  if (g_v.nounOpen) snprintf(noun, sizeof noun, "N%c%c", g_v.nounN > 0 ? '0' + g_v.nounDigits[0] : '_', '_');
  else snprintf(noun, sizeof noun, "N%02u", g_v.highlight + 1);
  snprintf(b, sizeof b, "%s %-8s %s%s%s%s%s", prog, p->name, noun, g_v.oprErr ? "  OPR ERR" : "",
           g_v.refused ? "  REFUSED" : "", g_v.masterSilent ? "  MASTER SILENT" : "", g_v.entryOpen ? "  [entry]" : "");
  line(b);
  for (uint8_t r = 0; r < p->count; r++) {
    const RowDef *d = &p->rows[r];
    RowState s = dskyRowState(p->id, r);
    char val[48] = "";
    if (g_v.entryOpen && r == g_v.highlight) snprintf(val, sizeof val, "%s%s", g_v.entryText, g_v.entryBad ? " !" : "_");
    else if (g_v.sentRow == (int8_t)r && g_sentProg == p->id) { dskyFormatValue(d, g_v.sentValue, val, sizeof val); strncat(val, " (sent)", sizeof val - strlen(val) - 1); }
    else if (d->kind == RK_DATA) progValueText(p->id, r, val, sizeof val);
    else if (s.note[0]) snprintf(val, sizeof val, "%s%s%s", s.text ? s.text : "", s.text ? " " : "", s.note);
    else if (s.text) snprintf(val, sizeof val, "%s", s.text);
    else if (s.hasValue && d->kind != RK_PROGRAM) dskyFormatValue(d, s.value, val, sizeof val);
    const char *mark = s.engaged == 1 ? "ON " : (s.engaged == 0 ? "off" : "   ");
    if (g_v.pendingRow == (int8_t)r && g_pendProg == p->id) mark = "...";
    snprintf(b, sizeof b, "%c N%02u %-10s %s %s %s", r == g_v.highlight ? '>' : ' ', r + 1, d->name, mark, val,
             d->kind == RK_DATA ? "" : d->units);
    line(b);
  }
}
