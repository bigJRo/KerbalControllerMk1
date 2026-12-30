/***************************************************************************************
   dsky.cpp — the keypad's logic (Expansion_Interface_Design.md §3, §6, accepted by the
   owner on 2026-12-29; E-47; Expansion_Module_Spec.md §7.6 for the pages). 0.12.0.

   OPS (§3.2): OPS nn PRO changes program; OPS PRO goes to OPS 0, the index. The OPS
   programs are 0 index, 1 CHECKLIST, 2 RECORDER, 11 ASCENT, 30 ORBITAL, 35 RENDEZVOUS,
   63 LANDING, 81 AIRCRAFT, 91 ROVER. An unknown number is ERR. The expansion never
   changes program by itself (but for AUTO PROG, off by default).

   SPEC (§3.3): SPEC nn PRO puts a page over the OPS page; RESUME goes back to it with
   its highlight as it was. The data programs (20–24, 40–42) are SPECs, and so are
   specs.cpp's pages (26, 27, 28, 55, 91, 98, 99).

   ITEM (§3.4): ITEM n +value EXEC sets row n (− for a negative value on a signed row);
   ITEM n EXEC does its action; ITEM n +v1 +v2 … EXEC sets rows n, n+1, … and ++ skips
   a row. Values are typed as written, with the point: more decimals than the row has, a
   point on a whole-number row, or − on an unsigned row is ERR, as is a number too long
   for the row's range. Out-of-range values are refused at EXEC, not clamped. The
   encoder: a turn moves the highlight (ITEM n then a turn: to row n) or steps an open
   value; a push opens ITEM n +current, or sends the open entry.

   The scratch pad (§3.1): everything keyed shows on the banner's bottom line, white while
   keyed and grey once sent until the next keystroke; the initiator's key flashes. A
   keystroke that cannot stand is shown and flashes ERR; CLEAR takes it off, RESUME
   abandons. CLEAR deletes the last keystroke; on an empty pad it clears ERR.

   EXEC alone (§3.5) does the highlighted row's action: engage or disengage, arm or
   disarm a burn, flip a toggle, act. Arming a P30 or P35 burn moves the highlight to
   row 9 EXEC, and EXEC flashes while the burn waits for its commit. PRO (§3.6) finishes
   OPS and SPEC, and answers yes to a request; it has no meaning on a row. RESUME goes
   back one step: the entry, then a request (no), then the SPEC.

   An action shows pending until the master's frame shows the new state; none within
   ECHO_TIMEOUT_MS is REFUSED, which is also a fault message (§4.4), as is every
   disconnect or refusal reason in the master's frames. MSG RESET clears REFUSED.

   0.10.0 (Expansion_Autopilot_Modes.md §2, §3, §5, §11): P30 CIRC and CIRC AT; P35
   RENDEZVOUS with MATCH, MATCH AT, TRANSFER and KILL REL. CIRC AT and MATCH AT are
   kept here: they start at the rule's pick (in amber) and follow it until flipped, then
   stay until the burn is disarmed after it ran, the program is left or the vessel
   changes. KILL REL past 1/8 of an orbit and TRANSFER over 0.5° ask first (requests).

   Commands are refused (ERR) while the master is silent or the queue is full.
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
#include "specs.h"
#include "settings.h"
#include "seq_list.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*-------------------------------------------------------------------------------------
  The pages (§7.6.4)
-------------------------------------------------------------------------------------*/
#define IDX(n) { n, RK_PROGRAM, 0, 0, 0, false, 0, 0, 0, "", false }
static const RowDef P00[] = {      // 0.12.0: the OPS programs, then the SPECs (design §3.2, §3.3)
  IDX("ASCENT"), IDX("SPACEPLANE"), IDX("ORBITAL"), IDX("RENDEZVOUS"), IDX("LANDING"), IDX("AIRCRAFT"), IDX("TAKEOFF & LANDING"), IDX("ROVER"), IDX("POINTING"),
  IDX("CHECKLIST"), IDX("RECORDER"), IDX("SEQUENCER"),
  IDX("ORBIT DATA"), IDX("MANEUVER"), IDX("ENTRY"), IDX("SURFACE"), IDX("DELTA-V"), IDX("DAP"), IDX("ACTION GROUPS"),
  IDX("KEYS"), IDX("CAMERA"), IDX("TRANSFER"), IDX("TARGET"), IDX("PLANE CHANGE"), IDX("WARP"),
  IDX("VERSIONS"), IDX("SYS SUMM"), IDX("FAULT SUMM"),
};
#undef IDX
static const uint8_t P00_PROGRAM[] = { 11, 12, 30, 35, 63, 81, 82, 91, 31, 1, 2, 3, 20, 21, 22, 23, 24, SPEC_BASE + 25, SPEC_BASE + 26, SPEC_BASE + 27,
                                       SPEC_BASE + 28, 40, 41, 42, SPEC_BASE + 55, SPEC_BASE + 91, SPEC_BASE + 98, SPEC_BASE + 99 };
static const uint8_t P00_COUNT = sizeof P00_PROGRAM;
static const uint8_t P00_AUTOPILOTS = 9;      // the rows before the expansion's own pages (POINTING, 0.13.0)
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
  // The launch window (0.16.0, E-37; Expansion_Autopilot_Modes.md §9.4): EXEC on WINDOW steps
  // OFF -> PLANE -> PHASE -> OFF; WIN AT flips to the other side and back to the nearer
  { "WINDOW", RK_MODE,    0, 0,      0, false, 0,    0x3B, 0,    "s",  false },
  { "WIN AT", RK_MODE,    0, 0,      0, false, 0,    0x3B, 0,    "",   false },
  { "PHASE",  RK_SETTING, -180, 180, 0, true,  1,    0,    0x3E, "deg", true },
  { "LEAD",   RK_SETTING, -300, 300, 0, true,  5,    0,    0x3C, "s",  false },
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
  { "AUTO CHUTE", RK_MODE, 100, 5000, 0, false, 50, 0x54, 0x56, "m",   false },   // 0.14.0 (E-39): MAIN AT
  { "AUTO GEAR",  RK_MODE, 20, 2000,  0, false, 10, 0x55, 0x57, "m",   false },   // GEAR AT
  { "TGT",        RK_MODE, 1, 50,      0, false, 1,  0x5F, 0x61, "m/s", false },   // APPR SPD (0.15.0, E-36): EXEC steps OFF, ON, BESIDE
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
// OPS 12 SPACEPLANE (0.18.0, E-45; Expansion_Autopilot_Modes.md §7.7): the ascent autopilot's
// second profile, from the runway. TGT Ap and INC are P11's own; ARM is 0x0F
static const RowDef P12[] = {
  { "TGT Ap",    RK_SETTING, 0, 2.0e9f,    0, false, 1000,  0,    0x01, "m",    false },
  { "INC",       RK_SETTING, 0, 180,       1, false, 0.5f,  0,    0x02, "deg",  false },
  { "CLIMB",     RK_SETTING, 5, 30,        0, false, 1,     0,    0x07, "deg",  false },
  { "RUN ALT",   RK_SETTING, 3000, 25000,  0, false, 500,   0,    0x08, "m",    false },
  { "RUN Q",     RK_SETTING, 10, 80,       0, false, 1,     0,    0x09, "kPa",  false },
  { "FADE",      RK_SETTING, 0.5f, 5.0f,   1, false, 0.1f,  0,    0x0A, "m/s2", false },
  { "SW SPEED",  RK_SETTING, 800, 2200,    0, false, 50,    0,    0x0B, "m/s",  false },
  { "ZOOM",      RK_SETTING, 10, 45,       0, false, 1,     0,    0x0C, "deg",  false },
  { "ENGINE AG", RK_SETTING, 0, 10,        0, false, 1,     0,    0x0D, "",     false },
  { "INTAKE AG", RK_SETTING, 0, 10,        0, false, 1,     0,    0x0E, "",     false },
  { "ARM",       RK_MODE,    0, 0,         0, false, 0,     0x0F, 0,    "",     false },
};
static const uint8_t ROW_SP_ARM = 10;

