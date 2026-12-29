/***************************************************************************************
   screen.h — the 7" panel (Expansion_Module_Spec.md §8.1, §8.2): the frame every page
   shares (the status strip of every engaged autopilot mode, the PROG / VERB / NOUN boxes
   and the status lamps, the banner) and the autopilot pages' numbered rows, drawn from
   the keypad logic's state (dsky.h) and the master's frames (ap_frames.h).

   Built on KerbalDisplayCommon and KCM_Display, like the other 7" panels: the LT7683
   on the 8080 bus, the pins of the KC-01-1911 V2.1 (KCMk1_SystemConfig.h).
****************************************************************************************/
#pragma once
#include <Arduino.h>

void screenBegin();                // the panel up, the boot screen
void screenBoot(const char *line); // the boot screen's status line (the boot hold)
void screenService();              // every loop(): redraws what changed, at most every SCREEN_FRAME_MS
void screenInvalidate();           // redraw everything on the next pass
// For panels.cpp (0.9.0): the panel, and the fonts by size (0: 12, 1: 16, 2: 20, 3: 24 px)
#include <KCM_Display.h>
#include "fonts_ili/kcm_ili9341_font.h"
KCM_TFT &screenTft();
const ILI9341_t3_font_t *screenFont(uint8_t i);

#if defined(KCM_HOST)
bool screenWritePPM(const char *path);   // the host renders (tools/tests)
uint32_t screenRedraws();                // elements drawn since boot (the test of the caching)
uint16_t screenPixel(int16_t x, int16_t y);   // RGB565 at a point
const char *screenNowText(uint8_t row);  // a row's NOW cell as last drawn
void screenStripText(char *buf, size_t n);    // the status strip as text (selftest)
#endif
