/***************************************************************************************
   ext_target.h — the expansion as a target on EXT (Wire2, 0x15; I2C spec §15.5).
****************************************************************************************/
#pragma once
#include <Arduino.h>

struct ExtControl {
  bool debug, demo, idle;      // control byte bits 0, 1, 3
  uint8_t requestType;         // bits 7:4 of the last control byte
};

void     extTargetBegin();               // (re)start the target; INT released. Also the RST restart
void     extTargetService();             // main thread: apply what the ISR latched
bool     extReleased();                  // the master's first PROCEED has arrived
bool     extMasterSilent();              // no CONTROL for MASTER_SILENT_MS (always true before the first)
const ExtControl &extControl();
uint8_t  extBacklightPct();              // the master's flight level (LED_DEFAULT_PCT until it sends one)
uint8_t  extBacklightStandbyPct();       // its standby level (PANEL_STANDBY_DEFAULT_PCT until then)

bool     extQueueCommand(uint8_t op, float v);   // false when the queue is full
uint8_t  extQueued();
void     extSetStatus(uint8_t flags, uint8_t program);   // bytes 1 and 2 of the status read
uint32_t extFramesReceived();            // status frames applied (all kinds)
uint32_t extCommandsAcked();
uint16_t extRstRestarts();
