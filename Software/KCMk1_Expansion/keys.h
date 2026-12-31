/***************************************************************************************
   keys.h — the 32 keys and the encoder as one event stream (keypad.cpp). 0.12.0 (E-47,
   Expansion_Interface_Design.md §2): a 4 × 8 keyboard, the encoder over the gap left of RESUME.
   Key ids follow the LED chain and the switches (SW1–SW32, LED1–LED32): left to right,
   top to bottom, so a key's id is also its matrix position (row × 8 + column).

     A          B     C          ITEM  1 2 3  RESUME
     FAULT SUMM ACK   MSG RESET  EXEC  4 5 6  CLEAR
     SYS SUMM   INFO  PAGE       OPS   7 8 9  .
     MENU       MARK  HOLD       SPEC  − 0 +  PRO
****************************************************************************************/
#pragma once
#include <Arduino.h>

enum KeyId : uint8_t {
  K_A = 0, K_B, K_C, K_ITEM, K_1, K_2, K_3, K_RESUME,
  K_FSUMM, K_ACK, K_MSGRST, K_EXEC, K_4, K_5, K_6, K_CLEAR,
  K_SSUMM, K_INFO, K_PAGE, K_OPS, K_7, K_8, K_9, K_DOT,
  K_MENU, K_MARK, K_HOLD, K_SPEC, K_MINUS, K_0, K_PLUS, K_PRO,
  K_COUNT,
  K_ENC_PUSH = 0x40, K_ENC_CW, K_ENC_CCW,          // the encoder, as events
  K_NONE = 0xFF
};

const char *keyName(uint8_t k);
uint8_t     keyByName(const char *name);   // case-insensitive; K_NONE if unknown
int         keyDigit(uint8_t k);           // 0–9, or −1
uint8_t     keyFromMatrix(uint8_t row, uint8_t col);   // row 0–3, column 0–7 → KeyId
