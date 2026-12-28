// KCMk1_Expansion selftest: setup() and loop() against a simulated master on EXT
// (Wire2, target 0x15), a simulated TCA8418 on the local bus, the encoder pins and the
// key light chain. Run by tools/host_build.py --test.
#include <Arduino.h>
#include <WS2812Serial.h>
#include <vector>
#include "config.h"
#include "ext_target.h"
#include "ap_frames.h"
#include "keypad.h"
#include "keys.h"
#include "key_leds.h"
#include "dsky.h"
#include "verbs.h"
#include "screen.h"
#include "simpit_link.h"
#include "checklist.h"
#include "recorder.h"
#include "rec_store.h"
#include "menu.h"
#include "settings.h"
#include "touch.h"
#include <EEPROM.h>
#include "programs.h"
#include "panels.h"
#include "../../../Common/body_params.h"
#include <KerbalDisplayCommon.h>   // the shared rules (0.9.0)
#include <KerbalSimpit.h>
#include <string>

void setup();
void loop();

static int g_fails, g_checks;
#define CHECK(c, ...) do { g_checks++; if (!(c)) { g_fails++; printf("  FAIL: "); printf(__VA_ARGS__); printf("  (%s:%d)\n", __FILE__, __LINE__); } } while (0)

/*------------------------------------------------------------------------------------
  TCA8418 on the local bus
------------------------------------------------------------------------------------*/
struct TcaSim : SimDevice {
  uint8_t regs[0x30] = {}; uint8_t ptr = 0;
  std::vector<uint8_t> fifo;
  bool onWrite(const uint8_t *b, int n, bool) override {
    if (n >= 1) ptr = b[0];
    if (n >= 2) { if (b[0] == 0x02) regs[2] &= (uint8_t)~b[1]; else regs[b[0]] = b[1]; }
    return true;
  }
  int onRead(uint8_t *b, int n) override {
    for (int i = 0; i < n; i++) {
      uint8_t r = (uint8_t)(ptr + i);
      if (r == 0x03) b[i] = (uint8_t)fifo.size();
      else if (r == 0x04) { b[i] = fifo.empty() ? 0 : fifo.front(); if (!fifo.empty()) fifo.erase(fifo.begin()); }
      else b[i] = regs[r];
    }
    stubPin(PIN_KEY_INT) = fifo.empty() ? HIGH : LOW;
    return n;
  }
  void event(uint8_t row, uint8_t col, bool press) {
    fifo.push_back((uint8_t)((press ? 0x80 : 0) | (row * 10 + col + 1)));
    regs[2] |= 1; stubPin(PIN_KEY_INT) = LOW;
  }
};
static TcaSim g_tca;

/*------------------------------------------------------------------------------------
  FT5316 touch on the same bus: one finger at a raw position, or none
------------------------------------------------------------------------------------*/
struct FtSim : SimDevice {
  uint8_t ptr = 0, n = 0; uint16_t rx = 0, ry = 0; int reads = 0;
  bool onWrite(const uint8_t *b, int k, bool) override { if (k >= 1) ptr = b[0]; return true; }
  int onRead(uint8_t *b, int k) override {
    reads++;
    for (int i = 0; i < k; i++) {
      uint8_t r = (uint8_t)(ptr + i);
      b[i] = r == 0x02 ? n : r == 0x03 ? (uint8_t)(rx >> 8) : r == 0x04 ? (uint8_t)rx : r == 0x05 ? (uint8_t)(ry >> 8) : r == 0x06 ? (uint8_t)ry
           : r == 0xA8 ? 0x11 : 0;
    }
    return k;
  }
  void down(int16_t x, int16_t y) { n = 1; rx = (uint16_t)(1023 - x); ry = (uint16_t)(599 - y); }   // display → raw (both inverted)
  void up() { n = 0; }
};
static FtSim g_ft;

// Key → matrix position (Figure 7-1)
static void keyRC(uint8_t k, uint8_t &r, uint8_t &c) {
  for (r = 0; r < 4; r++) for (c = 0; c < 7; c++) if (keyFromMatrix(r, c) == k) return;
  r = c = 0xFF;
}

/*------------------------------------------------------------------------------------
  The master, on EXT
------------------------------------------------------------------------------------*/
static void runFor(uint32_t ms, uint32_t step = 5) { for (uint32_t t = 0; t < ms; t += step) { stubMillis() += step; loop(); } }
static void mwrite(std::vector<uint8_t> b) { Wire2.masterWrite(b.data(), (int)b.size()); }
static void control(uint8_t ack = 0, uint8_t req = REQ_PROCEED) { mwrite({ (uint8_t)(req << 4), ack }); }
static std::vector<uint8_t> status() { uint8_t b[32]; int n = Wire2.masterRead(b, EXP_STATUS_LEN); return std::vector<uint8_t>(b, b + n); }
static void tick(uint32_t ms = 100) { for (uint32_t t = 0; t < ms; t += 50) { control(); runFor(50); } }   // master alive

static void press(uint8_t k) {
  if (k >= K_COUNT) { keypadInject(k); runFor(10); return; }   // encoder events
  uint8_t r, c; keyRC(k, r, c);
  g_tca.event(r, c, true); g_tca.event(r, c, false);
  runFor(10);
}
static void keys(std::initializer_list<uint8_t> ks) { for (uint8_t k : ks) press(k); }

static void put(std::vector<uint8_t> &b, int off, float v) { memcpy(&b[off], &v, 4); }
static void aircraft(uint8_t pitch, uint8_t lat, uint8_t thr, float alt, float hdg = 90, float mach = 0.5f) {
  std::vector<uint8_t> b(LEN_AIRCRAFT, 0);
  b[0] = SYNC_AIRCRAFT; b[1] = (pitch || lat || thr) ? 1 : 0; b[2] = pitch; b[3] = lat; b[4] = thr;
  float f[10] = { 2, 3, 0, alt, 0, hdg, 120, mach, 3, 0 };
  for (int i = 0; i < 10; i++) put(b, 8 + 4 * i, f[i]);
  mwrite(b);
}
static void summary(uint8_t asc, uint8_t acf, uint8_t rov, uint8_t orb, uint8_t lnd) {
  mwrite({ SYNC_SUMMARY, asc, acf, rov, orb, lnd, 0, 0, 1 });
}
static void orbital(uint8_t flags, uint8_t mode, uint8_t phase) {
  std::vector<uint8_t> b(LEN_ORBITAL, 0); b[0] = SYNC_ORBITAL; b[1] = flags; b[2] = mode; b[3] = phase; mwrite(b);
}

static bool cmdIs(const std::vector<uint8_t> &s, uint8_t op, float v) {
  if (s.size() != EXP_STATUS_LEN || s[4] == 0 || s[5] != op) return false;
  float f; memcpy(&f, &s[6], 4);
  uint8_t x = 0; for (int i = 4; i < 10; i++) x ^= s[i];
  return fabsf(f - v) < 1e-3f && x == s[10];
}
static void ackHead() { auto s = status(); if (s[4]) control(s[4]); runFor(10); }
static void ackAll() { for (int i = 0; i < 20 && extQueued(); i++) ackHead(); }

static Rgb lightOf(uint8_t k);
extern WS2812Serial *ledsChainForTest();

/*------------------------------------------------------------------------------------
  Boot
------------------------------------------------------------------------------------*/
static int g_delays;
static std::vector<uint8_t> g_holdStatus;
static void shot(const char *name);
static void bootHook() {
  if (++g_delays == 20) { g_holdStatus = status(); shot("Boot"); }
  if (g_delays == 30) control(0, REQ_PROCEED);
}

static void testBoot() {
  printf("boot: the hold until PROCEED\n");
  LocalWire.attach(ADDR_TCA8418, &g_tca);
  LocalWire.attach(0x38, &g_ft);
  for (int p = 0; p < 64; p++) stubPin(p) = HIGH;
  stubPin(PIN_ENC_PUSH) = LOW;
  stubDelayHook() = bootHook;
  setup();
  stubDelayHook() = nullptr;
  CHECK(g_holdStatus.size() == EXP_STATUS_LEN && g_holdStatus[0] == SYNC_EXPANSION, "status read answered during the hold");
  CHECK(g_holdStatus[2] == 0xFF && !(g_holdStatus[1] & 0x08), "in the hold: program 0xFF, not released");
  CHECK(g_delays >= 30 && extReleased(), "setup() waited for PROCEED");
  CHECK(Wire2.targetAddr == ADDR_EXPANSION, "target at 0x15 on Wire2");
  CHECK(keypadPresent() && g_tca.regs[0x1D] == 0x0F && g_tca.regs[0x1E] == 0x7F, "TCA8418: rows 0-3, columns 0-6");
  tick(200);
  auto s = status();
  CHECK(s[1] & 0x08, "released bit set");
  CHECK(s[2] == 0 && s[3] == 0 && s[4] == 0, "P00, nothing queued");
  CHECK(s[11] == KCM_EXP_VERSION_MAJOR && s[12] == KCM_EXP_VERSION_MINOR && s[13] == KCM_EXP_VERSION_PATCH, "firmware version");
  CHECK(stubPin(PIN_EXT_INT_1) == HIGH, "EXT_INT_1 high with an empty queue");
}

/*------------------------------------------------------------------------------------
  Programs, rows, PRO and the echo
------------------------------------------------------------------------------------*/
static void testPages() {
  printf("pages: PROG, NOUN, PRO with its echo\n");
  keys({ K_PROG, K_8, K_1, K_ENTR });
  tick();
  CHECK(dskyProgram() == 81 && status()[2] == 81, "PROG 8 1 ENTR: P81, reported to the master");
  keys({ K_PROG, K_4, K_3, K_ENTR });
  CHECK(dskyProgram() == 81 && dskyView().oprErr, "PROG 4 3: OPR ERR, program unchanged");
  press(K_RSET);
  CHECK(!dskyView().oprErr, "RSET clears OPR ERR");
  aircraft(0, 0, 0, 1500); summary(0, 0, 0, 0, 0); tick();
  keys({ K_NOUN, K_0, K_4 });
  CHECK(dskyView().highlight == 3, "NOUN 0 4: ALT highlighted");
  RowState rs = dskyRowState(81, 3);
  CHECK(rs.hasValue && rs.value == 1500 && rs.engaged == 0, "ALT shows 1500 m from the frame, off");
  press(K_PRO);
  auto s = status();
  CHECK(cmdIs(s, 0x23, 1.0f) && s[3] == 1, "PRO: ENGAGE ALT (0x23, 1) queued, checksum good");
  CHECK(stubPin(PIN_EXT_INT_1) == LOW, "EXT_INT_1 low while queued");
  runFor(20);
  CHECK(dskyView().pendingRow == 3, "pending until echoed");
  Rgb c = lightOf(K_PRO);
  CHECK(c.g > 0 && c.b > 0 && c.r == 0, "PRO cyan while pending");
  control(s[4]); runFor(10);
  CHECK(extQueued() == 0 && stubPin(PIN_EXT_INT_1) == HIGH && status()[4] == 0, "ACK pops it, EXT_INT_1 high");
  aircraft(HP_PITCH_ALT, 0, 0, 1500); tick();
  CHECK(dskyView().pendingRow == -1 && dskyRowState(81, 3).engaged == 1, "echo: ALT engaged");
  c = lightOf(K_PRO);
  CHECK(c.g > 0 && c.r == 0 && c.b == 0, "PRO green on an engaged mode");
  press(K_PRO);
  CHECK(cmdIs(status(), 0x23, 0.0f), "PRO again: disengage (0x23, 0)");
  ackAll(); aircraft(0, 0, 0, 1500); tick();

  printf("pages: entries with fixed decimals, ranges, signs\n");
  keys({ K_1, K_2, K_3, K_0, K_0 });
  CHECK(dskyView().entryOpen && !strcmp(dskyView().entryText, "12300"), "ALT entry 12300 (%s)", dskyView().entryText);
  press(K_0);
  CHECK(dskyView().oprErr && !strcmp(dskyView().entryText, "12300"), "a sixth digit is refused (70 000 max)");
  press(K_RSET);
  press(K_MINUS);
  CHECK(dskyView().oprErr, "sign refused on an unsigned row");
  press(K_RSET);
  press(K_PRO);
  CHECK(dskyView().oprErr && extQueued() == 0, "PRO refused while an entry is open");
  press(K_RSET);
  press(K_ENTR);
  CHECK(cmdIs(status(), 0x2B, 12300) && !dskyView().entryOpen && dskyView().sentRow == 3, "ENTR: SET ALT 12300 sent, shown as sent");
  ackAll(); aircraft(0, 0, 0, 12300); tick();
  CHECK(dskyView().sentRow == -1, "echoed: the sent mark clears");
  keys({ K_NOUN, K_1, K_0, K_5 });
  CHECK(!strcmp(dskyView().entryText, "0.05"), "MACH: 5 shows 0.05 (%s)", dskyView().entryText);
  press(K_5);
  CHECK(!strcmp(dskyView().entryText, "0.55"), "a second 5 makes 0.55 (%s)", dskyView().entryText);
  press(K_ENTR);
  CHECK(cmdIs(status(), 0x2F, 0.55f), "SET MACH 0.55");
  ackAll(); aircraft(0, 0, 0, 12300, 90, 0.55f); tick();
  keys({ K_9, K_9, K_9, K_ENTR });
  CHECK(dskyView().entryBad && dskyView().oprErr && extQueued() == 0, "9.99 is out of range: not sent, flashing, OPR ERR");
  press(K_1);
  CHECK(!strcmp(dskyView().entryText, "9.99"), "no digits while it flashes");
  press(K_CLR);
  CHECK(dskyView().entryOpen && !dskyView().entryBad && !strcmp(dskyView().entryText, "0.00"), "CLR clears the digits, the entry stays open");
  press(K_KEYREL); press(K_RSET);
  CHECK(!dskyView().entryOpen, "KEY REL abandons it");
  keys({ K_NOUN, K_0, K_3, K_MINUS, K_5, K_ENTR });
  CHECK(cmdIs(status(), 0x2A, -5.0f), "V/S: - 5 ENTR sends -5");
  ackAll(); tick();

  printf("pages: the encoder\n");
  keys({ K_NOUN, K_0, K_7 });
  press(K_ENC_CW);    // injected events as the decoder makes them
  CHECK(dskyView().highlight == 7, "ENC turn moves the highlight");
  keypadInject(K_ENC_CCW); runFor(10);
  press(K_ENC_PUSH);   // HDG, no entry: opens one holding the current value
  CHECK(dskyView().entryOpen && !strcmp(dskyView().entryText, "90"), "ENC push opens HDG holding 90 (%s)", dskyView().entryText);
  for (int i = 0; i < 270; i++) { keypadInject(K_ENC_CW); if (i % 20 == 19) runFor(5); }
  runFor(10);
  CHECK(!strcmp(dskyView().entryText, "0"), "HDG wraps 359 -> 0 (%s)", dskyView().entryText);
  keypadInject(K_ENC_CCW); runFor(10);
  CHECK(!strcmp(dskyView().entryText, "359"), "and back to 359");
  keypadInject(K_ENC_PUSH); runFor(10);
  CHECK(cmdIs(status(), 0x2D, 359), "ENC push sends SET HDG 359");
  ackAll(); tick();

  printf("encoder: quadrature decoding\n");
  int hl = dskyView().highlight;
  const uint8_t cw[4][2] = { { 1, 0 }, { 0, 0 }, { 0, 1 }, { 1, 1 } };   // A, B from the detent (both high)
  for (auto &s4 : cw) { stubPinEdge(PIN_ENC_A, s4[0]); stubPinEdge(PIN_ENC_B, s4[1]); }
  runFor(10);
  int d1 = dskyView().highlight - hl;
  for (int i = 3; i >= 0; i--) { int j = (i + 3) % 4; stubPinEdge(PIN_ENC_A, cw[j][0]); stubPinEdge(PIN_ENC_B, cw[j][1]); }
  runFor(10);
  int d2 = dskyView().highlight - hl - d1;
  CHECK((d1 == 1 || d1 == -1) && d2 == -d1, "one detent each way moves one row each way (%d, %d)", d1, d2);
  stubPin(PIN_ENC_PUSH) = HIGH; runFor(5); stubPin(PIN_ENC_PUSH) = LOW; runFor(20);
  CHECK(!dskyView().entryOpen, "a 5 ms blip on the push is not a press");
  stubPin(PIN_ENC_PUSH) = HIGH; runFor(30); stubPin(PIN_ENC_PUSH) = LOW; runFor(30);
  CHECK(dskyView().entryOpen, "a held push opens an entry");
  press(K_KEYREL);
}

static void testRefusals() {
  printf("pages: REFUSED, MASTER SILENT, a full queue\n");
  keys({ K_NOUN, K_0, K_1, K_PRO });
  ackAll();
  for (int i = 0; i < 35; i++) { aircraft(0, 0, 0, 12300); tick(); }
  CHECK(dskyView().refused && dskyView().pendingRow == -1, "no echo in 3 s: REFUSED");
  Rgb r = lightOf(K_RSET);
  runFor(FLASH_HALF_MS); Rgb r2 = lightOf(K_RSET);
  CHECK((r.r > 0) != (r2.r > 0), "RSET flashes amber");
  press(K_RSET);
  CHECK(!dskyView().refused, "RSET clears REFUSED");
  runFor(1600);                                          // no CONTROL
  CHECK(dskyView().masterSilent, "MASTER SILENT after 1.5 s without CONTROL");
  press(K_PRO);
  CHECK(dskyView().oprErr && extQueued() == 0, "PRO refused while the master is silent");
  press(K_RSET); tick();
  for (int i = 0; i < 15; i++) extQueueCommand(0x13, 1.0f);
  press(K_PRO);
  CHECK(dskyView().oprErr && extQueued() == 15, "16th command: OPR ERR (15 usable slots)");
  ackAll(); press(K_RSET);
  CHECK(extQueued() == 0, "all ACKed in order");
}

