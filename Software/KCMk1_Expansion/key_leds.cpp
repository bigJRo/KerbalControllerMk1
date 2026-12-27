/***************************************************************************************
   key_leds.cpp — the key light chain through WS2812Serial on Serial7 (pin 28 is TX7),
   so a frame goes out by DMA without blocking the loop. GRB order (SK6812MINI-EA).

   The cap (spec §5.2, E-02): every frame's draw is estimated from its channel values,
   at LED_MA_FULL_WHITE per LED for 255 on all three channels, and the whole frame is
   scaled down so the estimate stays at or below LED_CAP_MA (0.9 A at 5 V). The master's
   backlight level scales the frame first, so the cap only acts on bright frames.
****************************************************************************************/
#include "key_leds.h"
#include "config.h"
#include <WS2812Serial.h>

static uint8_t g_display[KEY_COUNT * 12];          // WS2812Serial's DMA buffer: 12 bytes per LED
DMAMEM static uint8_t g_draw[KEY_COUNT * 3];
static WS2812Serial g_chain(KEY_COUNT, g_display, g_draw, PIN_LED_DATA, WS2812_GRB);
static Rgb   g_want[KEY_COUNT];
static float g_lastMa, g_lastScale = 1.0f;

void ledsBegin() {
  for (auto &c : g_want) c = { 0, 0, 0 };
  g_chain.begin();
  ledsShow(0);
}

void ledsSet(uint8_t key, Rgb c) { if (key < KEY_COUNT) g_want[key] = c; }

void ledsShow(uint8_t pct) {
  if (pct > 100) pct = 100;
  float scale = pct / 100.0f;
  float sum = 0;
  for (auto &c : g_want) sum += (float)c.r + c.g + c.b;
  const float maPerUnit = LED_MA_FULL_WHITE / (3.0f * 255.0f);
  float ma = sum * scale * maPerUnit;
  float capScale = (ma > LED_CAP_MA) ? LED_CAP_MA / ma : 1.0f;
  scale *= capScale;
  g_lastScale = capScale;
  float sent = 0;
  for (uint8_t i = 0; i < KEY_COUNT; i++) {
    uint8_t r = (uint8_t)(g_want[i].r * scale), g = (uint8_t)(g_want[i].g * scale), b = (uint8_t)(g_want[i].b * scale);
    sent += (float)r + g + b;
    g_chain.setPixel(i, r, g, b);
  }
  g_lastMa = sent * maPerUnit;
  g_chain.show();
}

float ledsLastMa() { return g_lastMa; }
float ledsLastScale() { return g_lastScale; }

#if defined(KCM_HOST)
WS2812Serial *ledsChainForTest() { return &g_chain; }
#endif
