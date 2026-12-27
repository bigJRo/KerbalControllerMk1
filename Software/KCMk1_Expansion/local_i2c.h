/***************************************************************************************
   local_i2c.h — the local bus (pins 4 / 5, software I2C): the TCA8418 keypad scanner.
   The FT5316 touch controller shares the bus through KCM_Touch's own bit-bang; both run
   on the main thread, so they never overlap.
****************************************************************************************/
#pragma once
#include <Arduino.h>

void localBegin();
bool localWriteReg(uint8_t addr, uint8_t reg, uint8_t v);
bool localReadReg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t n);   // pointer write, repeated start, read