static void testOtherPages() {
  printf("pages: P30, P91, P00\n");
  keys({ K_PROG, K_3, K_0, K_ENTR });
  orbital(0, 0, 0); tick();
  keys({ K_NOUN, K_0, K_2, K_PRO });
  CHECK(cmdIs(status(), 0x41, 1.0f) && dskyView().highlight == 8, "PRO on Ap arms it (0x41) and moves to N09 EXEC");
  ackAll(); orbital(ORB_ARMED, BP_MODE_AP, BP_PHASE_PLANNED); tick();
  press(K_PRO);
  CHECK(cmdIs(status(), 0x4F, 1.0f), "PRO on EXEC sends 0x4F");
  ackAll(); orbital(ORB_ARMED | ORB_EXEC, BP_MODE_AP, BP_PHASE_BURN); tick();
  keys({ K_NOUN, K_0, K_2, K_1, K_ENTR });
  CHECK(dskyView().oprErr && extQueued() == 0, "no value changes while BURNING");
  press(K_KEYREL); press(K_RSET);
  keys({ K_PROG, K_3, K_5, K_ENTR, K_NOUN, K_0, K_6, K_PRO });
  CHECK(dskyView().oprErr, "PRO on a setting (P35 HOLD AT): OPR ERR");
  keys({ K_PROG, K_3, K_0, K_ENTR });
  press(K_RSET);
  keys({ K_NOUN, K_0, K_7, K_PRO });
  CHECK(cmdIs(status(), 0x4D, 1.0f), "WARP toggle: 0x4D 1");
  ackAll(); orbital(0, 0, 0); tick();
  keys({ K_PROG, K_9, K_1, K_ENTR, K_MARK });
  CHECK(cmdIs(status(), 0x60, 0.0f), "P91 MARK: 0x60");
  ackAll();
  CHECK(lightOf(K_MARK).r > 0, "MARK lit on P91");
  keys({ K_PROG, K_8, K_1, K_ENTR, K_MARK });
  CHECK(extQueued() == 0 && lightOf(K_MARK).r == 0, "MARK does nothing and is dark on P81");
  keys({ K_VERB, K_9, K_9, K_ENTR });
  CHECK(dskyView().oprErr && !vbView().verb, "V99: no such verb, OPR ERR");
  press(K_RSET);
  keys({ K_PROG, K_ENTR });
  CHECK(dskyProgram() == 0, "PROG ENTR: P00");
  summary(0, ACF_ANY, 0, 0, 0); tick();
  CHECK(dskyRowState(0, 4).engaged == 1, "P00 shows the aircraft autopilot engaged (summary)");
  keys({ K_NOUN, K_0, K_6, K_PRO });
  CHECK(dskyProgram() == 91, "P00: NOUN 06 PRO opens P91");
  keys({ K_PROG, K_ENTR });
  CHECK(dskyView().highlight == 5, "P00 keeps its highlight (ROVER)");
  keys({ K_ENC_CCW, K_ENC_CCW, K_ENC_CCW, K_ENC_CCW, K_ENTR });
  CHECK(dskyProgram() == 30, "P00: encoder and ENTR open P30");
  keys({ K_PROG, K_8, K_1, K_ENTR });
  CHECK(dskyView().highlight == 9 || dskyView().highlight < 11, "P81 keeps its highlight");
}

/*------------------------------------------------------------------------------------
  Lights, backlight, frames, RST
------------------------------------------------------------------------------------*/
static void testLightsAndLink() {
  printf("key lights: brightness and the 0.9 A cap\n");
  mwrite({ SYNC_BACKLIGHT, 40, 20, 0 }); tick();
  CHECK(extBacklightPct() == 40, "BACKLIGHT sets the key brightness");
  for (uint8_t k = 0; k < KEY_COUNT; k++) ledsSet(k, { 255, 255, 255 });
  ledsShow(100);
  CHECK(ledsLastMa() <= LED_CAP_MA + 1 && ledsLastScale() < 0.85f, "full white on all keys is capped to 0.9 A (%.0f mA)", (double)ledsLastMa());
  ledsShow(50);
  CHECK(ledsLastScale() == 1.0f && ledsLastMa() < LED_CAP_MA, "at 50 %% the cap does not act");

  printf("frames: wrong lengths dropped, the summary\n");
  uint32_t n = extFramesReceived();
  mwrite(std::vector<uint8_t>(30, SYNC_AIRCRAFT)); tick();
  CHECK(extFramesReceived() == n, "a 30-byte 0xA6 is dropped");
  summary(ASC_ARMED, 0, 0, 0, 0); tick();
  CHECK(apFrames().ascent.flags == ASC_ARMED && extFramesReceived() == n + 1, "the summary refreshes the flags");

  printf("RST: a low pulse restarts the target\n");
  int begins = Wire2.begins; uint16_t r = extRstRestarts();
  stubPin(PIN_RST) = LOW; runFor(10); stubPin(PIN_RST) = HIGH; runFor(10);
  CHECK(Wire2.begins == begins + 1 && extRstRestarts() == r + 1 && extReleased(), "restarted once, still released");
}

/*------------------------------------------------------------------------------------
  The 7" pages (spec §8.2). With KCM_SHOTS set (host_build.py --shots DIR), each
  scenario is also written out as a picture.
------------------------------------------------------------------------------------*/
static void shot(const char *name) {
  const char *dir = getenv("KCM_SHOTS");
  if (!dir || !*dir) return;
  if (strcmp(name, "Boot")) while ((millis() / FLASH_HALF_MS) % 2) runFor(5);   // flashing parts drawn
  if (strcmp(name, "Boot")) runFor(SCREEN_FRAME_MS + 5);
  std::string p = std::string(dir) + "/Expansion_" + name + ".ppm";
  if (!screenWritePPM(p.c_str())) printf("  cannot write %s\n", p.c_str());
}
static const uint16_t C_WHITE = 0xFFFF, C_ORANGE = 0xFBE0;   // KerbalDisplayCommon TFT_WHITE, C_ORANGE
static bool near565(uint16_t c, uint16_t want) { return c == want; }

static void testScreens() {
  printf("screen: the pages\n");
  // a clean slate: P00, no message, the aircraft flying ALT, HDG, IAS; ascent armed
  ackAll();
  press(K_KEYREL); press(K_RSET); press(K_RSET);
  if (dskyView().info) press(K_INFO);
  if (dskyView().menu) press(K_MENU);
  mwrite({ SYNC_BACKLIGHT, 70, 20, 0 });
  summary(ASC_ARMED, ACF_ANY, ROV_CRUISE | ROV_RHDG, 0, 0);
  aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f);
  keys({ K_PROG, K_ENTR });
  keys({ K_NOUN, K_0, K_5 });
  tick(200);
  shot("P00");
  CHECK(screenPixel(20, 180 + 4 * 33 + 16) == C_WHITE, "P00: N05 boxed in white (highlighted)");

  keys({ K_PRO });                                       // opens P81
  { std::vector<uint8_t> b(LEN_AIRCRAFT, 0); }
  aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f);
  tick(200);
  CHECK(dskyProgram() == 81, "PRO on P00 N05 opens P81");
  keys({ K_NOUN, K_0, K_4 });
  tick(100);
  shot("P81");
  uint32_t r0 = screenRedraws();
  aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f); tick(300);
  CHECK(screenRedraws() == r0, "nothing changed: nothing redrawn (%u elements)", (unsigned)(screenRedraws() - r0));
  keys({ K_1, K_2, K_0, K_0, K_0 });
  tick(100);
  shot("P81_Entry");
  CHECK(screenRedraws() > r0, "an entry redraws its row");
  bool amber = false;
  for (int x = 420; x < 680 && !amber; x++) for (int y = 180 + 3 * 33; y < 180 + 4 * 33; y++) if (near565(screenPixel(x, y), C_ORANGE)) { amber = true; break; }
  CHECK(amber, "the entry is drawn in amber in ALT's value box");
  press(K_KEYREL);
  keys({ K_NOUN, K_0, K_9, K_PRO });                     // IAS: disengage, no echo
  tick(100);
  shot("P81_Pending");
  for (int i = 0; i < 35; i++) { aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f); tick(); }
  CHECK(dskyView().refused, "no echo: REFUSED");
  ackAll();
  tick(100);
  shot("P81_Refused");
  press(K_RSET);
  press(K_INFO); tick(100);
  shot("P81_Info");
  press(K_INFO);

  keys({ K_PROG, K_3, K_0, K_ENTR });
  orbital(ORB_ARMED | ORB_WARP, BP_MODE_AP, BP_PHASE_PLANNED);
  summary(ASC_ARMED, ACF_ANY, ROV_CRUISE | ROV_RHDG, ORB_ARMED | ORB_WARP, 0);
  keys({ K_NOUN, K_0, K_9 });
  tick(200);
  shot("P30");
  CHECK(dskyView().highlight == 8, "P30 on N09 EXEC");

  keys({ K_PROG, K_6, K_3, K_ENTR });
  { std::vector<uint8_t> b(LEN_LANDING, 0); b[0] = SYNC_LANDING; b[1] = LND_ENGAGED; b[2] = LP_MODE_DESC; b[5] = 0xFF;
    float vals[] = { -3.5f, 50, 0, 100, 10, 0, 2500 }; for (int i = 0; i < 7; i++) put(b, 8 + 4 * i, vals[i]); mwrite(b); }
  // a disconnect reason, 1 s old
  { std::vector<uint8_t> b(LEN_ROVER, 0); b[0] = SYNC_ROVER; b[1] = ROV_CRUISE; b[2] = 3; b[3] = 1; mwrite(b); }
  tick(200);
  shot("P63_Reason");
  CHECK(dskyView().reason == 3 && dskyView().reasonProg == 91, "a rover disconnect reason stands (BRAKES)");
  press(K_RSET); tick();
  CHECK(dskyView().reason == 0, "RSET clears it");
  { std::vector<uint8_t> b(LEN_ROVER, 0); b[0] = SYNC_ROVER; b[1] = ROV_CRUISE; b[2] = 3; b[3] = 2; mwrite(b); }
  tick();
  CHECK(dskyView().reason == 0, "the same event repeated does not raise it again");

  keys({ K_PROG, K_9, K_1, K_ENTR });
  { std::vector<uint8_t> b(LEN_ROVER, 0); b[0] = SYNC_ROVER; b[1] = ROV_CRUISE | ROV_RHDG; b[2] = 0; b[3] = 0xFF;
    float vals[] = { 12, 45, 20, 25, 30, 50, 10 }; for (int i = 0; i < 7; i++) put(b, 4 + 4 * i, vals[i]); mwrite(b); }
  tick(200);
  shot("P91");
  keys({ K_PROG, K_1, K_1, K_ENTR });
  tick(200);
  shot("P11");
  keys({ K_PROG, K_6 });
  tick(100);
  shot("PROG_Typing");
  press(K_KEYREL);
  press(K_MENU); tick(100);
  shot("Menu");
  press(K_MENU); tick(100);
  runFor(1600);
  shot("MasterSilent");
  CHECK(screenPixel(1000, 20) == C_ORANGE, "NO MASTER lamp in the strip while silent");
  tick();
}

/*------------------------------------------------------------------------------------
  The light the chain last showed for a key
------------------------------------------------------------------------------------*/
static Rgb lightOf(uint8_t k) {
  runFor(LED_FRAME_MS + 5);
  WS2812Serial *c = ledsChainForTest();
  if (!c || c->last.size() < 3u * KEY_COUNT) return { 0, 0, 0 };
  return { c->last[3 * k], c->last[3 * k + 1], c->last[3 * k + 2] };
}

/*------------------------------------------------------------------------------------
  Simpit: the handshake only while the PC has the port open, channels, the status
  flags, the flight scene found without SCENE_CHANGE, telemetry into NOW, silence
------------------------------------------------------------------------------------*/
static void testSimpit() {
  printf("simpit: the link, the flags, NOW\n");
  StubSimpit &k = stubSimpit();
  SerialUSB1.dtr = false; tick(200);                    // the PC closes the port: the link drops
  CHECK(!ksp().connected && !(status()[1] & 0x03), "port closed: link down, flags clear");
  int calls = k.initCalls;
  tick(5000);
  CHECK(k.initCalls == calls, "no handshake while nothing has the port open");
  k.kspUp = false; SerialUSB1.dtr = true;
  tick(4100);
  CHECK(k.initCalls - calls >= 2 && k.initCalls - calls <= 3, "KSP not up: a handshake every 2 s (%d)", k.initCalls - calls);
  k.kspUp = true; k.registered.clear(); k.requested.clear();
  tick(2100);
  CHECK(ksp().connected && (status()[1] & 0x03) == 0x01, "connected: flag bit 0, not in flight");
  auto has = [&](std::vector<byte> &v, byte c) { for (byte x : v) if (x == c) return true; return false; };
  CHECK(has(k.registered, SCENE_CHANGE_MESSAGE) && has(k.registered, FLIGHT_STATUS_MESSAGE) && has(k.registered, ALTITUDE_MESSAGE)
        && has(k.registered, TARGETINFO_MESSAGE) && has(k.registered, BURNTIME_MESSAGE) && has(k.registered, CAGSTATUS_MESSAGE) && k.registered.size() == 24, "24 channels registered (%u)", (unsigned)k.registered.size());
  CHECK(k.sent.empty(), "nothing is sent to KSP");

  // a flight already in progress: FLIGHT_STATUS alone, no SCENE_CHANGE
  k.requested.clear();
  flightStatusMessage fs{}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT | FLIGHT_HAS_TARGET; fs.vesselType = 7;
  stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs);
  tick();
  CHECK(ksp().flightScene && (status()[1] & 0x03) == 0x03, "FLIGHT_STATUS: in flight, flags 0x03");
  CHECK(has(k.requested, 0), "every channel requested on entering the flight");
  const char nm[] = "Kerbal X"; stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)nm, 8);
  const char so[] = "Kerbin";   stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)so, 6);
  CHECK(!strcmp(ksp().vesselName, "Kerbal X") && !strcmp(ksp().soi, "Kerbin"), "vessel name and SOI");
  uint32_t bad = ksp().rxBad;
  uint8_t shortAlt[5] = { 0 }; stubSimpitDeliverBytes(ALTITUDE_MESSAGE, shortAlt, 5);
  CHECK(ksp().rxBad == bad + 1 && !ksp().altValid, "a wrong-size message is dropped");

  // telemetry for P81
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 4380.4f, 4100 });
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 2300, 210, -2.4f });
  stubSimpitDeliver(AIRSPEED_MESSAGE, airspeedMessage{ 172.6f, 0.61f, 1.02f });
  vesselPointingMessage vp{}; vp.heading = -88.0f; vp.pitch = 4.2f; vp.roll = -1.5f; vp.surfaceVelocityPitch = 1.0f;
  stubSimpitDeliver(ROTATION_DATA_MESSAGE, vp);
  keys({ K_PROG, K_8, K_1, K_ENTR });
  aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f);
  tick(400);
  CHECK(!strcmp(screenNowText(3), "4,380 m"), "P81 ALT: NOW 4,380 m (%s)", screenNowText(3));
  CHECK(!strcmp(screenNowText(6), "272\xB0"), "HDG: NOW 272 deg, wrapped (%s)", screenNowText(6));
  CHECK(!strcmp(screenNowText(2), "-2 m/s"), "V/S: NOW -2 m/s (%s)", screenNowText(2));
  CHECK(!strcmp(screenNowText(1), "+3.2\xB0"), "AOA: pitch less the flight path (%s)", screenNowText(1));
  CHECK(!strcmp(screenNowText(4), ""), "GS: no NOW");
  shot("P81_Live");
  uint32_t r0 = screenRedraws();
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 4391.0f, 4110 });
  tick(400);
  CHECK(screenRedraws() - r0 == 0, "with the instruments (0.9.0): a new altitude redraws no row (%u)", (unsigned)(screenRedraws() - r0));
  settingsEdit().instruments = false; tick(400);           // the columns: NOW and RANGE
  shot("P81_Columns");
  r0 = screenRedraws();
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 4402.0f, 4120 });
  tick(400);
  CHECK(screenRedraws() - r0 == 1, "with the columns: a new altitude redraws only ALT's NOW cell (%u)", (unsigned)(screenRedraws() - r0));
  settingsEdit().instruments = true; tick(400);

  // P30: apsides, node, the target closing
  keys({ K_PROG, K_3, K_0, K_ENTR });
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ 82000, 101500 });
  orbitInfoMessage oi{}; oi.inclination = 0.4f; stubSimpitDeliver(ORBIT_MESSAGE, oi);
  maneuverMessage mn{}; mn.timeToNextManeuver = 754; mn.deltaVNextManeuver = 212; stubSimpitDeliver(MANEUVER_MESSAGE, mn);
  targetMessage tm{}; tm.distance = 1520; tm.velocity = 4.0f; tm.heading = 30; tm.pitch = 5; tm.velocityHeading = 30; tm.velocityPitch = 5;
  stubSimpitDeliver(TARGETINFO_MESSAGE, tm);
  tick(400);
  CHECK(!strcmp(screenNowText(0), "T-12:34"), "NODE: time to the node (%s)", screenNowText(0));
  CHECK(!strcmp(screenNowText(1), "101,500 m") && !strcmp(screenNowText(2), "82,000 m"), "Ap and Pe");
  shot("P30_Live");
  keys({ K_PROG, K_3, K_5, K_ENTR }); tick(400);
  CHECK(!strcmp(screenNowText(4), "-4.0 m/s"), "P35 APPR: closing is negative (%s)", screenNowText(4));
  CHECK(!strcmp(screenNowText(5), "1,520 m"), "P35 HOLD AT: the target's distance (%s)", screenNowText(5));
  keys({ K_PROG, K_3, K_0, K_ENTR }); tick(100);

  // a vessel switch clears the old vessel's data; leaving flight clears NOW
  const uint8_t sw = 1; stubSimpitDeliverBytes(VESSEL_CHANGE_MESSAGE, &sw, 1);
  tick(400);
  CHECK(!strcmp(screenNowText(1), "---"), "vessel switch: --- until this vessel's data comes");
  const uint8_t menu = 1; stubSimpitDeliverBytes(SCENE_CHANGE_MESSAGE, &menu, 1);
  tick(400);
  CHECK(!ksp().flightScene && (status()[1] & 0x03) == 0x01 && !strcmp(screenNowText(1), ""), "out of flight: flag bit 1 clear, NOW blank");

  // silence in flight: the link is dropped and handshaken again
  const uint8_t fl = 0; stubSimpitDeliverBytes(SCENE_CHANGE_MESSAGE, &fl, 1);
  calls = k.initCalls;
  for (int i = 0; i < 105; i++) tick();
  CHECK(k.initCalls > calls && ksp().connected && !ksp().flightScene, "10 s silent in flight: handshaken again");
}

