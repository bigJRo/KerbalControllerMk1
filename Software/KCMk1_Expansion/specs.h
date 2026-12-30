/***************************************************************************************
   specs.h — the SPEC pages that are not data programs, the requests, and the fault
   messages (Expansion_Interface_Design.md §3.3, §3.6, §4.4, §4.5, §5; E-47). Expansion
   0.12.0: this replaces 0.11.0's verbs (verbs.h, Expansion_Verbs.md), each verb moved to
   its new home (design §5).

   SPEC pages here, each a page of rows like any other (ITEM, the encoder, EXEC):
     SPEC 25 DAP            the master's autopilot limits A and B (0.13.0, E-48): IN USE,
                            then AUTH, RATE, MAX-G, BANK of A (ITEM 2–5) and B (6–9)
     SPEC 26 ACTION GROUPS  a group by KSP's number (1–255) or 1–40 of the control group;
                            EXEC toggles it (opcode 0x65)
     SPEC 27 KEYS           a named KSP key, or a code with a modifier; EXEC sends (0x66).
                            LOAD and LOAD AS ask first (LOAD?)
     SPEC 28 CAMERA         a mode, or the next one; EXEC sets (0x64)
     SPEC 55 WARP           to Ap, Pe, the node, the SOI, the morning, or a time typed in
                            minutes; EXEC warps (0x63)
     SPEC 91 VERSIONS       every unit's firmware (the master's 0xB5 frame); RESTART asks
     SPEC 98 SYS SUMM       EC, the fuels, heat, CommNet, crew, the stage's Δv (Simpit)
     SPEC 99 FAULT SUMM     the last 15 messages, newest first
   The data SPECs (20–24, 40–42) are programs.cpp's pages, shown as SPECs by dsky.cpp.

   Their pages' ids in dsky.cpp are 100 + the SPEC number (SPEC 91 is not OPS 91).

   Requests (§3.6) show on the fault message line with PRO flashing: PRO yes, RESUME no.
   Faults (§4.4): the message line holds the newest until MSG RESET; ACK acknowledges.
****************************************************************************************/
#pragma once
#include <Arduino.h>
#include "dsky.h"

// The requests (§3.6)
enum : uint8_t { RQ_NONE = 0, RQ_FAR, RQ_MATCH_FIRST, RQ_CHECKLIST, RQ_RESTART, RQ_LOAD, RQ_FINISH, RQ_TGT_FAR, RQ_WINDOW, RQ_SEQ_DELETE };   // RQ_SEQ_DELETE: 0.19.0   // RQ_WINDOW: 0.16.0   // RQ_FINISH: 0.13.0; RQ_TGT_FAR: 0.15.0

// A fault message (§4.4). src: a program number, or one of FS_*
enum : uint8_t { FS_LINK = 200, FS_KSP, FS_CHECKLIST, FS_CARD };
struct SpFault { uint8_t reason, src; char text[22]; float met; bool ack; };   // met < 0: no flight time
static const uint8_t SP_FAULTS = 15;

struct SpecView {
  uint8_t request;           // RQ_*
  char    rqText[40];        // the message line's question ("KILL REL FAR?  PRO arm")
  int8_t  rqRow; uint8_t rqProg;   // the row it concerns (−1 none), for its chip
  int8_t  line;              // the fault on the message line (index, −1 none)
  bool    compActy;          // COMP ACTY: a command acknowledged in the last 200 ms
  bool    sysWarn;           // SYS SUMM: a row LOW, WEAK or HOT (its key light)
};

static const uint8_t SPEC_BASE = 100;        // dsky's page id for SPEC nn = SPEC_BASE + nn

void spInit();
void spService();                            // every loop(): requests' lifetimes, faults, the checklist prompt
const SpecView &spView();

// The pages
bool        spIsPage(uint8_t id);            // 125, 126, 127, 128, 155, 191, 198, 199
const char *spPageName(uint8_t id);
uint8_t     spRows(uint8_t id);
const RowDef *spRow(uint8_t id, uint8_t row);
RowState    spRowState(uint8_t id, uint8_t row);
void        spValueText(uint8_t id, uint8_t row, char *buf, size_t n);   // RK_DATA rows
void        spRangeText(uint8_t id, uint8_t row, char *buf, size_t n);   // the right-hand column ("" none)
bool        spExec(uint8_t id, uint8_t row);            // EXEC on a row (false: ERR)
bool        spSet(uint8_t id, uint8_t row, float v);    // ITEM n +v EXEC on a local row (false: ERR)
void        spOpened(uint8_t id);            // the page was opened (FAULT SUMM: the newest first)

// Requests
bool spRequest(uint8_t rq, uint8_t prog, int8_t row);   // ask (false: another request is up)
void spCancel(uint8_t rq);                   // the thing asked about went (0: any)
void spAnswer(bool yes);                     // PRO (yes) or RESUME (no)

// Faults
void spFault(uint8_t reason, uint8_t src, const char *text);   // a new message (text: the label)
void spAck();
void spMsgReset();
uint8_t spFaultCount();
const SpFault &spFaultAt(uint8_t i);         // newest first
bool spFaultNew();                           // any not acknowledged
void spFaultSource(const SpFault &f, char *buf, size_t n);   // "P35", "LINK", "CHECKLIST", "CARD"

// The versions from the master's 0xB5 frame (master 0.19.0), for SPEC 91
bool spIngestVersions(const uint8_t *b, uint8_t n);

#if defined(KCM_HOST)
uint32_t spRestarts();                       // restarts asked (the host does not restart)
void     spHostPrompts(bool on);             // the checklist prompt on or off (the tests of other parts)
#endif
