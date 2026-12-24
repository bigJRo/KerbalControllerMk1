/***************************************************************************************
   keys.h — the 25 keys and the encoder as one event stream (keypad.cpp, encoder.cpp).
   Key ids follow the LED chain (spec §7.3, Figure 7-1): left to right, top to bottom.
****************************************************************************************/
#pragma once
#include <Arduino.h>

enum KeyId : uint8_t {
  K_PROG = 0, K_HOLD, K_MENU, K_INFO, K_MARK, K_PAGE,
  K_VERB, K_PLUS, K_7, K_8, K_9, K_CLR, K_ENTR,
  K_NOUN, K_MINUS, K_4, K_5, K_6, K_PRO, K_RSET,
  K_0, K_1, K_2, K_3, K_KEYREL,
  K_COUNT,
  K_ENC_PUSH = 0x40, K_ENC_CW, K_ENC_CCW,          // the encoder, as events
  K_NONE = 0xFF
};

const char *keyName(uint8_t k);
uint8_t     keyByName(const char *name);   // case-insensitive; K_NONE if unknown
int         keyDigit(uint8_t k);           // 0–9, or −1
uint8_t     keyFromMatrix(uint8_t row, uint8_t col);   // row 0–3, column 0–6 → KeyId (K_NONE: empty position)
