/***************************************************************************************
   i2c_bus.cpp — bounded, counted I2C on the BUS.

   The Teensy 4 Wire library bounds every transaction itself; what it cannot do is free
   a bus that a device holds low (a reset mid-byte leaves the slave driving SDA). That
   shows as SDA low with no transfer in progress, and is freed by clocking SCL until
   the slave lets go, then a STOP (the standard 9-clock recovery).
****************************************************************************************/
#include "i2c_bus.h"
#include "config.h"
#include "debug.h"
#include <Wire.h>

// One per bus: the main BUS (Wire) and EXT (Wire1, the expansion; I2C spec §15.5).
// Their counts are kept apart, so a fault on one never shows on the other's.
struct BusCtx {
  TwoWire    &w;
  uint8_t     sda, scl;
  uint32_t    clock;
  const char *tag;          // debug prefix: "" for the main bus, "EXT " for EXT
  BusStats    stats;
};
static BusCtx g_main = { Wire,  PIN_SDA_BUS, PIN_SCL_BUS, I2C_CLOCK_HZ,     "",     {} };
static BusCtx g_ext  = { Wire1, PIN_SDA_EXT, PIN_SCL_EXT, EXT_I2C_CLOCK_HZ, "EXT ", {} };

const BusStats &busStats()    { return g_main.stats; }
const BusStats &extBusStats() { return g_ext.stats; }

const char *busResultName(BusResult r) {
  switch (r) {
    case BUS_OK:        return "ok";
    case BUS_TOO_LONG:  return "too long";
    case BUS_NACK_ADDR: return "no answer";
    case BUS_NACK_DATA: return "data NACK";
    case BUS_OTHER:     return "bus error";
    case BUS_SHORT:     return "short read";
  }
  return "?";
}

static void countError(BusCtx &c, BusResult r, uint8_t addr, const char *what) {
  switch (r) {
    case BUS_NACK_ADDR: c.stats.nackAddr++; break;
    case BUS_NACK_DATA: c.stats.nackData++; break;
    case BUS_SHORT:     c.stats.shortReads++; break;
    default:            c.stats.other++; break;
  }
  dbg(DBG_I2C, "%s%s 0x%02X: %s", c.tag, what, addr, busResultName(r));
}

static void begin(BusCtx &c) {
  c.w.begin();
  c.w.setClock(c.clock);
}

// SDA held low: clock SCL until the target lets go, then a STOP. `always` re-begins the
// bus even when SDA was already high: reading the pin takes it from the I2C block, so a
// check on a running bus must hand it back.
static bool recover(BusCtx &c, bool always) {
  pinMode(c.sda, INPUT);
  if (digitalRead(c.sda) == HIGH) {
    if (always) begin(c);
    return true;                                       // nothing to free
  }
  c.stats.recoveries++;
  pinMode(c.scl, OUTPUT);
  for (uint8_t i = 0; i < 9 && digitalRead(c.sda) == LOW; i++) {
    digitalWrite(c.scl, LOW);  delayMicroseconds(5);
    digitalWrite(c.scl, HIGH); delayMicroseconds(5);
  }
  // STOP: SDA low → high while SCL is high.
  pinMode(c.sda, OUTPUT);
  digitalWrite(c.sda, LOW);  delayMicroseconds(5);
  digitalWrite(c.scl, HIGH); delayMicroseconds(5);
  digitalWrite(c.sda, HIGH); delayMicroseconds(5);
  pinMode(c.sda, INPUT);
  pinMode(c.scl, INPUT);
  bool freed = digitalRead(c.sda) == HIGH;
  begin(c);
  if (freed) dbgErr(DBG_I2C, "%sbus held low: recovered", c.tag);
  else       dbgErr(DBG_I2C, "%sbus held low: recovery failed (SDA still low)", c.tag);
  return freed;
}

static BusResult write(BusCtx &c, uint8_t addr, const uint8_t *buf, uint8_t n) {
  c.stats.writes++;
  c.w.beginTransmission(addr);
  if (n) c.w.write(buf, n);
  uint8_t r = c.w.endTransmission();
  BusResult res = (r <= BUS_OTHER) ? (BusResult)r : BUS_OTHER;
  if (res != BUS_OK) countError(c, res, addr, "write");
  return res;
}

static BusResult readAtLeast(BusCtx &c, uint8_t addr, uint8_t *buf, uint8_t n, uint8_t min, uint8_t *gotOut) {
  c.stats.reads++;
  uint8_t got = c.w.requestFrom(addr, n);
  uint8_t i = 0;
  while (c.w.available() && i < n) buf[i++] = (uint8_t)c.w.read();
  while (c.w.available()) c.w.read();
  if (gotOut) *gotOut = i;
  if (got == 0 && i == 0) { countError(c, BUS_NACK_ADDR, addr, "read"); return BUS_NACK_ADDR; }
  if (i < min) { countError(c, BUS_SHORT, addr, "read"); return BUS_SHORT; }
  return BUS_OK;
}

/*-------------------------------------------------------------------------------------
  The main BUS (Wire)
-------------------------------------------------------------------------------------*/
bool busRecover() { return recover(g_main, false); }

void busInit() {
  memset(&g_main.stats, 0, sizeof g_main.stats);
  recover(g_main, false);
  begin(g_main);
}

BusResult busWrite(uint8_t addr, const uint8_t *buf, uint8_t n) { return write(g_main, addr, buf, n); }

BusResult busReadAtLeast(uint8_t addr, uint8_t *buf, uint8_t n, uint8_t min, uint8_t *gotOut) {
  return readAtLeast(g_main, addr, buf, n, min, gotOut);
}

BusResult busRead(uint8_t addr, uint8_t *buf, uint8_t n) {
  return readAtLeast(g_main, addr, buf, n, n, nullptr);
}

BusResult busReadReg(uint8_t addr, uint8_t reg, uint8_t *buf, uint8_t n) {
  g_main.stats.writes++;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  uint8_t r = Wire.endTransmission(false);    // repeated start
  if (r != 0) {
    BusResult res = (r <= BUS_OTHER) ? (BusResult)r : BUS_OTHER;
    countError(g_main, res, addr, "reg");
    return res;
  }
  return busRead(addr, buf, n);
}

bool busProbe(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission() == 0;
}

/*-------------------------------------------------------------------------------------
  EXT (Wire1): the expansion's bus. Nothing here touches the main bus.
-------------------------------------------------------------------------------------*/
void extBusInit() {
  memset(&g_ext.stats, 0, sizeof g_ext.stats);
  recover(g_ext, true);
}
bool      extBusRecover() { return recover(g_ext, true); }
BusResult extBusWrite(uint8_t addr, const uint8_t *buf, uint8_t n) { return write(g_ext, addr, buf, n); }
BusResult extBusRead(uint8_t addr, uint8_t *buf, uint8_t n) { return readAtLeast(g_ext, addr, buf, n, n, nullptr); }
