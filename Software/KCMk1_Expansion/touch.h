/***************************************************************************************
   touch.h — the FT5316 capacitive touch (0x38) on the local bus (pins 4 / 5, shared
   with the TCA8418 through local_i2c, all on the main thread), /RST on pin 3. Polled
   every TOUCH_POLL_MS, as KCM_Touch does (the INT line is not needed). Both axes are
   inverted to display space, as KCM_Touch's defaults for this panel (vendor demo).

   One tap per touch: the first point's position when a finger lands; nothing more
   until every finger has lifted, and at least TOUCH_GAP_MS between taps.
****************************************************************************************/
#pragma once
#include <Arduino.h>

void touchBegin();                          // reset pulse and probe (about 300 ms)
void touchService();                        // every loop()
bool touchPresent();                        // the FT5316 answered at boot
bool touchNextTap(int16_t &x, int16_t &y);  // a tap since the last call
uint32_t touchTaps();                       // taps since boot (the console)