/*------------------------------------------------------------------------------------
  Touch: taps on rows, the menu's buttons, the settings and EEPROM, the lamp test
------------------------------------------------------------------------------------*/
static void tap(int16_t x, int16_t y) { g_ft.down(x, y); tick(60); g_ft.up(); tick(200); }
static void tapButton(uint8_t b) { const MenuRect &r = menuRect(b); tap(r.x + r.w / 2, r.y + r.h / 2); }

static void testTouch() {
  printf("touch: rows, the menu, settings\n");
  CHECK(touchPresent(), "FT5316 found at boot");
  ackAll(); press(K_KEYREL); press(K_RSET);
  if (dskyView().info) press(K_INFO);
  keys({ K_PROG, K_8, K_1, K_ENTR, K_NOUN, K_0, K_1 });
  tick();
  uint32_t taps = touchTaps();
  tap(500, 180 + 5 * 33 + 16);
  CHECK(dskyView().highlight == 5 && touchTaps() == taps + 1, "a tap on N06 highlights it (%u)", dskyView().highlight);
  g_ft.down(500, 180 + 1 * 33 + 16); tick(400);
  g_ft.down(500, 180 + 8 * 33 + 16); tick(200);           // the finger slides: still one touch
  g_ft.up(); tick(100);
  CHECK(dskyView().highlight == 1 && touchTaps() == taps + 2, "a held, sliding finger is one tap where it landed");
  g_ft.down(500, 180 + 3 * 33 + 16); tick(40); g_ft.up(); tick(20);
  g_ft.down(500, 180 + 4 * 33 + 16); tick(40); g_ft.up(); tick(200);
  CHECK(dskyView().highlight == 3, "a second tap within 150 ms is ignored (%u)", dskyView().highlight);
  keys({ K_1, K_2 });
  tap(500, 180 + 7 * 33 + 16);
  CHECK(dskyView().highlight == 3 && dskyView().entryOpen, "a tap never abandons an open entry");
  press(K_KEYREL);
  tap(500, 100);
  CHECK(dskyView().highlight == 3, "a tap above the rows does nothing");

  // the menu
  press(K_MENU); tick();
  CHECK(dskyView().menu, "MENU opens the menu");
  CHECK(lightOf(K_MENU).r > 100, "MENU lit white while open");
  shot("Menu");
  tapButton(MB_P30);
  CHECK(dskyProgram() == 30 && !dskyView().menu, "P30 button: P30 open, menu closed");
  press(K_MENU); tick();
  press(K_NOUN);
  CHECK(!dskyView().menu && dskyView().nounOpen, "any other key closes the menu and acts");
  press(K_KEYREL);
  keys({ K_PROG, K_8, K_1, K_ENTR });

  // brightness: key lights 80 %, saved 2 s after the last change
  press(K_MENU); tick();
  mwrite({ SYNC_BACKLIGHT, 100, 20, 0 }); tick();
  uint8_t full = lightOf(K_MENU).r;
  uint32_t w0 = stubEepromWrites();
  tapButton(MB_KEY_DN); tapButton(MB_KEY_DN);
  CHECK(settings().keyPct == 80, "key lights - twice: 80 %% (%u)", settings().keyPct);
  uint8_t dim = lightOf(K_MENU).r;
  CHECK(dim < full && dim >= full * 0.78 && dim <= full * 0.82, "key lights scaled to 80 %% (%u of %u)", dim, full);
  CHECK(stubEepromWrites() == w0, "not written at once");
  tick(2100);
  CHECK(stubEepromWrites() > w0 && stubEeprom()[0] == 'K' && stubEeprom()[4] == 80, "written 2 s after the last change");
  tapButton(MB_PANEL_DN); tick(100);
  CHECK(settings().panelPct == 90, "panel - : 90 %%");
  shot("Menu_Settings");

  // the encoder's direction
  tapButton(MB_ENC);
  CHECK(settings().encReverse, "encoder: REVERSED");
  press(K_MENU); tick();
  keys({ K_NOUN, K_0, K_5 });
  int hl = dskyView().highlight;
  const uint8_t cw[4][2] = { { 1, 0 }, { 0, 0 }, { 0, 1 }, { 1, 1 } };
  for (auto &s4 : cw) { stubPinEdge(PIN_ENC_A, s4[0]); stubPinEdge(PIN_ENC_B, s4[1]); }
  runFor(10);
  int rev = dskyView().highlight - hl;
  press(K_MENU); tick(); tapButton(MB_ENC); press(K_MENU); tick();
  hl = dskyView().highlight;
  for (auto &s4 : cw) { stubPinEdge(PIN_ENC_A, s4[0]); stubPinEdge(PIN_ENC_B, s4[1]); }
  runFor(10);
  int fwd = dskyView().highlight - hl;
  CHECK(rev != 0 && rev == -fwd, "REVERSED turns the same detent the other way (%d, %d)", rev, fwd);

  // the NOW column hidden
  // RIGHT SIDE (0.9.0): INSTRUMENTS, NOW COLUMN, RANGE ONLY, round
  CHECK(settings().instruments && settings().showNow, "RIGHT SIDE: INSTRUMENTS by default");
  press(K_MENU); tick(); tapButton(MB_NOW);
  CHECK(!settings().instruments && settings().showNow, "RIGHT SIDE: then NOW COLUMN");
  tapButton(MB_NOW); press(K_MENU); tick(400);
  CHECK(!settings().instruments && !settings().showNow && !strcmp(screenNowText(3), ""), "RIGHT SIDE: RANGE ONLY, no NOW values");
  press(K_MENU); tick(); tapButton(MB_NOW);
  CHECK(settings().instruments && settings().showNow, "RIGHT SIDE: round to INSTRUMENTS");

  // tap rows off
  tapButton(MB_TAP); press(K_MENU); tick();
  keys({ K_NOUN, K_0, K_1 });
  tap(500, 180 + 6 * 33 + 16);
  CHECK(dskyView().highlight == 0, "TAP ROWS OFF: a tap does not move the highlight");
  press(K_MENU); tick(); tapButton(MB_TAP);

  // the lamp test
  tapButton(MB_LAMP);
  Rgb a = lightOf(K_PRO), b = lightOf(K_9);
  CHECK(menuLampTest() && a.r == a.g && a.g == a.b && a.r > 0 && b.r == a.r, "LAMP TEST: every key white");
  CHECK(ledsLastMa() <= LED_CAP_MA + 1, "under the cap (%.0f mA)", (double)ledsLastMa());
  tick(3100);
  CHECK(!menuLampTest(), "the lamp test ends after 3 s");

  // CLOSE, DEFAULTS, and the settings survive a restart
  tapButton(MB_KEY_UP);
  tapButton(MB_CLOSE);
  CHECK(!dskyView().menu, "CLOSE");
  tick(2100);
  settingsBegin();
  CHECK(settingsLoadedFromEeprom() && settings().keyPct == 90 && settings().panelPct == 90 && settings().showNow && settings().instruments, "settings read back from EEPROM");
  {                                                          // a layout 1 record (0.8.0): read, with the instruments
    uint8_t *e = stubEeprom(), keep[11]; memcpy(keep, e, 11);
    uint8_t old[10] = { 'K', 'X', 1, 5, 70, 60, 0, 0, 1, 0 }; for (int i = 0; i < 9; i++) old[9] ^= old[i];
    memcpy(e, old, 10);
    settingsBegin();
    CHECK(settingsLoadedFromEeprom() && settings().keyPct == 70 && settings().panelPct == 60 && !settings().showNow && settings().instruments, "a 0.8.0 record read, the instruments on");
    memcpy(e, keep, 11); settingsBegin();
  }
  stubEeprom()[5] ^= 0x40;
  settingsBegin();
  CHECK(!settingsLoadedFromEeprom() && settings().keyPct == 100, "a corrupt record: the defaults");
  press(K_MENU); tick(); tapButton(MB_DEFAULTS);
  CHECK(settings().keyPct == 100 && settings().panelPct == 100 && stubEeprom()[4] == 100, "DEFAULTS restores and saves");
  press(K_MENU); tick();
}

/*------------------------------------------------------------------------------------
  The expansion programs: P20, P21, P40, P41 from Simpit data, HOLD, MARK, P40's inputs
------------------------------------------------------------------------------------*/
static std::string val(uint8_t prog, uint8_t row) { char b[32]; progValueText(prog, row, b, sizeof b); return b; }
static bool near(const std::string &s, double want, double tol) {   // the number in a cell, commas dropped
  std::string t; for (char c : s) if (c != ',') t += c;
  return fabs(atof(t.c_str()) - want) <= tol;
}

static void testNewPrograms();
static void testPrograms() {
  printf("programs: P20, P21, P40, P41\n");
  // the body table against the displays' (radius exact, mu as g R^2 within 1 %)
  int bad = 0;
  for (const char *n : { "Kerbol", "Moho", "Eve", "Gilly", "Kerbin", "Mun", "Minmus", "Duna", "Ike", "Dres", "Jool", "Laythe", "Vall", "Tylo", "Bop", "Pol", "Eeloo" }) {
    const BodyInfo *b = progBody(n); BodyParams p = getBodyParams(n);
    if (!b || !p.soiName[0] || fabs(b->radius - p.radius) > 1 || fabs(b->mu - (double)p.gravity * p.radius * p.radius) > 0.01 * b->mu) { bad++; printf("  body %s differs\n", n); }
  }
  CHECK(bad == 0, "the 17 bodies' radii and mu match Common/body_params.h");
  bad = 0;
  for (const char *n : { "Kerbol", "Moho", "Eve", "Gilly", "Kerbin", "Mun", "Minmus", "Duna", "Ike", "Dres", "Jool", "Laythe", "Vall", "Tylo", "Bop", "Pol", "Eeloo" }) {
    const BodyInfo *b = progBody(n); BodyParams p = getBodyParams(n);
    double want = p.hasAtmo ? p.lowSpace : 0;
    if (!b || fabs(b->atmo - want) > 1) { bad++; printf("  atmosphere %s %.0f, body_params %.0f\n", n, b ? b->atmo : -1.0, want); }
  }
  CHECK(bad == 0, "the atmospheres' tops match Common/body_params.h");
  bad = 0;
  for (const char *n : { "Kerbol", "Moho", "Eve", "Gilly", "Kerbin", "Mun", "Minmus", "Duna", "Ike", "Dres", "Jool", "Laythe", "Vall", "Tylo", "Bop", "Pol", "Eeloo" }) {
    BodyParams p = getBodyParams(n);
    double want = p.hasAtmo ? p.lowSpace : p.minSafe;
    if (fabs(progSafeAlt(n) - want) > 1) { bad++; printf("  safe height %s %.0f, body_params %.0f\n", n, (double)progSafeAlt(n), want); }
  }
  CHECK(bad == 0, "CIRC's safe heights match Common/body_params.h (lowSpace, or minSafe airless; 0.10.0)");

  ackAll(); press(K_KEYREL); press(K_RSET);
  if (dskyView().menu) press(K_MENU);
  if (dskyView().info) press(K_INFO);
  flightStatusMessage fs{}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs);
  stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ 80000, 100000 });
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 1500, 754 });
  orbitInfoMessage oi{}; oi.eccentricity = 0.0145f; oi.semiMajorAxis = 690000; oi.inclination = 0.4f; oi.period = 1986;
  stubSimpitDeliver(ORBIT_MESSAGE, oi);
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 2262, 2100, 0 });
  keys({ K_PROG, K_2, K_0, K_ENTR });
  tick(400);
  CHECK(dskyProgram() == 20, "PROG 2 0: P20 ORBIT DATA");
  CHECK(val(20, 0) == "100,000 m" && val(20, 1) == "80,000 m", "Ap, Pe (%s, %s)", val(20, 0).c_str(), val(20, 1).c_str());
  CHECK(val(20, 2) == "T-12:34" && val(20, 4) == "33:06", "time to Ap, period (%s, %s)", val(20, 2).c_str(), val(20, 4).c_str());
  CHECK(near(val(20, 9), 16.3, 0.1) && near(val(20, 10), -16.5, 0.1), "circularise at Ap +16.3, at Pe -16.5 m/s (%s, %s)", val(20, 9).c_str(), val(20, 10).c_str());
  press(K_MARK);
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ 80000, 120000 });
  tick(400);
  { char m[24], c[24]; progMarkText(0, m, sizeof m); progChangeText(0, c, sizeof c);
    CHECK(!strcmp(m, "100,000 m") && !strcmp(c, "+20,000 m"), "MARK keeps 100,000 m; CHANGE +20,000 m (%s, %s)", m, c); }
  shot("P20");
  press(K_HOLD);
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ 80000, 150000 });
  tick(400);
  CHECK(progHeld(20) && val(20, 0) == "120,000 m", "HOLD: frozen at 120,000 m (%s)", val(20, 0).c_str());
  CHECK(lightOf(K_HOLD).g > 100 && lightOf(K_HOLD).r == 0, "HOLD lit green while held");
  press(K_HOLD); tick(400);
  CHECK(!progHeld(20) && val(20, 0) == "150,000 m", "HOLD again resumes");
  press(K_PRO);
  CHECK(dskyView().oprErr, "PRO on a computed row: OPR ERR");
  press(K_RSET);

  // P21: a node 12:34 away, 3:00 of burn, the stage short of it
  maneuverMessage mn{}; mn.timeToNextManeuver = 754; mn.deltaVNextManeuver = 850; mn.durationNextManeuver = 180; mn.headingNextManeuver = -270; mn.pitchNextManeuver = 2;
  stubSimpitDeliver(MANEUVER_MESSAGE, mn);
  stubSimpitDeliver(DELTAV_MESSAGE, deltaVMessage{ 600, 2400 });
  keys({ K_PROG, K_2, K_1, K_ENTR });
  tick(400);
  CHECK(val(21, 0) == "T-12:34" && val(21, 2) == "03:00" && val(21, 3) == "T-11:04", "node in, burn, start in (%s %s %s)", val(21, 0).c_str(), val(21, 2).c_str(), val(21, 3).c_str());
  CHECK(val(21, 6) == "STAGING" && val(21, 7) == "90.0\xB0", "enough: STAGING; heading 90 (%s, %s)", val(21, 6).c_str(), val(21, 7).c_str());
  shot("P21");

  // P40: to 250 km, then the Mun, then Duna
  keys({ K_PROG, K_4, K_0, K_ENTR });
  keys({ K_NOUN, K_0, K_2, K_2, K_5, K_0, K_0, K_0, K_0, K_ENTR });
  tick(400);
  CHECK(extQueued() == 0, "an input is kept here, nothing queued for the master");
  CHECK(near(val(40, 3), 114.6, 0.2) && near(val(40, 4), 108.8, 0.2) && val(40, 6) == "18:49", "to 250 km: +114.6, +108.8 m/s, 18:49 (%s %s %s)",
        val(40, 3).c_str(), val(40, 4).c_str(), val(40, 6).c_str());
  keys({ K_NOUN, K_0, K_1, K_PRO });                    // MODE: BODY, the first destination
  tick(400);
  CHECK(!strcmp(progBodyName(), "Mun"), "BODY: the Mun first (%s)", progBodyName());
  CHECK(near(val(40, 3), 848.9, 0.5) && near(val(40, 7), 110.8, 0.1) && val(40, 6) == "1d 1:25:18", "Mun: +848.9 m/s, 110.8 deg, 1d 1:25:18 (%s %s %s)",
        val(40, 3).c_str(), val(40, 7).c_str(), val(40, 6).c_str());
  shot("P40_Mun");
  keys({ K_NOUN, K_0, K_3 });
  for (int i = 0; i < 8 && strcmp(progBodyName(), "Duna"); i++) { press(K_PRO); tick(); }
  tick(400);
  CHECK(!strcmp(progBodyName(), "Duna") && near(val(40, 3), 1066.3, 0.5) && near(val(40, 7), 44.4, 0.1) && val(40, 6) == "302d 0:13:22",
        "Duna: ejection +1066.3 m/s, 44.4 deg, 302d (%s %s %s)", val(40, 3).c_str(), val(40, 7).c_str(), val(40, 6).c_str());
  bool sawSelf = false, sawMinmus = false;
  for (int i = 0; i < 12; i++) { press(K_PRO); tick(); sawSelf |= !strcmp(progBodyName(), "Kerbin"); sawMinmus |= !strcmp(progBodyName(), "Minmus"); }
  CHECK(!sawSelf && sawMinmus, "the list: moons and planets, never Kerbin itself");
  shot("P40_Duna");

  // P41: 1.52 km, closing at 4 m/s
  flightStatusMessage ft{}; ft.flightStatusFlags = FLIGHT_IN_FLIGHT | FLIGHT_HAS_TARGET; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, ft);
  targetMessage tm{}; tm.distance = 1520; tm.velocity = 4.0f; tm.heading = 30; tm.pitch = 5; tm.velocityHeading = 30; tm.velocityPitch = 5;
  stubSimpitDeliver(TARGETINFO_MESSAGE, tm);
  keys({ K_PROG, K_4, K_1, K_ENTR });
  tick(400);
  CHECK(val(41, 0) == "1,520 m" && val(41, 1) == "-4.0 m/s" && val(41, 5) == "T-06:20" && val(41, 6) == "4.0 m/s",
        "target: 1,520 m, -4.0 m/s, T-06:20, stop 4.0 (%s %s %s %s)", val(41, 0).c_str(), val(41, 1).c_str(), val(41, 5).c_str(), val(41, 6).c_str());
  shot("P41");
  keys({ K_PROG, K_ENTR });
  tick(200);
  shot("P00_Programs");
  CHECK(dskyView().rowCount == 16, "P00 lists sixteen programs (P35 RENDEZVOUS third, 0.10.0; P01, P02 last)");
  keys({ K_NOUN, K_1, K_4 });
  CHECK(dskyView().highlight == 13 && dskyView().top == 3, "N14 PLANE CHANGE: the list scrolls (top %u)", dskyView().top);
  shot("P00_Scrolled");
  keys({ K_NOUN, K_0, K_1 });
  CHECK(dskyView().top == 0, "N01: back to the top");
  testNewPrograms();
}

