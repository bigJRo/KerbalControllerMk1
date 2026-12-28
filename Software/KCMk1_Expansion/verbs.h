/***************************************************************************************
   verbs.h — the VERB key (expansion spec E-46; design Documents/Developer/
   Expansion_Verbs.md 0.5, the owner's answers of 2026-12-28). Expansion 0.11.0.

   Keying: VERB nn [NOUN nn] ENTR. After VERB, NOUN takes a data noun (§3), not a row;
   NOUN alone still highlights a row. CLR clears the field being typed, KEY REL abandons.
   The VERB box shows the verb in amber while it is typed and in white while it runs.

   What a verb does (§1): it shows a noun in three registers, R1 to R3, in a band at the
   top of the right side (V06 frozen, V16 live, and the shortcuts V64, V82, V83, V90);
   it asks the pilot with a flashing VERB and NOUN (a request: PRO or V33 answers yes,
   V34 no, V32 recycles where it may); it does a whole-module action (V35 lamp test,
   V36 restart, V37 change program); it reads the alarm history (V05 N09) or the
   firmware versions (V91); or it sends a command to KSP through the master (V26, V38
   action groups, V27 key, V28 and V29 camera, V55 warp; master 0.19.0).

   A verb never sets an autopilot value a row sets, and never engages what a row
   engages. V34 never disarms or disconnects anything: it answers no to a request, ends
   the verb or monitor, or, with nothing to end, goes back to the page before.
****************************************************************************************/
#pragma once
#include <Arduino.h>

// The requests (§5)
enum : uint8_t { RQ_NONE = 0, RQ_FAR, RQ_MATCH_FIRST, RQ_CHECKLIST, RQ_RESTART, RQ_LOAD };

struct VbReg { char label[14]; char text[24]; uint16_t colour; };   // colour 0: the default (white)

struct VerbView {
  // keying
  bool    verbOpen; uint8_t verbN, verbDigits[2];
  bool    nounOpen; uint8_t nounN, nounDigits[2];   // NOUN after VERB: a data noun
  // the verb running: its number in the VERB box (white), its noun in the NOUN box while a
  // request flashes; 0 none
  uint8_t verb, noun;
  bool    owns;              // the verb takes the digits, ENTR, PRO and the encoder (V05, V26, V27, V28, V37, V38, V55, V91)
  // the request flashing (§5)
  uint8_t request;           // RQ_*
  uint8_t rqVerb, rqNoun;
  const char *rqText;        // the banner's line ("FAR: PRO ARMS, V34 DOES NOT")
  int8_t  rqRow; uint8_t rqProg;   // the row it concerns (−1 none), for its chip
  bool    keyRel;            // KEY REL: the monitor back in the registers while the request waits
  // the registers
  bool    regs;              // the band is up
  char    title[28];         // "V16 N44  ORBIT"
  VbReg   r[3];
  const char *hint;          // the banner's hint while a verb owns the keys ("" none)
  // the lamps (§6)
  bool    prog;              // PROG: an alarm not yet read with V05 N09
  bool    compActy;          // COMP ACTY: a command acknowledged in the last 200 ms
};

void vbInit();
void vbService();                          // every loop(): monitors, requests' lifetimes, the lamps, the checklist prompt
bool vbKey(uint8_t k);                     // a key the verbs take (true), else dsky's
const VerbView &vbView();

// From dsky.cpp
void vbAlarm(uint8_t reason, uint8_t program);   // a disconnect or refusal reason was raised (PROG, V05)
void vbRset();                             // RSET: PROG goes out once the history has been read
bool vbRequest(uint8_t rq, uint8_t prog, int8_t row);   // ask (false: another request is up)
void vbCancel(uint8_t rq);                 // the thing asked about went
bool vbTyping();                           // VERB or its NOUN being typed
bool vbLampTest();                         // V35 running
int8_t vbLampKey();                        // V35's second phase: the key lit now (−1 all, or none after)

// The alarm history (V05 N09), newest first
struct VbAlarm { uint8_t reason, program; float met; };   // met < 0: no flight time
uint8_t vbAlarmCount();
const VbAlarm &vbAlarmAt(uint8_t i);

// Data nouns (§3): true and the registers filled for a noun this build shows
bool vbNoun(uint8_t noun, VbReg r[3], const char **name);

// The versions from the master's 0xB5 frame (master 0.19.0), for V91
bool vbIngestVersions(const uint8_t *b, uint8_t n);

#if defined(KCM_HOST)
uint32_t vbRestarts();                     // V36 restarts asked (the host does not restart)
void     vbHostPrompts(bool on);           // the checklist prompt on or off (the tests of other parts)
#endif
