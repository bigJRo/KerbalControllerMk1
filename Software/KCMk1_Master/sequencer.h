/***************************************************************************************
   sequencer.h — the event sequencer (master 0.26.0; expansion spec E-40,
   Expansion_Autopilot_Modes.md §12). A list of up to ten rules, each WHEN a trigger IS
   a comparison with a VALUE, THEN an action WITH an argument, AFTER a delay. While the
   list is armed each rule is checked every 100 ms and fires once.

   The expansion's P03 edits and stores the lists; it sends one with the opcodes
   0x78–0x7C (SEQ_CLEAR, SEQ_RULE_A, _B, _C, SEQ_ARM) and the master runs it here, so it
   works whatever page is shown. Its frame 0xA0 goes back every EXT cycle while the list
   is armed or P03 is shown.

   The rules of the panel hold: ABORT is not an action; STAGE and THROTTLE are BLOCKED at
   ENGINE SAFE (the rule fires later if the condition still holds); THROTTLE is BLOCKED
   while an autopilot owns the throttle and is set once on the lever; AUTOPILOT actions
   go through the consoles' engage rules (A/P INHIB, ENGINE SAFE). The list disarms on a
   vessel or scene change, at A/P INHIB, at the crew's DISARM and when every rule has
   fired (DONE). While a list with a resource trigger is armed the master registers that
   resource's Simpit channel.
****************************************************************************************/
#pragma once
#include <Arduino.h>

static const uint8_t SEQ_RULES = 10;
static const uint8_t SEQ_REC_LEN = 12;             // a rule's canonical record (the checksum's)
static const uint8_t SEQ_FRAME_LEN = 10;
static const uint8_t SYNC_SEQUENCER = 0xA0;
static const uint32_t SEQ_TICK_MS = 100;
static const uint32_t SEQ_STALE_MS = 3000;         // a trigger's data older than this is not checked
static const uint32_t SEQ_RETRY_MS = 1000;         // a BLOCKED rule is tried again this often

// The expansion's opcodes (I2C spec §15.4)
enum : uint8_t { SEQ_OP_CLEAR = 0x78, SEQ_OP_RULE_A, SEQ_OP_RULE_B, SEQ_OP_RULE_C, SEQ_OP_ARM };

enum SeqTrigger : uint8_t {
  ST_ALT = 0, ST_RADAR, ST_SRF_SPD, ST_ORB_SPD, ST_VS, ST_AP, ST_PE, ST_T_AP, ST_T_PE, ST_T_NODE,
  ST_LF_STAGE, ST_OX_STAGE, ST_SF_STAGE, ST_LF_TOTAL, ST_MONO, ST_EC, ST_Q, ST_MACH,
  ST_SITUATION, ST_ATMO, ST_SOI, ST_COUNT
};
enum SeqCompare : uint8_t {
  SC_ABOVE = 0, SC_BELOW, SC_RISES, SC_FALLS, SC_BECOMES, SC_ENTERS, SC_LEAVES, SC_CHANGES, SC_COUNT
};
static const uint8_t SC_CHAIN = 0x80, SC_OFF = 0x40, SC_MASK = 0x0F;   // the comparison byte's flags
enum SeqAction : uint8_t {
  SA_CAG = 0, SA_STAGE, SA_GEAR, SA_LIGHTS, SA_BRAKES, SA_RCS, SA_SAS, SA_SAS_MODE, SA_THROTTLE,
  SA_STOP_WARP, SA_AUTOPILOT, SA_COUNT
};
// SA_AUTOPILOT's argument
enum : uint8_t { SAP_CIRC_AP = 1, SAP_CIRC_PE, SAP_AUTO_CHUTE, SAP_AUTO_GEAR, SAP_HOVR, SAP_DESC, SAP_COUNT };
// SITUATION's values (BECOMES): 0 LANDED … 5 ESCAPE, Simpit's situation bits in this order
static const uint8_t SEQ_SITUATIONS = 6;

// The frame's flags
enum : uint8_t { SEQF_ARMED = 0x01, SEQF_DONE = 0x02, SEQF_ERROR = 0x04, SEQF_REFUSED = 0x08 };

struct SeqRule { uint8_t trig, cmp, act, arg, delay; float value; };

void    seqInit();
void    seqUpdate();                               // every pass, in flight (autopilotsService)
void    seqIngest(byte type, const byte *msg, byte size);
void    seqVesselChanged();                        // a vessel or scene change: disarm
void    seqApInhib();                              // A/P INHIB: disarm
bool    seqCommand(uint8_t op, float v);           // true when op is one of the sequencer's
bool    seqArmed();
bool    seqWantsFrame();                           // armed, or a change in the last 2 s
uint8_t seqBuildFrame(uint8_t *f);                 // 0xA0, SEQ_FRAME_LEN bytes
void    seqChannels(void (*reg)(byte channel));    // the resource channels an armed list needs
bool    seqConsoleLine(const char *args);

// Shared with the expansion: the record and the checksum
void     seqRecord(const SeqRule &r, uint8_t *out);   // SEQ_REC_LEN bytes
uint16_t seqChecksum(const SeqRule *rules, uint8_t n);
bool     seqRuleValid(const SeqRule &r);