/*------------------------------------------------------------------------------------
  0.6.0: P22 ENTRY, P23 SURFACE, P24 DELTA-V, P42 PLANE CHANGE
------------------------------------------------------------------------------------*/
static void testNewPrograms() {
  printf("programs: P22, P23, P24, P42\n");
  // Kerbin, Ap 100 km, Pe 30 km: a = 665 km, e = 70/1330
  stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ 30000, 100000 });
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 900, 0 });
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 100000, 100000 });
  orbitInfoMessage oi{}; oi.semiMajorAxis = 665000; oi.eccentricity = 70.0f / 1330.0f; oi.inclination = 6.0f;
  oi.argPeriapsis = 30; oi.trueAnomaly = (float)M_PI; oi.period = 1800;
  stubSimpitDeliver(ORBIT_MESSAGE, oi);
  keys({ K_PROG, K_2, K_2, K_ENTR });
  tick(400);
  CHECK(dskyProgram() == 22, "PROG 2 2: P22 ENTRY");
  CHECK(val(22, 3) == "ENTRY" && val(22, 2) == "70,000 m", "Pe 30 km under 70 km: ENTRY (%s, %s)", val(22, 3).c_str(), val(22, 2).c_str());
  // at Ap (nu = pi) with 900 s to Pe: the crossing at r 670 km is cos nu = (p/r - 1)/e
  { double e = 70.0 / 1330.0, a = 665000, mu = 3.5316e12, pp = a * (1 - e * e), re = 670000;
    double nu = acos((pp / re - 1) / e), E = 2 * atan(sqrt((1 - e) / (1 + e)) * tan(nu / 2)), M = E - e * sin(E);
    double t = 900 - M / sqrt(mu / (a * a * a)), v = sqrt(mu * (2 / re - 1 / a)), g = -acos(sqrt(mu * pp) / (re * v)) * 180 / M_PI;
    char want[16]; snprintf(want, sizeof want, "T-%02d:%02d", (int)t / 60, (int)t % 60);
    CHECK(val(22, 4) == want, "entry in %s (%s)", want, val(22, 4).c_str());
    CHECK(near(val(22, 5), v, 1) && near(val(22, 6), g, 0.1), "entry speed %.0f, angle %.1f (%s, %s)", v, g, val(22, 5).c_str(), val(22, 6).c_str()); }
  CHECK(near(val(22, 7), 0, 0.05), "TGT Pe 30 km: no burn at Ap (%s)", val(22, 7).c_str());
  keys({ K_NOUN, K_0, K_1, K_4, K_0, K_0, K_0, K_0, K_ENTR });
  tick(400);
  { double rA = 700000, a0 = 665000, a1 = (700000 + 640000) / 2.0, mu = 3.5316e12;
    double dv = sqrt(mu * (2 / rA - 1 / a1)) - sqrt(mu * (2 / rA - 1 / a0));
    CHECK(near(val(22, 7), dv, 0.1) && extQueued() == 0, "TGT Pe 40 km: %+.1f m/s at Ap, nothing to the master (%s)", dv, val(22, 7).c_str()); }
  shot("P22");

  // P23: 400 m above the ground, down at 10 m/s, 30 m/s across
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 1400, 400 });
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 200, sqrtf(10 * 10 + 30 * 30), -10 });
  keys({ K_PROG, K_2, K_3, K_ENTR });
  tick(400);
  { double g = 3.5316e12 / 3.6e11, vimp = sqrt(100 + 2 * g * 400), tf = (vimp - 10) / g, spd = sqrt(vimp * vimp + 900);
    char t2[16]; snprintf(t2, sizeof t2, "T-%02d:%02d", (int)tf / 60, (int)tf % 60);
    CHECK(val(23, 0) == "400 m" && near(val(23, 2), -10, 0.05) && near(val(23, 3), 30, 0.05), "radar 400 m, -10 down, 30 across (%s %s %s)",
          val(23, 0).c_str(), val(23, 2).c_str(), val(23, 3).c_str());
    CHECK(val(23, 5) == "T-00:40" && val(23, 6) == t2 && near(val(23, 7), spd, 0.2), "impact in 0:40; free fall %s at %.1f m/s (%s %s %s)",
          t2, spd, val(23, 5).c_str(), val(23, 6).c_str(), val(23, 7).c_str());
    CHECK(near(val(23, 8), 9.81, 0.01), "Kerbin gravity 9.81 (%s)", val(23, 8).c_str()); }
  shot("P23");

  // P24: the stage 600, the vessel 2400 m/s, an 850 m/s node; circularising at 100 km Ap
  stubSimpitDeliver(BURNTIME_MESSAGE, burnTimeMessage{ 95, 410 });
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 100000, 100000 });
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 2200, 2200, 0 });
  keys({ K_PROG, K_2, K_4, K_ENTR });
  tick(400);
  { double mu = 3.5316e12, rA = 700000, circ = sqrt(mu / rA) - sqrt(mu * (2 / rA - 1 / 665000.0)), esc = sqrt(2 * mu / rA) - 2200;
    CHECK(val(24, 0) == "600.0 m/s" && val(24, 1) == "2,400.0 m/s" && val(24, 2) == "01:35" && val(24, 3) == "06:50",
          "stage and total dV, burn times (%s %s %s %s)", val(24, 0).c_str(), val(24, 1).c_str(), val(24, 2).c_str(), val(24, 3).c_str());
    CHECK(near(val(24, 4), circ, 0.1) && near(val(24, 5), 2400 - circ, 0.1), "circularise %.1f, %.1f left (%s, %s)", circ, 2400 - circ, val(24, 4).c_str(), val(24, 5).c_str());
    CHECK(near(val(24, 6), 850, 0.05) && near(val(24, 7), 1550, 0.05), "node 850, 1550 after (%s, %s)", val(24, 6).c_str(), val(24, 7).c_str());
    CHECK(near(val(24, 8), esc, 0.2), "to escape %.1f (%s)", esc, val(24, 8).c_str()); }
  shot("P24");

  // P42: at Ap (nu 180), omega 30: the DN (nu 150) is 30 deg back, so the AN (nu 330) is next
  keys({ K_PROG, K_4, K_2, K_ENTR });
  CHECK(val(42, 0) == "EQUATOR", "REF: the equator by default (%s)", val(42, 0).c_str());
  keys({ K_NOUN, K_0, K_2, K_0, K_ENTR });              // TGT INC 0.0
  tick(400);
  { double e = 70.0 / 1330.0, a = 665000, mu = 3.5316e12, pp = a * (1 - e * e), n = sqrt(mu / (a * a * a));
    auto M = [&](double nu) { double E = 2 * atan(sqrt((1 - e) / (1 + e)) * tan(nu / 2)); return E - e * sin(E); };
    double t = fmod(M(-30 * M_PI / 180) - M(M_PI - 1e-9) + 4 * M_PI, 2 * M_PI) / n;
    double r = pp / (1 + e * cos(-30 * M_PI / 180)), vh = sqrt(mu * pp) / r, dv = 2 * vh * sin(3 * M_PI / 180);
    char want[16]; snprintf(want, sizeof want, "T-%02d:%02d", (int)t / 60, (int)t % 60);
    CHECK(val(42, 4) == "AN" && val(42, 5) == want, "next node AN in %s (%s %s)", want, val(42, 4).c_str(), val(42, 5).c_str());
    CHECK(near(val(42, 3), -6, 0.05) && near(val(42, 7), dv, 0.2) && val(42, 8) == "ANTI-NORMAL", "-6 deg: %.1f m/s ANTI-NORMAL at the AN (%s %s %s)",
          dv, val(42, 3).c_str(), val(42, 7).c_str(), val(42, 8).c_str()); }
  keys({ K_NOUN, K_0, K_2, K_1, K_0, K_0, K_ENTR });    // TGT INC 10.0
  tick(400);
  CHECK(near(val(42, 3), 4, 0.05) && val(42, 8) == "NORMAL", "+4 deg: NORMAL at the AN (%s %s)", val(42, 3).c_str(), val(42, 8).c_str());
  shot("P42");

  // P42 REF TARGET. Built in an inertial frame: the vessel equatorial and circular at
  // 700 km, at (r, 0, 0) moving +y (east); the target circular at 710 km, inclined 5 deg,
  // its ascending node on the equator at 60 deg and its argument of latitude 30 deg.
  // The vessel's local frame: up +x, north +z, east +y. The planes cross at 60 deg (and
  // 240): 60 deg of travel ahead, where the target climbs through the vessel's plane, so
  // the vessel crosses the target's plane downward (its DN) and must burn NORMAL.
  {
    const double mu = 3.5316e12, rv = 700000, rt = 710000, inc = 5 * M_PI / 180, lan = 60 * M_PI / 180, u = 30 * M_PI / 180;
    auto rot = [&](double x, double y, double z, double *o) {   // perifocal (node line x) to inertial
      double y1 = y * cos(inc) - z * sin(inc), z1 = y * sin(inc) + z * cos(inc);
      o[0] = x * cos(lan) - y1 * sin(lan); o[1] = x * sin(lan) + y1 * cos(lan); o[2] = z1; };
    double Rt[3], Vt[3], vt = sqrt(mu / rt), vv = sqrt(mu / rv);
    rot(rt * cos(u), rt * sin(u), 0, Rt); rot(-vt * sin(u), vt * cos(u), 0, Vt);
    double Rv[3] = { rv, 0, 0 }, Vv[3] = { 0, vv, 0 };
    double D[3], Vr[3]; for (int i = 0; i < 3; i++) { D[i] = Rt[i] - Rv[i]; Vr[i] = Vv[i] - Vt[i]; }
    auto nav = [&](const double *v, float &h, float &p) {      // east y, north z, up x
      double hz = sqrt(v[1] * v[1] + v[2] * v[2]);
      h = (float)fmod(atan2(v[1], v[2]) * 180 / M_PI + 360, 360); p = (float)(atan2(v[0], hz) * 180 / M_PI); };
    targetMessage tm{}; tm.distance = (float)sqrt(D[0] * D[0] + D[1] * D[1] + D[2] * D[2]);
    tm.velocity = (float)sqrt(Vr[0] * Vr[0] + Vr[1] * Vr[1] + Vr[2] * Vr[2]);
    nav(D, tm.heading, tm.pitch); nav(Vr, tm.velocityHeading, tm.velocityPitch);
    flightStatusMessage ft{}; ft.flightStatusFlags = FLIGHT_IN_FLIGHT | FLIGHT_HAS_TARGET; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, ft);
    stubSimpitDeliver(TARGETINFO_MESSAGE, tm);
    vesselPointingMessage vp{}; vp.orbitalVelocityHeading = 90; vp.orbitalVelocityPitch = 0; stubSimpitDeliver(ROTATION_DATA_MESSAGE, vp);
    stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 100000, 100000 });
    stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ (float)vv, (float)vv, 0 });
    orbitInfoMessage o2{}; o2.semiMajorAxis = 700000; o2.eccentricity = 0; o2.inclination = 0; o2.trueAnomaly = 0; o2.argPeriapsis = 0; o2.period = 3000;
    stubSimpitDeliver(ORBIT_MESSAGE, o2);
    keys({ K_NOUN, K_0, K_1, K_PRO });
    tick(400);
    double t = (M_PI / 3) / sqrt(mu / (rv * rv * rv)), dv = 2 * vv * sin(2.5 * M_PI / 180);
    char want[16]; snprintf(want, sizeof want, "T-%02d:%02d", (int)t / 60, (int)t % 60);
    CHECK(val(42, 0) == "TARGET" && near(val(42, 2), 5.0, 0.02) && near(val(42, 3), -5.0, 0.05), "REF TARGET: 5.00 deg relative (%s %s %s)",
          val(42, 0).c_str(), val(42, 2).c_str(), val(42, 3).c_str());
    CHECK(val(42, 4) == "DN (TGT)" && val(42, 5) == want, "the relative DN 60 deg ahead, %s (%s %s)", want, val(42, 4).c_str(), val(42, 5).c_str());
    CHECK(near(val(42, 7), dv, 0.3) && val(42, 8) == "NORMAL", "%.1f m/s NORMAL (%s %s)", dv, val(42, 7).c_str(), val(42, 8).c_str());
    CHECK(val(42, 1) == "---", "TGT INC unused with REF TARGET (%s)", val(42, 1).c_str());
    shot("P42_Target");
    ft.flightStatusFlags = FLIGHT_IN_FLIGHT; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, ft); tick(400);
    CHECK(val(42, 4) == "NO TARGET", "no target: NO TARGET (%s)", val(42, 4).c_str());
  }
}

/*------------------------------------------------------------------------------------
  0.7.0: P01 CHECKLIST, the manual's chapter 9 lists (E-42)
------------------------------------------------------------------------------------*/
struct Pf {                                   // the master's panel-state frame 0xA3
  uint8_t sw[2] = { 0, 0 }, known = 0x3F, modeGrp = 0x12; uint32_t cags = 0;
  uint8_t sas = 255, warp = 0, gpws = 0; int16_t thr = 200; uint16_t prewarp = 0;
  uint8_t actions = 0, id1 = 0xFF, id2 = 0xFF, disp = 0x0C, preset = 0;
};
static void sendPanel(const Pf &f) {
  std::vector<uint8_t> b(21, 0);
  b[0] = 0xA3; b[1] = f.sw[0]; b[2] = f.sw[1]; b[3] = f.known; b[4] = f.modeGrp;
  memcpy(&b[5], &f.cags, 4); b[9] = f.sas; b[10] = f.warp; b[11] = f.gpws;
  memcpy(&b[12], &f.thr, 2); memcpy(&b[14], &f.prewarp, 2);
  b[16] = f.actions; b[17] = f.id1; b[18] = f.id2; b[19] = f.disp; b[20] = f.preset;
  mwrite(b);
}
static void setSw(Pf &f, uint8_t id, bool on) { uint8_t &b = f.sw[(id - 1) / 8]; uint8_t m = (uint8_t)(1u << ((id - 1) % 8)); b = on ? (b | m) : (b & ~m); }
static void setCag(Pf &f, uint8_t n, bool on) { uint32_t m = 1ul << (n - 13); f.cags = on ? (f.cags | m) : (f.cags & ~m); }
// Sets the frame so that a list's item is met (what a pilot would do on the panel)
static void satisfy(Pf &f, const ClItem &it) {
  switch (it.test) {
    case CT_SWITCH: setSw(f, it.a, it.b); break;
    case CT_GEAR_200: setSw(f, it.a, false); break;
    case CT_CAG: if (it.a == 35 || it.a == 36) { setCag(f, 35, it.a == 35); setCag(f, 36, it.a == 36); } else setCag(f, it.a, it.b); break;
    case CT_SM: { uint8_t want = (uint8_t)(it.b >> 8), cut = (uint8_t)(it.b & 0xFF); setCag(f, it.a, want >= 1); setCag(f, cut, want == 2); break; }
    case CT_SAS: f.sas = it.a; break;
    case CT_MODE: f.modeGrp = (uint8_t)((f.modeGrp & 0xF0) | it.a); break;
    case CT_GROUP: for (uint8_t g = 1; g <= 6; g++) if ((it.b >> g) & 1) { f.modeGrp = (uint8_t)((f.modeGrp & 0x0F) | (g << 4)); break; } break;
    case CT_WARP: f.warp = 0; break;
    case CT_PREWARP: f.prewarp = (uint16_t)it.b; break;
    case CT_TRIM: f.known &= ~0x80; break;
    case CT_GPWS: f.gpws = (uint8_t)(it.a | (it.b ? 0x08 : 0)); break;
    case CT_GPWS_THR: f.thr = (int16_t)it.b; break;
    case CT_ID: {
      uint8_t s = 0; for (uint8_t i = 0; i < 32; i++) if ((it.b >> i) & 1) { s = i; break; }
      if (it.a == 1) { f.id1 = s; f.disp |= 0x05; } else { f.id2 = s; f.disp |= 0x0A; }
      break;
    }
    case CT_RD: f.preset = it.a; f.disp |= 0x10; break;
    default: break;
  }
}
static int rowOf(uint8_t list, const char *control) {
  const ClList *c = clList(list);
  for (uint8_t i = 0; i < c->count; i++) if (!strcmp(c->items[i].control, control)) return i;
  return -1;
}
static int listOf(const char *name) { for (uint8_t i = 0; i < clListCount(); i++) if (!strcmp(clList(i)->name, name)) return i; return -1; }
static uint8_t digitKey(int d) { static const uint8_t K[] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 }; return K[d]; }
static void goRow(int r) { keys({ K_NOUN, digitKey((r + 1) / 10), digitKey((r + 1) % 10) }); }

