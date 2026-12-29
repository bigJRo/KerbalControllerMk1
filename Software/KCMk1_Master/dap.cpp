/***************************************************************************************
   dap.cpp — DAP A and DAP B (dap.h).
   EEPROM block at DAP_EE_BASE: 'D' 'P' version, set in use, 8 floats (A then B), XOR.
****************************************************************************************/
#include "dap.h"
#include "ascent_autopilot.h"
#include "hold_autopilot.h"
#include "debug.h"
#include <EEPROM.h>
#include <math.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <ctype.h>

static const int      DAP_EE_BASE   = 64;          // after the INT map (module_bus.cpp, bytes 0–27)
static const uint8_t  DAP_EE_VER    = 1;
static const uint32_t DAP_SAVE_MS   = 2000;

static const float DAP_MIN[DAP_FIELDS] = { 10.0f, 0.5f, 0.0f, 5.0f };
static const float DAP_MAX[DAP_FIELDS] = { 100.0f, 20.0f, 20.0f, 60.0f };
static const char *const DAP_NAME[DAP_FIELDS] = { "AUTH", "RATE", "MAXG", "BANK" };

static DapSet   g_set[2];
static uint8_t  g_use;
static bool     g_dirty;
static uint32_t g_changedMs;

void dapDefaults(DapSet &a, DapSet &b) {
  a.v[DAP_AUTH] = 100.0f; a.v[DAP_RATE] = 10.0f; a.v[DAP_MAXG] = 0.0f; a.v[DAP_BANK] = 30.0f;
  b.v[DAP_AUTH] = 40.0f;  b.v[DAP_RATE] = 2.0f;  b.v[DAP_MAXG] = 3.0f; b.v[DAP_BANK] = 15.0f;
}

// The set in use into the autopilots that keep their own copy.
static void apply() {
  apGetConfig().maxG = g_set[g_use].v[DAP_MAXG];
  hpGetConfig().bankMax = g_set[g_use].v[DAP_BANK];
}

static void changed() { g_dirty = true; g_changedMs = millis(); apply(); }

static uint8_t xsum(const uint8_t *p, int n) { uint8_t x = 0; while (n--) x ^= *p++; return x; }

static bool load() {
  uint8_t b[4 + 32 + 1];
  for (int i = 0; i < (int)sizeof b; i++) b[i] = EEPROM.read(DAP_EE_BASE + i);
  if (b[0] != 'D' || b[1] != 'P' || b[2] != DAP_EE_VER || b[3] > 1) return false;
  if (xsum(b, 36) != b[36]) return false;
  DapSet s[2];
  memcpy(s, b + 4, 32);
  for (uint8_t k = 0; k < 2; k++)
    for (uint8_t f = 0; f < DAP_FIELDS; f++)
      if (!(s[k].v[f] >= DAP_MIN[f] && s[k].v[f] <= DAP_MAX[f])) return false;
  memcpy(g_set, s, sizeof g_set);
  g_use = b[3];
  return true;
}

static void save() {
  uint8_t b[37];
  b[0] = 'D'; b[1] = 'P'; b[2] = DAP_EE_VER; b[3] = g_use;
  memcpy(b + 4, g_set, 32);
  b[36] = xsum(b, 36);
  for (int i = 0; i < 37; i++) EEPROM.update(DAP_EE_BASE + i, b[i]);
}

void dapInit() {
  g_dirty = false;
  if (!load()) { dapDefaults(g_set[0], g_set[1]); g_use = 0; }
  apply();
}

void dapService() {
  if (g_dirty && millis() - g_changedMs >= DAP_SAVE_MS) { save(); g_dirty = false; }
}

bool dapSelect(uint8_t set) {
  if (set > 1) return false;
  if (set != g_use) { g_use = set; changed(); dbg(DBG_AP, "DAP %c in use", 'A' + set); }
  return true;
}
uint8_t dapInUse() { return g_use; }

bool dapSet(uint8_t set, uint8_t field, float v) {
  if (set > 1 || field >= DAP_FIELDS || !(v >= DAP_MIN[field] && v <= DAP_MAX[field])) return false;
  g_set[set].v[field] = v;
  changed();
  return true;
}
float dapGet(uint8_t set, uint8_t field) { return (set <= 1 && field < DAP_FIELDS) ? g_set[set].v[field] : 0.0f; }

void dapNoteMaxG(float g) {
  if (!(g >= DAP_MIN[DAP_MAXG] && g <= DAP_MAX[DAP_MAXG])) return;
  g_set[g_use].v[DAP_MAXG] = g; g_dirty = true; g_changedMs = millis();
}

float dapAuth() { return g_set[g_use].v[DAP_AUTH] * 0.01f; }
float dapRate() { return g_set[g_use].v[DAP_RATE]; }
float dapMaxG() { return g_set[g_use].v[DAP_MAXG]; }
float dapBank() { return g_set[g_use].v[DAP_BANK]; }

bool dapConsoleLine(const char *s) {
  while (*s == ' ') s++;
  if (*s == '\0' || !strncasecmp(s, "STATUS", 6)) {
    for (uint8_t k = 0; k < 2; k++)
      conPrintf("DAP %c%s  AUTH %s %%  RATE %s deg/s  MAX-G %s g  BANK %s deg", 'A' + k, k == g_use ? " (in use)" : "         ",
                fstr(g_set[k].v[DAP_AUTH], 0), fstr(g_set[k].v[DAP_RATE], 1), fstr(g_set[k].v[DAP_MAXG], 1), fstr(g_set[k].v[DAP_BANK], 0));
    return true;
  }
  char c = (char)toupper((unsigned char)s[0]);
  if ((c != 'A' && c != 'B') || (s[1] != '\0' && s[1] != ' ')) return false;
  uint8_t set = (uint8_t)(c - 'A');
  s++; while (*s == ' ') s++;
  if (*s == '\0') { dapSelect(set); return dapConsoleLine(""); }
  for (uint8_t f = 0; f < DAP_FIELDS; f++) {
    size_t n = strlen(DAP_NAME[f]);
    if (!strncasecmp(s, DAP_NAME[f], n) && s[n] == ' ') {
      if (!dapSet(set, f, (float)atof(s + n + 1))) conPrintf("dap: %s out of range (%s to %s)", DAP_NAME[f], fstr(DAP_MIN[f], 1), fstr(DAP_MAX[f], 1));
      return dapConsoleLine("");
    }
  }
  return false;
}
