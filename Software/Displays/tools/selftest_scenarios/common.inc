// Shared harness for tools/behaviour_selftest.py, prepended to each panel's scenario
// file and appended to the concatenated sketch (so it sees every tab's globals).
//
// The build leaves out KCM_Touch.cpp (its FT5316 driver bit-bangs I2C); the fakes
// below stand in for it, so a scenario can put fingers on the panel.

HardwareSerial Serial, SerialUSB1, Serial1, Serial2, Serial3;
TwoWire Wire, Wire1, Wire2;
volatile uint32_t ARM_DWT_CYCCNT, ARM_DWT_CTRL, ARM_DEMCR;

static int st_fails = 0, st_checks = 0;
#define CHECK(c, m) do { st_checks++; bool ok_ = (c); printf("  %s %s\n", ok_ ? "ok  " : "FAIL", m); \
                         if (!ok_) st_fails++; } while (0)
#define SECTION(s) printf("%s\n", s)
static int stDone() { printf("%d of %d checks failed\n", st_fails, st_checks); return st_fails != 0; }

// ---- Fake touch controller --------------------------------------------------------
static TouchResult st_touch;
bool        isTouched()            { return st_touch.count > 0; }
TouchResult readTouch()            { return st_touch; }
void        setupTouch()           {}
bool        probeTouch()           { return true; }
void        clearTouchISR()        {}
uint32_t    touchISRCount()        { return 0; }
void        setTouchDebug(bool)    {}
static void touchAt(uint16_t x, uint16_t y) { st_touch = TouchResult(); st_touch.count = 1; st_touch.points[0].x = x; st_touch.points[0].y = y; }
static void touch2(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1) {
  st_touch = TouchResult(); st_touch.count = 2;
  st_touch.points[0].x = x0; st_touch.points[0].y = y0; st_touch.points[0].id = 0;
  st_touch.points[1].x = x1; st_touch.points[1].y = y1; st_touch.points[1].id = 1;
}
static void untouch() { st_touch = TouchResult(); }

// ---- Driving the panel ------------------------------------------------------------
static void frames(int n) { for (int i = 0; i < n; i++) { loop(); stubMillis() += 50; } }
static void feed(byte t, const void *p, byte n) { onSimpitMessage(t, (byte *)p, n); }
static void scene(uint8_t v) { feed(SCENE_CHANGE_MESSAGE, &v, 1); }   // 0 flight, 1 not
static void vesselChange(uint8_t v) { feed(VESSEL_CHANGE_MESSAGE, &v, 1); }   // 1 switch, 2 dock, 3 undock
static const uint8_t ST_PROCEED = 0x20, ST_DEMO = 0x02;
// A tap: touch, a few frames, release, a few frames (past the debounce).
static void tap(uint16_t x, uint16_t y) { touchAt(x, y); frames(2); untouch(); frames(10); }   // 600 ms: past the 500 ms debounce

// ---- Backlight checks, shared by the three panels ----------------------------------
// onStandby(): put the panel on its standby screen; inFlight(): off it.
static void blFrame(uint8_t flight, uint8_t standby) { uint8_t b[4] = { KCM_I2C_SYNC_BACKLIGHT, flight, standby, 0 }; blLatch(b); }
static void backlightChecks(void (*onStandby)(), void (*inFlight)()) {
  SECTION("backlight");
  inFlight(); frames(10);
  CHECK(kcmBacklightPct() == KCM_BL_BRIGHTNESS_PCT, "before any frame: the configured flight level");
  onStandby(); frames(10);
  CHECK(kcmBacklightPct() == KCM_BL_STANDBY_PCT, "standby screen: the configured standby level");
  inFlight(); frames(10);
  blFrame(40, 10); frames(1);
  uint8_t mid = kcmBacklightPct();
  CHECK(mid < KCM_BL_BRIGHTNESS_PCT && mid > 40, "a new level ramps, it does not step");
  frames(10);
  CHECK(kcmBacklightPct() == 40, "the master's flight level, within the ramp time");
  onStandby(); frames(10);
  CHECK(kcmBacklightPct() == 10, "and its standby level on the standby screen");
  blFrame(0, 0); frames(10);
  CHECK(kcmBacklightPct() == KCM_BL_MIN_PCT, "0 % is clamped to the floor: never black");
  blFrame(250, 250); inFlight(); frames(10);
  CHECK(kcmBacklightPct() == 100, "over 100 % is clamped to 100");
  blFrame(KCM_BL_BRIGHTNESS_PCT, KCM_BL_STANDBY_PCT); frames(10);
}

// ---- RST from the master, shared by the three panels ------------------------------
// The master pulls RST (pin 1) low for 10 ms; the panel restarts its I2C target and
// redraws, once per pulse, and ignores a glitch shorter than KDC_RST_MIN_US.
static void rstLevel(int v) {
  stubFastPin(KCM_I2C_RST_PIN) = v;
  if (stubIsr(KCM_I2C_RST_PIN)) stubIsr(KCM_I2C_RST_PIN)();
}
static void rstPulse(uint32_t us) { rstLevel(LOW); stubMicros() += us; rstLevel(HIGH); stubMicros() += 1000; }
static void rstChecks() {
  SECTION("RST from the master");
  kdcBoardInputsBegin();
  CHECK(stubIsr(KCM_I2C_RST_PIN) != nullptr && stubPinMode(KCM_I2C_RST_PIN) == INPUT_PULLUP &&
        stubPinMode(KCM_AUDIO_BUSY_PIN) == INPUT_PULLUP, "RST and AUDIO_BUSY pulled up; RST watched by an interrupt");
  uint16_t n0 = i2cRstRestarts;
  rstPulse(500); frames(2);
  CHECK(i2cRstRestarts == n0, "a 0.5 ms glitch on RST is ignored");
  rstPulse(10000); frames(2);
  CHECK(i2cRstRestarts == n0 + 1, "the master's 10 ms pulse restarts the I2C target");
  frames(5);
  CHECK(i2cRstRestarts == n0 + 1, "once per pulse");
}
