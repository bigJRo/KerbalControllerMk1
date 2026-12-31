/***************************************************************************************
   keypad.cpp — TCA8418 (SCPS215G) and the PEC11R encoder.

   TCA8418: rows 0–3 and columns 0–7 in keypad mode (KP_GPIO1 = 0x0F, KP_GPIO2 = 0xFF;
   COL7 from 0.12.0, main board Rev D);
   hardware debounce on; key-event interrupt on. It holds INT (pin 2) low while events
   are queued (up to 10): each event is press (bit 7) and key code row × 10 + column + 1.
   The INT flag is cleared after the FIFO is emptied. It is also polled every 100 ms in
   case an edge was missed.

   Encoder: A and B (pins 29, 30, pulled up and RC-filtered on the keyboard) on CHANGE
   interrupts, decoded with the usual state table; one event per detent (the PEC11R
   rests with both high: 24 detents, 24 pulses per turn). Push (pin 10, active high) is
   polled and debounced. ENC_REVERSE, or the menu's ENCODER setting, swaps the direction.
****************************************************************************************/
#include "keypad.h"
#include "settings.h"
#include "keys.h"
#include "config.h"
#include "local_i2c.h"

#ifndef ENC_REVERSE
#define ENC_REVERSE 0
#endif

static const uint8_t R_CFG = 0x01, R_INT_STAT = 0x02, R_KEY_LCK_EC = 0x03, R_KEY_EVENT_A = 0x04;
static const uint8_t R_KP_GPIO1 = 0x1D, R_KP_GPIO2 = 0x1E, R_KP_GPIO3 = 0x1F;
static const uint8_t CFG_KE_IEN = 0x01, CFG_OVR_FLOW_IEN = 0x08;
static const uint32_t POLL_MS = 100;

static bool     g_present;
static uint8_t  g_q[32];
static uint8_t  g_qh, g_qt;
static uint32_t g_lastPollMs, g_releases;

static volatile int8_t g_encAcc;          // transitions since the last detent
static volatile int8_t g_encDetents;      // detents not yet taken by the service
static volatile uint8_t g_encState;
static bool     g_pushLevel, g_pushStable;
static uint32_t g_pushChangeMs;

static void push(uint8_t k) {
  uint8_t n = (uint8_t)((g_qt + 1) % sizeof g_q);
  if (n == g_qh) return;                   // full: dropped (32 presses unread)
  g_q[g_qt] = k; g_qt = n;
}
void    keypadInject(uint8_t k) { push(k); }
uint8_t keypadNext() { if (g_qh == g_qt) return K_NONE; uint8_t k = g_q[g_qh]; g_qh = (uint8_t)((g_qh + 1) % sizeof g_q); return k; }
bool    keypadPresent() { return g_present; }
uint32_t keypadReleases() { return g_releases; }

static void encIsr() {
  static const int8_t T[16] = { 0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0 };
  uint8_t s = (uint8_t)((digitalReadFast(PIN_ENC_A) ? 2 : 0) | (digitalReadFast(PIN_ENC_B) ? 1 : 0));
  g_encAcc += T[(g_encState << 2) | s];
  g_encState = s;
  if (s == 3) {                            // the detent
    if (g_encAcc >= 2) g_encDetents++;
    else if (g_encAcc <= -2) g_encDetents--;
    g_encAcc = 0;
  }
}

bool keypadBegin() {
  g_qh = g_qt = 0;
  pinMode(PIN_KEY_INT, INPUT_PULLUP);
  pinMode(PIN_KEY_RST, OUTPUT);
  digitalWrite(PIN_KEY_RST, LOW); delay(1);
  digitalWrite(PIN_KEY_RST, HIGH); delay(2);
  localBegin();
  g_present = localWriteReg(ADDR_TCA8418, R_KP_GPIO1, 0x0F) &&
              localWriteReg(ADDR_TCA8418, R_KP_GPIO2, 0xFF) &&
              localWriteReg(ADDR_TCA8418, R_KP_GPIO3, 0x00) &&
              localWriteReg(ADDR_TCA8418, R_CFG, CFG_KE_IEN | CFG_OVR_FLOW_IEN) &&
              localWriteReg(ADDR_TCA8418, R_INT_STAT, 0x1F);
  pinMode(PIN_ENC_A, INPUT);               // pull-ups on the keyboard (R8, R9)
  pinMode(PIN_ENC_B, INPUT);
  pinMode(PIN_ENC_PUSH, INPUT);            // pull-down on the keyboard (R12)
  g_encState = (uint8_t)((digitalReadFast(PIN_ENC_A) ? 2 : 0) | (digitalReadFast(PIN_ENC_B) ? 1 : 0));
  g_encAcc = g_encDetents = 0;
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_A), encIsr, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_B), encIsr, CHANGE);
  g_pushLevel = g_pushStable = digitalReadFast(PIN_ENC_PUSH) == HIGH;
  g_pushChangeMs = millis();
  g_lastPollMs = millis();
  return g_present;
}

static void readFifo() {
  uint8_t ec;
  for (uint8_t guard = 0; guard < 12; guard++) {
    if (!localReadReg(ADDR_TCA8418, R_KEY_LCK_EC, &ec, 1)) { g_present = false; return; }
    if ((ec & 0x0F) == 0) break;
    uint8_t e;
    if (!localReadReg(ADDR_TCA8418, R_KEY_EVENT_A, &e, 1)) { g_present = false; return; }
    uint8_t code = e & 0x7F;
    if (code == 0 || code > 80) continue;  // GPI events and empty reads
    uint8_t k = keyFromMatrix((uint8_t)((code - 1) / 10), (uint8_t)((code - 1) % 10));
    if (k == K_NONE) continue;
    if (e & 0x80) push(k); else g_releases++;
  }
  localWriteReg(ADDR_TCA8418, R_INT_STAT, 0x1F);
}

void keypadService() {
  uint32_t now = millis();
  if (digitalReadFast(PIN_KEY_INT) == LOW || now - g_lastPollMs >= POLL_MS) {
    g_lastPollMs = now;
    if (g_present) readFifo();
  }
  noInterrupts();
  int8_t d = g_encDetents; g_encDetents = 0;
  interrupts();
  if (ENC_REVERSE ^ settings().encReverse) d = (int8_t)-d;
  for (; d > 0; d--) push(K_ENC_CW);
  for (; d < 0; d++) push(K_ENC_CCW);
  bool lvl = digitalReadFast(PIN_ENC_PUSH) == HIGH;
  if (lvl != g_pushLevel) { g_pushLevel = lvl; g_pushChangeMs = now; }
  if (lvl != g_pushStable && now - g_pushChangeMs >= ENC_PUSH_DEBOUNCE_MS) {
    g_pushStable = lvl;
    if (lvl) push(K_ENC_PUSH);
  }
}
