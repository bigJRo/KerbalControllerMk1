/***************************************************************************************
   checklist.h — P01 CHECKLIST (Expansion_Checklists.md; expansion spec E-42, 0.7.0).

   The Technical Information Manual's chapter 9, Craft Configuration Checklists: 35
   lists as written (owner, 2026-12-26: the manual is the reference point), generated
   from the manual into checklists_data.h by tools/gen_checklists.py. Each row is ticked
   by what the controller senses: the master's panel-state frame 0xA3 (switches, CAG
   13–39, SAS mode, mode, control group, warp, Pre-Warp, trim, GPWS, the Information
   Displays' screens and AUTO bits, the Resource Display's preset) and, for the shuttle's
   gear, the radar altitude from the expansion's own Simpit link. What cannot be sensed
   (the ABORT and STAGE arming switches, the EVA keys, UN DOCK) is ticked by hand with PRO.

   Decisions (owner, 2026-12-26): fixed lists with N/A per vessel, kept on the microSD
   card; shown only when asked; no link to the event sequencer; two cautions on the
   expansion, CHECK CHUTE and CHECK GEAR, on the PROG key. A checklist informs; it never
   blocks or changes a command.
****************************************************************************************/
#pragma once
#include <Arduino.h>

enum ClTest : uint8_t {
  CT_NONE = 0,      // as required or "—": shown, not checked
  CT_HAND,          // cannot be sensed: PRO ticks it
  CT_SWITCH,        // a: SwitchId 1..16, b: wanted on (second position)
  CT_GEAR_200,      // a: GEAR; UP above 200 m radar altitude, DOWN below
  CT_CAG,           // a: CAG number (13..39), b: wanted active
  CT_SM,            // a: deploy CAG, b: cut CAG | wanted state << 8 (0 READY, 1 DEPLOYED, 2 RELEASED)
  CT_SAS,           // a: AutopilotMode
  CT_MODE,          // a: CTRL_MODE (RVR 0, PLN 1, SPC 2)
  CT_GROUP,         // b: bit n = control group n accepted
  CT_WARP,          // 1x
  CT_PREWARP,       // b: minutes
  CT_TRIM,          // clear
  CT_GPWS,          // a: mode (0 OFF, 1 full, 2 callouts), b: rendezvous radar wanted
  CT_GPWS_THR,      // b: metres
  CT_ID,            // a: display 1 or 2, b: bit n = screen n accepted (0 = any), on its automatic choice
  CT_RD,            // a: Resource Display preset (1 SPC … 6 ADV)
};
enum : uint8_t { CLF_PREV = 0x01, CLF_ASREQ = 0x02 };

struct ClItem {
  const char *loc;          // the manual's location code, "B2 VEH"
  const char *control;      // the NAME column
  const char *want;         // the manual's position, as written
  const char *wantShort;    // the WANTED column
  uint8_t  test, a;
  uint32_t b;
  uint8_t  flags;
};
struct ClList {
  const char *name;         // the index's short name
  const char *title;        // the manual's title, less "Configuration"
  const char *section;      // "9.4"
  const char *follows;      // the list it follows ("BASELINE", "" for none)
  const ClItem *items;
  uint8_t count;
};

// The master's panel-state frame 0xA3 (I2C spec §15.5), as latched
struct PanelFrame {
  bool     valid;
  uint32_t ms;
  uint8_t  sw[2], known, modeGrp;
  uint32_t cags;            // bit n = CAG 13 + n
  uint8_t  sas, warp, gpws;
  int16_t  gpwsThr;
  uint16_t prewarp;
  uint8_t  actions, id1, id2, disp, preset;
};
static const uint8_t SYNC_PANEL_STATE = 0xA3, LEN_PANEL_STATE = 21;
static const uint32_t PANEL_STALE_MS = 1000;

enum ClState : uint8_t { CS_DONE = 0, CS_OPEN, CS_ASREQ, CS_CHECK, CS_TICKED, CS_NA, CS_NOTCHECKED };
enum : uint8_t { CAU_CHUTE = 0x01, CAU_GEAR = 0x02, CAU_CHUTE_FAST = 0x04 };   // CHUTE FAST: 0.9.0

void     clInit();
void     clService();                       // vessel changes, cautions, the N/A file
bool     clIngestPanel(const uint8_t *b, uint8_t n);   // ext_target: a 0xA3 write
const PanelFrame &clPanel();
bool     clPanelLive();                     // a frame within PANEL_STALE_MS

uint8_t  clListCount();
const ClList *clList(uint8_t i);
int8_t   clOpenList();                      // the list on screen, −1 the index
void     clOpen(uint8_t i);
void     clClose();
uint8_t  clRows();                          // rows of the view: 35 on the index, a list's items + RESET LIST
bool     clPro(uint8_t row);                // false: nothing to do (OPR ERR)
bool     clEntr(uint8_t row);               // the index: opens; a list's last row: RESET LIST
ClState  clItemState(uint8_t list, uint8_t i, char *now = nullptr, size_t n = 0);
void     clCounts(uint8_t list, uint8_t &done, uint8_t &counted);
const char *clSourceText(const ClItem &it); // INFO: where the position comes from

uint8_t  clCautions();                      // CAU_* raised now
bool     clCautionLit();                    // raised and not silenced by RSET
void     clRset();
bool     clCardPresent();
bool     clNaDirty();
#if defined(KCM_HOST)
void     clStoreHostCard(bool present);    // the selftest's card
void     clStoreHostReset();
int      clStoreHostFiles();
uint32_t clVesselHash(const char *name);
#endif
