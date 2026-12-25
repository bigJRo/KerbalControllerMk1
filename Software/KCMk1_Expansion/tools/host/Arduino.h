// Host stand-in for the Arduino / Teensy 4.1 core, for the KCMk1_Expansion host build and
// selftest (tools/host_build.py). Taken from KCMk1_Master's, with I2C target mode (the
// expansion is a target on EXT), pin interrupts (the encoder) and the local bus. Unlike the displays' stub, this one RUNS: time, pins,
// Serial and the I2C bus are simulated, and a test can attach simulated devices to the
// bus and read back everything the firmware sent.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <cmath>
#include <strings.h>
#include <string>
#include <vector>

#define KCM_HOST 1

typedef unsigned char byte;
typedef bool boolean;
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define INPUT_PULLDOWN 3
#define F(x) (x)
#define PROGMEM
#define DMAMEM
#define bitRead(v, b) (((v) >> (b)) & 0x01)
#define bitSet(v, b) ((v) |= (1UL << (b)))
#define bitClear(v, b) ((v) &= ~(1UL << (b)))
#ifndef PI
#define PI 3.1415926535897932384626433832795
#define HALF_PI 1.5707963267948966192313216916398
#define TWO_PI 6.283185307179586476925286766559
#define DEG_TO_RAD 0.017453292519943295769236907684886
#define RAD_TO_DEG 57.295779513082320876798154814105
#define radians(deg) ((deg) * DEG_TO_RAD)
#define degrees(rad) ((rad) * RAD_TO_DEG)
#define sq(x) ((x) * (x))
#define HEX 16
#define DEC 10
#define BIN 2
#define lowByte(w) ((uint8_t)((w) & 0xff))
#define highByte(w) ((uint8_t)((w) >> 8))
#define abs(x) ((x) > 0 ? (x) : -(x))
#define F_CPU 600000000
// Teensy 4.1 registers the display library's reboot helpers touch (never called here)
inline volatile uint32_t &stubReg() { static volatile uint32_t r = 0; return r; }
#define SCB_AIRCR    stubReg()
#define USB1_USBCMD  stubReg()
#define USB1_USBSTS  stubReg()
#define USB1_USBINTR stubReg()
#define USB1_PORTSC1 stubReg()
#define USB1_USBMODE stubReg()
#define CCM_CCGR6    stubReg()
inline long random(long) { return 0; }
inline long random(long, long) { return 0; }
inline void randomSeed(unsigned long) {}
inline long map(long x, long a, long b, long c, long d) { return (x - a) * (d - c) / (b - a) + c; }
inline char *dtostrf(double v, int w, int p, char *b) { sprintf(b, "%*.*f", w, p, v); return b; }
inline void tone(int, unsigned int, unsigned long = 0) {}
inline void noTone(int) {}
#endif
#define min(a, b) ((a) < (b) ? (a) : (b))
#define max(a, b) ((a) > (b) ? (a) : (b))
#define constrain(x, l, h) ((x) < (l) ? (l) : ((x) > (h) ? (h) : (x)))

/*------------------------------------------------------------------------------------
  Time. delay() advances the clock, so a firmware wait loop finishes in a test.
------------------------------------------------------------------------------------*/
inline uint32_t &stubMillis() { static uint32_t m = 0; return m; }
inline uint32_t &stubMicroExtra() { static uint32_t u = 0; return u; }
inline uint32_t millis() { return stubMillis(); }
inline uint32_t micros() { return stubMillis() * 1000u + stubMicroExtra(); }
typedef void (*StubDelayHook)();
inline StubDelayHook &stubDelayHook() { static StubDelayHook h = nullptr; return h; }
// delay() advances the clock and gives a test a turn (the boot hold waits in delay()).
inline void delay(uint32_t ms) { stubMillis() += ms; if (stubDelayHook()) stubDelayHook()(); }
inline void delayMicroseconds(uint32_t us) { stubMicroExtra() += us; }
inline void yield() {}