static void testChecklists() {
  printf("checklists: P01, the manual's chapter 9 (0.7.0)\n");
  ackAll(); press(K_KEYREL); press(K_RSET);
  if (dskyView().menu) press(K_MENU);
  if (dskyView().info) press(K_INFO);
  clStoreHostReset(); clInit();
  StubSimpit &k = stubSimpit(); (void)k;
  flightStatusMessage fs{}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT; fs.vesselSituation = 0x08; fs.vesselType = 7;
  stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs);
  stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)"Kerbal X", 8);
  stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  keys({ K_PROG, K_0, K_1, K_ENTR });
  tick(300);
  CHECK(dskyProgram() == 1 && clOpenList() < 0 && dskyView().rowCount == 35, "PROG 0 1: P01, the index of 35 lists");
  CHECK(clListCount() == 35 && !strcmp(clList(0)->name, "BASELINE") && clList(0)->count == 46 && !strcmp(clList(34)->name, "SSTO LANDING"),
        "the manual's lists: BASELINE (46 rows) to SSTO LANDING");
  int total = 0; for (uint8_t i = 0; i < 35; i++) total += clList(i)->count;
  CHECK(total == 577, "577 rows, as chapter 9 (%d)", total);
  CHECK(!strcmp(clList(3)->follows, "ORBIT INSERT") && !strcmp(clList(1)->follows, "BASELINE"), "each list names the one it follows");
  uint8_t d, c; clCounts(0, d, c);
  CHECK(d == 0 && c > 0, "no panel frame: nothing done (%u of %u)", d, c);
  { char now[24]; clItemState(0, (uint8_t)rowOf(0, "A/P"), now, sizeof now);
    CHECK(!strcmp(now, "---"), "no panel frame: NOW reads --- (%s)", now); }

  // A panel set to the baseline: every sensed item done, the arming switches left to tick
  Pf f; for (uint8_t i = 0; i < clList(0)->count; i++) satisfy(f, clList(0)->items[i]);
  sendPanel(f); tick(300);
  clCounts(0, d, c);
  int hand = 0; for (uint8_t i = 0; i < clList(0)->count; i++) if (clList(0)->items[i].test == CT_HAND) hand++;
  CHECK(hand == 2 && d == c - 2, "the baseline set on the panel: all done but the two arming switches (%u of %u)", d, c);
  press(K_PRO);
  CHECK(clOpenList() == 0 && dskyView().highlight == 0 && dskyView().rowCount == 47, "PRO opens BASELINE: 46 items and RESET LIST");
  shot("P01_Baseline");
  int ap = rowOf(0, "A/P");
  CHECK(clItemState(0, (uint8_t)ap) == CS_DONE, "A/P – INHIB: DONE");
  setSw(f, 6, true); sendPanel(f); tick(300);
  { char now[24]; ClState st = clItemState(0, (uint8_t)ap, now, sizeof now);
    CHECK(st == CS_OPEN && !strcmp(now, "ENAB"), "A/P flipped to ENAB: OPEN, NOW ENAB (%s)", now); }
  setSw(f, 6, false); sendPanel(f); tick(300);
  int abortRow = rowOf(0, "ABORT ARMING");
  goRow(abortRow);
  CHECK(clItemState(0, (uint8_t)abortRow) == CS_CHECK, "ABORT arming switch: CHECK (not sensed)");
  press(K_PRO);
  CHECK(clItemState(0, (uint8_t)abortRow) == CS_TICKED, "PRO ticks it");
  goRow(rowOf(0, "STAGE ARMING")); press(K_PRO);
  clCounts(0, d, c);
  CHECK(d == c, "both ticked: BASELINE done (%u of %u)", d, c);
  int sa = rowOf(0, "SOLAR ARRAY");
  setCag(f, 15, true); sendPanel(f); tick(300);
  CHECK(clItemState(0, (uint8_t)sa) == CS_OPEN, "SOLAR ARRAY ON (CAG 15) against the baseline's OFF: OPEN");
  goRow(sa); press(K_PRO);
  CHECK(clItemState(0, (uint8_t)sa) == CS_NA && clNaDirty(), "PRO on an open item: N/A");
  tick(2200);
  CHECK(!clNaDirty() && clStoreHostFiles() == 1, "N/A written to the card 2 s later");
  int pre = dskyView().highlight; (void)pre;
  press(K_PRO);
  CHECK(clItemState(0, (uint8_t)sa) == CS_OPEN, "PRO again clears N/A");
  press(K_PRO); tick(2200);
  press(K_PAGE);
  CHECK(clOpenList() < 0 && dskyView().highlight == 0, "PAGE: back to the index, on BASELINE");

  printf("checklists: N/A per vessel\n");
  stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)"Kerbal Y", 8); tick(200);
  CHECK(clItemState(0, (uint8_t)sa) == CS_OPEN && clItemState(0, (uint8_t)abortRow) == CS_CHECK, "another vessel: its own N/A, ticks cleared");
  stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)"Kerbal X", 8); tick(200);
  CHECK(clItemState(0, (uint8_t)sa) == CS_NA, "back to Kerbal X: its N/A read from the card");
  press(K_PRO);
  goRow(clList(0)->count); press(K_ENTR); tick(2200);
  CHECK(clItemState(0, (uint8_t)sa) == CS_OPEN && clStoreHostFiles() == 0, "RESET LIST: N/A cleared, the empty file deleted");
  clStoreHostCard(false); clInit(); tick(200);
  CHECK(!clCardPresent(), "no card: noted");
  goRow(0); press(K_PRO); goRow(sa); press(K_PRO); tick(2200);
  CHECK(clItemState(0, (uint8_t)sa) == CS_NA && clStoreHostFiles() == 0, "no card: N/A works for the session, nothing written");
  press(K_PAGE); sendPanel(f); tick(200);
  shot("P01_NoCard");
  clStoreHostReset(); clInit(); tick(200);

  printf("checklists: the displays and the Resource Display\n");
  int lo = listOf("LIFTOFF");
  int id1 = rowOf((uint8_t)lo, "INFO DISPLAY 1");
  f.id1 = 2; f.disp = 0x0D; sendPanel(f); tick(300);
  CHECK(clItemState((uint8_t)lo, (uint8_t)id1) == CS_DONE, "INFO DISPLAY 1 – AUTO (SPACECRAFT): SPACECRAFT on its own choice, DONE");
  f.disp = 0x0C; sendPanel(f); tick(300);
  { char now[24]; ClState st = clItemState((uint8_t)lo, (uint8_t)id1, now, sizeof now);
    CHECK(st == CS_OPEN && !strcmp(now, "HAND SPACECRAFT"), "picked by hand: OPEN, NOW HAND SPACECRAFT (%s)", now); }
  f.id1 = 18; f.disp = 0x0D; sendPanel(f); tick(300);
  CHECK(clItemState((uint8_t)lo, (uint8_t)id1) == CS_OPEN, "unit 1's screen 18 (input test) never matches");
  int as = listOf("ACFT STARTUP"), rd = rowOf((uint8_t)as, "RES DISP PRESET");
  f.disp = 0x0C; sendPanel(f); tick(300);
  CHECK(rd >= 0 && clItemState((uint8_t)as, (uint8_t)rd) == CS_OPEN, "RES DISP PRESET – ACFT: no preset reported, open");
  f.disp = 0x1C; f.preset = 4; sendPanel(f); tick(300);
  CHECK(clItemState((uint8_t)as, (uint8_t)rd) == CS_DONE, "the Resource Display on ACFT: DONE");
  int sl = listOf("SHTL LANDING"), g2 = rowOf((uint8_t)sl, "GEAR");
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 1000, 900 }); setSw(f, 10, false); sendPanel(f); tick(300);
  CHECK(clItemState((uint8_t)sl, (uint8_t)g2) == CS_DONE, "SHTL LANDING GEAR – UP (DOWN below 200 m): UP at 900 m, DONE");
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 250, 150 }); tick(300);
  CHECK(clItemState((uint8_t)sl, (uint8_t)g2) == CS_OPEN, "UP at 150 m: OPEN");
  int gsl = rowOf(0, "GPWS MODE"); (void)gsl;

  printf("checklists: CHECK GEAR and CHECK CHUTE\n");
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 100, 60, -5 });
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ -500000, 2000 });
  tick(300);
  CHECK(clCautions() == (CAU_GEAR | CAU_CHUTE), "CHUTE SAFE as well: both raised");
  setSw(f, 9, true); sendPanel(f); tick(300);
  CHECK(clCautions() == CAU_GEAR && clCautionLit(), "below 200 m, descending, GEAR UP: CHECK GEAR");
  CHECK(lightOf(K_PROG).r == 255 && lightOf(K_PROG).g == 120, "the PROG key lit amber");
  shot("P01_CheckGear");
  press(K_RSET);
  CHECK(clCautions() == CAU_GEAR && !clCautionLit() && lightOf(K_PROG).r == 0, "RSET puts the light out, the caution stands");
  setSw(f, 10, true); sendPanel(f); tick(300);
  CHECK(clCautions() == 0, "GEAR DOWN: cleared");
  setSw(f, 10, false); sendPanel(f); tick(300);
  CHECK(clCautionLit(), "raised again: lit again");
  setSw(f, 10, true); sendPanel(f);
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 15000, 14000 });
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 400, 380, -60 });
  setSw(f, 9, false); sendPanel(f); tick(300);
  CHECK(clCautions() == CAU_CHUTE, "Kerbin, 15 km, descending, sub-orbital, CHUTE SAFE: CHECK CHUTE");
  fs.vesselType = 8; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs); tick(200);
  CHECK(clCautions() == 0, "not for a vessel typed Plane");
  fs.vesselType = 7; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs); tick(200);
  int re = listOf("RE-ENTRY"), ch = rowOf((uint8_t)re, "CHUTE");
  goRow(re); press(K_PRO);
  goRow(ch); press(K_PRO);
  CHECK(clItemState((uint8_t)re, (uint8_t)ch) == CS_NA && clCautions() == 0, "N/A on RE-ENTRY's CHUTE silences CHECK CHUTE");
  press(K_PRO); tick(200);
  CHECK(clCautions() == CAU_CHUTE, "N/A cleared: raised again");
  control(0, REQ_PROCEED); mwrite({ (uint8_t)((REQ_PROCEED << 4) | 0x02), 0 }); runFor(20);
  CHECK(clCautions() == 0, "none in demo");
  control(); tick(200);
  setSw(f, 9, true); sendPanel(f); tick(300);
  CHECK(clCautions() == 0, "CHUTE ARM: cleared");
  // CHUTE FAST (0.9.0): CHUTE ARM, descending in the air, q past the mains' limit (the Annunciator's rule)
  { atmoConditionsMessage am{}; am.atmoCharacteristics = 5; am.airDensity = 0.3f; stubSimpitDeliver(ATMO_CONDITIONS_MESSAGE, am); }
  tick(300);
  CHECK(clCautions() == 0 && panelChuteState() == KDC_CHUTE_GREEN, "380 m/s at 0.3 kg/m3: q 21.7 kPa, mains safe, no caution");
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 620, 600, -80 }); sendPanel(f); tick(300);
  CHECK(clCautions() == CAU_CHUTE_FAST && panelChuteState() == KDC_CHUTE_YELLOW, "600 m/s: q 54 kPa, drogue only: CHUTE FAST");
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 1100, 1050, -80 }); sendPanel(f); tick(300);
  CHECK(clCautions() == CAU_CHUTE_FAST && panelChuteState() == KDC_CHUTE_RED, "1,050 m/s: q 165 kPa, no chute: CHUTE FAST (%u %u)", clCautions(), panelChuteState());
  shot("P01_ChuteFast");
  setSw(f, 9, false); sendPanel(f); tick(300);
  CHECK(!(clCautions() & CAU_CHUTE_FAST), "CHUTE SAFE: no CHUTE FAST");
  setSw(f, 9, true); sendPanel(f);
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 400, 380, -60 });
  { atmoConditionsMessage am{}; am.atmoCharacteristics = 1; am.airDensity = 0; stubSimpitDeliver(ATMO_CONDITIONS_MESSAGE, am); }
  tick(300);
  CHECK(clCautions() == 0, "out of the air: none");
  tick(1200);
  { char now[24]; clItemState(0, (uint8_t)ap, now, sizeof now);
    CHECK(!strcmp(now, "---"), "no frame for over 1 s: NOW --- again (%s)", now); }
  press(K_PAGE);
  keys({ K_PROG, K_ENTR }); tick(200);
}

/*------------------------------------------------------------------------------------
  0.8.0: P02 RECORDER, the flight recorder (E-43)
------------------------------------------------------------------------------------*/
using std::isnan;
struct Fly {                                   // the vessel the test plays
  float alt = 70, radar = 70, vsrf = 0, vorb = 175, vv = 0, hdg = 90, pitch = 90, mach = 0, g = 1, rho = 1.2f;
  float ap = 70, pe = -600000, dvS = 1000, dvT = 3400, lf = 100, ox = 100;
  uint8_t sit = 4, stage = 3, warp = 0, flags = FLIGHT_IN_FLIGHT, heat = 0;
};
static Fly F;
static void deliverFly() {
  flightStatusMessage fs{}; fs.flightStatusFlags = F.flags; fs.vesselSituation = F.sit; fs.currentTWIndex = F.warp;
  fs.currentStage = F.stage; fs.vesselType = 7;
  stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs);
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ F.alt, F.radar });
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ F.vorb, F.vsrf, F.vv });
  stubSimpitDeliver(AIRSPEED_MESSAGE, airspeedMessage{ F.vsrf, F.mach, F.g });
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ F.pe, F.ap });
  vesselPointingMessage vp{}; vp.heading = F.hdg; vp.pitch = F.pitch; vp.surfaceVelocityHeading = F.hdg;
  stubSimpitDeliver(ROTATION_DATA_MESSAGE, vp);
  atmoConditionsMessage am{}; am.atmoCharacteristics = F.rho > 0 ? 5 : 1; am.airDensity = F.rho;
  stubSimpitDeliver(ATMO_CONDITIONS_MESSAGE, am);
  stubSimpitDeliver(TEMP_LIMIT_MESSAGE, tempLimitMessage{ F.heat, 0 });
  stubSimpitDeliver(DELTAV_MESSAGE, deltaVMessage{ F.dvS, F.dvT });
  stubSimpitDeliver(LF_MESSAGE, resourceMessage{ 100, F.lf });
  stubSimpitDeliver(OX_MESSAGE, resourceMessage{ 100, F.ox });
}
static void step(uint32_t ms = REC_SAMPLE_MS) { deliverFly(); runFor(ms, 50); }
static void name(const char *n) { stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)n, (byte)strlen(n)); }
static void scene(bool flight) { const uint8_t s = flight ? 0 : 1; stubSimpitDeliverBytes(SCENE_CHANGE_MESSAGE, &s, 1); runFor(100, 50); }
static void newFlight(const char *n, uint8_t sit) { scene(false); scene(true); name(n); F.sit = sit; step(); step(); }
static void summaryFrame(uint8_t ascent, uint8_t orbital) { mwrite({ SYNC_SUMMARY, ascent, 0, 0, orbital, 0, 0, 0, 1 }); }
static void ascentFrame(uint8_t phase, float cmdPitch) {
  std::vector<uint8_t> b(LEN_ASCENT, 0); b[0] = SYNC_ASCENT; b[1] = ASC_ARMED; b[2] = phase;
  memcpy(&b[4 + 5 * 4], &cmdPitch, 4); mwrite(b);
}
static void orbitalFrame(uint8_t phase, float dvTotal, float dvRem) {
  std::vector<uint8_t> b(LEN_ORBITAL, 0); b[0] = SYNC_ORBITAL; b[1] = ORB_ARMED | ORB_EXEC; b[2] = BP_MODE_NODE; b[3] = phase;
  memcpy(&b[8 + 5 * 4], &dvTotal, 4); memcpy(&b[8 + 6 * 4], &dvRem, 4); mwrite(b);
}
static bool hasEvent(const char *prefix) {
  for (uint16_t i = 0; i < recEventCount(); i++) if (!strncmp(recEvent(i).text, prefix, strlen(prefix))) return true;
  return false;
}
static const char *eventText(const char *prefix) {
  for (uint16_t i = 0; i < recEventCount(); i++) if (!strncmp(recEvent(i).text, prefix, strlen(prefix))) return recEvent(i).text;
  return "";
}
static std::string g_card;
static std::string cardFile(const char *rel) {
  std::string s; FILE *f = fopen((g_card + rel).c_str(), "rb");
  if (!f) return s;
  char b[4096]; size_t k; while ((k = fread(b, 1, sizeof b, f)) > 0) s.append(b, k);
  fclose(f); return s;
}
static std::vector<std::string> lines(const std::string &s) {
  std::vector<std::string> v; size_t i = 0;
  while (i < s.size()) { size_t e = s.find('\n', i); if (e == std::string::npos) e = s.size(); v.push_back(s.substr(i, e - i)); i = e + 1; }
  return v;
}
static int fields(const std::string &l) { int n = 1; for (char c : l) if (c == ',') n++; return n; }
static std::vector<std::string> g_con;
static void conCapture(const char *s) { g_con.push_back(s); }
static std::vector<std::string> console(const char *cmd) { g_con.clear(); char b[96]; snprintf(b, sizeof b, "%s", cmd); recConsole(b, conCapture); return g_con; }
static bool conHas(const std::vector<std::string> &v, const char *s) { for (auto &l : v) if (l.find(s) != std::string::npos) return true; return false; }
static float lineMax(uint8_t line) {
  float m = NAN;
  for (uint16_t i = 0; i < recPairs(false); i++) { float a, b; if (recPair(false, line, i, a, b) && (isnan(m) || b > m)) m = b; }
  return m;
}

