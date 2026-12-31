/***************************************************************************************
   dsky.h — the keypad's logic (Expansion_Interface_Design.md §3, §6; spec §7.6): OPS,
   SPEC and ITEM keyed on the scratch pad, EXEC, PRO and RESUME, the rows, the echo of
   what the master did, ERR and REFUSED, the key lights. 0.12.0 (E-47).
   It owns no hardware: keys come in as KeyIds, commands go out through ext_target,
   lights through key_leds, and the display reads its state.
****************************************************************************************/
#pragma once
#include <Arduino.h>

enum RowKind : uint8_t { RK_MODE = 0, RK_ARM, RK_SETTING, RK_TOGGLE, RK_ACTION, RK_PROGRAM,
                        RK_DATA };   // RK_DATA: an expansion program's computed value (programs.h)

struct RowDef {
  const char *name;
  uint8_t kind;
  float   lo, hi;
  uint8_t dec;
  bool    sign;
  float   step;
  uint8_t proOp, setOp;        // 0 = none
  const char *units;
  bool    wrap;                // the encoder wraps (HDG 359 → 0)
};

struct RowState {
  int8_t  engaged;             // −1 no PRO state, 0 off, 1 on / armed
  bool    hasValue;            // a value from the master to show
  float   value;
  const char *text;            // a toggle's word (N / S, AUTO / OFF, RETR / VERT), else nullptr
  bool    warn;                // the word in amber: a rule's pick not yet chosen, FAR, MATCH FIRST (0.10.0)
  char    note[28];            // the value as text, where the row has no setting (0.10.0: CIRC, P35)
};

static const uint8_t DSKY_ROWS_SHOWN = 11;   // rows on screen (screen.cpp MAX_ROWS); longer pages scroll

// What is being keyed on the scratch pad (design §3)
enum : uint8_t { KY_NONE = 0, KY_OPS, KY_SPEC, KY_ITEM };

struct DskyView {
  uint8_t program;             // the page shown: a SPEC's page while one is up (specs.h SPEC_BASE + nn, or
                               // 20–24, 40–42 for the data programs), else the OPS program
  uint8_t ops, spec;           // the OPS program (0, 1, 2, 11, 30, 35, 63, 81, 91); the SPEC up (0 none)
  uint8_t highlight;           // row index (ITEM 1 = 0)
  uint8_t rowCount;
  uint8_t top;                 // the first row on screen
  // the scratch pad (§3.1)
  uint8_t keying;              // KY_*
  char    scratch[48];         // "ITEM 2 +120000", "OPS 30 PRO" (after it is sent)
  bool    scratchLive;         // white while keyed; grey once sent or abandoned
  bool    err;                 // ERR (§3.1, §4.2): CLEAR or RESUME clears it
  char    boxDigits[3];        // the OPS, SPEC or ITEM number being keyed (its box)
  int8_t  entryRow;            // the row an ITEM value is being keyed for (−1 none)
  char    entryText[16];       // that value as typed ("+1.25")
  bool    refused, masterSilent, info, menu;
  int8_t  pendingRow;          // an action awaiting its echo (−1 none)
  uint8_t pendingProg;
  int8_t  confirmRow;          // the row a FAR or MATCH FIRST request asks about (−1 none)
  uint8_t confirmProg;
  bool    burnWaits;           // an armed burn waits for EXEC (the EXEC key flashes, §3.5)
  uint8_t softView;            // the softkey lit (0 A, 1 B, 2 C; 0xFF none)
};

// Disconnect / refusal reasons the frames carry (the master's hold_autopilot.h)
enum : uint8_t { HP_REASON_NONE = 0, HP_REASON_REFUSED = 9, HP_REASON_PILOT = 10,
                 HP_REASON_FAR = 28, HP_REASON_MATCH_FIRST = 29, HP_REASON_NO_AP = 31, HP_REASON_PE_ATMO = 32,
                 HP_REASON_AIRBORNE = 4, HP_REASON_RTO = 34,
                 HP_REASON_NO_THRUST = 37, HP_REASON_HEAT = 38 };   // 37, 38: the expansion's own (0.18.0)
const char *dskyReasonLabel(uint8_t r);   // "STICK", "A/P INHIB", … ("" for none)

void dskyInit();
void dskyKey(uint8_t key);                 // one key press or encoder event
void dskyGoProgram(uint8_t program);       // OPS nn PRO (the menu's buttons)
bool dskyGoSpec(uint8_t spec);             // SPEC nn PRO (false: not a SPEC)
void dskyTapRow(uint8_t row);              // a tap on a page row: the highlight
void dskySoftkey(uint8_t i);               // A, B, C or a tap on its box (0–2)
const char *dskySoftLabel(uint8_t i);      // the softkey's label ("" blank)
void dskyCloseMenu();
void dskyService();                        // timeouts, and the key lights
const DskyView &dskyView();
uint8_t dskyProgram();
const RowDef *dskyRow(uint8_t program, uint8_t row);
RowState dskyRowState(uint8_t program, uint8_t row);
bool dskySentValue(uint8_t program, uint8_t row, float &v);   // a value sent, awaiting its echo
void dskyFormatValue(const RowDef *d, float v, char *buf, uint8_t n);
void dskyDump(void (*line)(const char *));  // the page as text (console `screen`)
const char *dskyPageName(uint8_t program);  // "AIRCRAFT", … (nullptr for an unknown page)
uint8_t     dskySpecOf(uint8_t page);       // the SPEC number a page is shown as (0: an OPS page)
uint8_t     dskySpecPage(uint8_t spec);     // the page shown as SPEC nn (0xFF none)
bool        dskyIsOps(uint8_t n);           // an OPS number
const char *dskyPhaseName(uint8_t phase);   // the orbital burn phase ("PLANNED", …; "" for idle)
const char *dskyBurnName(uint8_t mode, uint8_t sub);   // "Ap", "CIRC Pe", "MATCH AN", "KILL REL", … ("" none)
uint8_t     dskyBurnPage(uint8_t mode);     // the page a burn is armed from: 30 or 35 (0 none)
uint8_t     dskyIndexProgram(uint8_t row);  // OPS 0's row → its page id
bool        dskyTgtFar();                   // OPS 63 TGT (0.15.0): the target beyond 5 km horizontally
uint8_t     dskyCircAt();                   // P30 CIRC AT: 1 Ap, 2 Pe (as shown)
uint8_t     dskyMatchAt();                  // P35 MATCH AT: 1 AN, 2 DN (as shown)
// For specs.cpp
void dskyOpenChecklist(uint8_t list);       // the checklist request answered: OPS 1 with that list open
void dskyAnswer(uint8_t rq, bool yes, uint8_t prog, int8_t row);   // FAR, MATCH FIRST