/*------------------------------------------------------------------------------------
  Pins. stubPin(p) is the level digitalRead sees; writes are recorded per pin.
------------------------------------------------------------------------------------*/
struct StubPins { int level[64]; int mode[64]; std::vector<std::pair<int, int>> writes; };
inline StubPins &stubPins() { static StubPins p; return p; }
inline int &stubPin(int p) { return stubPins().level[p & 63]; }
inline void pinMode(int p, int m) { stubPins().mode[p & 63] = m; }
inline void digitalWrite(int p, int v) { stubPins().level[p & 63] = v; stubPins().writes.push_back({p, v}); }
inline void digitalWriteFast(int p, int v) { digitalWrite(p, v); }
inline int  digitalRead(int p) { return stubPins().level[p & 63]; }
inline int  digitalReadFast(int p) { return stubPins().level[p & 63]; }
inline int  analogRead(int) { return 0; }
inline void analogWrite(int, int) {}
inline void noInterrupts() {}
inline void interrupts() {}
#define CHANGE 4
#define FALLING 2
#define RISING 3
inline int digitalPinToInterrupt(int p) { return p; }
typedef void (*StubIsr)();
inline StubIsr *stubIsrs() { static StubIsr f[64]; return f; }
inline void attachInterrupt(int p, StubIsr f, int) { stubIsrs()[p & 63] = f; }
inline void detachInterrupt(int p) { stubIsrs()[p & 63] = nullptr; }
// A test changes a pin and fires its interrupt, as the chip would on CHANGE.
inline void stubPinEdge(int p, int level) { stubPin(p) = level; if (stubIsrs()[p & 63]) stubIsrs()[p & 63](); }

/*------------------------------------------------------------------------------------
  Teensy 4.1 specifics the board code touches.
------------------------------------------------------------------------------------*/
inline uint32_t &stubSrsr() { static uint32_t v = 1; return v; }   // power-on by default
// SRC_SRSR is write-1-to-clear on the chip; the stub keeps the last value written for
// inspection and lets the test set the next boot's value directly.
#define SRC_SRSR (stubSrsr())
inline uint32_t *stubRetain() { static uint32_t r[4]; return r; }  // SNVS_LPGPR0..3
inline uint32_t &stubRtc() { static uint32_t s = 1000; return s; }
inline unsigned long rtc_get() { return stubRtc(); }

/*------------------------------------------------------------------------------------
  String (the displays' stub's: what KerbalDisplayCommon uses).
------------------------------------------------------------------------------------*/
struct String {
  std::string s;
  String() {}
  String(const char *c) : s(c ? c : "") {}
  String(const std::string &x) : s(x) {}
  String(char c) : s(1, c) {}
  String(int v) : s(std::to_string(v)) {}
  String(unsigned v) : s(std::to_string(v)) {}
  String(long v) : s(std::to_string(v)) {}
  String(unsigned long v) : s(std::to_string(v)) {}
  String(long long v) : s(std::to_string(v)) {}
  String(float v, int d = 2) { char b[32]; snprintf(b, 32, "%.*f", d, (double)v); s = b; }
  String(double v, int d = 2) { char b[32]; snprintf(b, 32, "%.*f", d, v); s = b; }
  String operator+(const String &o) const { return String(s + o.s); }
  String operator+(const char *o) const { return String(s + o); }
  String operator+(char c) const { return String(s + c); }
  String &operator+=(const String &o) { s += o.s; return *this; }
  String &operator+=(const char *o) { s += o; return *this; }
  String &operator+=(char c) { s += c; return *this; }
  bool operator==(const String &o) const { return s == o.s; }
  bool operator!=(const String &o) const { return s != o.s; }
  bool operator==(const char *o) const { return s == o; }
  bool operator!=(const char *o) const { return s != o; }
  size_t length() const { return s.size(); }
  const char *c_str() const { return s.c_str(); }
  char charAt(size_t i) const { return s[i]; }
  char operator[](size_t i) const { return s[i]; }
  String substring(size_t a) const { return String(s.substr(a)); }
  String substring(size_t a, size_t b) const { return String(s.substr(a, b - a)); }
  int indexOf(char c) const { auto p = s.find(c); return p == std::string::npos ? -1 : (int)p; }
  int indexOf(const char *c) const { auto p = s.find(c); return p == std::string::npos ? -1 : (int)p; }
  bool startsWith(const char *c) const { return s.rfind(c, 0) == 0; }
  void toCharArray(char *b, size_t n) const { snprintf(b, n, "%s", s.c_str()); }
  void toUpperCase() {}
  void trim() {}
  float toFloat() const { return atof(s.c_str()); }
  int toInt() const { return atoi(s.c_str()); }
  void reserve(size_t) {}
};
inline String operator+(const char *a, const String &b) { return String(std::string(a) + b.s); }