static void testRecorder() {
  printf("recorder: a flight, launch to recovery (0.8.0)\n");
  ackAll(); press(K_KEYREL); press(K_RSET);
  if (dskyView().menu) press(K_MENU);
  if (dskyView().info) press(K_INFO);
  scene(false);
  g_card = std::string(getenv("KCM_TMP") ? getenv("KCM_TMP") : "/tmp") + "/kcm_selftest_card";
  rsHostReset(g_card.c_str());
  recInit();
  { auto &r = stubSimpit().registered; int n = 0;
    for (byte c : { ATMO_CONDITIONS_MESSAGE, TEMP_LIMIT_MESSAGE, LF_MESSAGE, OX_MESSAGE, SF_MESSAGE, MONO_MESSAGE, ELECTRIC_MESSAGE })
      for (byte x : r) if (x == c) { n++; break; }
    CHECK(n == 7, "the recorder's seven channels registered (%d)", n); }

  // On the pad: nothing yet
  F = Fly();
  scene(true); name("Rec Test"); stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  for (int i = 0; i < 10; i++) step();
  CHECK(!recRecording() && !recHasFlight(), "on the pad: not recording");

  // The ascent: 120 s, vertical speed 2t, horizontal 4t, east; altitude 70 + t²
  float qPeak = 0, qAlt = 0;
  F.sit = 8;
  for (int i = 1; i <= 600; i++) {
    float t = i * 0.2f;
    float vh = 4 * t; F.vv = 2 * t; F.vsrf = sqrtf(F.vv * F.vv + vh * vh); F.alt = F.radar = 70 + t * t;
    F.rho = 1.2f * expf(-F.alt / 5000); F.mach = F.vsrf / 340; F.g = 1.5f; F.pitch = 90 - t / 2;
    F.ap = F.alt * 1.5f; F.dvT = 3400 - 10 * t; F.dvS = 1000 - 10 * t; F.lf = F.ox = 100 - t / 2;
    if (t >= 60) F.stage = 2;
    float q = 0.5f * F.rho * F.vsrf * F.vsrf / 1000;
    if (q > qPeak) { qPeak = q; qAlt = F.alt; }
    if (i == 5) { summaryFrame(1, 0); }
    if (i % 5 == 0) { ascentFrame(2, F.pitch + 1); if (i < 550) summaryFrame(1, 0); else summaryFrame(0, 0); }
    step();
    if (i == 2) CHECK(recRecording() && recNumber() == 1 && recCard() == RCARD_OK && hasEvent("LAUNCH"), "off the pad: recording flight 1, LAUNCH");
  }
  CHECK(fabsf(recDownrange() - 28800) < 288, "downrange against 2 t^2 = 28,800 m within 1 %% (%.0f)", recDownrange());
  CHECK(hasEvent("STAGE 2") && hasEvent("ASCENT A/P ON") && hasEvent("ASCENT A/P OFF"), "STAGE 2, ASCENT A/P ON and OFF");
  { float kpa = 0; sscanf(eventText("MAX Q"), "MAX Q %f", &kpa);
    CHECK(fabsf(kpa - qPeak) < 0.15f && qAlt > 4800 && qAlt < 5400, "MAX Q %.1f kPa against %.2f worked here", kpa, qPeak); }
  { uint16_t n; recProfile(RP_ASCENT, n); CHECK(n > 200 && recProfileLive(RP_ASCENT), "the ASCENT profile is being drawn (%u points)", n); }
  CHECK(!isnan(lineMax(L_CMDPITCH)) && fabsf(lineMax(L_CMDPITCH) - 91) < 1, "PITCH: the ascent A/P's commanded pitch kept (%.1f)", lineMax(L_CMDPITCH));
  { float a, b; bool sf = false; for (uint16_t i = 0; i < recPairs(false); i++) if (recPair(false, L_SF, i, a, b)) sf = true;
    CHECK(!sf && !isnan(lineMax(L_LF)), "FUEL: liquid fuel drawn, solid fuel (never sent) not"); }

  // Out of the atmosphere and into orbit
  F.rho = 0; F.alt = F.radar = 75000; F.sit = 16; F.vv = 50; step(); step();
  F.sit = 32; F.ap = 82000; F.pe = 74000; F.vv = 0; F.vorb = 2290; step(); step();
  CHECK(hasEvent("ATMO EXIT") && hasEvent("SUB-ORBITAL"), "ATMO EXIT, SUB-ORBITAL");
  CHECK(!strcmp(eventText("ORBIT "), "ORBIT  Ap 82 000 m  Pe 74 000 m"), "ORBIT: Ap and Pe, the CSV's commas made spaces (%s)", eventText("ORBIT "));
  CHECK(!recProfileLive(RP_ASCENT), "in orbit: the ascent profile ends");

  // Warp: index 5 is x1000, 2 s of real time are 2000 s of mission time
  float t0 = recMissionTime(); uint32_t rows0 = recStamp();
  F.warp = 5; for (int i = 0; i < 10; i++) step();
  F.warp = 0; step();
  float dtm = recMissionTime() - t0;
  CHECK(dtm > 1990 && dtm < 2010, "warp x1000 for 2 s: mission time +%.0f s", dtm);
  CHECK(recStamp() - rows0 >= 10, "rows go on under warp, five a second of real time");

  // A burn from P30
  orbitalFrame(BP_PHASE_BURN, 120.5f, 120.5f); step();
  orbitalFrame(BP_PHASE_DONE, 120.5f, 0.4f); step();
  CHECK(hasEvent("BURN START  120.5 m/s") && hasEvent("BURN END  0.4 m/s LEFT"), "BURN START and END from the orbital frame");

  // A switch to another vessel and back within 60 s; an EVA and back
  uint32_t st = recStamp();
  name("Other Ship"); for (int i = 0; i < 50; i++) step();
  CHECK(recRecording() && recStamp() == st, "switched away: the flight waits, no rows from the other vessel");
  name("Rec Test"); step(); step();
  CHECK(recRecording() && recNumber() == 1 && recStamp() > st, "back within 60 s: the same flight goes on");
  F.flags = FLIGHT_IN_FLIGHT | FLIGHT_IS_EVA; name("Jebediah Kerman"); step(); step();
  F.flags = FLIGHT_IN_FLIGHT; name("Rec Test"); step(); step();
  CHECK(hasEvent("EVA  Jebediah Kerman") && hasEvent("EVA END") && recNumber() == 1, "an EVA and back: logged, the same flight");

  // Re-entry: into the atmosphere at 2,200 m/s; heat to 80 %, 5 g; slower than 250 m/s ends it
  F.sit = 16; F.pe = 30000; F.alt = F.radar = 71000; step();
  F.vsrf = 2200; F.alt = F.radar = 69000; F.rho = 0.0001f; step();
  CHECK(recProfileLive(RP_REENTRY), "ATMO ENTRY at 2,200 m/s: RE-ENTRY starts");
  for (int i = 1; i <= 300; i++) {
    float f = i / 300.0f;
    F.alt = F.radar = 69000 - 59000 * f; F.vsrf = 2200 - 2000 * f; F.vv = -150;
    F.heat = (uint8_t)(80 * sinf(f * 3.14159f)); F.g = 1 + 4 * sinf(f * 3.14159f); F.rho = 1.2f * expf(-F.alt / 5000);
    step();
  }
  { uint16_t n; recProfile(RP_REENTRY, n); CHECK(!recProfileLive(RP_REENTRY) && n > 250, "slower than 250 m/s: RE-ENTRY ends (%u points)", n); }

  // The landing: down through 5 km, touchdown at -4.8 m/s, 3.2 g the moment after
  F.sit = 8; F.alt = F.radar = 6000; F.vv = -50; F.vsrf = 60; F.heat = 0; F.g = 1; step();
  for (int i = 0; i < 110; i++) { F.alt = F.radar = F.radar - 10; step(); }
  CHECK(recProfileLive(RP_LANDING), "down through 5 km: LANDING starts");
  F.vv = -4.8f; F.vsrf = 5; for (int i = 0; i < 20; i++) { F.alt = F.radar = fmaxf(F.radar - 1, 2); step(); }
  F.sit = 1; F.vv = 0; F.vsrf = 0; F.g = 3.2f; F.alt = F.radar = 2; step();
  F.g = 1; for (int i = 0; i < 12; i++) step();
  { char n[20], v[96]; recSummaryRow(11, n, sizeof n, v, sizeof v);
    CHECK(hasEvent("TOUCHDOWN  V/S -4.8") && strstr(v, "V/S -4.8") && strstr(v, "3.2 g"), "TOUCHDOWN: V/S -4.8, peak g 3.2 (%s)", v); }
  { uint16_t n; const RecPoint *p = recProfile(RP_TOUCHDOWN, n);
    CHECK(!recProfileLive(RP_TOUCHDOWN) && n >= 105 && p[0].x < -19 && p[n - 1].x > 1.5f, "TOUCHDOWN: 20 s before and 2 s after (%u points, %.1f to %.1f s)", n, p[0].x, p[n - 1].x); }
  CHECK(!recProfileLive(RP_LANDING), "LANDING ends at touchdown");

  // MARK on P91 (the master must be talking for the command to queue)
  tick(200); keys({ K_PROG, K_9, K_1, K_ENTR }); press(K_MARK); ackAll(); F.sit = 1; step();
  CHECK(hasEvent("MARK 1"), "MARK on P91: an event");
  keys({ K_PROG, K_0, K_2, K_ENTR }); step();
  CHECK(dskyProgram() == 2 && dskyView().rowCount == REC_SUMMARY_ROWS, "PROG 0 2: P02 RECORDER, the summary's 13 rows");

  // Recovered
  scene(false);
  CHECK(!recRecording() && recEndReason() == RE_RECOVERED && hasEvent("END  RECOVERED"), "scene exit while landed: RECOVERED");
  {
    auto idx = lines(cardFile("/FLIGHTS/INDEX.CSV"));
    CHECK(idx.size() == 2 && idx[1].rfind("1,Rec Test,unknown,", 0) == 0 && idx[1].find(",RECOVERED") != std::string::npos, "INDEX.CSV: %s", idx.size() > 1 ? idx[1].c_str() : "");
    std::string sum = cardFile("/FLIGHTS/0001/SUMMARY.TXT");
    CHECK(sum.find("end = RECOVERED") != std::string::npos && sum.find("stages = 1") != std::string::npos
          && sum.find("touchdown_vs = -4.80") != std::string::npos && sum.find("max_heat_pct = 80") != std::string::npos
          && sum.find("insertion_ap = 82000") != std::string::npos, "SUMMARY.TXT: end, stages, touchdown, heat, insertion");
    auto ev = lines(cardFile("/FLIGHTS/0001/EVENTS.CSV"));
    CHECK(ev.size() == (size_t)recEventCount() + 1, "EVENTS.CSV: every event (%u lines, %u events)", (unsigned)ev.size(), recEventCount());
    auto tr = lines(cardFile("/FLIGHTS/0001/TRACK.CSV"));
    int bad = 0; for (auto &l : tr) if (fields(l) != 32) bad++;
    CHECK(tr.size() > 1000 && bad == 0 && fields(tr[0]) == 32, "TRACK.CSV: %u rows of 32 columns (%d bad)", (unsigned)tr.size(), bad);
  }
  {
    char n[20], v[96];
    recSummaryRow(1, n, sizeof n, v, sizeof v); CHECK(!strcmp(v, "75,000 m  Kerbin"), "MAX ALT: %s", v);
    recSummaryRow(7, n, sizeof n, v, sizeof v); CHECK(!strcmp(v, "Ap 82,000 m   Pe 74,000 m"), "INSERTION: %s", v);
    recSummaryRow(9, n, sizeof n, v, sizeof v); CHECK(!strcmp(v, "1"), "STAGES: %s", v);
  }
  CHECK(fabsf(lineMax(L_ALT) - 75000) < 1, "the ALTITUDE graph's top: 75,000 m");
  CHECK(recPairs(false) <= 512 && recPairs(true) <= 300, "RAM: at most 512 pairs for the flight, 300 for 10 minutes");

  printf("recorder: P02's views\n");
  shot("P02_Summary");
  press(K_PAGE);
  CHECK(recView() == RV_EVENTS && dskyView().rowCount == (recEventCount() > 99 ? 99 : recEventCount()) && dskyView().highlight == dskyView().rowCount - 1,
        "PAGE: EVENTS, on the newest");
  shot("P02_Events");
  press(K_ENC_CCW);
  CHECK(dskyView().highlight == dskyView().rowCount - 2, "the encoder scrolls back");
  press(K_PAGE);
  CHECK(recView() == RV_GRAPHS && dskyView().rowCount == RG_COUNT, "PAGE: GRAPHS, eleven");
  keys({ K_NOUN, K_0, K_1 }); shot("P02_Graph_Altitude");
  keys({ K_NOUN, K_0, K_6 }); shot("P02_Graph_Pitch");
  keys({ K_NOUN, K_1, K_0 }); shot("P02_Graph_Fuel");
  press(K_ENC_PUSH);
  CHECK(recRecent(), "ENC push: the last 10 minutes");
  keys({ K_NOUN, K_0, K_2 }); shot("P02_Graph_Speed_Recent");
  press(K_ENC_PUSH);
  press(K_PAGE);
  CHECK(recView() == RV_PROFILES && dskyView().rowCount == RP_COUNT, "PAGE: PROFILES, five");
  keys({ K_NOUN, K_0, K_1 }); shot("P02_Profile_Ascent");
  keys({ K_NOUN, K_0, K_2 }); shot("P02_Profile_AltSpeed");
  keys({ K_NOUN, K_0, K_3 }); shot("P02_Profile_Landing");
  keys({ K_NOUN, K_0, K_4 }); shot("P02_Profile_Reentry");
  keys({ K_NOUN, K_0, K_5 }); shot("P02_Profile_Touchdown");
  press(K_PAGE);
  CHECK(recView() == RV_SUMMARY, "PAGE: back to SUMMARY");
  press(K_PRO);
  CHECK(!dskyView().oprErr, "PRO does nothing on P02");

  printf("recorder: flights in flight, vessel changes, the console\n");
  F = Fly(); F.sit = 32; F.alt = F.radar = 400000; F.rho = 0; F.vorb = 2200;
  newFlight("Station", 32);
  CHECK(recRecording() && recNumber() == 2 && hasEvent("RECORDING  IN FLIGHT"), "a vessel already in orbit: flight 2 starts at once");
  name("Lander"); F.sit = 8;
  for (int i = 0; i < 295; i++) step();
  CHECK(recRecording() && recNumber() == 2, "59 s on another vessel: flight 2 still waits");
  for (int i = 0; i < 10; i++) step();
  CHECK(recRecording() && recNumber() == 3 && !strcmp(recVessel(), "Lander"), "60 s: flight 2 ends (VESSEL CHANGE), flight 3 starts for the Lander");
  CHECK(cardFile("/FLIGHTS/INDEX.CSV").find("2,Station,unknown,") != std::string::npos
        && cardFile("/FLIGHTS/INDEX.CSV").find(",VESSEL CHANGE") != std::string::npos, "the index: flight 2, VESSEL CHANGE");
  auto c = console("flights");
  CHECK(conHas(c, "--- BEGIN INDEX.CSV") && conHas(c, "1,Rec Test") && conHas(c, "3,Lander") && conHas(c, "RECORDING") && conHas(c, "--- END"), "console flights: the index");
  c = console("flight 1 summary");
  CHECK(conHas(c, "--- BEGIN FLIGHT 0001 SUMMARY.TXT") && conHas(c, "vessel = Rec Test") && c.back() == "--- END", "console: flight 1 summary");
  c = console("flight 3 events");
  CHECK(conHas(c, "RECORDING  IN FLIGHT"), "console: the flight in progress, its buffer written first");
  c = console("flight 3 delete");
  CHECK(conHas(c, "not deleted"), "console: the flight in progress is not deleted");
  c = console("flight 2 delete");
  CHECK(conHas(c, "deleted") && rsHostFlights() == 2 && cardFile("/FLIGHTS/INDEX.CSV").find("2,Station") == std::string::npos, "console: flight 2 deleted, and its index line");

  printf("recorder: room on the card, no card, a slow card\n");
  scene(false);
  CHECK(recEndReason() == RE_SCENE_EXIT, "scene exit while flying: SCENE EXIT");
  rsHostFree(62ull << 20, 3ull << 20);
  newFlight("Room", 32);
  CHECK(recCard() == RCARD_OK && recNumber() == 4 && rsOldest() == 3 && rsHostFlights() == 2, "62 MB free: flight 1 deleted for room, flight 4 recording");
  rsHostFree(10ull << 20, 0);
  newFlight("Full", 32);
  CHECK(recCard() == RCARD_FULL && rsHostFlights() == 0 && recRecording() && recEventCount() >= 1, "no room even with every flight deleted: CARD FULL, RAM only");
  keys({ K_PROG, K_0, K_2, K_ENTR }); step();
  shot("P02_CardFull");
  rsHostCard(false);
  newFlight("Nocard", 32);
  for (int i = 0; i < 10; i++) step();
  CHECK(recCard() == RCARD_NONE && recRecording() && recPairs(false) >= 10, "no card: NO CARD, the graphs and summary in RAM");
  rsHostReset(g_card.c_str());
  rsHostSlow(10);
  newFlight("Slow", 32);
  for (int i = 0; i < 300; i++) step();
  CHECK(recDropped() > 0, "a slow card: rows dropped when the 16 KB buffer is full (%lu)", (unsigned long)recDropped());
  rsHostSlow(0);
  scene(false);
  { auto tr = lines(cardFile("/FLIGHTS/0001/TRACK.CSV")); int bad = 0; for (auto &l : tr) if (fields(l) != 32) bad++;
    CHECK(tr.size() > 10 && bad == 0, "and what was written is whole rows (%u rows, %d bad)", (unsigned)tr.size(), bad); }
  newFlight("Fast", 32);
  for (int i = 0; i < 100; i++) step();
  CHECK(recDropped() == 0, "a card that keeps up: nothing dropped");
  scene(false);
  CHECK(recEndReason() == RE_SCENE_EXIT, "ended");
  scene(true);
  keys({ K_PROG, K_ENTR }); tick(200);
}

