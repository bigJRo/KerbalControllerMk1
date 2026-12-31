/***************************************************************************************
   menu.cpp — the button layout (screen.cpp draws from it) and what each tap does.
****************************************************************************************/
#include "menu.h"
#include "config.h"
#include "dsky.h"
#include "touch.h"
#include "settings.h"

// Layout: the body area y 154–546. PROGRAMS 2 × 4 at the left, SETTINGS in the middle,
// STATUS at the right (its text is drawn by screen.cpp above LAMP TEST).
static const int16_t TOP = 184;
static const MenuRect R[MB_COUNT] = {
  { 8,   TOP,       157, 82 }, { 173, TOP,       157, 82 },       // P00, P11 (0.10.0: four rows, for P35)
  { 8,   TOP + 88,  157, 82 }, { 173, TOP + 88,  157, 82 },       // P30, P35
  { 8,   TOP + 176, 157, 82 }, { 173, TOP + 176, 157, 82 },       // P63, P81
  { 8,   TOP + 264, 157, 82 },                                    // P91
  { 520, TOP,        48, 46 },  { 638, TOP,        48, 46 },      // key lights − + (the value between); 0.11.0: rows of 52
  { 520, TOP + 52,   48, 46 },  { 638, TOP + 52,   48, 46 },      // panel − +
  { 520, TOP + 104, 166, 46 },                                    // encoder
  { 520, TOP + 156, 166, 46 },                                    // RIGHT SIDE
  { 520, TOP + 208, 166, 46 },                                    // tap rows
  { 520, TOP + 260, 166, 46 },                                    // AUTO PROG (0.11.0)
  { 346, TOP + 312, 340, 44 },                                    // defaults
  { 702, TOP + 248, 314, 52 },                                    // lamp test
  { 702, TOP + 310, 314, 46 },                                    // close
};
static const uint8_t PROG_OF[] = { 0, 11, 30, 35, 63, 81, 91 };

static int8_t   g_pressed = -1;
static uint32_t g_pressMs, g_lampMs;
static bool     g_lamp;

const MenuRect &menuRect(uint8_t b) { return R[b < MB_COUNT ? b : 0]; }
bool menuLampTest() { return g_lamp; }
// 0.12.0 (design §5, V35's sequence): every key and lamp for LAMP_TEST_MS, then each key in turn
int8_t menuLampKey() {
  if (!g_lamp) return -2;
  uint32_t t = millis() - g_lampMs;
  return t < LAMP_TEST_MS ? (int8_t)-1 : (int8_t)((t - LAMP_TEST_MS) / LAMP_STEP_MS);
}
int8_t menuPressed() { return (g_pressed >= 0 && millis() - g_pressMs < TOUCH_FEEDBACK_MS) ? g_pressed : -1; }

int8_t menuHit(int16_t x, int16_t y) {
  for (uint8_t b = 0; b < MB_COUNT; b++)
    if (x >= R[b].x && x < R[b].x + R[b].w && y >= R[b].y && y < R[b].y + R[b].h) return (int8_t)b;
  return -1;
}

static void step(uint8_t &v, int d) { int n = (int)v + d; v = (uint8_t)(n < 0 ? 0 : n > 100 ? 100 : n); }

void menuTap(int16_t x, int16_t y) {
  const DskyView &v = dskyView();
  if (!v.menu) {                                        // a page: a softkey (0.12.0) or a row
    if (y >= SOFT_Y) {
      for (uint8_t i = 0; i < 3; i++) {
        int16_t sx = SOFT_X0 + i * (SOFT_W + SOFT_GAP);
        if (x >= sx && x < sx + SOFT_W) { dskySoftkey(i); return; }
      }
      return;
    }
    if (!settings().tapRows || v.info) return;
    if (y < MENU_ROW_Y0 || x >= 1024) return;
    int r = (y - MENU_ROW_Y0) / MENU_ROW_H;
    if (r >= 0 && r < DSKY_ROWS_SHOWN && v.top + r < v.rowCount) dskyTapRow((uint8_t)(v.top + r));
    return;
  }
  int8_t b = menuHit(x, y);
  if (b < 0) return;
  g_pressed = b; g_pressMs = millis();
  Settings &s = settingsEdit();
  switch (b) {
    case MB_P00: case MB_P11: case MB_P30: case MB_P35: case MB_P63: case MB_P81: case MB_P91:
      dskyGoProgram(PROG_OF[b]); dskyCloseMenu(); return;
    case MB_KEY_DN:   step(s.keyPct, -10); break;
    case MB_KEY_UP:   step(s.keyPct, 10); break;
    case MB_PANEL_DN: step(s.panelPct, -10); break;
    case MB_PANEL_UP: step(s.panelPct, 10); break;
    case MB_ENC:      s.encReverse = !s.encReverse; break;
    case MB_NOW:                                      // RIGHT SIDE: INSTRUMENTS, NOW COLUMN, RANGE ONLY, round
      if (s.instruments) { s.instruments = false; s.showNow = true; }
      else if (s.showNow) s.showNow = false;
      else { s.instruments = true; s.showNow = true; }
      break;
    case MB_TAP:      s.tapRows = !s.tapRows; break;
    case MB_AUTO:     s.autoProg = !s.autoProg; break;
    case MB_DEFAULTS: settingsDefaults(); return;
    case MB_LAMP:     g_lamp = true; g_lampMs = millis(); return;
    case MB_CLOSE:    dskyCloseMenu(); return;
  }
  settingsChanged();
}

void menuService() {
  int16_t x, y;
  while (touchNextTap(x, y)) menuTap(x, y);
  if (g_lamp && (millis() - g_lampMs >= LAMP_TEST_MS + (uint32_t)KEY_COUNT * LAMP_STEP_MS || !dskyView().menu)) g_lamp = false;
}
