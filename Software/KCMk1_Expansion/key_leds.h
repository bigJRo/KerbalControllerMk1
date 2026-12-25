/***************************************************************************************
   key_leds.h — the 25 key lights (SK6812MINI-EA chain on pin 28; spec §7.3, §7.6.5),
   under the firmware current cap (E-02).
****************************************************************************************/
#pragma once
#include <Arduino.h>

struct Rgb { uint8_t r, g, b; };

void  ledsBegin();
void  ledsSet(uint8_t key, Rgb c);       // the colour wanted, before brightness and cap
void  ledsShow(uint8_t brightnessPct);   // scale, cap, send
float ledsLastMa();                      // the estimated draw of the last frame sent
float ledsLastScale();                   // the cap's scale on the last frame (1 = not capped)
