/***************************************************************************************
   local_i2c.cpp — bit-banged I2C master on the local bus (SCL 4, SDA 5), open drain
   on the board's 10 kΩ pull-ups (KC-01-2702 R5, R6), about 100 kHz. The host build
   routes the same calls to a simulated bus (LocalWire).
****************************************************************************************/
#include "local_i2c.h"
#include "config.h"

#if defined(KCM_HOST)
#include <Wire.h>
void localBegin() { LocalWire.begin(); }
bool localWriteReg(uint8_t addr, uint8_t reg, uint8_t v) {
  LocalWire.beginTransmission(addr); LocalWire.write(reg); LocalWire.write(v);
  return LocalWire.endTransmission() == 0;
}
bool localReadReg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t n) {
  LocalWire.beginTransmission(addr); LocalWire.write(reg);
  if (LocalWire.endTransmission(false) != 0) return false;
  if (LocalWire.requestFrom(addr, n) != n) return false;
  for (uint8_t i = 0; i < n; i++) buf[i] = (uint8_t)LocalWire.read();
  return true;
}
#else
static const uint8_t HALF_US = 5;
static inline void sclHigh() { pinMode(PIN_LOCAL_SCL, INPUT); }
static inline void sclLow()  { pinMode(PIN_LOCAL_SCL, OUTPUT); digitalWriteFast(PIN_LOCAL_SCL, LOW); }
static inline void sdaHigh() { pinMode(PIN_LOCAL_SDA, INPUT); }
static inline void sdaLow()  { pinMode(PIN_LOCAL_SDA, OUTPUT); digitalWriteFast(PIN_LOCAL_SDA, LOW); }
static inline void half()    { delayMicroseconds(HALF_US); }

static void sclRelease() {                 // allow clock stretching, bounded
  sclHigh();
  for (uint16_t i = 0; i < 1000 && digitalReadFast(PIN_LOCAL_SCL) == LOW; i++) delayMicroseconds(1);
}
static void start() { sdaHigh(); sclRelease(); half(); sdaLow(); half(); sclLow(); }
static void stop()  { sdaLow(); half(); sclRelease(); half(); sdaHigh(); half(); }
static bool writeByte(uint8_t b) {
  for (uint8_t i = 0; i < 8; i++) {
    if (b & 0x80) sdaHigh(); else sdaLow();
    b <<= 1; half(); sclRelease(); half(); sclLow();
  }
  sdaHigh(); half(); sclRelease(); half();
  bool ack = digitalReadFast(PIN_LOCAL_SDA) == LOW;
  sclLow();
  return ack;
}
static uint8_t readByte(bool ack) {
  uint8_t b = 0;
  sdaHigh();
  for (uint8_t i = 0; i < 8; i++) {
    half(); sclRelease(); half();
    b = (uint8_t)(b << 1) | (digitalReadFast(PIN_LOCAL_SDA) ? 1 : 0);
    sclLow();
  }
  if (ack) sdaLow(); else sdaHigh();
  half(); sclRelease(); half(); sclLow(); sdaHigh();
  return b;
}

void localBegin() { sdaHigh(); sclHigh(); }

bool localWriteReg(uint8_t addr, uint8_t reg, uint8_t v) {
  start();
  bool ok = writeByte((uint8_t)(addr << 1)) && writeByte(reg) && writeByte(v);
  stop();
  return ok;
}

bool localReadReg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t n) {
  start();
  if (!writeByte((uint8_t)(addr << 1)) || !writeByte(reg)) { stop(); return false; }
  start();                                 // repeated start
  if (!writeByte((uint8_t)(addr << 1) | 1)) { stop(); return false; }
  for (uint8_t i = 0; i < n; i++) buf[i] = readByte(i + 1 < n);
  stop();
  return true;
}
#endif