// OPS 82 TAKEOFF & LANDING (0.17.0, E-35, E-34; Expansion_Autopilot_Modes.md §6, §8): TOGA and LAND
// on the master's hold autopilot, their settings beside them
static const RowDef P82[] = {
  { "TOGA",    RK_MODE,    0, 0,      0, false, 0,    0x17, 0,    "",    false },
  { "VR",      RK_SETTING, 20, 300,   0, false, 5,    0,    0x18, "m/s", false },
  { "ROTATE",  RK_SETTING, 3, 25,     0, false, 1,    0,    0x19, "deg", false },
  { "CLIMB",   RK_SETTING, 2, 60,     0, false, 1,    0,    0x1A, "m/s", false },
  { "GEAR UP", RK_SETTING, 10, 500,   0, false, 5,    0,    0x1B, "m",   false },
  { "LAND",    RK_MODE,    0, 0,      0, false, 0,    0x1C, 0,    "",    false },
  { "FLARE",   RK_SETTING, 5, 50,     0, false, 1,    0,    0x1D, "m",   false },
  { "SINK",    RK_SETTING, 0.3f, 3.0f, 1, false, 0.1f, 0,   0x1E, "m/s", false },
  { "RWY HDG", RK_SETTING, 0, 350,    0, false, 10,   0,    0x1F, "deg", true  },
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

// OPS 31 POINTING (0.13.0, E-48; Expansion_Master_Options_Design.md §4): the master's
// attitude hold on the navball's surface frame. ROLL: EXEC frees it, or holds 0 again
static const RowDef P31[] = {
  { "HOLD",  RK_MODE,    0, 0,     1, false, 0, 0x6A, 0,    "deg", false },
  { "PITCH", RK_SETTING, -90, 90,  1, true,  1, 0,    0x6B, "deg", false },
  { "HDG",   RK_SETTING, 0, 359,   0, false, 1, 0,    0x6C, "deg", true  },
  { "ROLL",  RK_SETTING, -180, 180, 0, true, 5, 0,    0x6D, "deg", false },
  { "NOW",   RK_ACTION,  0, 0,     0, false, 0, 0x6E, 0,    "",    false },
  { "DAP",   RK_TOGGLE,  0, 0,     0, false, 0, 0x68, 0,    "",    false },
};
static const uint8_t ROW_PT_ROLL = 3;

struct Page { uint8_t id; const char *name; const RowDef *rows; uint8_t count; };
static const Page PAGES[] = {
  { 0,  "INDEX",    P00, P00_COUNT },  { 1, "CHECKLIST", nullptr, 0 },  { 2, "RECORDER", nullptr, 0 },  { 3, "SEQUENCER", nullptr, 0 },  { 11, "ASCENT",  P11, 11 }, { 12, "SPACEPLANE", P12, 11 }, { 30, "ORBITAL", P30, 9 },
  { 35, "RENDEZVOUS", P35, 9 },
  { 31, "POINTING", P31, 6 },
  { 63, "LANDING",  P63, 11 },  { 81, "AIRCRAFT", P81, 11 }, { 82, "TAKEOFF & LANDING", P82, 9 }, { 91, "ROVER", P91, 8 },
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
static uint8_t  g_specHl[9];                // and each of specs.cpp's pages
static int8_t   g_pendWant;                 // the state the pending action asked for
static uint32_t g_pendMs;
static uint8_t  g_pendProg;
static bool     g_killXfer;                 // KILL REL armed by TRANSFER, last seen
struct Sent { uint8_t prog, row; float v; uint32_t ms; bool on; };
static Sent     g_sent[8];                  // values sent, awaiting their echo (ITEM chaining sends several)

const char *dskyPageName(uint8_t program) {
  const Page *p = pageOf(program); if (p) return p->name;
  return spPageName(program);
}
uint8_t dskySpecOf(uint8_t page) { return progIs(page) ? page : page > SPEC_BASE && spIsPage(page) ? (uint8_t)(page - SPEC_BASE) : 0; }
uint8_t dskySpecPage(uint8_t spec) {
  if (progIs(spec)) return spec;
  if (spec < 100 && spIsPage((uint8_t)(SPEC_BASE + spec))) return (uint8_t)(SPEC_BASE + spec);
  return 0xFF;
}
bool dskyIsOps(uint8_t n) { return !progIs(n) && pageOf(n) != nullptr; }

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
    "TOO CLOSE", "TGT SOI", "ALIGNED", "FAR", "MATCH FIRST", "NO ORBIT", "NO Ap", "Pe IN ATMOSPHERE",   // 25–32: 0.10.0
    "ENG",                                                                                        // 33: 0.13.0 (flameout)
    "RTO", "NOT LINED UP", "UNSTABLE",                                                            // 34–36: 0.17.0 (TOGA, LAND)
    "NO THRUST", "HEAT" };                                                                        // 37–38: 0.18.0, the expansion's own, from the spaceplane's bits
  return r < sizeof L / sizeof L[0] ? L[r] : "";
}

// Disconnect reasons: one that appears in a frame stands until RSET (§7.6.3). The frames
// repeat a reason with its age in seconds, so an event is the reason and the time it
// was set; a repeat of the same event is not raised again.
struct ReasonSeen { uint8_t reason; uint32_t setMs; };
static ReasonSeen g_reasonSeen[5];            // aircraft, rover, orbital, landing, pointing (0.13.0)

static void raiseReason(uint8_t reason, uint8_t prog) { spFault(reason, prog, dskyReasonLabel(reason)); }   // 0.12.0: a fault message (§4.4)

static void watchReasons(uint32_t now) {
  const ApFrames &f = apFrames();
  const struct { uint8_t prog; bool valid; uint8_t reason, age; } src[5] = {
    { (uint8_t)(((f.aircraft.reason >= 34 && f.aircraft.reason <= 36) || g_v.ops == 82) ? 82 : 81),   // TOGA and LAND's on OPS 82 (0.17.0)
            f.aircraft.valid, f.aircraft.reason, f.aircraft.reasonAge },
    { 91, f.rover.valid,    f.rover.reason,    f.rover.reasonAge },
    { (uint8_t)(dskyBurnPage(f.orbital.mode) == 35 || (!f.orbital.mode && g_v.ops == 35) ? 35 : 30),
            f.orbital.valid,  f.orbital.reason,  f.orbital.reasonAge },
    { 63, f.landing.valid,  f.landing.reason,  f.landing.reasonAge },
    { 31, apfOptionsFresh(), f.options.reason, f.options.reasonAge },
  };
  for (uint8_t i = 0; i < 5; i++) {
    if (!src[i].valid || src[i].reason == HP_REASON_NONE || src[i].reason == HP_REASON_PILOT || src[i].age > 5) continue;
    uint32_t setMs = now - (uint32_t)src[i].age * 1000u;
    ReasonSeen &s = g_reasonSeen[i];
    bool same = s.reason == src[i].reason && (int32_t)(setMs - s.setMs) < 1500 && (int32_t)(s.setMs - setMs) < 1500;
    if (same) continue;
    s.reason = src[i].reason; s.setMs = setMs;
    raiseReason(src[i].reason, src[i].prog);
  }
  // The spaceplane's ends (0.18.0): its bits in the ascent frame's byte 3, raised as they come on
  static bool spSeen; static uint8_t spWas;
  if (f.ascent.valid && now - f.lastMs[0] < 3000) {
    const uint8_t b = f.ascent.prof & (SPF_HEAT | SPF_NO_THRUST | SPF_AIRBORNE | SPF_RTO), up = spSeen ? (uint8_t)(b & ~spWas) : 0;
    if (up & SPF_AIRBORNE)  raiseReason(HP_REASON_AIRBORNE, 12);
    if (up & SPF_RTO)       raiseReason(HP_REASON_RTO, 12);
    if (up & SPF_NO_THRUST) raiseReason(HP_REASON_NO_THRUST, 12);
    if (up & SPF_HEAT)      raiseReason(HP_REASON_HEAT, 12);
    spWas = b; spSeen = true;
  }
}
static uint8_t pageIndex(uint8_t id) { for (uint8_t i = 0; i < PAGE_COUNT; i++) if (PAGES[i].id == id) return i; return 0xFF; }
static uint8_t &hlSlot(uint8_t id) {
  static const uint8_t SP[] = { 25, 26, 27, 28, 55, 91, 98, 99 };
  uint8_t i = pageIndex(id);
  if (i != 0xFF) return g_hl[i];
  for (uint8_t j = 0; j < sizeof SP; j++) if (id == SPEC_BASE + SP[j]) return g_specHl[j];
  return g_specHl[8];
}

// The rows on screen: DSKY_ROWS_SHOWN from g_v.top, moved only as far as keeps the
// highlight in view (P00 has 13 rows from 0.6.0)
static void fixTop() {
  if (g_v.rowCount <= DSKY_ROWS_SHOWN) { g_v.top = 0; return; }
  if (g_v.highlight < g_v.top) g_v.top = g_v.highlight;
  else if (g_v.highlight >= g_v.top + DSKY_ROWS_SHOWN) g_v.top = (uint8_t)(g_v.highlight - DSKY_ROWS_SHOWN + 1);
  if (g_v.top + DSKY_ROWS_SHOWN > g_v.rowCount) g_v.top = (uint8_t)(g_v.rowCount - DSKY_ROWS_SHOWN);
}

static uint8_t rowsOf(uint8_t id) {
  if (id == 1) return clRows();
  if (id == 2) return recRows();
  if (id == 3) return seqRows();
  if (spIsPage(id)) return spRows(id);
  const Page *p = pageOf(id); return p ? p->count : 0;
}

static void syncRows() {
  g_v.rowCount = rowsOf(g_v.program);
  if (g_v.program == 3) { int8_t h = seqTakeHighlight(); if (h >= 0) g_v.highlight = (uint8_t)h; }   // the view changed (0.19.0)
  if (g_v.program == 2 && recView() == RV_EVENTS && g_recFollow) g_v.highlight = (uint8_t)(g_v.rowCount - 1);
  if (g_v.rowCount && g_v.highlight >= g_v.rowCount) g_v.highlight = (uint8_t)(g_v.rowCount - 1);
}

const DskyView &dskyView() {
  syncRows(); fixTop();
  const SpecView &sp = spView();                 // FAR and MATCH FIRST are requests (specs.h)
  bool rq = sp.request == RQ_FAR || sp.request == RQ_MATCH_FIRST || sp.request == RQ_TGT_FAR;
  g_v.confirmRow = rq ? sp.rqRow : (int8_t)-1; g_v.confirmProg = sp.rqProg;
  return g_v;
}
uint8_t dskyProgram() { return g_v.program; }
const RowDef *dskyRow(uint8_t program, uint8_t row) {
  if (program == 1) return row < clRows() ? &CL_ROW : nullptr;
  if (program == 2) return row < recRows() ? &CL_ROW : nullptr;
  if (program == 3) return seqRow(row);
  if (spIsPage(program)) return spRow(program, row);
  const Page *p = pageOf(program); return (p && row < p->count) ? &p->rows[row] : nullptr;
}

static void errOn() { g_v.err = true; }