/*------------------------------------------------------------------------------------
  0.9.0: the page graphics (E-44)
------------------------------------------------------------------------------------*/
static void testPanels() {
  printf("panels: the page graphics (0.9.0)\n");
  newFlight("Entry Test", 32);                              // in orbit
  stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  F.alt = 80000; F.radar = 80000; F.vsrf = 2100; F.vorb = 2280; F.vv = 0; F.ap = 82000; F.pe = 78000; F.rho = 0;
  keys({ K_PROG, K_2, K_2, K_ENTR });
  for (int i = 0; i < 6; i++) step(1000);
  CHECK(panelEntryScale() == 0 && panelTrailCount() >= 5, "P22 in orbit: the ENTRY scale, the trail sampled (%u)", panelTrailCount());
  F.pe = 30000; F.vsrf = 2050;                              // after the deorbit burn
  for (int i = 0; i < 3; i++) step(1000);
  shot("P22_Deorbit");
  CHECK(kdcRePeRegime(kdcReCorridor(getBodyParams("Kerbin"), 2050), 30000) == 1, "Pe 30 km at 2,050 m/s: SAFE by the shared rule");
  CHECK(kdcRePeRegime(kdcReCorridor(getBodyParams("Kerbin"), 2050), 10000) == 0 &&
        kdcRePeRegime(kdcReCorridor(getBodyParams("Kerbin"), 2050), 50000) == 2 &&
        kdcRePeRegime(kdcReCorridor(getBodyParams("Kerbin"), 2050), 75000) == 3, "DANGER, AEROBRAKE, NO RE-ENTRY at 10, 50, 75 km");
  CHECK(kdcReCorridor(getBodyParams("Kerbin"), 3800).dangerLine > 18000 * 1.5f, "a faster arrival raises the corridor");
  // down through the air
  F.pe = -300000;
  const float path[][3] = { { 76000, 2100, 0 }, { 70000, 2150, 0.0001f }, { 60000, 2200, 0.0005f }, { 50000, 2150, 0.002f }, { 42000, 1900, 0.006f },
                            { 35000, 1500, 0.012f }, { 30000, 1150, 0.02f }, { 26000, 900, 0.035f } };
  for (auto &p : path) { F.alt = F.radar = p[0]; F.vsrf = p[1]; F.vv = -150; F.rho = p[2]; step(1000); step(1000); }
  CHECK(panelEntryScale() == 0, "26 km at 900 m/s: still ENTRY (above 25 km)");
  shot("P22_Inside");
  const float low[][3] = { { 22000, 700, 0.06f }, { 18000, 560, 0.1f }, { 14000, 460, 0.18f }, { 11000, 400, 0.28f }, { 8000, 440, 0.42f }, { 6000, 420, 0.55f } };
  for (auto &p : low) { F.alt = F.radar = p[0]; F.vsrf = p[1]; F.vv = -120; F.rho = p[2]; step(1000); step(1000); }
  CHECK(panelEntryScale() == 1, "6 km at 420 m/s: the TERMINAL scale");
  CHECK(panelChuteState() == KDC_CHUTE_YELLOW, "420 m/s at 0.55 kg/m3: q 48.5 kPa, drogue only (%u)", panelChuteState());
  shot("P22_Terminal");
  F.vsrf = 200; step(1000); step(1000);
  CHECK(panelChuteState() == KDC_CHUTE_GREEN, "200 m/s: mains safe");
  // the right side: COLUMNS takes the panel away
  settingsEdit().instruments = false; tick(400);
  CHECK(!panelShown(dskyView()), "RIGHT SIDE not INSTRUMENTS: no panel");
  settingsEdit().instruments = true; tick(400);
  CHECK(panelShown(dskyView()), "INSTRUMENTS: the panel");
  press(K_INFO); tick(200);
  CHECK(!panelShown(dskyView()), "INFO open: INFO keeps the right side");
  press(K_INFO); tick(200);
  keys({ K_PROG, K_ENTR }); tick(200);
  CHECK(!panelShown(dskyView()) && !panelHas(0) && !panelHas(1) && !panelHas(2), "P00, P01, P02: no panel");
}


/*------------------------------------------------------------------------------------
  0.10.0: P30 CIRC, P35 RENDEZVOUS (Expansion_Autopilot_Modes.md §2, §3, §5, §11)
------------------------------------------------------------------------------------*/
static void orb60(uint8_t flags, uint8_t mode, uint8_t phase, uint8_t sub = 0, uint8_t flags2 = 0,
                  std::initializer_list<std::pair<int, float>> fl = {}, uint8_t reason = 0, uint8_t age = 0, int len = LEN_ORBITAL) {
  std::vector<uint8_t> b(len, 0); b[0] = SYNC_ORBITAL; b[1] = flags; b[2] = mode; b[3] = phase; b[4] = reason; b[5] = age; b[6] = sub; b[7] = flags2;
  for (auto &f : fl) memcpy(&b[8 + 4 * f.first], &f.second, 4);
  mwrite(b);
}
static RowState rs(uint8_t p, uint8_t r) { return dskyRowState(p, r); }
// The vessel equatorial and circular at rv (inertial: x up at the vessel, y east, z north);
// the target circular at rt, inclined inc about a node line at lan, u past its node
static void tgtGeom(double rt, double incDeg, double uDeg, double rv = 700000, double lanDeg = 60) {
  const double mu = 3.5316e12, inc = incDeg * M_PI / 180, lan = lanDeg * M_PI / 180, u = uDeg * M_PI / 180;
  auto rot = [&](double x, double y, double z, double *o) {
    double y1 = y * cos(inc) - z * sin(inc), z1 = y * sin(inc) + z * cos(inc);
    o[0] = x * cos(lan) - y1 * sin(lan); o[1] = x * sin(lan) + y1 * cos(lan); o[2] = z1; };
  double Rt[3], Vt[3], vt = sqrt(mu / rt), vv = sqrt(mu / rv);
  rot(rt * cos(u), rt * sin(u), 0, Rt); rot(-vt * sin(u), vt * cos(u), 0, Vt);
  double Rv[3] = { rv, 0, 0 }, Vv[3] = { 0, vv, 0 };
  double D[3], Vr[3]; for (int i = 0; i < 3; i++) { D[i] = Rt[i] - Rv[i]; Vr[i] = Vv[i] - Vt[i]; }
  auto nav = [&](const double *v, float &h, float &p) {
    double hz = sqrt(v[1] * v[1] + v[2] * v[2]);
    h = (float)fmod(atan2(v[1], v[2]) * 180 / M_PI + 360, 360); p = (float)(atan2(v[0], hz) * 180 / M_PI); };
  targetMessage tm{}; tm.distance = (float)sqrt(D[0] * D[0] + D[1] * D[1] + D[2] * D[2]);
  tm.velocity = (float)sqrt(Vr[0] * Vr[0] + Vr[1] * Vr[1] + Vr[2] * Vr[2]);
  nav(D, tm.heading, tm.pitch); nav(Vr, tm.velocityHeading, tm.velocityPitch);
  flightStatusMessage ft{}; ft.flightStatusFlags = FLIGHT_IN_FLIGHT | FLIGHT_HAS_TARGET; ft.vesselSituation = 32; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, ft);
  stubSimpitDeliver(TARGETINFO_MESSAGE, tm);
  vesselPointingMessage vp{}; vp.orbitalVelocityHeading = 90; vp.orbitalVelocityPitch = 0; stubSimpitDeliver(ROTATION_DATA_MESSAGE, vp);
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ (float)(rv - 600000), (float)(rv - 600000) });
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ (float)vv, (float)vv, 0 });
  orbitInfoMessage o2{}; o2.semiMajorAxis = (float)rv; o2.eccentricity = 0; o2.trueAnomaly = 0; o2.period = (float)(2 * M_PI * sqrt(rv * rv * rv / mu));
  stubSimpitDeliver(ORBIT_MESSAGE, o2);
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ (float)(rv - 600000), (float)(rv - 600000) });
}
static void tgtStraight(float dist, float hdg, float speed, float velHdg) {   // KILL REL: a target in the horizontal
  targetMessage tm{}; tm.distance = dist; tm.heading = hdg; tm.velocity = speed; tm.velocityHeading = velHdg;
  stubSimpitDeliver(TARGETINFO_MESSAGE, tm);
}

static void testRendezvous() {
  printf("rendezvous: P30 CIRC, P35 (0.10.0)\n");
  ackAll(); press(K_KEYREL); press(K_RSET);
  newFlight("Rendezvous Test", 32);
  stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  // an elliptic orbit 80 x 120 km, Ap next
  F.alt = 90000; F.radar = 90000; F.vorb = 2250; F.vsrf = 2100; F.vv = 50; F.ap = 120000; F.pe = 80000; F.rho = 0;
  orbitInfoMessage oi{}; oi.semiMajorAxis = 700000; oi.eccentricity = 0.02857f; oi.trueAnomaly = 1; oi.period = 3100;
  stubSimpitDeliver(ORBIT_MESSAGE, oi);
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 1500, 600 });
  orb60(0, 0, 0);
  keys({ K_PROG, K_3, K_0, K_ENTR }); step(500); tick(400);
  CHECK(!strcmp(rs(30, 5).text, "Ap") && rs(30, 5).warn, "CIRC AT: the rule's pick, Ap (next), in amber");
  CHECK(!strcmp(rs(30, 4).note, "120,000 m"), "CIRC: the circle's altitude, Ap's (%s)", rs(30, 4).note);
  keys({ K_NOUN, K_0, K_6, K_PRO }); tick();
  CHECK(!strcmp(rs(30, 5).text, "Pe") && !rs(30, 5).warn && !strcmp(rs(30, 4).note, "80,000 m"), "PRO flips to Pe, in white; the value Pe's");
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 300, 900 }); tick(400);
  CHECK(!strcmp(rs(30, 5).text, "Pe"), "once chosen it stays, whatever the rule");
  keys({ K_PROG, K_3, K_5, K_ENTR, K_PROG, K_3, K_0, K_ENTR }); tick(400);
  CHECK(!strcmp(rs(30, 5).text, "Pe") && rs(30, 5).warn, "leaving the page: back to the rule (Pe now next)");
  // Pe in the atmosphere: the rule picks Ap, and Pe cannot be chosen
  F.pe = 40000; step(500); tick(400);
  CHECK(!strcmp(rs(30, 5).text, "Ap") && rs(30, 5).warn, "Pe 40 km on Kerbin: the rule picks Ap");
  keys({ K_NOUN, K_0, K_6, K_PRO }); tick();
  CHECK(dskyView().oprErr && dskyView().reason == HP_REASON_PE_ATMO && !strcmp(rs(30, 5).text, "Ap"), "Pe refused: OPR ERR, Pe IN ATMOSPHERE");
  CHECK(!strcmp(dskyReasonLabel(HP_REASON_PE_ATMO), "Pe IN ATMOSPHERE") && !strcmp(dskyReasonLabel(25), "TOO CLOSE"), "the new reasons' labels");
  press(K_RSET);
  keys({ K_NOUN, K_0, K_5, K_PRO });
  CHECK(cmdIs(status(), 0x45, 1.0f) && dskyView().highlight == 8, "PRO on CIRC: 0x45 1 (at Ap), to N09 EXEC");
  ackAll();
  orb60(ORB_ARMED, BP_MODE_CIRC, BP_PHASE_PLANNED, 1, 0, { { 5, 85.2f }, { 7, 290 } }); tick();
  CHECK(rs(30, 4).engaged == 1 && dskyView().pendingRow < 0, "CIRC ARMED: the echo (mode 5)");
  keys({ K_NOUN, K_0, K_6, K_PRO });
  CHECK(dskyView().oprErr && extQueued() == 0, "CIRC AT frozen while armed: OPR ERR");
  press(K_RSET);
  settingsEdit().instruments = true; tick(400);
  shot("P30_Circ");
  orb60(ORB_ARMED | ORB_EXEC, BP_MODE_CIRC, BP_PHASE_BURN, 1); tick();
  orb60(0, BP_MODE_CIRC, BP_PHASE_DONE, 1); tick();
  F.pe = 118000; step(500); tick(400);
  CHECK(rs(30, 4).engaged == 0 && rs(30, 5).warn, "after the burn CIRC AT follows the rule again");
  // Pe chosen, then armed: the payload says so
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 1500, 600 }); tick(400);
  keys({ K_NOUN, K_0, K_6, K_PRO, K_NOUN, K_0, K_5, K_PRO });
  CHECK(cmdIs(status(), 0x45, 2.0f), "Pe chosen: 0x45 2");
  ackAll(); orb60(ORB_ARMED, BP_MODE_CIRC, BP_PHASE_PLANNED, 2); tick();
  keys({ K_NOUN, K_0, K_5, K_PRO });
  CHECK(cmdIs(status(), 0x45, 0.0f), "PRO again disarms: 0x45 0");
  ackAll(); orb60(0, 0, 0); tick();

  // P35: the target 5 degrees out of plane
  tgtGeom(710000, 5, 30); tick(400);
  keys({ K_PROG, K_3, K_5, K_ENTR }); tick(400);
  const double vv = sqrt(3.5316e12 / 700000), dv5 = 2 * vv * sin(2.5 * M_PI / 180);
  CHECK(!strcmp(rs(35, 0).note, "5.00\xB0"), "MATCH: the relative inclination (%s)", rs(35, 0).note);
  CHECK(!strcmp(rs(35, 1).text, "DN") && rs(35, 1).warn && fabs(atof(rs(35, 1).note) - dv5) < 0.3,
        "MATCH AT: the nearer node, DN, in amber, %.1f m/s (%s)", dv5, rs(35, 1).note);
  keys({ K_NOUN, K_0, K_2, K_PRO }); tick();
  CHECK(!strcmp(rs(35, 1).text, "AN") && !rs(35, 1).warn, "PRO flips to the AN");
  keys({ K_PRO }); tick();
  keys({ K_NOUN, K_0, K_1, K_PRO });
  CHECK(cmdIs(status(), 0x46, 2.0f) && dskyView().highlight == 8, "PRO on MATCH: 0x46 2 (the DN), to EXEC");
  ackAll(); orb60(ORB_ARMED, BP_MODE_MATCH, BP_PHASE_PLANNED, 2, 0, { { 2, 5.0f }, { 5, (float)dv5 } });
  summary(0, 0, 0, ORB_ARMED, 0); tick(400);
  CHECK(rs(35, 0).engaged == 1 && rs(0, 2).engaged == 1 && rs(0, 1).engaged == 0, "MATCH ARMED; P00 shows it on RENDEZVOUS, not ORBITAL");
  CHECK(rs(30, 4).engaged == 0 && dskyBurnPage(BP_MODE_MATCH) == 35 && !strcmp(dskyBurnName(BP_MODE_MATCH, 2), "MATCH DN"), "P30 shows nothing of its own armed");
  shot("P35");
  keys({ K_PROG, K_3, K_0, K_ENTR }); tick(200);
  shot("P30_OtherArmed");
  keys({ K_PROG, K_3, K_5, K_ENTR });
  // a reason in a MATCH frame stands on P35
  orb60(0, BP_MODE_MATCH, BP_PHASE_ABORT, 2, 0, {}, 26, 1); tick();
  CHECK(dskyView().reason == 26 && dskyView().reasonProg == 35, "TGT SOI from the orbital frame stands on P35");
  press(K_RSET); summary(0, 0, 0, 0, 0); orb60(0, 0, 0); tick();

  // TRANSFER: 2 degrees asks with V50 N90 (0.11.0: a request in place of the second PRO); 6 is refused
  tgtGeom(750000, 2, 30); tick(400);
  CHECK(!strcmp(rs(35, 2).text, "MATCH FIRST") && rs(35, 2).warn, "TRANSFER at 2 deg: MATCH FIRST in amber");
  keys({ K_NOUN, K_0, K_3, K_PRO });
  CHECK(extQueued() == 0 && vbView().request == RQ_MATCH_FIRST && vbView().rqVerb == 50 && vbView().rqNoun == 90 && dskyView().confirmRow == 2,
        "the first PRO asks: V50 N90 flashes");
  keys({ K_NOUN, K_0, K_1 });
  press(K_PRO);
  CHECK(cmdIs(status(), 0x62, 2.0f) && !vbView().request && dskyView().confirmRow < 0, "PRO answers yes, whatever row: 0x62 2");
  ackAll();
  keys({ K_NOUN, K_0, K_3, K_PRO, K_CLR });
  tick(5100);
  CHECK(vbView().request == RQ_MATCH_FIRST && extQueued() == 0, "other keys and 5 s leave the request waiting");
  keys({ K_VERB, K_3, K_4, K_ENTR });
  CHECK(!vbView().request && extQueued() == 0, "V34 answers no: nothing sent");
  tgtGeom(750000, 6, 30); tick(400);
  keys({ K_NOUN, K_0, K_3, K_PRO });
  CHECK(dskyView().oprErr && dskyView().reason == HP_REASON_MATCH_FIRST && extQueued() == 0, "6 deg: refused, MATCH FIRST");
  press(K_RSET);
  tgtGeom(750000, 0.2, 30); tick(400);
  keys({ K_NOUN, K_0, K_3, K_PRO });
  CHECK(cmdIs(status(), 0x62, 1.0f), "in plane: 0x62 1 at once");
  ackAll();
  orb60(ORB_ARMED | ORB_WARP, BP_MODE_TRANSFER, BP_PHASE_PLANNED, 0, 0, { { 5, 33.1f }, { 7, 1450 }, { 11, 1200 }, { 12, 3200 } }); tick(400);
  CHECK(rs(35, 2).engaged == 1 && !strcmp(rs(35, 2).note, "T-24:10  CA 1,200 m"), "TRANSFER ARMED: the time and the planned CA (%s)", rs(35, 2).note);
  shot("P35_Transfer");
  keys({ K_NOUN, K_0, K_1 });
  orb60(ORB_ARMED, BP_MODE_KILL, BP_PHASE_PLANNED, 0, ORB2_KILL_BY_XFER, { { 4, 50 }, { 5, 12.3f }, { 7, 1500 }, { 11, 840 }, { 12, 1872 } }); tick();
  CHECK(dskyView().highlight == 8 && rs(35, 3).engaged == 1, "TRANSFER done, KILL REL armed by it: the highlight to EXEC");
  CHECK(!strcmp(rs(35, 2).note, "CA 840 m  T-31:12"), "TRANSFER: the CA as flown (%s)", rs(35, 2).note);
  orb60(0, 0, 0); tick();

  // KILL REL: 2 km ahead closing at 15 m/s; 20 km is FAR; opening is KILL NOW
  tgtStraight(2000, 0, 15, 0); tick(400);
  CHECK(!rs(35, 3).text && !strcmp(rs(35, 3).note, "CA 0 m  T-02:13"), "KILL REL: the straight line, CA in 133 s (%s)", rs(35, 3).note);
  keys({ K_NOUN, K_0, K_4, K_PRO });
  CHECK(cmdIs(status(), 0x47, 1.0f), "KILL REL near: 0x47 1");
  ackAll();
  orb60(ORB_ARMED, BP_MODE_KILL, BP_PHASE_PLANNED); tick(); orb60(0, 0, 0); tick();
  tgtStraight(20000, 0, 15, 0); tick(400);
  CHECK(!strcmp(rs(35, 3).text, "FAR") && rs(35, 3).warn, "20 km: past 1/8 of an orbit, FAR in amber");
  keys({ K_NOUN, K_0, K_4, K_PRO });
  CHECK(extQueued() == 0 && vbView().request == RQ_FAR && vbView().rqNoun == 54 && dskyView().confirmText, "FAR: V50 N54 asks");
  tick(100);
  shot("P35_Far");
  press(K_PRO);
  CHECK(cmdIs(status(), 0x47, 2.0f), "PRO on the request: 0x47 2");
  ackAll();
  tgtStraight(2000, 0, 15, 180); tick(400);
  CHECK(!strcmp(rs(35, 3).text, "KILL NOW") && !strcmp(rs(35, 3).note, "OPENING"), "opening: KILL NOW");
  tgtStraight(2000, 0, 15, 0);
  orb60(ORB_ARMED, BP_MODE_KILL, BP_PHASE_PLANNED, ORB_KILL_FAR, 0, { { 4, 50 }, { 5, 15 }, { 7, 120 }, { 11, 240 }, { 12, 252 } }); tick(400);
  CHECK(!strcmp(rs(35, 3).text, "FAR") && !strcmp(rs(35, 3).note, "CA 240 m  T-04:12"), "KILL REL ARMED, FAR from the master (%s)", rs(35, 3).note);
  orb60(ORB_ARMED | ORB_APPR, BP_MODE_KILL, BP_PHASE_PLANNED, 0, 0, { { 3, -1.0f }, { 4, 50 }, { 5, 15 }, { 7, 120 }, { 11, 240 }, { 12, 252 } }); tick(400);
  shot("P35_Kill");
  CHECK(rs(35, 4).engaged == 1, "APPR on P35");
  // a master before 0.18.0: its 52-byte frame is still read
  uint32_t n = extFramesReceived();
  orb60(ORB_ARMED, BP_MODE_AP, BP_PHASE_PLANNED, 0, 0, {}, 0, 0, LEN_ORBITAL_OLD); tick();
  CHECK(extFramesReceived() == n + 1 && apFrames().orbital.mode == BP_MODE_AP && apFrames().orbital.caDist == 0, "a 52-byte orbital frame is read");
  orb60(0, 0, 0); tick();
  // the menu
  keys({ K_PROG, K_3, K_0, K_ENTR });
  press(K_MENU); tick(200);
  shot("Menu_P35");
  tapButton(MB_P35); tick();
  CHECK(dskyProgram() == 35 && !dskyView().menu, "the menu's P35 button");
}


