// Host stand-in for WS2812Serial (Paul Stoffregen): records what show() would send.
#pragma once
#include "Arduino.h"
#define WS2812_GRB 1
class WS2812Serial {
 public:
  int n, pin, order; uint8_t *draw; int shows = 0; bool begun = false;
  std::vector<uint8_t> last;           // the drawing buffer at the last show(), 3 bytes per LED
  WS2812Serial(int num, void *fb, void *db, int p, int o) : n(num), pin(p), order(o), draw((uint8_t *)db) { (void)fb; }
  bool begin() { begun = true; return true; }
  void setPixel(uint32_t i, uint8_t r, uint8_t g, uint8_t b) { if ((int)i < n) { draw[3 * i] = r; draw[3 * i + 1] = g; draw[3 * i + 2] = b; } }
  void show() { shows++; last.assign(draw, draw + 3 * n); }
  bool busy() { return false; }
};
