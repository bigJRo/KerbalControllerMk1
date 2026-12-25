/***************************************************************************************
   touch.cpp — FT5316: reg 0x02 TD_STATUS (low nibble = points), then per point
   XH (event [7:6], X[11:8]), XL, YH (id [7:4], Y[11:8]), YL. No init writes needed.
****************************************************************************************/
#include "touch.h"
#include "config.h"
#include "local_i2c.h"

static const uint8_t FT_ADDR = 0x38;
static bool     g_present, g_down, g_tap;
static int16_t  g_tx, g_ty;
static uint32_t g_lastPollMs, g_lastTapMs, g_taps;

bool touchPresent() { return g_present; }
uint32_t touchTaps() { return g_taps; }

void touchBegin() {
  pinMode(PIN_TOUCH_RST, OUTPUT);
  digitalWrite(PIN_TOUCH_RST, HIGH); delay(5);
  digitalWrite(PIN_TOUCH_RST, LOW);  delay(10);
  digitalWrite(PIN_TOUCH_RST, HIGH); delay(300);   // the FT5316's boot time
  uint8_t id;
  g_present = localReadReg(FT_ADDR, 0xA8, &id, 1);  // vendor id: an ACK is enough
  g_down = g_tap = false;
}

void touchService() {
  if (!g_present) return;
  uint32_t now = millis();
  if (now - g_lastPollMs < TOUCH_POLL_MS) return;
  g_lastPollMs = now;
  uint8_t b[5];
  if (!localReadReg(FT_ADDR, 0x02, b, 5)) return;
  uint8_t n = b[0] & 0x0F;
  if (n == 0 || n > 5) { g_down = false; return; }
  if (g_down) return;                                // still the same touch
  g_down = true;
  if (now - g_lastTapMs < TOUCH_GAP_MS) return;
  int16_t rx = (int16_t)(((b[1] & 0x0F) << 8) | b[2]);
  int16_t ry = (int16_t)(((b[3] & 0x0F) << 8) | b[4]);
  int16_t x = (int16_t)(1023 - rx), y = (int16_t)(599 - ry);   // both axes inverted
  if (x < 0 || x > 1023 || y < 0 || y > 599) return;
  g_tx = x; g_ty = y; g_tap = true; g_lastTapMs = now; g_taps++;
}

bool touchNextTap(int16_t &x, int16_t &y) {
  if (!g_tap) return false;
  g_tap = false; x = g_tx; y = g_ty;
  return true;
}
