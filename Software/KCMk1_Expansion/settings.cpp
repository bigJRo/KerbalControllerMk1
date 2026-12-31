/***************************************************************************************
   settings.cpp — EEPROM layout: [magic 'K','X', version, length, fields…, XOR].
****************************************************************************************/
#include "settings.h"
#include "config.h"
#include <EEPROM.h>
#include <string.h>

static const uint8_t MAGIC0 = 'K', MAGIC1 = 'X', LAYOUT = 3;   // 2: + instruments (0.9.0); 3: + AUTO PROG (0.11.0); layouts 1 and 2 are read too
static const uint8_t NFIELDS = 7, NBYTES = 4 + NFIELDS + 1;
static Settings g_s;
static bool     g_dirty, g_loaded;
static uint32_t g_changedMs;

const Settings &settings() { return g_s; }
Settings &settingsEdit() { return g_s; }
bool settingsLoadedFromEeprom() { return g_loaded; }
bool settingsDirty() { return g_dirty; }

static void defaults() {
  g_s.keyPct = 100; g_s.panelPct = 100; g_s.encReverse = false; g_s.showNow = true; g_s.tapRows = true; g_s.instruments = true; g_s.autoProg = false;
}

static void clampAll() {
  if (g_s.keyPct < 10) g_s.keyPct = 10;
  if (g_s.keyPct > 100) g_s.keyPct = 100;
  if (g_s.panelPct < 20) g_s.panelPct = 20;
  if (g_s.panelPct > 100) g_s.panelPct = 100;
}

static void pack(uint8_t *b) {
  b[0] = MAGIC0; b[1] = MAGIC1; b[2] = LAYOUT; b[3] = NFIELDS;
  b[4] = g_s.keyPct; b[5] = g_s.panelPct; b[6] = g_s.encReverse; b[7] = g_s.showNow; b[8] = g_s.tapRows; b[9] = g_s.instruments; b[10] = g_s.autoProg;
  uint8_t x = 0; for (int i = 0; i < NBYTES - 1; i++) x ^= b[i];
  b[NBYTES - 1] = x;
}

static void save() {
  uint8_t b[NBYTES]; pack(b);
  for (int i = 0; i < NBYTES; i++) EEPROM.update(SETTINGS_EEPROM_ADDR + i, b[i]);   // only changed bytes are programmed
  g_dirty = false;
  g_loaded = true;
}

void settingsBegin() {
  defaults();
  uint8_t b[NBYTES];
  for (int i = 0; i < NBYTES; i++) b[i] = EEPROM.read(SETTINGS_EEPROM_ADDR + i);
  // the record's own length: layout 1 (5 fields, before the instruments), 2 (6) or 3
  uint8_t nf = (b[2] == 1) ? 5 : (b[2] == 2) ? 6 : NFIELDS;
  uint8_t x = 0; for (int i = 0; i < 4 + nf; i++) x ^= b[i];
  g_loaded = b[0] == MAGIC0 && b[1] == MAGIC1 && (b[2] == LAYOUT || b[2] == 1 || b[2] == 2) && b[3] == nf && x == b[4 + nf];
  if (g_loaded) {
    g_s.keyPct = b[4]; g_s.panelPct = b[5]; g_s.encReverse = b[6] != 0; g_s.showNow = b[7] != 0; g_s.tapRows = b[8] != 0;
    g_s.instruments = nf >= 6 ? b[9] != 0 : true;   // an older record: the instruments, the new default
    g_s.autoProg = nf >= 7 ? b[10] != 0 : false;
    clampAll();
  }
  g_dirty = false;
}

void settingsChanged() { clampAll(); g_dirty = true; g_changedMs = millis(); }
void settingsDefaults() { defaults(); save(); }

void settingsService() {
  if (g_dirty && millis() - g_changedMs >= SETTINGS_SAVE_MS) save();
}
