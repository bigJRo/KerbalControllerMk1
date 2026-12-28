/***************************************************************************************
   settings.h — the pilot's settings from the touch menu (spec §8.3), kept in the
   Teensy's EEPROM. A change is written SETTINGS_SAVE_MS after the last one, so a run
   of + presses programs the flash once.
****************************************************************************************/
#pragma once
#include <Arduino.h>

struct Settings {
  uint8_t keyPct;        // key lights, % of the master's level (then the 0.9 A cap), 10–100
  uint8_t panelPct;      // the panel, % of the master's level, 20–100
  bool    encReverse;    // the encoder's direction flipped (with the ENC_REVERSE build flag)
  bool    showNow;       // the pages' NOW column (with the columns, below)
  bool    instruments;   // RIGHT SIDE: the page graphics (0.9.0, E-44), else the NOW and RANGE columns
  bool    tapRows;       // a tap on a page row moves the highlight
  bool    autoProg;      // AUTO PROG (0.11.0): an autopilot page follows its autopilot; off by default
};

void            settingsBegin();          // load, or the defaults if the EEPROM holds none
void            settingsService();        // the delayed write
const Settings &settings();
Settings       &settingsEdit();           // change, then settingsChanged()
void            settingsChanged();
void            settingsDefaults();       // back to the defaults (saved)
bool            settingsLoadedFromEeprom();  // the EEPROM holds a good record (read at boot, or written since)
bool            settingsDirty();             // a change not yet written
