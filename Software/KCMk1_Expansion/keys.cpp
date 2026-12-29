/***************************************************************************************
   keys.cpp — key names and the matrix map (design §2.1; spec §7.1, §7.2). The matrix is
   ROW0–ROW3 by COLUMN_0–COLUMN_7 (keyboard KC-01-2712 Rev C, main board Rev D); every
   position is a key. The encoder's push is its own pin (PIN_ENC_PUSH), not in the matrix.
****************************************************************************************/
#include "keys.h"
#include <strings.h>

static const char *const NAMES[K_COUNT] = {
  "A", "B", "C", "ITEM", "1", "2", "3", "RESUME",
  "FAULTSUMM", "ACK", "MSGRESET", "EXEC", "4", "5", "6", "CLEAR",
  "SYSSUMM", "INFO", "PAGE", "OPS", "7", "8", "9", ".",
  "MENU", "MARK", "HOLD", "SPEC", "-", "0", "+", "PRO"
};

const char *keyName(uint8_t k) {
  if (k < K_COUNT) return NAMES[k];
  switch (k) { case K_ENC_PUSH: return "ENC"; case K_ENC_CW: return "ENC+"; case K_ENC_CCW: return "ENC-"; }
  return "?";
}

uint8_t keyByName(const char *n) {
  for (uint8_t k = 0; k < K_COUNT; k++) if (strcasecmp(n, NAMES[k]) == 0) return k;
  if (strcasecmp(n, "ENC") == 0) return K_ENC_PUSH;
  if (strcasecmp(n, "ENC+") == 0) return K_ENC_CW;
  if (strcasecmp(n, "ENC-") == 0) return K_ENC_CCW;
  if (strcasecmp(n, "FSUMM") == 0 || strcasecmp(n, "FAULT") == 0) return K_FSUMM;
  if (strcasecmp(n, "SSUMM") == 0 || strcasecmp(n, "SYS") == 0) return K_SSUMM;
  if (strcasecmp(n, "RESET") == 0 || strcasecmp(n, "MSGRST") == 0) return K_MSGRST;
  if (strcasecmp(n, "DOT") == 0) return K_DOT;
  if (strcasecmp(n, "PLUS") == 0) return K_PLUS;
  if (strcasecmp(n, "MINUS") == 0) return K_MINUS;
  return K_NONE;
}

int keyDigit(uint8_t k) {
  switch (k) {
    case K_0: return 0; case K_1: return 1; case K_2: return 2; case K_3: return 3; case K_4: return 4;
    case K_5: return 5; case K_6: return 6; case K_7: return 7; case K_8: return 8; case K_9: return 9;
  }
  return -1;
}

uint8_t keyFromMatrix(uint8_t row, uint8_t col) {
  return (row < 4 && col < 8) ? (uint8_t)(row * 8 + col) : (uint8_t)K_NONE;
}
