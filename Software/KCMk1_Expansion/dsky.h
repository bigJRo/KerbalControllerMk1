/***************************************************************************************
   dsky.h — the keypad's logic on the autopilot pages (spec §7.6): programs, rows,
   entries, PRO, the echo of what the master did, OPR ERR and REFUSED, the key lights.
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

struct DskyView {
  uint8_t program;             // 0, 11, 30, 63, 81, 91, and the expansion programs (programs.h)
  uint8_t highlight;           // row index (N01 = 0)
  uint8_t rowCount;
  uint8_t top;                 // the first row on screen (0.6.0: P00 has more rows than fit)
  bool    progOpen; uint8_t progN; uint8_t progDigits[2];
  bool    nounOpen; uint8_t nounN; uint8_t nounDigits[2];
  bool    entryOpen, entryBad;
  char    entryText[16];       // the entry as typed, with its fixed decimals and sign
  bool    oprErr, refused, masterSilent, info, menu;
  int8_t  pendingRow;          // a PRO awaiting its echo (−1 none)
  int8_t  sentRow;             // a value sent, awaiting its echo (−1 none)
  float   sentValue;
  uint8_t pendingProg, sentProg;   // the program the pending PRO / sent value belongs to
  uint8_t reason, reasonProg;  // a disconnect reason standing until RSET (HP_REASON_*, 0 none), and its page
  int8_t  confirmRow;          // the row a FAR or MATCH FIRST request asks about (−1 none); 0.11.0: from verbs.h
  uint8_t confirmProg;
  const char *confirmText;     // the request's line
};

// Disconnect / refusal reasons the frames carry (the master's hold_autopilot.h)
enum : uint8_t { HP_REASON_NONE = 0, HP_REASON_REFUSED = 9, HP_REASON_PILOT = 10,
                 HP_REASON_FAR = 28, HP_REASON_MATCH_FIRST = 29, HP_REASON_NO_AP = 31, HP_REASON_PE_ATMO = 32 };
const char *dskyReasonLabel(uint8_t r);   // "STICK", "A/P INHIB", … ("" for none)

void dskyInit();
void dskyKey(uint8_t key);                 // one key press or encoder event
void dskyGoProgram(uint8_t program);       // the menu's program buttons (as PROG nn ENTR)
void dskyTapRow(uint8_t row);              // a tap on a page row (as NOUN nn)
void dskyCloseMenu();
void dskyService();                        // timeouts, and the key lights
const DskyView &dskyView();
uint8_t dskyProgram();
const RowDef *dskyRow(uint8_t program, uint8_t row);
RowState dskyRowState(uint8_t program, uint8_t row);
void dskyFormatValue(const RowDef *d, float v, char *buf, uint8_t n);
void dskyDump(void (*line)(const char *));  // the page as text (console `screen`)
const char *dskyPageName(uint8_t program);  // "AIRCRAFT", … (nullptr for an unknown program)
const char *dskyPhaseName(uint8_t phase);   // the orbital burn phase ("PLANNED", …; "" for idle)
const char *dskyBurnName(uint8_t mode, uint8_t sub);   // "Ap", "CIRC Pe", "MATCH AN", "KILL REL", … ("" none)
uint8_t     dskyBurnPage(uint8_t mode);     // the page a burn is armed from: 30 or 35 (0 none)
uint8_t     dskyIndexProgram(uint8_t row);  // P00's row → its program
uint8_t     dskyCircAt();                   // P30 CIRC AT: 1 Ap, 2 Pe (as shown)
uint8_t     dskyMatchAt();                  // P35 MATCH AT: 1 AN, 2 DN (as shown)
// For the verbs (0.11.0, verbs.cpp)
void dskyOprErr();
bool dskyBusy();                            // a value, PROG or NOUN being typed
void dskyBack();                            // V34 with nothing to end: the page before
void dskyOpenChecklist(uint8_t list);       // V50 N25 answered: P01 with that list open
void dskyAnswer(uint8_t rq, bool yes, uint8_t prog, int8_t row);   // FAR, MATCH FIRST
