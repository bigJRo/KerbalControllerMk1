/***************************************************************************************
   keys.cpp — key names and the matrix map (spec §7.1, §7.2; Figure 7-1). The matrix
   columns are COLUMN_0–COLUMN_6; the encoder takes row 0, column 6 (not a key).
****************************************************************************************/
#include "keys.h"
#include <strings.h>

static const char *const NAMES[K_COUNT] = {
  "PROG", "HOLD", "MENU", "INFO", "MARK", "PAGE",
  "VERB", "+", "7", "8", "9", "CLR", "ENTR",
  "NOUN", "-", "4", "5", "6", "PRO", "RSET",
  "0", "1", "2", "3", "KEYREL"
};

static const uint8_t MATRIX[4][7] = {
  { K_PROG, K_HOLD,  K_MENU, K_INFO, K_MARK, K_PAGE,   K_NONE },
  { K_VERB, K_PLUS,  K_7,    K_8,    K_9,    K_CLR,    K_ENTR },
  { K_NOUN, K_MINUS, K_4,    K_5,    K_6,    K_PRO,    K_RSET },
  { K_NONE, K_0,     K_1,    K_2,    K_3,    K_KEYREL, K_NONE },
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
  if (strcasecmp(n, "REL") == 0 || strcasecmp(n, "KEY REL") == 0) return K_KEYREL;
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
  return (row < 4 && col < 7) ? MATRIX[row][col] : (uint8_t)K_NONE;
}