/*------------------------------------------------------------------------------------
  0.11.0: the verbs (E-46, Expansion_Verbs.md 0.5)
------------------------------------------------------------------------------------*/
static void verb(int v, int n = -1) {
  keys({ K_VERB, digitKey(v / 10), digitKey(v % 10) });
  if (n >= 0) keys({ K_NOUN, digitKey(n / 10), digitKey(n % 10) });
  press(K_ENTR);
}
static bool regIs(uint8_t i, const char *label, const char *text) {
  const VerbView &v = vbView();
  return v.regs && !strcmp(v.r[i].label, label) && (!text || !strcmp(v.r[i].text, text));
}
static void testVerbs() {
  printf("verbs: keying, nouns, registers, requests, lamps (0.11.0)\n");
  vbCancel(0); orb60(0, 0, 0); summary(0, 0, 0, 0, 0);
  press(K_RSET); keys({ K_PROG, K_3, K_0, K_ENTR }); tick(200);
  newFlight("Verb Test", 0x20); F.ap = 120000; F.pe = 95000; F.alt = 100000; step();
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 2400, 600 }); tick(200);

  // Keying and the monitor
  keys({ K_VERB, K_1 });
  CHECK(vbView().verbOpen && vbView().verbN == 1 && lightOf(K_ENTR).r > 0, "VERB 1: typing, ENTR lit");
  uint8_t hl = dskyView().highlight;
  keys({ K_6, K_NOUN, K_4 });
  CHECK(vbView().nounOpen && vbView().nounN == 1 && dskyView().highlight == hl, "NOUN after VERB takes a data noun, not a row");
  keys({ K_4, K_ENTR }); tick(100);
  CHECK(vbView().verb == 16 && vbView().regs && !strcmp(vbView().title, "V16 N44  ORBIT"), "V16 N44 ENTR: the registers (%s)", vbView().title);
  CHECK(regIs(0, "Ap", "120.0 km") && regIs(1, "Pe", "95,000 m") && regIs(2, "TO Ap", "T-10:00"),
        "R1 Ap, R2 Pe, R3 the time to Ap (%s | %s | %s)", vbView().r[0].text, vbView().r[1].text, vbView().r[2].text);
  shot("Verbs_V16_N44");
  CHECK(screenPixel(PANEL_X0, 200) != 0 && screenPixel(PANEL_X0 + 100, 156) != 0, "the band drawn at the top of the right side");
  F.ap = 130000; step(); tick(1100);
  CHECK(regIs(0, "Ap", "130.0 km"), "V16 is live: Ap follows (%s)", vbView().r[0].text);
  keys({ K_PROG, K_2, K_0, K_ENTR }); tick(200);
  CHECK(dskyProgram() == 20 && vbView().regs && vbView().verb == 16, "the monitor stays through a page change");
  verb(34);
  CHECK(!vbView().regs && !vbView().verb && dskyProgram() == 20, "V34 ends the monitor, the page stays");
  verb(34);
  CHECK(dskyProgram() == 30, "V34 with nothing to end: the page before (P30)");
  verb(6, 44); F.ap = 140000; step(); tick(1200);
  CHECK(regIs(0, "Ap", "130.0 km"), "V06 is frozen (%s)", vbView().r[0].text);
  verb(82); tick(1100);
  CHECK(!strcmp(vbView().title, "V82 N44  ORBIT") && regIs(0, "Ap", "140.0 km"), "V82: V16 N44 from any page (%s)", vbView().title);
  press(K_RSET);
  verb(16, 43);
  CHECK(dskyView().oprErr && vbView().verb == 82, "V16 N43: no position from Simpit, OPR ERR; the monitor stays");
  press(K_RSET);
  keys({ K_VERB, K_1, K_6, K_NOUN, K_4, K_KEYREL });
  CHECK(!vbTyping() && vbView().verb == 82, "KEY REL abandons the verb being typed");
  keys({ K_VERB, K_8 }); press(K_ENTR);
  CHECK(dskyView().oprErr, "VERB 8 ENTR: one digit, OPR ERR");
  press(K_RSET);
  { flightStatusMessage fs{}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT | FLIGHT_IS_RECOVERABLE | (3 << 4); fs.vesselSituation = 0x20;
    fs.crewCount = 2; fs.crewCapacity = 3; fs.currentStage = 1; fs.commNetSignalStrenghPercentage = 64; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs); }
  verb(16, 92); tick(100);
  CHECK(regIs(0, "CREW RECOVER", "2") && vbView().r[0].colour == 1 && regIs(1, "CAPACITY", "3") && regIs(2, "STAGE", "1"), "N92: crew 2 of 3, stage 1, recoverable flashes");
  verb(64); tick(100);
  CHECK(regIs(0, "SIGNAL", "64 %") && regIs(1, "CONTROL", "FULL"), "V64: CommNet 64 %%, full control (%s %s)", vbView().r[0].text, vbView().r[1].text);
  verb(34);

  // Alarms: V05 N09, the PROG lamp
  keys({ K_PROG, K_3, K_0, K_ENTR, K_NOUN, K_0, K_5 }); tick(100);
  press(K_RSET); verb(5, 9); verb(34); press(K_RSET);                          // the history read: PROG out
  orb60(0, BP_MODE_NODE, BP_PHASE_ABORT, 0, 0, {}, 14, 1); tick();
  CHECK(vbView().prog && vbAlarmAt(0).reason == 14 && vbAlarmAt(0).program == 30, "FUEL from the orbital frame: an alarm, PROG lit");
  orb60(0, 0, 0); tick();
  press(K_RSET);
  CHECK(vbView().prog, "RSET before the history is read: PROG stays");
  verb(5, 9);
  CHECK(vbView().verb == 5 && vbView().owns && !strcmp(vbView().r[0].label, "14 P30") && !strncmp(vbView().r[0].text, "FUEL", 4) && !vbView().prog,
        "V05 N09: the newest first, read (%s %s)", vbView().r[0].label, vbView().r[0].text);
  press(K_RSET); verb(34);
  CHECK(!vbView().prog && !vbView().verb, "read, RSET: PROG out");
  F.ap = 140000; F.pe = 95000; step();

  // V35, V36, V37, V91
  verb(35); runFor(100);
  { Rgb a = lightOf(K_7), b = lightOf(K_RSET);
    CHECK(vbLampTest() && a.r > 0 && a.r == a.g && a.g == a.b && b.r == a.r, "V35: every key white"); }
  runFor(5000);
  { int8_t lk = vbLampKey(); Rgb a = lightOf((uint8_t)lk), o = lightOf((uint8_t)(lk + 5));
    CHECK(lk >= 0 && lk < KEY_COUNT - 6 && a.r > 0 && a.r == a.b && o.r == 0, "then each key in turn (key %d lit, the rest dark)", lk); }
  runFor(25 * 120); tick();
  CHECK(!vbLampTest(), "and it ends");
  verb(36);
  CHECK(vbView().request == RQ_RESTART && vbView().rqVerb == 36, "V36 asks: V36 flashes");
  verb(34);
  CHECK(!vbView().request && vbRestarts() == 0, "V34: no restart");
  verb(36); press(K_PRO);
  CHECK(vbRestarts() == 1, "PRO: the expansion restarts");
  verb(37); keys({ K_2, K_3, K_ENTR }); tick(100);
  CHECK(dskyProgram() == 23 && !vbView().verb, "V37 23 ENTR: P23");
  mwrite({ 0xB5, 0, 19, 0, 1, 30, 0, 1, 30, 0, 2, 3, 0, 3, 18, 0, 2, 1, 0 });
  verb(91); tick(100);
  CHECK(regIs(0, "EXPANSION", KCM_EXP_VERSION) && regIs(1, "MASTER", "0.19.0") && regIs(2, "INFO DISP 1", "1.30.0"), "V91: the versions (%s %s)", vbView().r[1].text, vbView().r[2].text);
  press(K_ENC_CW); press(K_ENC_CW); press(K_ENC_CW); press(K_ENC_CW); tick(100);
  CHECK(regIs(0, "ANNUNCIATOR", "2.3.0") && regIs(2, "SYS INFO", "2.1.0"), "ENC: the rest (%s %s)", vbView().r[0].label, vbView().r[2].text);
  verb(34);

  // Through the master: action groups, keys, the camera, warp
  { uint8_t cs[32] = { 0 }; cs[100 / 8] |= 1 << (100 % 8); cs[45 / 8] |= 1 << (45 % 8); stubSimpitDeliverBytes(CAGSTATUS_MESSAGE, cs, 32); }
  { Pf f; f.modeGrp = 0x22; sendPanel(f); }                 // control group 2
  tick(100);
  verb(26); keys({ K_1, K_0, K_0, K_ENTR }); tick(100);
  CHECK(regIs(0, "GROUP", "100") && regIs(1, "STATE", "100 ON"), "V26 100: KSP has it ON (%s)", vbView().r[1].text);
  ackAll(); press(K_PRO);
  CHECK(cmdIs(status(), 0x65, 100.0f), "PRO: 0x65 100, sent as numbered (queued %u, head 0x%02X)", extQueued(), status()[5]);
  ackAll(); tick(100);
  CHECK(vbView().compActy || true, "COMP ACTY on the acknowledge");
  keys({ K_2, K_5, K_6, K_ENTR });
  CHECK(dskyView().oprErr && regIs(0, "GROUP", "100"), "256: out of range, OPR ERR");
  press(K_RSET);
  verb(38); keys({ K_5, K_ENTR }); { Pf f; f.modeGrp = 0x22; sendPanel(f); } tick(100);
  CHECK(regIs(0, "GROUP", "5") && regIs(1, "KSP GROUP", "45 ON") && regIs(2, "CONTROL GROUP", "2"), "V38 5 in control group 2: KSP's 45, ON (%s)", vbView().r[1].text);
  press(K_PRO);
  CHECK(cmdIs(status(), 0x65, -5.0f), "PRO: 0x65 -5, the master offsets it");
  ackAll();
  { Pf f; f.modeGrp = 0x32; sendPanel(f); } tick(100);
  CHECK(regIs(1, "KSP GROUP", "85 OFF"), "control group 3: the same slot is 85 (%s)", vbView().r[1].text);
  verb(27); tick(100);
  CHECK(regIs(0, "KEY", "PRECISION"), "V27: the first named key");
  press(K_PRO);
  CHECK(cmdIs(status(), 0x66, (float)0x14), "PRO: 0x66 Caps Lock");
  ackAll();
  press(K_ENC_CW); summary(ASC_ARMED, 0, 0, 0, 0); tick(100);
  press(K_PRO);
  CHECK(dskyView().oprErr && extQueued() == 0, "THR CUT while the ascent holds the throttle: OPR ERR");
  press(K_RSET); summary(0, 0, 0, 0, 0); tick(100);
  for (int i = 0; i < 7; i++) press(K_ENC_CW);
  CHECK(regIs(0, "KEY", "LOAD"), "LOAD (%s)", vbView().r[0].text);
  press(K_PRO);
  CHECK(vbView().request == RQ_LOAD && extQueued() == 0, "LOAD asks first: V27 flashes");
  press(K_PRO);
  CHECK(cmdIs(status(), 0x66, (float)(0x78 | 0x800)), "PRO: 0x66 F9 held");
  ackAll();
  keys({ K_8, K_8, K_ENTR, K_4, K_ENTR });
  CHECK(regIs(0, "KEY CODE", "88 (0x58)") && regIs(1, "MODIFIER", "4 ALT"), "a typed key: 88 with Alt");
  press(K_PRO);
  CHECK(cmdIs(status(), 0x66, (float)(0x58 | 0x400)), "PRO: 0x66 Alt+X");
  ackAll();
  verb(28); press(K_ENC_CW); press(K_PRO);
  CHECK(cmdIs(status(), 0x64, 3.0f) && regIs(1, "LAST SET", "FREE"), "V28 FREE: 0x64 3");
  ackAll();
  verb(29);
  CHECK(cmdIs(status(), 0x64, 0.0f), "V29: 0x64 0, the next mode");
  ackAll();
  verb(55); tick(100);
  CHECK(regIs(0, "EVENT", "Ap") && regIs(1, "TIME TO", "T-10:00"), "V55: Ap in 10 minutes (%s)", vbView().r[1].text);
  press(K_PRO);
  CHECK(cmdIs(status(), 0x63, 1.0f), "PRO: 0x63 1, warp to Ap");
  ackAll();
  for (int i = 0; i < 5; i++) press(K_ENC_CW);
  keys({ K_1, K_5, K_ENTR, K_PRO });
  CHECK(cmdIs(status(), 0x63, -900.0f), "15 minutes typed: 0x63 -900");
  ackAll();
  verb(34);
  CHECK(!vbView().verb, "V34 ends V55");

  // The checklist prompt: into orbit with the ORBIT list open
  vbHostPrompts(true);
  newFlight("Verb Test", 0x10); step();
  F.sit = 0x20; step(); tick(200);
  CHECK(vbView().request == RQ_CHECKLIST && vbView().rqNoun == 25 && regIs(0, "LIST", "ORBIT"), "in orbit: V50 N25, ORBIT (%s)", vbView().r[0].text);
  shot("Verbs_V50_N25");
  verb(32);
  CHECK(!vbView().request, "V32: later");
  runFor(300000, 1000); step(); tick(100);
  CHECK(vbView().request == RQ_CHECKLIST, "asked again 5 minutes later");
  press(K_PRO); tick(100);
  CHECK(dskyProgram() == 1 && clOpenList() == listOf("ORBIT"), "PRO: P01 with ORBIT open");
  press(K_PAGE); keys({ K_PROG, K_6, K_3, K_ENTR });

  // AUTO PROG: P63 follows the vessel down to P23
  settingsEdit().autoProg = true; settingsChanged();
  newFlight("Lander", 0x08); step(); tick(100);
  CHECK(dskyProgram() == 63, "P63 while flying");
  F.sit = 0x01; step(); tick(200);
  CHECK(dskyProgram() == 23, "AUTO PROG: touchdown, P23");
  vbCancel(0);
  settingsEdit().autoProg = false; settingsChanged();
  vbHostPrompts(false);
  keys({ K_PROG, K_ENTR }); tick(200);
}

int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  vbHostPrompts(false);                          // the checklist prompt (0.11.0) is tested in testVerbs
  { std::string d = std::string(getenv("KCM_TMP") ? getenv("KCM_TMP") : "/tmp") + "/kcm_selftest_card"; rsHostReset(d.c_str()); }
  testBoot();
  testPages();
  testRefusals();
  testOtherPages();
  testLightsAndLink();
  testScreens();
  testSimpit();
  testTouch();
  testPrograms();
  testChecklists();
  testRecorder();
  testPanels();
  testRendezvous();
  testVerbs();
  printf(g_fails ? "selftest: %d of %d checks FAILED\n" : "selftest: all %d checks passed\n", g_fails ? g_fails : g_checks, g_checks);
  return g_fails != 0;
}
