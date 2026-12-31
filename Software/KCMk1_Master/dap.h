/***************************************************************************************
   dap.h — the two sets of autopilot limits, DAP A and DAP B (master 0.20.0;
   Expansion_Master_Options_Design.md §3, expansion spec E-48).

   A set holds the limits every autopilot flies with:
     AUTH   10–100 %   each attitude loop's stick limit, as a share of its own default
     RATE   0.5–20 °/s POINTING's slew rate
     MAX-G  0–20 g     the ascent's acceleration cap (0 = off); OPS 11's MAX-G sets the set in use
     BANK   5–60 °     the aircraft's bank limit in HDG and NAV
   Set A's defaults are the values before 0.20.0, so a controller that never selects B or
   changes A flies as before. Both sets and the set in use are kept in EEPROM (their own
   block after the INT map), written 2 s after the last change.
****************************************************************************************/
#pragma once
#include <Arduino.h>

enum DapField : uint8_t { DAP_AUTH = 0, DAP_RATE, DAP_MAXG, DAP_BANK, DAP_FIELDS };

struct DapSet { float v[DAP_FIELDS]; };

void   dapInit();                                  // load from EEPROM (defaults when blank or bad)
void   dapService();                               // the deferred EEPROM write
bool   dapSelect(uint8_t set);                     // 0 A, 1 B
uint8_t dapInUse();
bool   dapSet(uint8_t set, uint8_t field, float v);   // false: out of range
float  dapGet(uint8_t set, uint8_t field);
void   dapNoteMaxG(float g);                       // OPS 11 / the ascent console set MAX-G: into the set in use

// The limits in use
float  dapAuth();                                  // 0.10–1.00
float  dapRate();                                  // deg/s
float  dapMaxG();
float  dapBank();

void   dapDefaults(DapSet &a, DapSet &b);
bool   dapConsoleLine(const char *line);           // "dap", "dap A|B", "dap A AUTH 80"
