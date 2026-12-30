/***************************************************************************************
   seq_list.h — OPS 3 SEQUENCER (0.19.0; expansion spec E-40, Expansion_Autopilot_Modes.md
   §12). The expansion edits and keeps the lists, one per craft by the vessel's name on the
   microSD card; the master runs them (its sequencer.cpp, 0.26.0).

   Two views, PAGE between them:
     the list   ITEM 1–10 the rules ("ALT RISES 55.0 km", the action, the state: ARMED,
                WAIT for a chained rule, FIRED, BLOCKED, OFF); EXEC switches a rule off or
                on, EXEC on the first empty row starts a new one, PAGE (or A EDIT) opens the
                highlighted rule. ITEM 11 ARM: EXEC sends the list and arms it (LOADING until
                the master's 0xA0 frame shows it), or disarms it; its value the count fired.
     the rule   ITEM 1 WHEN, 2 IS, 3 VALUE, 4 THEN, 5 WITH, 6 AFTER, 7 THEN NEXT, 8 DELETE.
                EXEC steps a list part through the choices that fit (WHEN, IS, THEN, WITH,
                SITUATION's value) or flips THEN NEXT; ITEM n +v EXEC sets VALUE, AFTER, and
                WITH's CAG and THROTTLE; DELETE asks (PRO deletes). PAGE (or A LIST) back.
   Nothing changes while the list is armed (ERR): disarm first.

   Upload (on ARM): SEQ_CLEAR 0x78, then for each rule SEQ_RULE_A 0x79 (index, trigger,
   comparison byte with OFF and NEXT, action), SEQ_RULE_B 0x7A (the value), SEQ_RULE_C 0x7B
   (argument, delay), then SEQ_ARM 0x7C (the count and the checksum), paced into the
   command queue. A firing seen in the frame shows "SEQ 4: CAG 3" on the message line for
   3 s, whatever page is shown.
****************************************************************************************/
#pragma once
#include <Arduino.h>
#include "dsky.h"

// Shared with the master's sequencer.h
static const uint8_t SEQ_RULES = 10, SEQ_REC_LEN = 12;
enum : uint8_t { SEQ_OP_CLEAR = 0x78, SEQ_OP_RULE_A, SEQ_OP_RULE_B, SEQ_OP_RULE_C, SEQ_OP_ARM };
enum : uint8_t {
  ST_ALT = 0, ST_RADAR, ST_SRF_SPD, ST_ORB_SPD, ST_VS, ST_AP, ST_PE, ST_T_AP, ST_T_PE, ST_T_NODE,
  ST_LF_STAGE, ST_OX_STAGE, ST_SF_STAGE, ST_LF_TOTAL, ST_MONO, ST_EC, ST_Q, ST_MACH,
  ST_SITUATION, ST_ATMO, ST_SOI, ST_COUNT
};
enum : uint8_t { SC_ABOVE = 0, SC_BELOW, SC_RISES, SC_FALLS, SC_BECOMES, SC_ENTERS, SC_LEAVES, SC_CHANGES, SC_COUNT };
static const uint8_t SC_CHAIN = 0x80, SC_OFF = 0x40, SC_MASK = 0x0F;
enum : uint8_t { SA_CAG = 0, SA_STAGE, SA_GEAR, SA_LIGHTS, SA_BRAKES, SA_RCS, SA_SAS, SA_SAS_MODE, SA_THROTTLE,
                 SA_STOP_WARP, SA_AUTOPILOT, SA_COUNT };
enum : uint8_t { SAP_CIRC_AP = 1, SAP_CIRC_PE, SAP_AUTO_CHUTE, SAP_AUTO_GEAR, SAP_HOVR, SAP_DESC, SAP_COUNT };
static const uint8_t SEQ_SITUATIONS = 6;
enum : uint8_t { SEQF_ARMED = 0x01, SEQF_DONE = 0x02, SEQF_ERROR = 0x04, SEQF_REFUSED = 0x08 };
static const uint8_t SYNC_SEQUENCER = 0xA0, LEN_SEQUENCER = 10;

struct SeqRule { uint8_t trig, cmp, act, arg, delay; float value; };

void     seqRecord(const SeqRule &r, uint8_t *out);
uint16_t seqChecksum(const SeqRule *rules, uint8_t n);

// The list
uint8_t        seqCount();
const SeqRule &seqRule(uint8_t i);
bool           seqArmed();                 // the master's frame says so (fresh), or loading
bool           seqLoading();
void           seqText(const SeqRule &r, char *when, size_t nw, char *then, size_t nt);   // "ALT RISES 55.0 km", "CAG 3"

// The page (dsky.cpp, screen.cpp)
static const uint8_t SEQ_ROW_ARM = 10;
bool          seqEditing();                // the rule view
int8_t        seqEditIndex();
uint8_t       seqRows();
const RowDef *seqRow(uint8_t row);
RowState      seqRowState(uint8_t row);
void          seqRangeText(uint8_t row, char *buf, size_t n);
bool          seqExec(uint8_t row);        // EXEC (false: ERR)
bool          seqSet(uint8_t row, float v);  // ITEM n +v EXEC (false: ERR)
bool          seqPage(uint8_t row);        // PAGE: open the rule, or back to the list (false: ERR)
int8_t        seqTakeHighlight();          // a highlight the view asks for (−1 none)
void          seqDeleteAnswer(bool yes, int8_t rule);   // the DELETE request's answer
bool          seqNotice(char *buf, size_t n);           // a firing to show (3 s)

void seqInit();
void seqService();
bool seqIngestFrame(const uint8_t *b, uint8_t n);   // 0xA0

#if defined(KCM_HOST)
void seqStoreHostReset();
int  seqStoreHostFiles();
#endif