static float pow10i(uint8_t d) { float f = 1; while (d--) f *= 10; return f; }
static uint8_t intDigits(const RowDef *d) {      // the digits before the point the row's range needs
  double m = fabs((double)d->hi) > fabs((double)d->lo) ? fabs((double)d->hi) : fabs((double)d->lo);
  uint64_t v = (uint64_t)m;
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
static RowState windowRow(uint8_t row);     // P11's launch window rows (0.16.0)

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
  if (program == 3) return seqRowState(row);           // OPS 3 (0.19.0)
  switch (program) {
    case 0: {
      const SummaryFrame &s = f.summary;
      if (row >= P00_COUNT) return st(-1);
      if (P00_PROGRAM[row] == 3) return st(seqArmed() ? 1 : -1, false, 0, seqArmed() ? "ARMED" : nullptr);   // 0.19.0
      if (row >= P00_AUTOPILOTS) return st(progHeld(P00_PROGRAM[row]) ? 1 : -1, false, 0, progHeld(P00_PROGRAM[row]) ? "HELD" : nullptr);
      // P30 and P35 share the orbital flags: the burn's page from its mode, APPR on P35
      uint8_t page = dskyBurnPage(f.orbital.mode);
      bool burn = s.orbital & (ORB_ARMED | ORB_EXEC);
      const bool spaceplane = f.ascent.valid && ascSpaceplane(f.ascent.prof);
      switch (row) {
        case 0: return st((s.ascent & ASC_ARMED) && !spaceplane ? 1 : 0);
        case 1: return st((s.ascent & ASC_ARMED) && spaceplane ? 1 : 0);   // 0.18.0
        case 2: return st(burn && page != 35 ? 1 : 0);
        case 3: return st((burn && page == 35) || (s.orbital & ORB_APPR) ? 1 : 0);
        case 4: return st((s.landing & LND_ENGAGED) ? 1 : 0);
        case 5: return st((s.aircraft & ACF_ANY) ? 1 : 0);
        case 6: return st(f.aircraft.valid && (f.aircraft.tl & 0x77) ? 1 : 0);
        case 7: return st((s.rover & 0x47) ? 1 : 0);
        default: return st((s.orbital & SUM_ORB_POINT) ? 1 : 0);
      }
    }
    case 20: case 21: case 22: case 23: case 24: case 40: case 41: case 42: return progRowState(program, row);
    case SPEC_BASE + 25: case SPEC_BASE + 26: case SPEC_BASE + 27: case SPEC_BASE + 28: case SPEC_BASE + 55: case SPEC_BASE + 91:
    case SPEC_BASE + 98: case SPEC_BASE + 99: return spRowState(program, row);
    case 31: {
      const OptionsFrame &o = f.options;
      bool fr = apfOptionsFresh();
      switch (row) {
        case 0: { RowState s = st((fr && (o.flags & OPT_POINT)) ? 1 : 0, fr && (o.flags & OPT_POINT), o.error); return s; }
        case 1: return st(-1, fr, o.pitch);
        case 2: return st(-1, fr, o.heading);
        case 3: {
          bool free_ = fr && (o.flags & OPT_ROLL_FREE);
          RowState s = st(-1, fr, free_ ? PT_ROLL_FREE : o.roll);
          if (free_) snprintf(s.note, sizeof s.note, "FREE");
          return s;
        }
        case 4: return st(-1);
        case 5: return st((fr && (o.flags & OPT_DAP_B)) ? 1 : 0, false, 0, !fr ? nullptr : (o.flags & OPT_DAP_B) ? "B" : "A");
      }
      break;
    }
    case 11: {
      const AscentFrame &a = f.ascent;
      switch (row) {
        case 0: return st(-1, a.valid, a.targetAp);
        case 1: {                                   // with WINDOW on: the target's, from the plan
          const WindowFrame &w = f.window;
          if (apfWindowFresh() && (w.flags & LWF_VALID)) { RowState s = st(-1, true, w.inc, "TGT"); return s; }
          return st(-1, a.valid, a.inc);
        }
        case 2: return st((a.flags & ASC_SOUTH) ? 1 : 0, false, 0, (a.flags & ASC_SOUTH) ? "S" : "N");
        case 3: case 4: case 5: case 6: return windowRow(row);
        case 7: return st(-1, a.valid, a.loft);
        case 8: return st((a.flags & ASC_ROLL) ? 1 : 0, a.valid, a.roll);
        case 9: return st(-1, a.valid, a.maxG);
        case 10: return st((a.flags & ASC_ARMED) && !ascSpaceplane(a.prof) ? 1 : 0, false, 0, (a.flags & ASC_ARMED) && ascSpaceplane(a.prof) ? "ON OPS 12" : nullptr);
      }
      break;
    }
    case 12: {                         // 0.18.0: the spaceplane
      const AscentFrame &a = f.ascent; const SpFrame &p = f.sp; const bool ok = apfSpFresh();
      switch (row) {
        case 0: return st(-1, a.valid, a.targetAp);
        case 1: return st(-1, a.valid, a.inc);
        case 2: return st(-1, ok, p.climb);
        case 3: return st(-1, ok, p.runAlt);
        case 4: return st(-1, ok, p.runQ);
        case 5: return st(-1, ok, p.fade);
        case 6: return st(-1, ok, p.swSpeed);
        case 7: return st(-1, ok, p.zoom);
        case 8: case 9: {                         // an action group, 0 OFF
          const uint8_t g = row == 8 ? p.engineAg : p.intakeAg;
          RowState s = st(-1, ok && g, g);
          if (ok && !g) snprintf(s.note, sizeof s.note, "OFF");
          return s;
        }
        case 10: {
          const bool on = (a.flags & ASC_ARMED) && ascSpaceplane(a.prof);
          const bool rocket = (a.flags & ASC_ARMED) && !ascSpaceplane(a.prof);
          RowState s = st(on ? 1 : 0, false, 0, on ? apfAscentPhaseName(a.phase) : rocket ? "ON OPS 11" : nullptr);
          return s;
        }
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
        case 8: {                                   // AUTO CHUTE (0.14.0, E-39)
          bool armed = l.opts & LO_CHUTE_ARMED;
          const char *t = armed ? ((l.opts & LO_CHUTE_SAFE) ? "CHUTE SAFE" : (l.opts & LO_DROGUE_FIRED) ? "DROGUE OUT" : "ARMED")
                                : (l.opts & LO_MAIN_FIRED) ? "DONE" : "OFF";
          RowState s = st(armed ? 1 : 0, l.valid && l.mainAt > 0, l.mainAt, t);
          s.warn = armed && (l.opts & LO_CHUTE_SAFE);
          return s;
        }
        case 9: {                                   // AUTO GEAR
          bool armed = l.opts & LO_GEAR_ARMED;
          return st(armed ? 1 : 0, l.valid && l.gearAt > 0, l.gearAt, armed ? "ARMED" : (l.opts & LO_GEAR_FIRED) ? "DONE" : "OFF");
        }
        case 10: {                                  // TGT (0.15.0, E-36)
          bool on = l.tgt & LT_ON;
          bool far = on ? (l.tgt & LT_FAR) != 0 : dskyTgtFar();
          const char *t = !on ? (far ? "FAR" : "OFF") : (l.tgt & LT_OVER) ? "OVER" : (l.tgt & LT_FAR) ? "FAR"
                        : (l.tgt & LT_WAIT) ? "WAIT" : (l.tgt & LT_BESIDE) ? "BESIDE" : "ON";
          RowState s = st(on ? 1 : 0, l.valid && l.apprSpd > 0, l.apprSpd, t);
          s.warn = far;
          return s;
        }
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
    case 82: {                         // 0.17.0: TOGA and LAND
      const TlFrame &t = f.tl; const bool ok = apfTlFresh();
      const uint8_t tg = ok ? t.toga : (f.aircraft.valid ? (f.aircraft.tl & 0x07) : 0);
      const uint8_t ld = ok ? t.land : (f.aircraft.valid ? ((f.aircraft.tl >> 4) & 0x07) : 0);
      switch (row) {
        case 0: { static const char *const N[] = { "OFF", "ROLL", "ROTATE", "CLIMB", "HANDOVER" };
                  return st(tg ? 1 : 0, false, 0, N[tg < 5 ? tg : 0]); }
        case 1: return st(-1, ok, t.vr);
        case 2: return st(-1, ok, t.rotate);
        case 3: return st(-1, ok, t.climb);
        case 4: return st(-1, ok, t.gearUp);
        case 5: { static const char *const N[] = { "OFF", "APPROACH", "FLARE", "ROLLOUT", "DONE" };
                  const bool uns = ok ? t.unstable : (f.aircraft.valid && (f.aircraft.tl & 0x80));
                  RowState s = st((ld && ld != LD_DONE) ? 1 : 0, false, 0, uns ? "UNSTABLE" : N[ld < 5 ? ld : 0]);
                  s.warn = uns; return s; }
        case 6: return st(-1, ok, t.flare);
        case 7: return st(-1, ok, t.sink);
        case 8: return st(-1, ok, t.rwy);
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
  Values
-------------------------------------------------------------------------------------*/
void dskyFormatValue(const RowDef *d, float v, char *buf, uint8_t n) {
  if (!d) { snprintf(buf, n, "-"); return; }
  snprintf(buf, n, "%.*f", d->dec, (double)v);
}

bool dskySentValue(uint8_t prog, uint8_t row, float &v) {
  for (auto &s : g_sent) if (s.on && s.prog == prog && s.row == row) { v = s.v; return true; }
  return false;
}
static void noteSent(uint8_t prog, uint8_t row, float v) {
  Sent *slot = &g_sent[0];
  for (auto &s : g_sent) if (s.on && s.prog == prog && s.row == row) { slot = &s; goto put; }
  for (auto &s : g_sent) if (!s.on) { slot = &s; break; }
put:
  *slot = { prog, row, v, millis(), true };
}

/*-------------------------------------------------------------------------------------
  Commands and pages
-------------------------------------------------------------------------------------*/
static bool send(uint8_t op, float v) {
  if (g_v.masterSilent || !extQueueCommand(op, v)) { errOn(); return false; }
  return true;
}

static void pending(int8_t want) {
  g_v.pendingRow = (int8_t)g_v.highlight; g_v.pendingProg = g_pendProg = g_v.program; g_pendWant = want; g_pendMs = millis();
}

static void showPage(uint8_t id) {
  hlSlot(g_v.program) = g_v.highlight;
  g_v.program = id;
  g_v.rowCount = rowsOf(id);
  g_v.highlight = hlSlot(id);
  if (g_v.highlight >= g_v.rowCount) g_v.highlight = 0;
  g_v.top = 0;
}
static void setOps(uint8_t id) {
  if (g_v.ops == 30 && id != 30) g_circAt = 0;     // leaving the program: the choice follows the rule again
  if (g_v.ops == 35 && id != 35) g_matchAt = 0;
  g_v.ops = id; g_v.spec = 0;
  showPage(id);
}
static void openSpec(uint8_t spec) {
  g_v.spec = spec;
  uint8_t id = dskySpecPage(spec);
  showPage(id);
  if (id == SPEC_BASE + 99) g_v.highlight = 0;     // FAULT SUMM: the newest first
  spOpened(id);
}
static void closeSpec() { g_v.spec = 0; showPage(g_v.ops); }

void dskyGoProgram(uint8_t id) { if (dskyIsOps(id)) setOps(id); }
bool dskyGoSpec(uint8_t spec) { if (dskySpecPage(spec) == 0xFF) return false; openSpec(spec); return true; }
void dskyCloseMenu() { g_v.menu = false; }

static void moveHighlight(int d) {
  int h = (int)g_v.highlight + d;
  if (h < 0) h = 0;
  if (h >= g_v.rowCount) h = g_v.rowCount - 1;
  g_v.highlight = (uint8_t)(h < 0 ? 0 : h);
}

// OPS 1: EXEC on the index opens a list; on a list it ticks, marks N/A or clears; on
// RESET LIST it resets; PAGE goes back to the index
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
static void clExec() {
  uint8_t row = g_v.highlight;
  int8_t l = clOpenList();
  if (l < 0) { if (row < clListCount()) clOpenRow(row); else errOn(); return; }
  bool ok = row >= clList((uint8_t)l)->count ? clEntr(row) : clPro(row);
  if (!ok) errOn();
}

// CIRC AT and MATCH AT (§2.2, §3.4): EXEC flips, unless the burn is armed (frozen) or the
// other cannot be chosen (ERR, and a message says why)
static void flipChoice() {
  const ProgRdv &g = progRdv();
  if (g_v.program == 30) {
    if (burnArmed(BP_MODE_CIRC)) { errOn(); return; }
    uint8_t to = dskyCircAt() == 1 ? 2 : 1;
    if (to == 2 && g.circOk && !g.peOk) { errOn(); raiseReason(HP_REASON_PE_ATMO, 30); return; }
    if (to == 1 && g.circOk && !g.apOk) { errOn(); raiseReason(HP_REASON_NO_AP, 30); return; }
    g_circAt = to;
  } else {
    if (burnArmed(BP_MODE_MATCH)) { errOn(); return; }
    g_matchAt = dskyMatchAt() == 1 ? 2 : 1;
  }
}

// A burn on P30 or P35: EXEC arms with the choice in the payload, or disarms (payload 0).
// FAR and MATCH FIRST ask with a request (§3.6); over 5° TRANSFER is refused here.
static void armBurn(const RowDef *d, const RowState &s) {
  const ProgRdv &g = progRdv();
  if (s.engaged == 1) { if (send(d->proOp, 0.0f)) pending(0); return; }
  float payload = 1.0f;
  uint8_t ask = RQ_NONE;
  switch (d->proOp) {
    case 0x45: {
      uint8_t at = dskyCircAt();
      if (g.circOk && at == 2 && !g.peOk) { errOn(); raiseReason(HP_REASON_PE_ATMO, 30); return; }
      if (g.circOk && at == 1 && !g.apOk) { errOn(); raiseReason(HP_REASON_NO_AP, 30); return; }
      payload = at;
      break;
    }
    case 0x46: payload = dskyMatchAt(); break;
    case 0x47: if (g.killOk && g.killFar && !g.killOpening) ask = RQ_FAR; break;
    case 0x62:
      if (g.planeOk && g.relInc > 5.0f) { errOn(); raiseReason(HP_REASON_MATCH_FIRST, 35); return; }
      if (g.planeOk && g.relInc > 0.5f) ask = RQ_MATCH_FIRST;
      break;
  }
  if (ask) { if (!spRequest(ask, g_v.program, (int8_t)g_v.highlight)) errOn(); return; }
  if (!send(d->proOp, payload)) return;
  pending(1);
  g_v.highlight = ROW_EXEC;                             // to row 9, EXEC
}

// The launch window's rows on P11 (0.16.0, E-37): WINDOW, WIN AT, PHASE, LEAD
static RowState windowRow(uint8_t row) {
  const ApFrames &f = apFrames();
  const AscentFrame &a = f.ascent; const WindowFrame &w = f.window;
  const bool on = a.valid && (a.flags & ASC_WINDOW), fr = on && apfWindowFresh();
  const bool phase = on && (a.flags & ASC_PHASE);
  switch (row) {
    case 3: {                                         // WINDOW: the mode, the time to the window
      if (!on) return st(0, false, 0, "OFF");
      const char *t = (w.flags & LWF_LATE) ? "LATE" : (a.flags & ASC_NOPASS) ? "NO PASS" : (a.flags & ASC_NOPHASE) ? "NO PHASE" :
                      (fr && (w.flags & LWF_ANYTIME)) ? "ANY TIME" : phase ? "PHASE" : "PLANE";
      RowState s = st(1, fr && (w.flags & LWF_VALID), fr ? w.tWindow : 0, t);
      s.warn = (a.flags & (ASC_NOPASS | ASC_NOPHASE)) || (fr && (w.flags & LWF_LATE));
      return s;
    }
    case 4: {                                         // WIN AT: the plan's side, amber when not the nearer
      if (!on) return st(-1, false, 0, "----");
      RowState s = st(fr && w.side != LW_AUTO ? 1 : 0, false, 0, (a.flags & ASC_WIN_DN) ? "DN" : "AN");
      s.warn = fr && w.side != LW_AUTO;
      return s;
    }
    case 5: return phase && fr ? st(-1, true, w.phase) : st(-1, false, 0, "----");
    case 6: return fr ? st(-1, true, w.lead) : st(-1, false, 0, "----");
  }
  return st(-1);
}
// EXEC on WINDOW: OFF -> PLANE (the nearer side) -> PHASE -> OFF; on WIN AT: the other side, then the nearer again
static void stepWindow(bool winAt) {
  const AscentFrame &a = apFrames().ascent; const WindowFrame &w = apFrames().window;
  const bool on = a.valid && (a.flags & ASC_WINDOW);
  if (winAt) {
    if (!on) { errOn(); return; }
    const float v = (apfWindowFresh() && w.side != LW_AUTO) ? LW_AUTO : (a.flags & ASC_WIN_DN) ? LW_AN : LW_DN;
    if (send(0x3B, v)) pending(v == LW_AUTO ? 0 : 1);
    return;
  }
  if (!on) { if (send(0x3D, LW_PLANE) && send(0x3B, LW_AUTO)) pending(1); return; }
  if (!(a.flags & ASC_PHASE)) { if (send(0x3D, LW_PHASE)) pending(1); return; }
  if (send(0x3B, LW_OFF)) pending(0);
}

// TGT (0.15.0, E-36): the target beyond 5 km horizontally, from the expansion's own Simpit
bool dskyTgtFar() {
  const KspData &k = ksp();
  return k.connected && k.flightScene && k.hasTarget && k.tgtValid && k.tgtDistance * cosf(k.tgtPitch * 0.0174532925f) > TGT_FAR_M;
}
// EXEC on TGT steps OFF -> ON -> BESIDE -> OFF (payload bits: 1 on, 2 BESIDE, 4 FAR confirmed);
// from OFF beyond 5 km it asks first, as KILL REL's FAR
static void stepTgt(const RowDef *d) {
  const LandingFrame &l = apFrames().landing;
  const uint8_t t = l.valid ? l.tgt : 0;
  if (!(t & LT_ON) && dskyTgtFar()) { if (!spRequest(RQ_TGT_FAR, g_v.program, (int8_t)g_v.highlight)) errOn(); return; }
  const float v = !(t & LT_ON) ? 1.0f : (t & LT_BESIDE) ? 0.0f : 3.0f;
  if (send(d->proOp, v)) pending(v != 0.0f ? 1 : 0);
}

// The answer to FAR or MATCH FIRST (specs.cpp): yes arms it confirmed (payload 2)
void dskyAnswer(uint8_t rq, bool yes, uint8_t prog, int8_t row) {
  if (!yes || row < 0) return;
  const RowDef *d = dskyRow(prog, (uint8_t)row);
  if (d && rq == RQ_WINDOW && prog == 11 && d->proOp == 0x10) {   // NO PASS / NO PHASE (0.16.0): ARM 2
    if (send(0x10, 2.0f)) { g_v.pendingRow = row; g_v.pendingProg = g_pendProg = prog; g_pendWant = 1; g_pendMs = millis(); }
    return;
  }
  if (d && rq == RQ_TGT_FAR && d->proOp == 0x5F) {       // TGT FAR (0.15.0): ON, confirmed
    if (send(0x5F, 5.0f)) { g_v.pendingRow = row; g_v.pendingProg = g_pendProg = prog; g_pendWant = 1; g_pendMs = millis(); }
    return;
  }
  if (!d || (rq == RQ_FAR && d->proOp != 0x47) || (rq == RQ_MATCH_FIRST && d->proOp != 0x62)) return;
  if (!send(d->proOp, 2.0f)) return;
  g_v.pendingRow = row; g_v.pendingProg = g_pendProg = prog; g_pendWant = 1; g_pendMs = millis();
  if (g_v.program == prog && !g_v.keying) g_v.highlight = ROW_EXEC;
}
void dskyOpenChecklist(uint8_t list) {
  if (g_v.ops != 1 || g_v.spec) setOps(1);
  if (clOpenList() >= 0) clBack();
  if (list < clListCount()) clOpenRow(list);
}

// A row's action (§3.4, §3.5): ITEM n EXEC, or EXEC alone on the highlighted row
static void doAction() {
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  if (!d) { errOn(); return; }
  if (g_v.program == 1) { clExec(); return; }
  if (g_v.program == 3) { if (!seqExec(g_v.highlight)) errOn(); return; }   // OPS 3 (0.19.0)
  if (g_v.program == 2) return;                                  // OPS 2: EXEC does nothing (design §2)
  if (d->kind == RK_PROGRAM) {
    uint8_t id = P00_PROGRAM[g_v.highlight];
    uint8_t sp = dskySpecOf(id);
    if (sp) openSpec(sp); else setOps(id);
    return;
  }
  if (g_v.program == 31 && g_v.highlight == ROW_PT_ROLL) {      // ROLL: EXEC frees it, or holds 0 (0.13.0)
    bool free_ = apfOptionsFresh() && (apFrames().options.flags & OPT_ROLL_FREE);
    float v = free_ ? 0.0f : PT_ROLL_FREE;
    if (send(d->setOp, v)) noteSent(31, ROW_PT_ROLL, v);
    return;
  }
  if (d->kind == RK_DATA || d->kind == RK_SETTING) { errOn(); return; }
  if (spIsPage(g_v.program)) { if (!spExec(g_v.program, g_v.highlight)) errOn(); return; }
  if (d->proOp == OP_LOCAL) { progPro(g_v.program, g_v.highlight); return; }
  if (d->proOp == OP_CHOICE) { flipChoice(); return; }
  RowState s = dskyRowState(g_v.program, g_v.highlight);
  if ((g_v.program == 30 || g_v.program == 35) && d->kind == RK_ARM) { armBurn(d, s); return; }
  switch (d->kind) {
    case RK_TOGGLE:
      if (send(d->proOp, s.engaged ? 0.0f : 1.0f)) pending(s.engaged ? 0 : 1);
      return;
    case RK_ACTION:
      if (g_v.program == 11) {                            // P11 ARM: arm / disarm
        const uint8_t af = apFrames().ascent.flags;      // NO PASS / NO PHASE ask first (0.16.0)
        if (!s.engaged && (af & ASC_WINDOW) && (af & (ASC_NOPASS | ASC_NOPHASE))) {
          if (!spRequest(RQ_WINDOW, g_v.program, (int8_t)g_v.highlight)) errOn();
          return;
        }
        if (send(s.engaged ? OP_DISARM : d->proOp, 1.0f)) pending(s.engaged ? 0 : 1);
      } else send(d->proOp, 1.0f);                        // EXEC, LVL
      return;
    case RK_MODE: case RK_ARM: {
      if (d->proOp == 0x3B) { stepWindow(g_v.highlight == 4); return; }   // WINDOW, WIN AT (0.16.0)
      if (g_v.program == 11) {                            // P11 ROLL: on at the set angle, off as 1e9
        float angle = apFrames().ascent.valid ? apFrames().ascent.roll : 0.0f;
        if (send(d->proOp, s.engaged ? ROLL_OFF : angle)) pending(s.engaged ? 0 : 1);
        return;
      }
      if (d->proOp == 0x5F) { stepTgt(d); return; }
      bool arming = !s.engaged;
      if (send(d->proOp, arming ? 1.0f : 0.0f)) pending(arming ? 1 : 0);
      return;
    }
  }
}

// Set a row (ITEM n +v EXEC): local rows here, the rest sent. false: refused (ERR)
static bool rangeOk(const RowDef *d, float v) { float eps = 0.5f / pow10i(d->dec) * 0.01f; return v >= d->lo - eps && v <= d->hi + eps; }
static bool setRow(uint8_t row, float v) {
  const RowDef *d = dskyRow(g_v.program, row);
  if (!takesValue(d)) return false;
  if (g_v.program == 3) return seqSet(row, v);
  if (d->setOp == OP_LOCAL) {
    if (spIsPage(g_v.program)) return spSet(g_v.program, row, v);
    progSet(g_v.program, row, v);
    return true;
  }
  if (!send(d->setOp, v)) return false;
  noteSent(g_v.program, row, v);
  return true;
}

/*-------------------------------------------------------------------------------------
  The scratch pad (§3): the keystrokes of the entry being keyed, from its initiator
-------------------------------------------------------------------------------------*/
static uint8_t g_ks[40], g_ksN;
static bool    g_bad;                       // the last keystroke was refused: CLEAR takes it off

struct Field { int16_t row; bool neg; uint8_t len, decs; bool point; char txt[16]; };
struct Item  { int item; uint8_t itemDigits, nf; Field f[8]; };

static bool isSign(uint8_t k) { return k == K_PLUS || k == K_MINUS; }

// The ITEM keystrokes g_ks[1 .. n) against the page: false at the first one that cannot stand
static bool parseItem(uint8_t n, Item &it) {
  it.item = -1; it.itemDigits = 0; it.nf = 0;
  for (uint8_t i = 1; i < n; i++) {
    uint8_t k = g_ks[i];
    int dg = keyDigit(k);
    if (isSign(k)) {
      if (it.nf == 0 && (it.itemDigits == 0 || it.item < 1 || it.item > g_v.rowCount)) return false;
      int16_t row = it.nf == 0 ? (int16_t)(it.item - 1) : (int16_t)(it.f[it.nf - 1].row + 1);
      if (row >= g_v.rowCount || it.nf >= 8) return false;
      Field &f = it.f[it.nf++];
      f = {}; f.row = row; f.neg = k == K_MINUS;
      continue;
    }
    if (it.nf == 0) {                                     // the item number
      if (dg < 0 || it.itemDigits >= 2) return false;
      it.item = (it.item < 0 ? 0 : it.item) * 10 + dg; it.itemDigits++;
      continue;
    }
    Field &f = it.f[it.nf - 1];
    const RowDef *d = dskyRow(g_v.program, (uint8_t)f.row);
    if (!takesValue(d) || (f.neg && !d->sign)) return false;
    if (k == K_DOT) {
      if (f.point || d->dec == 0) return false;
      f.point = true; f.txt[f.len++] = '.'; f.txt[f.len] = 0;
      continue;
    }
    if (dg < 0) return false;
    if (f.point) { if (f.decs >= d->dec) return false; f.decs++; }
    else if (f.len >= intDigits(d)) return false;
    if ((size_t)f.len + 1 >= sizeof f.txt) return false;
    f.txt[f.len++] = (char)('0' + dg); f.txt[f.len] = 0;
  }
  return true;
}
static float fieldValue(const Field &f) { float v = (float)atof(f.txt); return f.neg ? -v : v; }
static bool fieldHasDigits(const Field &f) { for (uint8_t i = 0; i < f.len; i++) if (f.txt[i] != '.') return true; return false; }

static const char *initWord(uint8_t ky) { return ky == KY_OPS ? "OPS" : ky == KY_SPEC ? "SPEC" : "ITEM"; }

// The scratch pad's text, the box's digits and the row being set, from the keystrokes
static void rebuild(const char *fin = nullptr) {
  char *b = g_v.scratch; size_t n = sizeof g_v.scratch; int o = 0;
  o += snprintf(b + o, n - o, "%s", initWord(g_v.keying));
  bool afterWord = true, delim = false;
  uint8_t bd = 0;
  for (uint8_t i = 1; i < g_ksN && o < (int)n - 3; i++) {
    uint8_t k = g_ks[i];
    if (isSign(k)) { o += snprintf(b + o, n - o, " %c", k == K_PLUS ? '+' : '-'); afterWord = false; delim = true; continue; }
    if (afterWord) { b[o++] = ' '; afterWord = false; }
    int dg = keyDigit(k);
    b[o++] = k == K_DOT ? '.' : (char)('0' + (dg < 0 ? 0 : dg)); b[o] = 0;
    if (!delim && dg >= 0 && bd < 2) g_v.boxDigits[bd++] = (char)('0' + dg);
  }
  g_v.boxDigits[bd] = 0;
  if (fin) snprintf(b + o, n - o, " %s", fin);
  g_v.entryRow = -1; g_v.entryText[0] = 0;
  if (g_v.keying == KY_ITEM) {
    Item it; uint8_t ok = g_ksN;
    while (ok > 1 && !parseItem(ok, it)) ok--;
    parseItem(ok, it);
    if (it.nf) {
      const Field &f = it.f[it.nf - 1];
      g_v.entryRow = (int8_t)f.row;
      snprintf(g_v.entryText, sizeof g_v.entryText, "%c%s", f.neg ? '-' : '+', f.txt);
    }
  }
}

static void startKeying(uint8_t ky, uint8_t initiator) {
  g_v.keying = ky; g_v.scratchLive = true; g_bad = false; g_v.err = false;
  g_ks[0] = initiator; g_ksN = 1;
  rebuild();
}
static void endKeying(const char *fin, bool keepText) {
  if (keepText) rebuild(fin); else g_v.scratch[0] = 0;
  g_v.keying = KY_NONE; g_v.scratchLive = false; g_bad = false;
  g_v.boxDigits[0] = 0; g_v.entryRow = -1; g_v.entryText[0] = 0;
  g_ksN = 0;
}
static void refuse() { errOn(); }                    // a finishing key that cannot finish: ERR, the entry stays

static void addKey(uint8_t k) {
  if (g_ksN >= sizeof g_ks) { errOn(); return; }
  g_ks[g_ksN++] = k;
  bool ok;
  if (g_v.keying == KY_ITEM) { Item it; ok = parseItem(g_ksN, it); }
  else ok = keyDigit(k) >= 0 && g_ksN <= 3;          // OPS and SPEC: two digits
  if (!ok) { g_bad = true; errOn(); }
  rebuild();
}

static void finishNumber() {                         // OPS nn PRO, SPEC nn PRO
  int n = -1;
  for (uint8_t i = 1; i < g_ksN; i++) n = (n < 0 ? 0 : n) * 10 + keyDigit(g_ks[i]);
  if (g_v.keying == KY_OPS) {
    if (n < 0) n = 0;                                 // OPS PRO: the index
    if (!dskyIsOps((uint8_t)n)) { refuse(); return; }
    endKeying("PRO", true);
    setOps((uint8_t)n);
  } else {
    if (n < 0 || dskySpecPage((uint8_t)n) == 0xFF) { refuse(); return; }
    endKeying("PRO", true);
    openSpec((uint8_t)n);
  }
}

static void finishItem() {                           // ITEM n EXEC, ITEM n +v … EXEC
  Item it;
  if (!parseItem(g_ksN, it) || it.itemDigits == 0 || it.item < 1 || it.item > g_v.rowCount) { refuse(); return; }
  if (it.nf == 0) { endKeying("EXEC", true); g_v.highlight = (uint8_t)(it.item - 1); doAction(); return; }
  // every value present must stand before any is sent; the last field may not be empty
  bool any = false;
  for (uint8_t i = 0; i < it.nf; i++) {
    const Field &f = it.f[i];
    if (!fieldHasDigits(f)) { if (i == it.nf - 1) { refuse(); return; } continue; }
    const RowDef *d = dskyRow(g_v.program, (uint8_t)f.row);
    if (!takesValue(d) || !rangeOk(d, fieldValue(f))) { refuse(); return; }
    if (d->setOp != OP_LOCAL && (g_v.masterSilent || ((g_v.program == 30 || g_v.program == 35) && apFrames().orbital.phase == BP_PHASE_BURN))) { refuse(); return; }
    any = true;
  }
  if (!any) { refuse(); return; }
  endKeying("EXEC", true);
  g_v.highlight = (uint8_t)(it.item - 1);
  for (uint8_t i = 0; i < it.nf; i++) if (fieldHasDigits(it.f[i]) && !setRow((uint8_t)it.f[i].row, fieldValue(it.f[i]))) errOn();
}

// The open field's value replaced (the encoder): the keystrokes after its delimiter
static void putFieldValue(const Item &it, float v) {
  const Field &f = it.f[it.nf - 1];
  const RowDef *d = dskyRow(g_v.program, (uint8_t)f.row);
  uint8_t last = 0;
  for (uint8_t i = 1; i < g_ksN; i++) if (isSign(g_ks[i])) last = i;
  g_ksN = last;
  g_ks[g_ksN++] = v < 0 ? K_MINUS : K_PLUS;
  char t[24]; snprintf(t, sizeof t, "%.*f", d->dec, fabs((double)v));
  static const uint8_t DK[] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
  for (char *c = t; *c && g_ksN < sizeof g_ks; c++) g_ks[g_ksN++] = *c == '.' ? (uint8_t)K_DOT : DK[*c - '0'];
  g_bad = false;
  rebuild();
}

static const uint8_t DIGIT_KEY[] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
static void openWithValue() {                        // the encoder's push: ITEM n +current
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  RowState s = dskyRowState(g_v.program, g_v.highlight);
  float v = s.hasValue ? s.value : 0.0f;
  if (v < d->lo) v = d->lo;
  if (v > d->hi) v = d->hi;
  startKeying(KY_ITEM, K_ITEM);
  uint8_t n = (uint8_t)(g_v.highlight + 1);
  if (n >= 10) g_ks[g_ksN++] = DIGIT_KEY[n / 10];
  g_ks[g_ksN++] = DIGIT_KEY[n % 10];
  g_ks[g_ksN++] = K_PLUS;
  Item it; parseItem(g_ksN, it);
  putFieldValue(it, v);
}

static void stepField(int dir) {
  Item it;
  if (!parseItem(g_ksN, it)) return;
  if (it.nf == 0) {                                   // ITEM n, then a turn: the highlight to row n
    if (it.itemDigits == 0 || it.item < 1 || it.item > g_v.rowCount) { errOn(); return; }
    endKeying(nullptr, true);
    g_v.highlight = (uint8_t)(it.item - 1);
    return;
  }
  if (it.nf != 1) return;
  const Field &f = it.f[0];
  const RowDef *d = dskyRow(g_v.program, (uint8_t)f.row);
  if (!takesValue(d)) return;
  float v;
  if (fieldHasDigits(f)) v = fieldValue(f);
  else { RowState s = dskyRowState(g_v.program, (uint8_t)f.row); v = s.hasValue ? s.value : 0.0f; }
  v += dir * d->step;
  if (d->wrap) { float span = d->hi - d->lo + d->step; if (v > d->hi) v -= span; if (v < d->lo) v += span; }
  if (v > d->hi) v = d->hi;
  if (v < d->lo) v = d->lo;
  putFieldValue(it, v);
}

// A key while an entry is keyed: true if it was the entry's
static bool keyingKey(uint8_t k) {
  int dg = keyDigit(k);
  switch (k) {
    case K_OPS: case K_SPEC: case K_ITEM: return false;          // a new entry: dskyKey starts it
    case K_CLEAR:
      g_v.err = false;
      if (g_ksN > 1) { g_ksN--; g_bad = false; rebuild(); }
      else endKeying(nullptr, false);
      return true;
    case K_RESUME: g_v.err = false; endKeying(nullptr, false); return true;
    case K_FSUMM: case K_SSUMM: case K_A: case K_B: case K_C: case K_PAGE:
      endKeying(nullptr, false); return false;                   // a page change abandons, then acts
    case K_ENC_CW: case K_ENC_CCW:
      if (g_v.keying == KY_ITEM && !g_bad) stepField(k == K_ENC_CW ? 1 : -1);
      return true;
  }
  bool stroke = dg >= 0 || k == K_DOT || isSign(k) || k == K_PRO || k == K_EXEC || k == K_ENC_PUSH;
  if (!stroke) return false;                                     // INFO, MENU, MARK, HOLD, ACK, MSG RESET: as ever
  if (g_bad) { errOn(); return true; }                           // CLEAR or RESUME first
  if (dg >= 0 || k == K_DOT || isSign(k)) { addKey(k); return true; }
  if (g_v.keying == KY_ITEM) { if (k == K_PRO) refuse(); else finishItem(); }
  else { if (k == K_EXEC) refuse(); else finishNumber(); }
  return true;
}

/*-------------------------------------------------------------------------------------
  Softkeys (§4.3): views only, never the vessel
-------------------------------------------------------------------------------------*/
static uint8_t specShortcut(uint8_t page) {          // C on an autopilot page: its data SPEC
  switch (page) { case 11: case 12: return 24; case 30: return 20; case 35: return 41; case 63: return 23; case 31: return 25; }
  return 0;
}
static bool rowsPage(uint8_t p) { return p == 11 || p == 12 || p == 30 || p == 31 || p == 35 || p == 63 || p == 81 || p == 82 || p == 91 || progIs(p); }

const char *dskySoftLabel(uint8_t i) {
  const uint8_t p = g_v.program;
  if (i > 2) return "";
  if (p == 0) { static const char *const L[] = { "OPS", "SPEC", "" }; return L[i]; }
  if (p == 1) { static const char *const L[] = { "INDEX", "LIST", "" }; return L[i]; }
  if (p == 2) { static const char *const L[] = { "SUMMARY", "EVENTS", "GRAPHS" }; return L[i]; }
  if (p == 3) return i == 0 ? (seqEditing() ? "LIST" : "EDIT") : "";
  if (p == SPEC_BASE + 99) return i == 0 ? "NEWEST" : "";
  if (p == SPEC_BASE + 25) return i == 2 ? "A <> B" : "";       // 0.13.0: the set in use
  if (rowsPage(p)) {
    if (i == 0) return "NOW";
    if (i == 1) return "PANEL";
    switch (specShortcut(p)) { case 20: return "ORB DATA"; case 24: return "DELTA-V"; case 41: return "TARGET"; case 23: return "SURFACE"; case 25: return "DAP"; }
  }
  return "";
}

static uint8_t softView() {
  const uint8_t p = g_v.program;
  if (p == 0) return g_v.highlight >= 9 ? 1 : 0;
  if (p == 1) return clOpenList() >= 0 ? 1 : 0;
  if (p == 2) return recView() <= RV_GRAPHS ? recView() : 0xFF;
  if (rowsPage(p)) return settings().instruments ? 1 : 0;
  return 0xFF;
}

void dskySoftkey(uint8_t i) {
  const char *lbl = dskySoftLabel(i);
  if (!lbl[0]) return;                                // a blank box does nothing
  const uint8_t p = g_v.program;
  if (p == 0) { g_v.highlight = i == 0 ? 0 : 9; return; }
  if (p == 3) { if (!seqPage(g_v.highlight)) errOn(); return; }
  if (p == 1) {
    if (i == 0) clBack();
    else if (clOpenList() < 0 && g_clIndexHl < clListCount()) clOpenRow(g_clIndexHl);
    return;
  }
  if (p == 2) {
    for (uint8_t n = 0; n < RV_COUNT && recView() != i; n++) {
      g_recHl[recView()] = g_v.highlight;
      recNextView();
    }
    g_v.highlight = g_recHl[recView()]; g_v.top = 0;
    if (recView() == RV_EVENTS) g_recFollow = true;
    syncRows();
    return;
  }
  if (p == SPEC_BASE + 99) { g_v.highlight = 0; return; }
  if (p == SPEC_BASE + 25) { if (!spExec(p, 0)) errOn(); return; }
  if (rowsPage(p)) {
    if (i == 2) { openSpec(specShortcut(p)); return; }
    Settings &s = settingsEdit();
    s.instruments = i == 1;
    if (i == 0) s.showNow = true;
    settingsChanged();
  }
}

/*-------------------------------------------------------------------------------------
  Keys
-------------------------------------------------------------------------------------*/
void dskyTapRow(uint8_t row) {
  if (g_v.keying) return;                             // a tap never abandons keying
  if (row < g_v.rowCount) g_v.highlight = row;
  if (g_v.program == 2 && recView() == RV_EVENTS) g_recFollow = g_v.highlight + 1 >= g_v.rowCount;
}

static void encPush() {
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  if (g_v.program == 2) { if (recView() == RV_GRAPHS) recToggleRecent(); return; }   // whole flight / last 10 min
  if (g_v.program == 1 || (d && d->kind == RK_PROGRAM)) { doAction(); return; }
  if (takesValue(d)) openWithValue();
}

void dskyKey(uint8_t k) {
  // The menu covers the page: any key but MENU closes it, then does its own work
  if (g_v.menu && k != K_MENU) g_v.menu = false;
  syncRows();
  // The scratch pad keeps a sent entry, in grey, until the next keystroke (§3.1)
  if (!g_v.keying && k != K_ENC_CW && k != K_ENC_CCW) g_v.scratch[0] = 0;
  if (g_v.keying && keyingKey(k)) return;
  int dg = keyDigit(k);
  if (dg >= 0 || k == K_DOT || isSign(k)) {            // a number with no initiator: ERR
    errOn(); return;
  }
  const SpecView &sp = spView();
  switch (k) {
    case K_OPS:   startKeying(KY_OPS, k); break;
    case K_SPEC:  startKeying(KY_SPEC, k); break;
    case K_ITEM:  startKeying(KY_ITEM, k); break;
    case K_EXEC:  snprintf(g_v.scratch, sizeof g_v.scratch, "EXEC"); doAction(); break;
    case K_PRO:
      if (sp.request) { snprintf(g_v.scratch, sizeof g_v.scratch, "PRO"); spAnswer(true); }
      else errOn();                                     // PRO has no meaning on a row (§3.6)
      break;
    case K_RESUME:                                      // back one step: a request, then the SPEC
      g_v.err = false;
      if (sp.request) spAnswer(false);
      else if (g_v.spec) closeSpec();
      break;
    case K_CLEAR: g_v.err = false; break;
    case K_ACK:    spAck(); break;
    case K_MSGRST: spMsgReset(); g_v.refused = false; clRset(); break;
    case K_FSUMM:  openSpec(99); break;
    case K_SSUMM:  openSpec(98); break;
    case K_A: dskySoftkey(0); break;
    case K_B: dskySoftkey(1); break;
    case K_C: dskySoftkey(2); break;
    case K_MARK:   if (g_v.program == 91) { if (send(OP_MARK, 0.0f)) recMark(); }
                   else if (g_v.program == 20) progMark(20);
                   break;
    case K_INFO:   g_v.info = !g_v.info; break;
    case K_MENU:   g_v.menu = !g_v.menu; break;
    case K_PAGE:   if (g_v.program == 3) { if (!seqPage(g_v.highlight)) errOn(); }   // OPS 3: a rule, or back to the list
                   else if (g_v.program == 1 && clOpenList() >= 0) clBack();   // OPS 1: a list back to the index
                   else if (g_v.program == 2) {                          // OPS 2: the next view, PROFILES too
                     g_recHl[recView()] = g_v.highlight;
                     recNextView();
                     g_v.highlight = g_recHl[recView()]; g_v.top = 0;
                     if (recView() == RV_EVENTS) g_recFollow = true;
                     syncRows();
                   }
                   break;
    case K_HOLD:   if (progIs(g_v.program)) progHold(g_v.program); break;   // freezes an expansion program's values
    case K_ENC_CW:  moveHighlight(1); break;
    case K_ENC_CCW: moveHighlight(-1); break;
    case K_ENC_PUSH: encPush(); break;
  }
  if (g_v.program == 2 && recView() == RV_EVENTS) g_recFollow = g_v.highlight + 1 >= g_v.rowCount;
}

/*-------------------------------------------------------------------------------------
  Echoes, timeouts and the key lights (§6)
-------------------------------------------------------------------------------------*/
static const Rgb OFF = { 0, 0, 0 }, WHITE = { 200, 200, 200 }, DIM = { 30, 30, 30 },
                 GREEN = { 0, 220, 0 }, AMBER = { 255, 120, 0 };

static void lights() {
  bool fl = (millis() / FLASH_HALF_MS) % 2 == 0;
  const RowDef *d = dskyRow(g_v.program, g_v.highlight);
  RowState s = dskyRowState(g_v.program, g_v.highlight);
  const SpecView &sp = spView();
  for (uint8_t k = 0; k < KEY_COUNT; k++) ledsSet(k, OFF);
  // the initiators flash while keyed
  ledsSet(K_ITEM, g_v.keying == KY_ITEM ? (fl ? WHITE : OFF) : DIM);
  ledsSet(K_OPS,  g_v.keying == KY_OPS  ? (fl ? WHITE : OFF) : DIM);
  ledsSet(K_SPEC, g_v.keying == KY_SPEC ? (fl ? WHITE : OFF) : DIM);
  // EXEC
  Rgb exec = OFF;
  if (g_v.keying == KY_ITEM) exec = AMBER;
  else if (g_v.burnWaits) exec = fl ? WHITE : OFF;
  else if (!g_v.keying && d && (d->kind == RK_MODE || d->kind == RK_ARM) && s.engaged == 1) exec = GREEN;
  else if (!g_v.keying && d && (g_v.program == 1 || (d->kind != RK_SETTING && d->kind != RK_DATA && g_v.program != 2))) exec = WHITE;
  ledsSet(K_EXEC, exec);
  // PRO: a request (amber) or an OPS / SPEC entry (white), flashing
  if (sp.request && g_v.keying != KY_OPS && g_v.keying != KY_SPEC) ledsSet(K_PRO, fl ? AMBER : OFF);
  else if (g_v.keying == KY_OPS || g_v.keying == KY_SPEC) ledsSet(K_PRO, fl ? WHITE : OFF);
  // digits, point and signs
  const RowDef *vd = d;
  if (g_v.keying == KY_ITEM && g_v.entryRow >= 0) vd = dskyRow(g_v.program, (uint8_t)g_v.entryRow);
  bool val = takesValue(vd) && g_v.keying != KY_OPS && g_v.keying != KY_SPEC;
  if (val || g_v.keying) for (uint8_t k : DIGIT_KEY) ledsSet(k, WHITE);
  if (val && vd->dec) ledsSet(K_DOT, WHITE);
  if (val || g_v.keying == KY_ITEM) ledsSet(K_PLUS, WHITE);
  if ((val && vd->sign) || (g_v.keying == KY_ITEM && g_v.entryRow < 0)) ledsSet(K_MINUS, WHITE);
  // CLEAR, RESUME
  if (g_v.keying || g_v.err) ledsSet(K_CLEAR, WHITE);
  if (g_v.keying || g_v.spec || sp.request) ledsSet(K_RESUME, WHITE);
  // the fault keys
  bool lineNew = sp.line >= 0 && !spFaultAt((uint8_t)sp.line).ack;
  ledsSet(K_FSUMM, lineNew ? (fl ? AMBER : OFF) : sp.line >= 0 ? AMBER : DIM);
  ledsSet(K_ACK, spFaultNew() ? AMBER : DIM);
  ledsSet(K_MSGRST, sp.line >= 0 || g_v.refused || clCautionLit() ? AMBER : DIM);
  ledsSet(K_SSUMM, sp.sysWarn ? AMBER : DIM);
  // the softkeys
  for (uint8_t i = 0; i < 3; i++) ledsSet((uint8_t)(K_A + i), dskySoftLabel(i)[0] ? WHITE : OFF);
  // the page keys
  if (g_v.program == 91 || g_v.program == 20) ledsSet(K_MARK, WHITE);
  if (progIs(g_v.program)) ledsSet(K_HOLD, progHeld(g_v.program) ? GREEN : DIM);
  if (g_v.program == 2 || g_v.program == 3 || (g_v.program == 1 && clOpenList() >= 0)) ledsSet(K_PAGE, DIM);
  ledsSet(K_MENU, g_v.menu ? WHITE : DIM);
  ledsSet(K_INFO, g_v.info ? WHITE : DIM);
  // the lamp test (the menu's LAMP TEST, design §5: every key, then each in turn)
  int8_t lk = menuLampKey();
  if (lk == -1) for (uint8_t k = 0; k < KEY_COUNT; k++) ledsSet(k, { 255, 255, 255 });
  else if (lk >= 0) for (uint8_t k = 0; k < KEY_COUNT; k++) ledsSet(k, k == lk ? Rgb{ 255, 255, 255 } : OFF);
}

// The choices' lifetimes (§2.2, §3.4), and TRANSFER's hand-over to KILL REL (§11.4: the
// highlight to EXEC)
static void watchChoices() {
  const OrbitalFrame &o = apFrames().orbital;
  if (burnArmed(BP_MODE_KILL)) spCancel(RQ_FAR);         // the thing asked about went
  if (burnArmed(BP_MODE_TRANSFER) || !progRdv().planeOk) spCancel(RQ_MATCH_FIRST);
  if (burnArmed(BP_MODE_CIRC)) { if (o.phase >= BP_PHASE_BURN) g_circRan = true; }
  else if (g_circRan) { g_circRan = false; g_circAt = 0; }
  if (burnArmed(BP_MODE_MATCH)) { if (o.phase >= BP_PHASE_BURN) g_matchRan = true; }
  else if (g_matchRan) { g_matchRan = false; g_matchAt = 0; }
  const KspData &k = ksp();
  char key[48]; snprintf(key, sizeof key, "%s|%lu", k.vesselName, (unsigned long)k.nameRx);
  if (strcmp(key, g_vesselKey)) { snprintf(g_vesselKey, sizeof g_vesselKey, "%s", key); g_circAt = g_matchAt = 0; }
  bool kx = burnArmed(BP_MODE_KILL) && (o.flags2 & ORB2_KILL_BY_XFER);
  if (kx && !g_killXfer && g_v.program == 35 && !g_v.keying) g_v.highlight = ROW_EXEC;
  g_killXfer = kx;
  // EXEC flashes while an armed burn waits for its commit, on its page with EXEC highlighted (§3.5)
  g_v.burnWaits = (o.flags & ORB_ARMED) && !(o.flags & ORB_EXEC) && o.phase < BP_PHASE_BURN &&
                  dskyBurnPage(o.mode) == g_v.program && g_v.highlight == ROW_EXEC;
}

// AUTO PROG (0.11.0, owner 2026-12-28; off by default): an autopilot page follows its
// autopilot: OPS 11 to OPS 30 when the ascent ends with a burn armed; on OPS 63 at
// touchdown, SPEC 23 SURFACE over it. Never while anything is keyed or a SPEC is up.
static bool    g_ascWas, g_grndWas, g_advSeen;
static uint8_t g_advance;
static void watchAdvance() {
  const ApFrames &f = apFrames();
  const KspData &k = ksp();
  bool asc = f.summary.valid && (f.summary.ascent & ASC_ARMED);
  bool grnd = k.connected && k.flightScene && (k.situation & 0x03);       // LANDED, SPLASHED
  if (g_advSeen) {
    if ((g_v.ops == 11 || g_v.ops == 12) && g_ascWas && !asc && (f.orbital.flags & ORB_ARMED)) g_advance = 30;
    if (g_v.ops == 63 && !g_grndWas && grnd) g_advance = 23;
  }
  g_ascWas = asc; g_grndWas = grnd; g_advSeen = true;
  if (!settings().autoProg) { g_advance = 0; return; }
  if (g_advance && !g_v.keying && !g_v.spec) {
    if (g_advance == 23) openSpec(23); else setOps(g_advance);
    g_advance = 0;
  }
}

void dskyService() {
  uint32_t now = millis();
  g_v.masterSilent = extMasterSilent();
  watchReasons(now);
  watchChoices();
  watchAdvance();
  if (g_v.pendingRow >= 0) {
    RowState s = dskyRowState(g_pendProg, (uint8_t)g_v.pendingRow);
    if (s.engaged == g_pendWant) g_v.pendingRow = -1;
    else if (now - g_pendMs >= ECHO_TIMEOUT_MS) {
      g_v.pendingRow = -1; g_v.refused = true; spFault(HP_REASON_REFUSED, g_pendProg, "REFUSED");
    }
  }
  for (auto &e : g_sent) {
    if (!e.on) continue;
    const RowDef *d = dskyRow(e.prog, e.row);
    RowState s = dskyRowState(e.prog, e.row);
    float tol = d ? 0.5f / pow10i(d->dec) + fabsf(e.v) * 1e-6f : 0;
    if (!d) e.on = false;
    else if (s.hasValue && fabsf(s.value - e.v) <= tol) e.on = false;
    else if (now - e.ms >= ECHO_TIMEOUT_MS) { e.on = false; g_v.refused = true; spFault(HP_REASON_REFUSED, e.prog, "REFUSED"); }
  }
  g_v.softView = softView();
  lights();
}

void dskyInit() {
  memset(&g_v, 0, sizeof g_v);
  memset(g_hl, 0, sizeof g_hl);
  memset(g_specHl, 0, sizeof g_specHl);
  memset(g_reasonSeen, 0, sizeof g_reasonSeen);
  memset(g_sent, 0, sizeof g_sent);
  g_v.pendingRow = -1; g_v.confirmRow = -1; g_v.entryRow = -1;
  g_ascWas = g_grndWas = g_advSeen = false; g_advance = 0;
  g_circAt = g_matchAt = 0; g_circRan = g_matchRan = g_killXfer = false; g_vesselKey[0] = 0;
  g_ksN = 0; g_bad = false;
  g_v.program = g_v.ops = 0;
  g_v.rowCount = P00_COUNT;
  g_v.softView = 0xFF;
}

/*-------------------------------------------------------------------------------------
  The page as text, for the console
-------------------------------------------------------------------------------------*/
static void clDump(void (*line)(const char *)) {
  char b[128];
  int8_t l = clOpenList();
  if (l < 0) {
    snprintf(b, sizeof b, "OPS 1 CHECKLIST  ITEM %u%s", g_v.highlight + 1, g_v.err ? "  ERR" : ""); line(b);
    for (uint8_t i = 0; i < clListCount(); i++) {
      uint8_t done, cnt; clCounts(i, done, cnt);
      const ClList *c = clList(i);
      snprintf(b, sizeof b, "%c %2u %-15s %u/%u  %s%s%s", i == g_v.highlight ? '>' : ' ', i + 1, c->name, done, cnt, c->section,
               c->follows[0] ? "  after " : "", c->follows);
      line(b);
    }
    return;
  }
  const ClList *c = clList((uint8_t)l);
  uint8_t done, cnt; clCounts((uint8_t)l, done, cnt);
  snprintf(b, sizeof b, "OPS 1 %s  %s  %u OF %u DONE  ITEM %u%s", c->name, c->section, done, cnt, g_v.highlight + 1, g_v.err ? "  ERR" : ""); line(b);
  static const char *const ST[] = { "DONE", "OPEN", "AS REQ", "CHECK", "TICKED", "N/A", "" };
  for (uint8_t i = 0; i < c->count; i++) {
    char now[24]; ClState s = clItemState((uint8_t)l, i, now, sizeof now);
    const ClItem &it = c->items[i];
    snprintf(b, sizeof b, "%c %2u %-8s %-16s %-22s %-14s %s%s", i == g_v.highlight ? '>' : ' ', i + 1, it.loc, it.control,
             it.wantShort, now, ST[s], (it.flags & CLF_PREV) ? "  prev" : "");
    line(b);
  }
  snprintf(b, sizeof b, "%c %2u RESET LIST", g_v.highlight == c->count ? '>' : ' ', c->count + 1); line(b);
}

void dskyDump(void (*line)(const char *)) {
  syncRows();
  char b[128];
  char head[32];
  if (g_v.spec) snprintf(head, sizeof head, "OPS %u SPEC %u", g_v.ops, g_v.spec);
  else snprintf(head, sizeof head, "OPS %u", g_v.ops);
  snprintf(b, sizeof b, "%s %s  ITEM %u%s%s%s  [%s]%s", head, dskyPageName(g_v.program), g_v.highlight + 1, g_v.err ? "  ERR" : "",
           g_v.refused ? "  REFUSED" : "", g_v.masterSilent ? "  MASTER SILENT" : "", g_v.scratch, g_v.scratchLive ? "" : " (sent)");
  if (g_v.program == 1) { line(b); clDump(line); return; }
  if (g_v.program == 2) { line(b); recDump(line); return; }
  line(b);
  for (uint8_t r = 0; r < g_v.rowCount; r++) {
    const RowDef *d = dskyRow(g_v.program, r);
    if (!d) break;
    RowState s = dskyRowState(g_v.program, r);
    char val[48] = ""; float sv;
    if (g_v.entryRow == (int8_t)r) snprintf(val, sizeof val, "%s_", g_v.entryText);
    else if (dskySentValue(g_v.program, r, sv)) { dskyFormatValue(d, sv, val, sizeof val); strncat(val, " (sent)", sizeof val - strlen(val) - 1); }
    else if (d->kind == RK_DATA) { if (progIs(g_v.program)) progValueText(g_v.program, r, val, sizeof val); else spValueText(g_v.program, r, val, sizeof val); }
    else if (g_v.program == 0) { uint8_t id = P00_PROGRAM[r]; uint8_t sp = dskySpecOf(id); snprintf(val, sizeof val, "%s %u", sp ? "SPEC" : "OPS", sp ? sp : id); }
    else if (s.note[0]) snprintf(val, sizeof val, "%s%s%s", s.text ? s.text : "", s.text ? " " : "", s.note);
    else if (s.text && !(s.hasValue && d->setOp)) snprintf(val, sizeof val, "%s", s.text);
    else if (s.hasValue && d->kind != RK_PROGRAM) dskyFormatValue(d, s.value, val, sizeof val);
    const char *mark = s.engaged == 1 ? "ON " : (s.engaged == 0 ? "off" : "   ");
    if (g_v.pendingRow == (int8_t)r && g_pendProg == g_v.program) mark = "...";
    if (d->kind == RK_DATA && s.text) mark = s.text;
    snprintf(b, sizeof b, "%c %2u %-13s %s %s %s", r == g_v.highlight ? '>' : ' ', r + 1, d->name, mark, val,
             d->kind == RK_DATA ? "" : d->units);
    line(b);
  }
}