/*------------------------------------------------------------------------------------
  Serial. Output is captured in `out`; a test queues console input with stubType().
------------------------------------------------------------------------------------*/
struct Stream {
  std::string out, in;
  size_t inPos = 0;
  int writeRoom = 4096;                        // what availableForWrite() reports
  virtual ~Stream() {}
  virtual int available() { return (int)(in.size() - inPos); }
  virtual int read() { return inPos < in.size() ? (uint8_t)in[inPos++] : -1; }
  virtual int peek() { return inPos < in.size() ? (uint8_t)in[inPos] : -1; }
  virtual size_t write(uint8_t c) { out.push_back((char)c); return 1; }
  virtual size_t write(const uint8_t *b, size_t n) { out.append((const char *)b, n); return n; }
  int availableForWrite() { return writeRoom; }
  void flush() {}
  size_t print(const char *s) { return write((const uint8_t *)s, strlen(s)); }
  size_t print(char *s) { return print((const char *)s); }
  size_t print(const String &v) { return print(v.c_str()); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t print(double v, int d = 2) { char b[48]; snprintf(b, sizeof b, "%.*f", d, v); return print(b); }
  size_t print(float v, int d = 2) { return print((double)v, d); }
  template <class T> size_t print(T v, int base = 10) {
    char b[40];
    if (base == 16) snprintf(b, sizeof b, "%llX", (unsigned long long)v); else snprintf(b, sizeof b, "%lld", (long long)v);
    return print(b);
  }
  size_t println() { return write((const uint8_t *)"\r\n", 2); }
  template <class T> size_t println(const T &v) { size_t n = print(v); return n + println(); }
  template <class T> size_t println(const T &v, int b) { size_t n = print(v, b); return n + println(); }
  void stubType(const char *s) { in += s; }
};
struct HardwareSerial : Stream {
  bool dtr = true;                             // a USB serial port is open on the PC (a test can clear it)
  void begin(long) {}
  void end() {}
  operator bool() const { return dtr; }
};
typedef HardwareSerial usb_serial_class;
extern HardwareSerial Serial, SerialUSB1;

/*------------------------------------------------------------------------------------
  I2C. A test attaches a SimDevice per address; an address with none NACKs.
  Every transaction is logged (address, direction, bytes).
------------------------------------------------------------------------------------*/
struct SimDevice {
  virtual ~SimDevice() {}
  virtual bool onWrite(const uint8_t *b, int n, bool stop) = 0;   // false = NACK the data
  virtual int  onRead(uint8_t *b, int n) = 0;                      // bytes supplied
};
struct WireRec { uint8_t addr; bool read; std::vector<uint8_t> b; uint32_t ms; };

class TwoWire {
 public:
  SimDevice *dev[128] = {};
  std::vector<WireRec> log;
  uint8_t txAddr = 0, tx[256]; int txN = 0;
  uint8_t rx[256]; int rxN = 0, rxI = 0;
  bool begun = false; uint32_t clock = 0;
  int targetAddr = -1; int begins = 0;
  void (*recvCb)(int) = nullptr; void (*reqCb)() = nullptr;
  void attach(uint8_t a, SimDevice *d) { dev[a & 127] = d; }
  void detach(uint8_t a) { dev[a & 127] = nullptr; }
  void begin() { begun = true; begins++; }
  void begin(uint8_t a) { begun = true; targetAddr = a; begins++; }
  void onReceive(void (*f)(int)) { recvCb = f; }
  void onRequest(void (*f)()) { reqCb = f; }
  // Target mode, driven by a test as the bus master: a write lands in rx and fires
  // onReceive; a read fires onRequest, whose write() calls fill tx.
  bool masterWrite(const uint8_t *b, int n) {
    if (targetAddr < 0 || !recvCb) return false;
    memcpy(rx, b, n); rxN = n; rxI = 0; recvCb(n); return true;
  }
  int masterRead(uint8_t *b, int n) {
    if (targetAddr < 0 || !reqCb) return 0;
    txN = 0; reqCb(); int k = txN < n ? txN : n; memcpy(b, tx, k); return k;
  }
  void setClock(uint32_t c) { clock = c; }
  void beginTransmission(uint8_t a) { txAddr = a; txN = 0; }
  size_t write(uint8_t v) { if (txN < 256) tx[txN++] = v; return 1; }
  size_t write(const uint8_t *b, size_t n) { for (size_t i = 0; i < n; i++) write(b[i]); return n; }
  uint8_t endTransmission(bool stop = true) {
    log.push_back({txAddr, false, std::vector<uint8_t>(tx, tx + txN), millis()});
    SimDevice *d = dev[txAddr & 127];
    if (!d) return 2;
    return d->onWrite(tx, txN, stop) ? 0 : 3;
  }
  uint8_t requestFrom(uint8_t a, uint8_t n, bool = true) {
    rxN = rxI = 0;
    SimDevice *d = dev[a & 127];
    if (d) rxN = d->onRead(rx, n);
    log.push_back({a, true, std::vector<uint8_t>(rx, rx + rxN), millis()});
    return (uint8_t)rxN;
  }
  int available() { return rxN - rxI; }
  int read() { return rxI < rxN ? rx[rxI++] : -1; }
};
extern TwoWire Wire, Wire1, Wire2, LocalWire;   // LocalWire: the bit-banged local bus (pins 4 / 5)
