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
#include "specs.h"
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
#include "seq_list.h"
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

// Key → matrix position (design §2.1: row × 8 + column)
static void keyRC(uint8_t k, uint8_t &r, uint8_t &c) {
  for (r = 0; r < 4; r++) for (c = 0; c < 8; c++) if (keyFromMatrix(r, c) == k) return;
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
// 0.12.0's keying (design §3), spelt as text: "OPS 30 PRO", "ITEM 4 +12300 EXEC", "SPEC 99 PRO"
static void type(const char *s) {
  static const uint8_t DK[] = { K_0, K_1, K_2, K_3, K_4, K_5, K_6, K_7, K_8, K_9 };
  char w[16];
  while (*s) {
    while (*s == ' ') s++;
    if (!*s) break;
    if (*s >= '0' && *s <= '9') { press(DK[*s - '0']); s++; continue; }
    if (*s == '+') { press(K_PLUS); s++; continue; }
    if (*s == '-') { press(K_MINUS); s++; continue; }
    if (*s == '.') { press(K_DOT); s++; continue; }
    int n = 0; while (*s && *s != ' ' && n < 15) w[n++] = *s++;
    w[n] = 0;
    uint8_t k = keyByName(w);
    if (k == K_NONE) { printf("type: unknown key %s\n", w); g_fails++; return; }
    press(k);
  }
}
static void ops(int n) { char b[16]; snprintf(b, sizeof b, "OPS %d PRO", n); type(b); }
static void spec(int n) { char b[16]; snprintf(b, sizeof b, "SPEC %d PRO", n); type(b); }
static void goRow(int r) { char b[16]; snprintf(b, sizeof b, "ITEM %d", r + 1); type(b); press(K_ENC_CW); }   // ITEM n, a turn
static void act(int n) { char b[16]; snprintf(b, sizeof b, "ITEM %d EXEC", n); type(b); }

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
  CHECK(keypadPresent() && g_tca.regs[0x1D] == 0x0F && g_tca.regs[0x1E] == 0xFF, "TCA8418: rows 0-3, columns 0-7");
  tick(200);
  auto s = status();
  CHECK(s[1] & 0x08, "released bit set");
  CHECK(s[2] == 0 && s[3] == 0 && s[4] == 0, "P00, nothing queued");
  CHECK(s[11] == KCM_EXP_VERSION_MAJOR && s[12] == KCM_EXP_VERSION_MINOR && s[13] == KCM_EXP_VERSION_PATCH, "firmware version");
  CHECK(stubPin(PIN_EXT_INT_1) == HIGH, "EXT_INT_1 high with an empty queue");
}

/*------------------------------------------------------------------------------------
  Programs, rows, EXEC and the echo (0.12.0: design §3)
------------------------------------------------------------------------------------*/
static void testPages() {
  printf("pages: OPS, ITEM, EXEC with its echo\n");
  type("OPS 81 PRO");
  tick();
  CHECK(dskyProgram() == 81 && status()[2] == 81, "OPS 81 PRO: P81, reported to the master");
  CHECK(!strcmp(dskyView().scratch, "OPS 81 PRO") && !dskyView().scratchLive, "the scratch pad keeps it, grey (%s)", dskyView().scratch);
  type("OPS 43 PRO");
  CHECK(dskyProgram() == 81 && dskyView().err && dskyView().keying == KY_OPS, "OPS 43 PRO: ERR, program unchanged, the entry stays");
  press(K_RESUME);
  CHECK(!dskyView().err && !dskyView().keying, "RESUME abandons it and clears ERR");
  type("OPS 8 PRO");
  CHECK(dskyView().err, "OPS 8: ERR");
  type("CLEAR CLEAR CLEAR");
  CHECK(!dskyView().keying && !dskyView().err && !dskyView().scratch[0], "CLEAR takes the keystrokes off, the initiator last");
  aircraft(0, 0, 0, 1500); summary(0, 0, 0, 0, 0); tick();
  goRow(3);
  CHECK(dskyView().highlight == 3 && !dskyView().keying, "ITEM 4 and a turn: ALT highlighted");
  RowState rs = dskyRowState(81, 3);
  CHECK(rs.hasValue && rs.value == 1500 && rs.engaged == 0, "ALT shows 1500 m from the frame, off");
  Rgb c = lightOf(K_EXEC);
  CHECK(c.r > 0 && c.g > 0 && c.b > 0, "EXEC white: it would act on ALT");
  CHECK(lightOf(K_PRO).r == 0 && lightOf(K_PRO).g == 0, "PRO dark: no meaning on a row");
  press(K_PRO);
  CHECK(dskyView().err && extQueued() == 0, "PRO on a row: ERR, nothing sent");
  press(K_CLEAR);
  press(K_EXEC);
  auto s = status();
  CHECK(cmdIs(s, 0x23, 1.0f) && s[3] == 1, "EXEC: ENGAGE ALT (0x23, 1) queued, checksum good");
  CHECK(stubPin(PIN_EXT_INT_1) == LOW, "EXT_INT_1 low while queued");
  runFor(20);
  CHECK(dskyView().pendingRow == 3, "pending until echoed");
  control(s[4]); runFor(10);
  CHECK(extQueued() == 0 && stubPin(PIN_EXT_INT_1) == HIGH && status()[4] == 0, "ACK pops it, EXT_INT_1 high");
  aircraft(HP_PITCH_ALT, 0, 0, 1500); tick();
  CHECK(dskyView().pendingRow == -1 && dskyRowState(81, 3).engaged == 1, "echo: ALT engaged");
  c = lightOf(K_EXEC);
  CHECK(c.g > 0 && c.r == 0 && c.b == 0, "EXEC green on an engaged mode");
  act(4);
  CHECK(cmdIs(status(), 0x23, 0.0f), "ITEM 4 EXEC: disengage (0x23, 0)");
  ackAll(); aircraft(0, 0, 0, 1500); tick();

  printf("pages: values typed as written, ranges, signs, the point\n");
  type("ITEM 4 +12300");
  CHECK(dskyView().keying == KY_ITEM && dskyView().entryRow == 3 && !strcmp(dskyView().entryText, "+12300"), "ALT entry +12300 (%s)", dskyView().entryText);
  CHECK(!strcmp(dskyView().scratch, "ITEM 4 +12300") && dskyView().scratchLive, "scratch pad: %s", dskyView().scratch);
  CHECK(lightOf(K_EXEC).r > 0 && lightOf(K_EXEC).b == 0, "EXEC amber while an ITEM entry is open");
  press(K_0);
  CHECK(dskyView().err && !strcmp(dskyView().scratch, "ITEM 4 +123000"), "a sixth digit is ERR, shown (70 000 max)");
  press(K_1);
  CHECK(!strcmp(dskyView().scratch, "ITEM 4 +123000"), "nothing more until CLEAR");
  press(K_CLEAR);
  CHECK(!dskyView().err && !strcmp(dskyView().scratch, "ITEM 4 +12300"), "CLEAR takes the bad keystroke off");
  press(K_DOT);
  CHECK(dskyView().err, "a point on a whole-number row is ERR");
  press(K_CLEAR);
  press(K_EXEC);
  float sv;
  CHECK(cmdIs(status(), 0x2B, 12300) && !dskyView().keying && dskySentValue(81, 3, sv) && sv == 12300, "EXEC: SET ALT 12300 sent, shown as sent");
  CHECK(!strcmp(dskyView().scratch, "ITEM 4 +12300 EXEC") && !dskyView().scratchLive, "the pad keeps it, grey");
  ackAll(); aircraft(0, 0, 0, 12300); tick();
  CHECK(!dskySentValue(81, 3, sv), "echoed: the sent mark clears");
  type("ITEM 4 -5");
  CHECK(dskyView().err, "- on an unsigned row is ERR");
  press(K_RESUME);
  type("ITEM 10 +1.25 EXEC");
  CHECK(cmdIs(status(), 0x2F, 1.25f), "ITEM 10 +1.25 EXEC: SET MACH 1.25");
  ackAll(); aircraft(0, 0, 0, 12300, 90, 1.25f); tick();
  type("ITEM 10 +1.255");
  CHECK(dskyView().err, "a third decimal on MACH is ERR");
  press(K_RESUME);
  type("ITEM 10 +9.9 EXEC");
  CHECK(dskyView().err && dskyView().keying == KY_ITEM && extQueued() == 0, "9.9 is out of range: refused, not sent, the entry stays");
  type("CLEAR CLEAR CLEAR 2 EXEC");
  CHECK(cmdIs(status(), 0x2F, 2.0f) && !dskyView().err, "CLEAR back to the sign, 2 EXEC sends 2");
  ackAll(); tick();
  type("ITEM 3 -5 EXEC");
  CHECK(cmdIs(status(), 0x2A, -5.0f), "V/S: ITEM 3 -5 EXEC sends -5");
  ackAll(); tick();
  type("5");
  CHECK(dskyView().err && !dskyView().keying, "a digit with no initiator: ERR");
  press(K_CLEAR);
  CHECK(!dskyView().err, "CLEAR on an empty pad clears ERR");

  printf("pages: item chaining\n");
  type("ITEM 3 +10 +2000 EXEC");
  s = status();
  CHECK(cmdIs(s, 0x2A, 10.0f), "ITEM 3 +10 +2000: V/S 10 first");
  ackHead();
  CHECK(cmdIs(status(), 0x2B, 2000.0f), "then ALT 2000");
  ackAll(); tick();
  type("ITEM 3 ++3000 EXEC");
  CHECK(cmdIs(status(), 0x2B, 3000.0f) && extQueued() == 1, "++ skips V/S: only ALT 3000");
  ackAll(); tick();
  type("ITEM 11 +1");
  CHECK(dskyView().err, "a value for a row that takes none (LVL): ERR");
  press(K_RESUME);
  type("ITEM 10 +1 +2");
  CHECK(dskyView().err, "a chain past the page's end: ERR");
  press(K_RESUME);
  type("ITEM 9 +100 +9 EXEC");
  CHECK(dskyView().err && extQueued() == 0, "one value out of range: none sent");
  press(K_RESUME);

  printf("pages: the encoder\n");
  goRow(6);
  press(K_ENC_CW);    // injected events as the decoder makes them
  CHECK(dskyView().highlight == 7, "ENC turn moves the highlight");
  keypadInject(K_ENC_CCW); runFor(10);
  press(K_ENC_PUSH);   // HDG, no entry: opens one holding the current value
  CHECK(dskyView().keying == KY_ITEM && !strcmp(dskyView().scratch, "ITEM 7 +90"), "ENC push opens ITEM 7 +90 (%s)", dskyView().scratch);
  for (int i = 0; i < 270; i++) { keypadInject(K_ENC_CW); if (i % 20 == 19) runFor(5); }
  runFor(10);
  CHECK(!strcmp(dskyView().entryText, "+0"), "HDG wraps 359 -> 0 (%s)", dskyView().entryText);
  keypadInject(K_ENC_CCW); runFor(10);
  CHECK(!strcmp(dskyView().entryText, "+359"), "and back to 359");
  keypadInject(K_ENC_PUSH); runFor(10);
  CHECK(cmdIs(status(), 0x2D, 359), "ENC push sends SET HDG 359");
  ackAll(); tick();
  goRow(9);
  press(K_ENC_PUSH);
  CHECK(!strcmp(dskyView().entryText, "+1.25"), "MACH opens with its two decimals (%s)", dskyView().entryText);
  press(K_RESUME);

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
  CHECK(!dskyView().keying, "a 5 ms blip on the push is not a press");
  stubPin(PIN_ENC_PUSH) = HIGH; runFor(30); stubPin(PIN_ENC_PUSH) = LOW; runFor(30);
  CHECK(dskyView().keying == KY_ITEM, "a held push opens an entry");
  press(K_RESUME);
}

static void testRefusals() {
  printf("pages: REFUSED, MASTER SILENT, a full queue\n");
  for (int i = 0; i < 35; i++) { aircraft(0, 0, 0, 12300); tick(); }   // the values above the simulated master never took: REFUSED
  CHECK(dskyView().refused && spFaultCount() >= 1 && !strcmp(spFaultAt(0).text, "REFUSED"), "a sent value never echoed: REFUSED");
  while (spFaultNew()) press(K_ACK);
  press(K_MSGRST);
  CHECK(!dskyView().refused, "MSG RESET clears REFUSED");
  uint8_t nf = spFaultCount();
  act(1);
  ackAll();
  for (int i = 0; i < 35; i++) { aircraft(0, 0, 0, 12300); tick(); }
  CHECK(dskyView().refused && dskyView().pendingRow == -1, "no echo in 3 s: REFUSED");
  CHECK(spFaultCount() == nf + 1 && !strcmp(spFaultAt(0).text, "REFUSED") && spView().line == 0, "REFUSED is a fault message, on the line (%u of %u, %s, line %d)",
        spFaultCount(), nf + 1, spFaultAt(0).text, spView().line);
  Rgb r = lightOf(K_FSUMM);
  runFor(FLASH_HALF_MS); Rgb r2 = lightOf(K_FSUMM);
  CHECK((r.r > 0) != (r2.r > 0), "FAULT SUMM flashes amber on a NEW message");
  CHECK(lightOf(K_ACK).r > 0 && lightOf(K_MSGRST).r > 0, "ACK and MSG RESET amber");
  press(K_ACK);
  CHECK(spFaultAt(0).ack && lightOf(K_FSUMM).r > 0, "ACK: acknowledged, FAULT SUMM steady");
  press(K_MSGRST);
  CHECK(!dskyView().refused && spView().line < 0, "MSG RESET clears REFUSED and the line");
  runFor(1600);                                          // no CONTROL
  CHECK(dskyView().masterSilent, "MASTER SILENT after 1.5 s without CONTROL");
  CHECK(!strcmp(spFaultAt(0).text, "SILENT") && spFaultAt(0).src == FS_LINK, "and a message: MASTER SILENT");
  press(K_EXEC);
  CHECK(dskyView().err && extQueued() == 0, "EXEC refused while the master is silent");
  press(K_CLEAR); tick();
  CHECK(!strcmp(spFaultAt(0).text, "LINK BACK"), "the master back: a message");
  press(K_MSGRST);
  for (int i = 0; i < 15; i++) extQueueCommand(0x13, 1.0f);
  press(K_EXEC);
  CHECK(dskyView().err && extQueued() == 15, "16th command: ERR (15 usable slots)");
  ackAll(); press(K_CLEAR);
  CHECK(extQueued() == 0, "all ACKed in order");
}

static void testOtherPages() {
  printf("pages: P30, P91, the index\n");
  ops(30);
  orbital(0, 0, 0); tick();
  act(2);
  CHECK(cmdIs(status(), 0x41, 1.0f) && dskyView().highlight == 8, "ITEM 2 EXEC arms Ap (0x41) and moves to row 9 EXEC");
  ackAll(); orbital(ORB_ARMED, BP_MODE_AP, BP_PHASE_PLANNED); tick();
  Rgb e1 = lightOf(K_EXEC); runFor(FLASH_HALF_MS); Rgb e2 = lightOf(K_EXEC);
  CHECK(dskyView().burnWaits && (e1.r > 0) != (e2.r > 0), "EXEC flashes while the burn waits for its commit");
  press(K_EXEC);
  CHECK(cmdIs(status(), 0x4F, 1.0f), "EXEC on row 9 sends 0x4F");
  ackAll(); orbital(ORB_ARMED | ORB_EXEC, BP_MODE_AP, BP_PHASE_BURN); tick();
  CHECK(!dskyView().burnWaits, "committed: EXEC stops flashing");
  type("ITEM 2 +1 EXEC");
  CHECK(dskyView().err && extQueued() == 0, "no value changes while BURNING");
  press(K_RESUME);
  ops(35); act(6);
  CHECK(dskyView().err, "EXEC on a setting (P35 HOLD AT): ERR");
  press(K_CLEAR);
  ops(30);
  act(7);
  CHECK(cmdIs(status(), 0x4D, 1.0f), "WARP toggle: 0x4D 1");
  ackAll(); orbital(0, 0, 0); tick();
  ops(91); press(K_MARK);
  CHECK(cmdIs(status(), 0x60, 0.0f), "P91 MARK: 0x60");
  ackAll();
  CHECK(lightOf(K_MARK).r > 0, "MARK lit on P91");
  ops(81); press(K_MARK);
  CHECK(extQueued() == 0 && lightOf(K_MARK).r == 0, "MARK does nothing and is dark on P81");
  type("SPEC 77 PRO");
  CHECK(dskyView().err && !dskyView().spec, "SPEC 77: no such page, ERR");
  press(K_RESUME);
  type("OPS PRO");
  CHECK(dskyProgram() == 0, "OPS PRO: the index");
  summary(0, ACF_ANY, 0, 0, 0); tick();
  CHECK(dskyRowState(0, 5).engaged == 1, "the index shows the aircraft autopilot engaged (summary)");
  act(8);
  CHECK(dskyProgram() == 91 && dskyView().ops == 91, "the index: ITEM 8 EXEC opens OPS 91");
  ops(0);
  CHECK(dskyView().highlight == 7, "the index keeps its highlight (ROVER)");
  keys({ K_ENC_CCW, K_ENC_CCW, K_ENC_CCW, K_ENC_CCW, K_ENC_CCW, K_EXEC });
  CHECK(dskyProgram() == 30, "the index: encoder and EXEC open OPS 30");
  ops(0); act(13);
  CHECK(dskyProgram() == 20 && dskyView().spec == 20 && dskyView().ops == 0, "the index: ITEM 13 EXEC opens SPEC 20 over OPS 0");
  ops(81);
  CHECK(dskyView().highlight == 9 || dskyView().highlight < 11, "P81 keeps its highlight");

  printf("pages: SPEC over OPS, RESUME back\n");
  goRow(2);
  spec(20);
  CHECK(dskyProgram() == 20 && dskyView().ops == 81 && dskyView().spec == 20, "SPEC 20 PRO over OPS 81");
  CHECK(lightOf(K_RESUME).r > 0, "RESUME lit while a SPEC is up");
  spec(41);
  CHECK(dskyProgram() == 41 && dskyView().spec == 41, "SPEC 41 replaces it");
  press(K_RESUME);
  CHECK(dskyProgram() == 81 && !dskyView().spec && dskyView().highlight == 2, "RESUME: back to OPS 81, its highlight as it was");
  press(K_SSUMM);
  CHECK(dskyView().spec == 98, "SYS SUMM opens SPEC 98");
  press(K_FSUMM);
  CHECK(dskyView().spec == 99, "FAULT SUMM opens SPEC 99");
  press(K_RESUME);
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
  press(K_RESUME); press(K_MSGRST); press(K_CLEAR);
  if (dskyView().info) press(K_INFO);
  if (dskyView().menu) press(K_MENU);
  mwrite({ SYNC_BACKLIGHT, 70, 20, 0 });
  summary(ASC_ARMED, ACF_ANY, ROV_CRUISE | ROV_RHDG, 0, 0);
  aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f);
  ops(0);
  goRow(5);
  tick(200);
  shot("P00");
  CHECK(screenPixel(20, 180 + 3 * 33 + 16) == C_WHITE, "P00: N06 boxed in white (highlighted)");

  press(K_EXEC);                                       // opens P81
  { std::vector<uint8_t> b(LEN_AIRCRAFT, 0); }
  aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f);
  tick(200);
  CHECK(dskyProgram() == 81, "EXEC on the index row 6 opens OPS 81");
  goRow(3);
  tick(100);
  shot("P81");
  uint32_t r0 = screenRedraws();
  aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f); tick(300);
  CHECK(screenRedraws() == r0, "nothing changed: nothing redrawn (%u elements)", (unsigned)(screenRedraws() - r0));
  type("ITEM 4 +12000");
  tick(100);
  shot("P81_Entry");
  CHECK(screenRedraws() > r0, "an entry redraws its row");
  bool amber = false;
  for (int x = 420; x < 680 && !amber; x++) for (int y = 180 + 3 * 33; y < 180 + 4 * 33; y++) if (near565(screenPixel(x, y), C_ORANGE)) { amber = true; break; }
  CHECK(amber, "the entry is drawn in amber in ALT's value box");
  press(K_RESUME);
  act(9);                     // IAS: disengage, no echo
  tick(100);
  shot("P81_Pending");
  for (int i = 0; i < 35; i++) { aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f); tick(); }
  CHECK(dskyView().refused, "no echo: REFUSED");
  ackAll();
  tick(100);
  shot("P81_Refused");
  press(K_MSGRST);
  press(K_INFO); tick(100);
  shot("P81_Info");
  press(K_INFO);

  ops(30);
  orbital(ORB_ARMED | ORB_WARP, BP_MODE_AP, BP_PHASE_PLANNED);
  summary(ASC_ARMED, ACF_ANY, ROV_CRUISE | ROV_RHDG, ORB_ARMED | ORB_WARP, 0);
  goRow(8);
  tick(200);
  shot("P30");
  CHECK(dskyView().highlight == 8, "P30 on N09 EXEC");

  ops(63);
  { std::vector<uint8_t> b(LEN_LANDING, 0); b[0] = SYNC_LANDING; b[1] = LND_ENGAGED; b[2] = LP_MODE_DESC; b[5] = 0xFF;
    float vals[] = { -3.5f, 50, 0, 100, 10, 0, 2500 }; for (int i = 0; i < 7; i++) put(b, 8 + 4 * i, vals[i]); mwrite(b); }
  // a disconnect reason, 1 s old
  { std::vector<uint8_t> b(LEN_ROVER, 0); b[0] = SYNC_ROVER; b[1] = ROV_CRUISE; b[2] = 3; b[3] = 1; mwrite(b); }
  tick(200);
  shot("P63_Reason");
  CHECK(spFaultAt(0).reason == 3 && spFaultAt(0).src == 91 && spView().line == 0, "a rover disconnect reason: a fault message on the line (BRAKES)");
  uint8_t nfaults = spFaultCount();
  press(K_MSGRST); tick();
  CHECK(spView().line < 0 && spFaultCount() == nfaults, "MSG RESET clears the line; FAULT SUMM keeps it");
  { std::vector<uint8_t> b(LEN_ROVER, 0); b[0] = SYNC_ROVER; b[1] = ROV_CRUISE; b[2] = 3; b[3] = 2; mwrite(b); }
  tick();
  CHECK(spFaultCount() == nfaults, "the same event repeated does not raise it again");

  ops(91);
  { std::vector<uint8_t> b(LEN_ROVER, 0); b[0] = SYNC_ROVER; b[1] = ROV_CRUISE | ROV_RHDG; b[2] = 0; b[3] = 0xFF;
    float vals[] = { 12, 45, 20, 25, 30, 50, 10 }; for (int i = 0; i < 7; i++) put(b, 4 + 4 * i, vals[i]); mwrite(b); }
  tick(200);
  shot("P91");
  ops(11);
  tick(200);
  shot("P11");
  type("OPS 6");
  tick(100);
  shot("OPS_Typing");
  press(K_RESUME);
  type("ITEM 1 +250000 +12.5");
  tick(100);
  shot("ITEM_Chaining");
  press(K_RESUME);
  spec(99); tick(200);
  shot("SPEC99_FaultSumm");
  CHECK(dskyView().rowCount == spFaultCount() && dskyRow(SPEC_BASE + 99, 0) != nullptr, "FAULT SUMM: a row per message (%u)", dskyView().rowCount);
  spec(27); tick(200);
  shot("SPEC27_Keys");
  press(K_RESUME);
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
  ops(81);
  aircraft(HP_PITCH_ALT, HP_LAT_HDG, HP_THR_IAS, 4500, 270, 0.62f);
  tick(400);
  CHECK(!strcmp(screenNowText(3), "4,380 m"), "P81 ALT: NOW 4,380 m (%s)", screenNowText(3));
  CHECK(!strcmp(screenNowText(6), "272\xB0"), "HDG: NOW 272 deg, wrapped (%s)", screenNowText(6));
  CHECK(!strcmp(screenNowText(2), "-2 m/s"), "V/S: NOW -2 m/s (%s)", screenNowText(2));
  CHECK(!strcmp(screenNowText(1), "+3.2\xB0"), "AOA: pitch less the flight path (%s)", screenNowText(1));
  CHECK(!strcmp(screenNowText(4), ""), "GS: no NOW");
  shot("P81_Live");
  while (spFaultNew()) press(K_ACK);                     // a NEW message flashes (0.12.0): acknowledged, it stands still
  press(K_MSGRST); tick(400);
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
  ops(30);
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ 82000, 101500 });
  orbitInfoMessage oi{}; oi.inclination = 0.4f; stubSimpitDeliver(ORBIT_MESSAGE, oi);
  maneuverMessage mn{}; mn.timeToNextManeuver = 754; mn.deltaVNextManeuver = 212; stubSimpitDeliver(MANEUVER_MESSAGE, mn);
  targetMessage tm{}; tm.distance = 1520; tm.velocity = 4.0f; tm.heading = 30; tm.pitch = 5; tm.velocityHeading = 30; tm.velocityPitch = 5;
  stubSimpitDeliver(TARGETINFO_MESSAGE, tm);
  tick(400);
  CHECK(!strcmp(screenNowText(0), "T-12:34"), "NODE: time to the node (%s)", screenNowText(0));
  CHECK(!strcmp(screenNowText(1), "101,500 m") && !strcmp(screenNowText(2), "82,000 m"), "Ap and Pe");
  shot("P30_Live");
  ops(35); tick(400);
  CHECK(!strcmp(screenNowText(4), "-4.0 m/s"), "P35 APPR: closing is negative (%s)", screenNowText(4));
  CHECK(!strcmp(screenNowText(5), "1,520 m"), "P35 HOLD AT: the target's distance (%s)", screenNowText(5));
  ops(30); tick(100);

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
  ackAll(); press(K_RESUME); press(K_MSGRST);
  if (dskyView().info) press(K_INFO);
  ops(81); goRow(0);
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
  type("ITEM 4 +12");
  tap(500, 180 + 7 * 33 + 16);
  CHECK(dskyView().highlight == 3 && dskyView().keying == KY_ITEM, "a tap never abandons an open entry");
  press(K_RESUME);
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
  press(K_ITEM);
  CHECK(!dskyView().menu && dskyView().keying == KY_ITEM, "any other key closes the menu and acts");
  press(K_RESUME);
  ops(81);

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
  goRow(4);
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
  goRow(0);
  tap(500, 180 + 6 * 33 + 16);
  CHECK(dskyView().highlight == 0, "TAP ROWS OFF: a tap does not move the highlight");
  press(K_MENU); tick(); tapButton(MB_TAP);

  // the lamp test
  tapButton(MB_LAMP);
  Rgb a = lightOf(K_PRO), b = lightOf(K_9);
  CHECK(menuLampTest() && a.r == a.g && a.g == a.b && a.r > 0 && b.r == a.r, "LAMP TEST: every key white");
  CHECK(ledsLastMa() <= LED_CAP_MA + 1, "under the cap (%.0f mA)", (double)ledsLastMa());
  tick(3100 + 5 * LAMP_STEP_MS);
  { int8_t lk = menuLampKey(); Rgb on = lightOf((uint8_t)lk), off = lightOf((uint8_t)(lk + 3));
    CHECK(lk >= 4 && lk < 16 && on.r > 0 && on.r == on.b && off.r == 0, "then each key in turn (key %d)", lk); }
  tick(KEY_COUNT * LAMP_STEP_MS);
  CHECK(!menuLampTest(), "the lamp test ends after the last key");

  // the softkeys (0.12.0): a tap on the banner's box, or the key under it
  ops(30); tick();
  CHECK(!strcmp(dskySoftLabel(0), "NOW") && !strcmp(dskySoftLabel(1), "PANEL") && !strcmp(dskySoftLabel(2), "ORB DATA"), "OPS 30: NOW, PANEL, ORB DATA");
  CHECK(dskyView().softView == 1, "the instruments: PANEL is the view");
  tap(SOFT_X0 + SOFT_W / 2, SOFT_Y + 20);
  CHECK(!settings().instruments && dskyView().softView == 0, "a tap on A: the NOW column");
  press(K_B);
  CHECK(settings().instruments, "B: the panel");
  press(K_C);
  CHECK(dskyView().spec == 20 && dskyView().ops == 30, "C: SPEC 20 over OPS 30");
  press(K_RESUME);
  press(K_MENU); tick();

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

  ackAll(); press(K_RESUME); press(K_MSGRST);
  if (dskyView().menu) press(K_MENU);
  if (dskyView().info) press(K_INFO);
  flightStatusMessage fs{}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs);
  stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  stubSimpitDeliver(APSIDES_MESSAGE, apsidesMessage{ 80000, 100000 });
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 1500, 754 });
  orbitInfoMessage oi{}; oi.eccentricity = 0.0145f; oi.semiMajorAxis = 690000; oi.inclination = 0.4f; oi.period = 1986;
  stubSimpitDeliver(ORBIT_MESSAGE, oi);
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 2262, 2100, 0 });
  spec(20);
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
  press(K_EXEC);
  CHECK(dskyView().err, "EXEC on a computed row: ERR");
  press(K_CLEAR);

  // P21: a node 12:34 away, 3:00 of burn, the stage short of it
  maneuverMessage mn{}; mn.timeToNextManeuver = 754; mn.deltaVNextManeuver = 850; mn.durationNextManeuver = 180; mn.headingNextManeuver = -270; mn.pitchNextManeuver = 2;
  stubSimpitDeliver(MANEUVER_MESSAGE, mn);
  stubSimpitDeliver(DELTAV_MESSAGE, deltaVMessage{ 600, 2400 });
  spec(21);
  tick(400);
  CHECK(val(21, 0) == "T-12:34" && val(21, 2) == "03:00" && val(21, 3) == "T-11:04", "node in, burn, start in (%s %s %s)", val(21, 0).c_str(), val(21, 2).c_str(), val(21, 3).c_str());
  CHECK(val(21, 6) == "STAGING" && val(21, 7) == "90.0\xB0", "enough: STAGING; heading 90 (%s, %s)", val(21, 6).c_str(), val(21, 7).c_str());
  shot("P21");

  // P40: to 250 km, then the Mun, then Duna
  spec(40);
  type("ITEM 2 +250000 EXEC");
  tick(400);
  CHECK(extQueued() == 0, "an input is kept here, nothing queued for the master");
  CHECK(near(val(40, 3), 114.6, 0.2) && near(val(40, 4), 108.8, 0.2) && val(40, 6) == "18:49", "to 250 km: +114.6, +108.8 m/s, 18:49 (%s %s %s)",
        val(40, 3).c_str(), val(40, 4).c_str(), val(40, 6).c_str());
  act(1);                    // MODE: BODY, the first destination
  tick(400);
  CHECK(!strcmp(progBodyName(), "Mun"), "BODY: the Mun first (%s)", progBodyName());
  CHECK(near(val(40, 3), 848.9, 0.5) && near(val(40, 7), 110.8, 0.1) && val(40, 6) == "1d 1:25:18", "Mun: +848.9 m/s, 110.8 deg, 1d 1:25:18 (%s %s %s)",
        val(40, 3).c_str(), val(40, 7).c_str(), val(40, 6).c_str());
  shot("P40_Mun");
  goRow(2);
  for (int i = 0; i < 8 && strcmp(progBodyName(), "Duna"); i++) { press(K_EXEC); tick(); }
  tick(400);
  CHECK(!strcmp(progBodyName(), "Duna") && near(val(40, 3), 1066.3, 0.5) && near(val(40, 7), 44.4, 0.1) && val(40, 6) == "302d 0:13:22",
        "Duna: ejection +1066.3 m/s, 44.4 deg, 302d (%s %s %s)", val(40, 3).c_str(), val(40, 7).c_str(), val(40, 6).c_str());
  bool sawSelf = false, sawMinmus = false;
  for (int i = 0; i < 12; i++) { press(K_EXEC); tick(); sawSelf |= !strcmp(progBodyName(), "Kerbin"); sawMinmus |= !strcmp(progBodyName(), "Minmus"); }
  CHECK(!sawSelf && sawMinmus, "the list: moons and planets, never Kerbin itself");
  shot("P40_Duna");

  // P41: 1.52 km, closing at 4 m/s
  flightStatusMessage ft{}; ft.flightStatusFlags = FLIGHT_IN_FLIGHT | FLIGHT_HAS_TARGET; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, ft);
  targetMessage tm{}; tm.distance = 1520; tm.velocity = 4.0f; tm.heading = 30; tm.pitch = 5; tm.velocityHeading = 30; tm.velocityPitch = 5;
  stubSimpitDeliver(TARGETINFO_MESSAGE, tm);
  spec(41);
  tick(400);
  CHECK(val(41, 0) == "1,520 m" && val(41, 1) == "-4.0 m/s" && val(41, 5) == "T-06:20" && val(41, 6) == "4.0 m/s",
        "target: 1,520 m, -4.0 m/s, T-06:20, stop 4.0 (%s %s %s %s)", val(41, 0).c_str(), val(41, 1).c_str(), val(41, 5).c_str(), val(41, 6).c_str());
  shot("P41");
  ops(0);
  tick(200);
  shot("P00_Programs");
  CHECK(dskyView().rowCount == 28, "the index lists 28 pages (9 autopilots, OPS 1, 2 and 3, the SPECs)");
  goRow(13);
  CHECK(dskyView().highlight == 13 && dskyView().top == 3, "ITEM 14: the list scrolls (top %u)", dskyView().top);
  shot("P00_Scrolled");
  goRow(0);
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
  spec(22);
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
  type("ITEM 1 +40000 EXEC");
  tick(400);
  { double rA = 700000, a0 = 665000, a1 = (700000 + 640000) / 2.0, mu = 3.5316e12;
    double dv = sqrt(mu * (2 / rA - 1 / a1)) - sqrt(mu * (2 / rA - 1 / a0));
    CHECK(near(val(22, 7), dv, 0.1) && extQueued() == 0, "TGT Pe 40 km: %+.1f m/s at Ap, nothing to the master (%s)", dv, val(22, 7).c_str()); }
  shot("P22");

  // P23: 400 m above the ground, down at 10 m/s, 30 m/s across
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 1400, 400 });
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 200, sqrtf(10 * 10 + 30 * 30), -10 });
  spec(23);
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
  spec(24);
  tick(400);
  { double mu = 3.5316e12, rA = 700000, circ = sqrt(mu / rA) - sqrt(mu * (2 / rA - 1 / 665000.0)), esc = sqrt(2 * mu / rA) - 2200;
    CHECK(val(24, 0) == "600.0 m/s" && val(24, 1) == "2,400.0 m/s" && val(24, 2) == "01:35" && val(24, 3) == "06:50",
          "stage and total dV, burn times (%s %s %s %s)", val(24, 0).c_str(), val(24, 1).c_str(), val(24, 2).c_str(), val(24, 3).c_str());
    CHECK(near(val(24, 4), circ, 0.1) && near(val(24, 5), 2400 - circ, 0.1), "circularise %.1f, %.1f left (%s, %s)", circ, 2400 - circ, val(24, 4).c_str(), val(24, 5).c_str());
    CHECK(near(val(24, 6), 850, 0.05) && near(val(24, 7), 1550, 0.05), "node 850, 1550 after (%s, %s)", val(24, 6).c_str(), val(24, 7).c_str());
    CHECK(near(val(24, 8), esc, 0.2), "to escape %.1f (%s)", esc, val(24, 8).c_str()); }
  shot("P24");

  // P42: at Ap (nu 180), omega 30: the DN (nu 150) is 30 deg back, so the AN (nu 330) is next
  spec(42);
  CHECK(val(42, 0) == "EQUATOR", "REF: the equator by default (%s)", val(42, 0).c_str());
  type("ITEM 2 +0 EXEC");                         // TGT INC 0.0
  tick(400);
  { double e = 70.0 / 1330.0, a = 665000, mu = 3.5316e12, pp = a * (1 - e * e), n = sqrt(mu / (a * a * a));
    auto M = [&](double nu) { double E = 2 * atan(sqrt((1 - e) / (1 + e)) * tan(nu / 2)); return E - e * sin(E); };
    double t = fmod(M(-30 * M_PI / 180) - M(M_PI - 1e-9) + 4 * M_PI, 2 * M_PI) / n;
    double r = pp / (1 + e * cos(-30 * M_PI / 180)), vh = sqrt(mu * pp) / r, dv = 2 * vh * sin(3 * M_PI / 180);
    char want[16]; snprintf(want, sizeof want, "T-%02d:%02d", (int)t / 60, (int)t % 60);
    CHECK(val(42, 4) == "AN" && val(42, 5) == want, "next node AN in %s (%s %s)", want, val(42, 4).c_str(), val(42, 5).c_str());
    CHECK(near(val(42, 3), -6, 0.05) && near(val(42, 7), dv, 0.2) && val(42, 8) == "ANTI-NORMAL", "-6 deg: %.1f m/s ANTI-NORMAL at the AN (%s %s %s)",
          dv, val(42, 3).c_str(), val(42, 7).c_str(), val(42, 8).c_str()); }
  type("ITEM 2 +10 EXEC");                        // TGT INC 10.0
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
    act(1);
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

static void testChecklists() {
  printf("checklists: P01, the manual's chapter 9 (0.7.0)\n");
  ackAll(); press(K_RESUME); press(K_MSGRST);
  if (dskyView().menu) press(K_MENU);
  if (dskyView().info) press(K_INFO);
  clStoreHostReset(); clInit();
  StubSimpit &k = stubSimpit(); (void)k;
  flightStatusMessage fs{}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT; fs.vesselSituation = 0x08; fs.vesselType = 7;
  stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs);
  stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)"Kerbal X", 8);
  stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  ops(1);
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
  press(K_EXEC);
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
  press(K_EXEC);
  CHECK(clItemState(0, (uint8_t)abortRow) == CS_TICKED, "PRO ticks it");
  goRow(rowOf(0, "STAGE ARMING")); press(K_EXEC);
  clCounts(0, d, c);
  CHECK(d == c, "both ticked: BASELINE done (%u of %u)", d, c);
  int sa = rowOf(0, "SOLAR ARRAY");
  setCag(f, 15, true); sendPanel(f); tick(300);
  CHECK(clItemState(0, (uint8_t)sa) == CS_OPEN, "SOLAR ARRAY ON (CAG 15) against the baseline's OFF: OPEN");
  goRow(sa); press(K_EXEC);
  CHECK(clItemState(0, (uint8_t)sa) == CS_NA && clNaDirty(), "PRO on an open item: N/A");
  tick(2200);
  CHECK(!clNaDirty() && clStoreHostFiles() == 1, "N/A written to the card 2 s later");
  int pre = dskyView().highlight; (void)pre;
  press(K_EXEC);
  CHECK(clItemState(0, (uint8_t)sa) == CS_OPEN, "PRO again clears N/A");
  press(K_EXEC); tick(2200);
  press(K_PAGE);
  CHECK(clOpenList() < 0 && dskyView().highlight == 0, "PAGE: back to the index, on BASELINE");

  printf("checklists: N/A per vessel\n");
  stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)"Kerbal Y", 8); tick(200);
  CHECK(clItemState(0, (uint8_t)sa) == CS_OPEN && clItemState(0, (uint8_t)abortRow) == CS_CHECK, "another vessel: its own N/A, ticks cleared");
  stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)"Kerbal X", 8); tick(200);
  CHECK(clItemState(0, (uint8_t)sa) == CS_NA, "back to Kerbal X: its N/A read from the card");
  press(K_EXEC);
  goRow(clList(0)->count); press(K_EXEC); tick(2200);
  CHECK(clItemState(0, (uint8_t)sa) == CS_OPEN && clStoreHostFiles() == 0, "RESET LIST: N/A cleared, the empty file deleted");
  clStoreHostCard(false); clInit(); tick(200);
  CHECK(!clCardPresent(), "no card: noted");
  goRow(0); press(K_EXEC); goRow(sa); press(K_EXEC); tick(2200);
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
  CHECK(lightOf(K_MSGRST).r == 255 && lightOf(K_MSGRST).g == 120, "MSG RESET lit amber");
  shot("P01_CheckGear");
  press(K_MSGRST);
  CHECK(clCautions() == CAU_GEAR && !clCautionLit() && !clCautionLit(), "MSG RESET puts the light out, the caution stands");
  setSw(f, 10, true); sendPanel(f); tick(300);
  CHECK(clCautions() == 0, "GEAR DOWN: cleared");
  setSw(f, 10, false); sendPanel(f); tick(300);
  CHECK(clCautionLit(), "raised again: lit again");
  f.actions = GEAR_ACTION; sendPanel(f); tick(300);
  CHECK(clCautions() == 0, "the gear down in KSP with the switch UP: satisfied (0.14.0, E-39)");
  f.actions = 0; sendPanel(f); tick(300);
  { std::vector<uint8_t> b(LEN_LANDING, 0); b[0] = SYNC_LANDING; b[7] = LO_GEAR_ARMED; b[5] = 0xFF; mwrite(b); }
  tick(300);
  CHECK(clCautions() == 0, "AUTO GEAR armed: not shown");
  { std::vector<uint8_t> b(LEN_LANDING, 0); b[0] = SYNC_LANDING; b[5] = 0xFF; mwrite(b); }
  tick(300);
  CHECK(clCautions() == CAU_GEAR, "disarmed: shown again");
  setSw(f, 10, true); sendPanel(f);
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 15000, 14000 });
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 400, 380, -60 });
  setSw(f, 9, false); sendPanel(f); tick(300);
  CHECK(clCautions() == CAU_CHUTE, "Kerbin, 15 km, descending, sub-orbital, CHUTE SAFE: CHECK CHUTE");
  fs.vesselType = 8; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs); tick(200);
  CHECK(clCautions() == 0, "not for a vessel typed Plane");
  fs.vesselType = 7; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs); tick(200);
  int re = listOf("RE-ENTRY"), ch = rowOf((uint8_t)re, "CHUTE");
  goRow(re); press(K_EXEC);
  goRow(ch); press(K_EXEC);
  CHECK(clItemState((uint8_t)re, (uint8_t)ch) == CS_NA && clCautions() == 0, "N/A on RE-ENTRY's CHUTE silences CHECK CHUTE");
  press(K_EXEC); tick(200);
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
  ops(0); tick(200);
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
  ackAll(); press(K_RESUME); press(K_MSGRST);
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
  tick(200); ops(91); press(K_MARK); ackAll(); F.sit = 1; step();
  CHECK(hasEvent("MARK 1"), "MARK on P91: an event");
  ops(2); step();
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
  goRow(0); shot("P02_Graph_Altitude");
  goRow(5); shot("P02_Graph_Pitch");
  goRow(9); shot("P02_Graph_Fuel");
  press(K_ENC_PUSH);
  CHECK(recRecent(), "ENC push: the last 10 minutes");
  goRow(1); shot("P02_Graph_Speed_Recent");
  press(K_ENC_PUSH);
  press(K_PAGE);
  CHECK(recView() == RV_PROFILES && dskyView().rowCount == RP_COUNT, "PAGE: PROFILES, five");
  goRow(0); shot("P02_Profile_Ascent");
  goRow(1); shot("P02_Profile_AltSpeed");
  goRow(2); shot("P02_Profile_Landing");
  goRow(3); shot("P02_Profile_Reentry");
  goRow(4); shot("P02_Profile_Touchdown");
  press(K_PAGE);
  CHECK(recView() == RV_SUMMARY, "PAGE: back to SUMMARY");
  press(K_EXEC);
  CHECK(extQueued() == 0, "EXEC sends nothing on OPS 2");
  if (dskyView().err) press(K_CLEAR);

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
  ops(2); step();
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
  ops(0); tick(200);
}

/*------------------------------------------------------------------------------------
  0.9.0: the page graphics (E-44)
------------------------------------------------------------------------------------*/
static void testPanels() {
  printf("panels: the page graphics (0.9.0)\n");
  newFlight("Entry Test", 32);                              // in orbit
  stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  F.alt = 80000; F.radar = 80000; F.vsrf = 2100; F.vorb = 2280; F.vv = 0; F.ap = 82000; F.pe = 78000; F.rho = 0;
  spec(22);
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
  ops(0); tick(200);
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
  ackAll(); press(K_RESUME); press(K_MSGRST);
  newFlight("Rendezvous Test", 32);
  stubSimpitDeliverBytes(SOI_MESSAGE, (const uint8_t *)"Kerbin", 6);
  // an elliptic orbit 80 x 120 km, Ap next
  F.alt = 90000; F.radar = 90000; F.vorb = 2250; F.vsrf = 2100; F.vv = 50; F.ap = 120000; F.pe = 80000; F.rho = 0;
  orbitInfoMessage oi{}; oi.semiMajorAxis = 700000; oi.eccentricity = 0.02857f; oi.trueAnomaly = 1; oi.period = 3100;
  stubSimpitDeliver(ORBIT_MESSAGE, oi);
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 1500, 600 });
  orb60(0, 0, 0);
  ops(30); step(500); tick(400);
  CHECK(!strcmp(rs(30, 5).text, "Ap") && rs(30, 5).warn, "CIRC AT: the rule's pick, Ap (next), in amber");
  CHECK(!strcmp(rs(30, 4).note, "120,000 m"), "CIRC: the circle's altitude, Ap's (%s)", rs(30, 4).note);
  act(6); tick();
  CHECK(!strcmp(rs(30, 5).text, "Pe") && !rs(30, 5).warn && !strcmp(rs(30, 4).note, "80,000 m"), "PRO flips to Pe, in white; the value Pe's");
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 300, 900 }); tick(400);
  CHECK(!strcmp(rs(30, 5).text, "Pe"), "once chosen it stays, whatever the rule");
  ops(35); ops(30); tick(400);
  CHECK(!strcmp(rs(30, 5).text, "Pe") && rs(30, 5).warn, "leaving the page: back to the rule (Pe now next)");
  // Pe in the atmosphere: the rule picks Ap, and Pe cannot be chosen
  F.pe = 40000; step(500); tick(400);
  CHECK(!strcmp(rs(30, 5).text, "Ap") && rs(30, 5).warn, "Pe 40 km on Kerbin: the rule picks Ap");
  act(6); tick();
  CHECK(dskyView().err && spFaultAt(0).reason == HP_REASON_PE_ATMO && !strcmp(rs(30, 5).text, "Ap"), "Pe refused: ERR, Pe IN ATMOSPHERE on the line");
  CHECK(!strcmp(dskyReasonLabel(HP_REASON_PE_ATMO), "Pe IN ATMOSPHERE") && !strcmp(dskyReasonLabel(25), "TOO CLOSE"), "the new reasons' labels");
  press(K_CLEAR); press(K_MSGRST);
  act(5);
  CHECK(cmdIs(status(), 0x45, 1.0f) && dskyView().highlight == 8, "EXEC on CIRC: 0x45 1 (at Ap), to N09 EXEC");
  ackAll();
  orb60(ORB_ARMED, BP_MODE_CIRC, BP_PHASE_PLANNED, 1, 0, { { 5, 85.2f }, { 7, 290 } }); tick();
  CHECK(rs(30, 4).engaged == 1 && dskyView().pendingRow < 0, "CIRC ARMED: the echo (mode 5)");
  act(6);
  CHECK(dskyView().err && extQueued() == 0, "CIRC AT frozen while armed: ERR");
  press(K_CLEAR);
  settingsEdit().instruments = true; tick(400);
  shot("P30_Circ");
  orb60(ORB_ARMED | ORB_EXEC, BP_MODE_CIRC, BP_PHASE_BURN, 1); tick();
  orb60(0, BP_MODE_CIRC, BP_PHASE_DONE, 1); tick();
  F.pe = 118000; step(500); tick(400);
  CHECK(rs(30, 4).engaged == 0 && rs(30, 5).warn, "after the burn CIRC AT follows the rule again");
  // Pe chosen, then armed: the payload says so
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 1500, 600 }); tick(400);
  act(6); act(5);
  CHECK(cmdIs(status(), 0x45, 2.0f), "Pe chosen: 0x45 2");
  ackAll(); orb60(ORB_ARMED, BP_MODE_CIRC, BP_PHASE_PLANNED, 2); tick();
  act(5);
  CHECK(cmdIs(status(), 0x45, 0.0f), "PRO again disarms: 0x45 0");
  ackAll(); orb60(0, 0, 0); tick();

  // P35: the target 5 degrees out of plane
  tgtGeom(710000, 5, 30); tick(400);
  ops(35); tick(400);
  const double vv = sqrt(3.5316e12 / 700000), dv5 = 2 * vv * sin(2.5 * M_PI / 180);
  CHECK(!strcmp(rs(35, 0).note, "5.00\xB0"), "MATCH: the relative inclination (%s)", rs(35, 0).note);
  CHECK(!strcmp(rs(35, 1).text, "DN") && rs(35, 1).warn && fabs(atof(rs(35, 1).note) - dv5) < 0.3,
        "MATCH AT: the nearer node, DN, in amber, %.1f m/s (%s)", dv5, rs(35, 1).note);
  act(2); tick();
  CHECK(!strcmp(rs(35, 1).text, "AN") && !rs(35, 1).warn, "PRO flips to the AN");
  press(K_EXEC); tick();
  act(1);
  CHECK(cmdIs(status(), 0x46, 2.0f) && dskyView().highlight == 8, "PRO on MATCH: 0x46 2 (the DN), to EXEC");
  ackAll(); orb60(ORB_ARMED, BP_MODE_MATCH, BP_PHASE_PLANNED, 2, 0, { { 2, 5.0f }, { 5, (float)dv5 } });
  summary(0, 0, 0, ORB_ARMED, 0); tick(400);
  CHECK(rs(35, 0).engaged == 1 && rs(0, 3).engaged == 1 && rs(0, 2).engaged == 0, "MATCH ARMED; P00 shows it on RENDEZVOUS, not ORBITAL");
  CHECK(rs(30, 4).engaged == 0 && dskyBurnPage(BP_MODE_MATCH) == 35 && !strcmp(dskyBurnName(BP_MODE_MATCH, 2), "MATCH DN"), "P30 shows nothing of its own armed");
  shot("P35");
  ops(30); tick(200);
  shot("P30_OtherArmed");
  ops(35);
  // a reason in a MATCH frame stands on P35
  orb60(0, BP_MODE_MATCH, BP_PHASE_ABORT, 2, 0, {}, 26, 1); tick();
  CHECK(spFaultAt(0).reason == 26 && spFaultAt(0).src == 35, "TGT SOI from the orbital frame: a P35 message");
  press(K_MSGRST); summary(0, 0, 0, 0, 0); orb60(0, 0, 0); tick();

  // TRANSFER: 2 degrees asks with V50 N90 (0.11.0: a request in place of the second PRO); 6 is refused
  tgtGeom(750000, 2, 30); tick(400);
  CHECK(!strcmp(rs(35, 2).text, "MATCH FIRST") && rs(35, 2).warn, "TRANSFER at 2 deg: MATCH FIRST in amber");
  act(3);
  CHECK(extQueued() == 0 && spView().request == RQ_MATCH_FIRST && dskyView().confirmRow == 2 && !strcmp(spView().rqText, "MATCH FIRST?  PRO arm"),
        "EXEC asks: MATCH FIRST? on the message line (%s)", spView().rqText);
  { Rgb p1 = lightOf(K_PRO); runFor(FLASH_HALF_MS); Rgb p2 = lightOf(K_PRO);
    CHECK((p1.g > 0) != (p2.g > 0) && lightOf(K_RESUME).r > 0, "PRO flashes green, RESUME lit"); }
  goRow(0);
  press(K_PRO);
  CHECK(cmdIs(status(), 0x62, 2.0f) && !spView().request && dskyView().confirmRow < 0, "PRO answers yes, whatever row: 0x62 2");
  ackAll();
  act(3);
  type("ITEM 4");
  tick(5100);
  CHECK(spView().request == RQ_MATCH_FIRST && extQueued() == 0, "keying and 5 s leave the request waiting");
  press(K_RESUME);
  CHECK(spView().request == RQ_MATCH_FIRST && !dskyView().keying, "RESUME abandons the entry first");
  press(K_RESUME);
  CHECK(!spView().request && extQueued() == 0, "then answers no: nothing sent");
  tgtGeom(750000, 6, 30); tick(400);
  act(3);
  CHECK(dskyView().err && spFaultAt(0).reason == HP_REASON_MATCH_FIRST && extQueued() == 0, "6 deg: refused, MATCH FIRST");
  press(K_CLEAR); press(K_MSGRST);
  tgtGeom(750000, 0.2, 30); tick(400);
  act(3);
  CHECK(cmdIs(status(), 0x62, 1.0f), "in plane: 0x62 1 at once");
  ackAll();
  orb60(ORB_ARMED | ORB_WARP, BP_MODE_TRANSFER, BP_PHASE_PLANNED, 0, 0, { { 5, 33.1f }, { 7, 1450 }, { 11, 1200 }, { 12, 3200 } }); tick(400);
  CHECK(rs(35, 2).engaged == 1 && !strcmp(rs(35, 2).note, "T-24:10  CA 1,200 m"), "TRANSFER ARMED: the time and the planned CA (%s)", rs(35, 2).note);
  shot("P35_Transfer");
  goRow(0);
  orb60(ORB_ARMED, BP_MODE_KILL, BP_PHASE_PLANNED, 0, ORB2_KILL_BY_XFER, { { 4, 50 }, { 5, 12.3f }, { 7, 1500 }, { 11, 840 }, { 12, 1872 } }); tick();
  CHECK(dskyView().highlight == 8 && rs(35, 3).engaged == 1, "TRANSFER done, KILL REL armed by it: the highlight to EXEC");
  CHECK(!strcmp(rs(35, 2).note, "CA 840 m  T-31:12"), "TRANSFER: the CA as flown (%s)", rs(35, 2).note);
  orb60(0, 0, 0); tick();

  // KILL REL: 2 km ahead closing at 15 m/s; 20 km is FAR; opening is KILL NOW
  tgtStraight(2000, 0, 15, 0); tick(400);
  CHECK(!rs(35, 3).text && !strcmp(rs(35, 3).note, "CA 0 m  T-02:13"), "KILL REL: the straight line, CA in 133 s (%s)", rs(35, 3).note);
  act(4);
  CHECK(cmdIs(status(), 0x47, 1.0f), "KILL REL near: 0x47 1");
  ackAll();
  orb60(ORB_ARMED, BP_MODE_KILL, BP_PHASE_PLANNED); tick(); orb60(0, 0, 0); tick();
  tgtStraight(20000, 0, 15, 0); tick(400);
  CHECK(!strcmp(rs(35, 3).text, "FAR") && rs(35, 3).warn, "20 km: past 1/8 of an orbit, FAR in amber");
  act(4);
  CHECK(extQueued() == 0 && spView().request == RQ_FAR && !strcmp(spView().rqText, "KILL REL FAR?  PRO arm"), "FAR: KILL REL FAR? asks");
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
  ops(30);
  press(K_MENU); tick(200);
  shot("Menu_P35");
  tapButton(MB_P35); tick();
  CHECK(dskyProgram() == 35 && !dskyView().menu, "the menu's P35 button");
}


/*------------------------------------------------------------------------------------
  0.12.0: the SPEC pages, requests and faults (Expansion_Interface_Design.md §4)
------------------------------------------------------------------------------------*/
static std::string sv(uint8_t id, uint8_t row) { char b[48]; spValueText(id, row, b, sizeof b); return b; }
static int specRow(uint8_t id, const char *name) {
  for (uint8_t i = 0; i < spRows(id); i++) if (!strcmp(spRow(id, i)->name, name)) return i;
  return -1;
}

static void testSpecs() {
  printf("specs: SYS SUMM, VERSIONS, RESTART\n");
  spCancel(0); orb60(0, 0, 0); summary(0, 0, 0, 0, 0);
  press(K_MSGRST); ops(30); tick(200);
  newFlight("Spec Test", 0x20); F.ap = 120000; F.pe = 95000; F.alt = 100000; step();
  stubSimpitDeliver(APSIDESTIME_MESSAGE, apsidesTimeMessage{ 2400, 600 }); tick(200);
  { flightStatusMessage fs{}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT | FLIGHT_IS_RECOVERABLE | (3 << 4); fs.vesselSituation = 0x20;
    fs.crewCount = 2; fs.crewCapacity = 3; fs.currentStage = 1; fs.commNetSignalStrenghPercentage = 64; stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs); }
  tick(200);
  press(K_SSUMM); tick(200);
  const uint8_t S98 = SPEC_BASE + 98, S91 = SPEC_BASE + 91, S99 = SPEC_BASE + 99;
  CHECK(dskyProgram() == S98 && dskyView().ops == 30, "SYS SUMM: SPEC 98 over OPS 30");
  int crew = specRow(S98, "CREW"), comm = specRow(S98, "COMM"), ctl = specRow(S98, "CONTROL");
  CHECK(crew >= 0 && sv(S98, crew) == "2 / 3" && sv(S98, comm) == "64 %" && sv(S98, ctl) == "FULL",
        "crew 2 / 3, CommNet 64 %%, FULL control (%s, %s, %s)", sv(S98, crew).c_str(), sv(S98, comm).c_str(), sv(S98, ctl).c_str());
  shot("SPEC98_SysSumm");
  press(K_EXEC);
  CHECK(dskyView().err && extQueued() == 0, "EXEC on a data row: ERR");
  press(K_CLEAR); press(K_RESUME);
  CHECK(dskyProgram() == 30, "RESUME: back to OPS 30");

  mwrite({ 0xB5, 0, 19, 0, 1, 30, 0, 1, 30, 0, 2, 3, 0, 3, 18, 0, 2, 1, 0 });
  spec(91); tick(100);
  CHECK(sv(S91, 0) == KCM_EXP_VERSION && sv(S91, 1) == "0.19.0" && sv(S91, 2) == "1.30.0" && sv(S91, 4) == "2.3.0" && sv(S91, 6) == "2.1.0",
        "SPEC 91: the versions (%s %s %s)", sv(S91, 1).c_str(), sv(S91, 2).c_str(), sv(S91, 6).c_str());
  shot("SPEC91_Versions");
  act(8);
  CHECK(spView().request == RQ_RESTART && !strcmp(spView().rqText, "RESTART?  PRO"), "ITEM 8 EXEC: RESTART? asks");
  press(K_RESUME);
  CHECK(!spView().request && spRestarts() == 0, "RESUME answers no: no restart");
  CHECK(dskyView().spec == 91, "and the SPEC stays (the answer came first)");
  act(8); press(K_PRO);
  CHECK(spRestarts() == 1, "PRO: the expansion restarts");

  printf("specs: action groups, keys, the camera, warp (through the master)\n");
  { uint8_t cs[32] = { 0 }; cs[100 / 8] |= 1 << (100 % 8); cs[45 / 8] |= 1 << (45 % 8); stubSimpitDeliverBytes(CAGSTATUS_MESSAGE, cs, 32); }
  { Pf f; f.modeGrp = 0x22; sendPanel(f); }                 // control group 2
  tick(100);
  spec(26);
  ackAll();
  type("ITEM 1 +100 EXEC");
  CHECK(extQueued() == 0 && !dskyView().err && dskyRowState(SPEC_BASE + 26, 0).value == 100, "ITEM 1 +100 EXEC: GROUP set, nothing sent yet");
  CHECK(dskyRowState(SPEC_BASE + 26, 0).text && !strcmp(dskyRowState(SPEC_BASE + 26, 0).text, "ON"), "KSP has 100 ON: the chip");
  act(1);
  CHECK(cmdIs(status(), 0x65, 100.0f), "ITEM 1 EXEC: 0x65 100 (queued %u, head 0x%02X)", extQueued(), status()[5]);
  ackAll(); tick(100);
  type("ITEM 1 +256 EXEC");
  CHECK(dskyView().err && dskyRowState(SPEC_BASE + 26, 0).value == 100, "256: out of range, ERR");
  press(K_RESUME);
  type("ITEM 2 +5 EXEC"); act(2);
  CHECK(cmdIs(status(), 0x65, -5.0f) && sv(SPEC_BASE + 26, 2) == "2", "CTRL GROUP 5 in control group 2: 0x65 -5, the master offsets it");
  ackAll();
  spec(27); act(1);
  CHECK(cmdIs(status(), 0x66, (float)0x14), "SPEC 27 ITEM 1 EXEC: 0x66 Caps Lock");
  ackAll();
  summary(ASC_ARMED, 0, 0, 0, 0); tick(100);
  act(2);
  CHECK(dskyView().err && extQueued() == 0, "THR CUT while the ascent holds the throttle: ERR");
  press(K_CLEAR); summary(0, 0, 0, 0, 0); tick(100);
  act(9);
  CHECK(spView().request == RQ_LOAD && !strcmp(spView().rqText, "LOAD?  PRO send") && extQueued() == 0, "LOAD asks first (%s)", spView().rqText);
  press(K_PRO);
  CHECK(cmdIs(status(), 0x66, (float)(0x78 | 0x800)), "PRO: 0x66 F9 held");
  ackAll();
  type("ITEM 10 +88 +4 EXEC");
  CHECK(extQueued() == 0 && dskyRowState(SPEC_BASE + 27, 9).value == 88 && dskyRowState(SPEC_BASE + 27, 10).value == 4, "ITEM 10 +88 +4: code 88 with Alt, chained");
  act(12);
  CHECK(cmdIs(status(), 0x66, (float)(0x58 | 0x400)), "SEND CODE: 0x66 Alt+X");
  ackAll();
  spec(28); act(2);
  CHECK(cmdIs(status(), 0x64, 3.0f), "SPEC 28 FREE: 0x64 3");
  ackAll();
  act(6);
  CHECK(cmdIs(status(), 0x64, 0.0f), "NEXT: 0x64 0");
  ackAll();
  spec(55); act(1);
  CHECK(cmdIs(status(), 0x63, 1.0f), "SPEC 55 TO Ap: 0x63 1");
  ackAll();
  type("ITEM 6 +15 EXEC"); act(6);
  CHECK(cmdIs(status(), 0x63, -900.0f), "FOR TIME 15 minutes: 0x63 -900");
  ackAll(); tick(100);
  shot("SPEC55_Warp");

  printf("specs: FAULT SUMM, ACK, MSG RESET\n");
  press(K_RESUME); press(K_MSGRST);
  while (spFaultNew()) { press(K_ACK); }
  uint8_t nf = spFaultCount();
  orb60(0, BP_MODE_NODE, BP_PHASE_ABORT, 0, 0, {}, 14, 1); tick();
  CHECK(spFaultCount() == (nf < SP_FAULTS ? nf + 1 : SP_FAULTS) && spFaultAt(0).reason == 14 && spFaultAt(0).src == 30 && !spFaultAt(0).ack && spView().line == 0,
        "FUEL from the orbital frame: a NEW message from P30, on the line");
  orb60(0, 0, 0); tick();
  { char src[12]; spFaultSource(spFaultAt(0), src, sizeof src); CHECK(!strcmp(src, "P30"), "named by its source (%s)", src); }
  press(K_FSUMM); tick(100);
  CHECK(dskyProgram() == S99 && dskyView().rowCount == spFaultCount() && !strncmp(sv(S99, 0).c_str(), "FUEL", 4), "SPEC 99: the newest first (%s)", sv(S99, 0).c_str());
  CHECK(dskyRowState(S99, 0).warn && !strcmp(dskyRowState(S99, 0).text, "NEW") && !dskyRowState(S99, 1).warn && !strcmp(dskyRowState(S99, 1).text, "ACK"), "NEW and ACK told apart");
  press(K_ACK);
  CHECK(!spFaultNew() && spView().line == 0, "ACK: acknowledged, the line keeps it");
  press(K_MSGRST);
  CHECK(spView().line < 0 && spFaultCount() >= 1, "MSG RESET clears the line, not the list");
  for (int i = 0; i < 20; i++) spFault(HP_REASON_REFUSED, 81, "REFUSED");
  CHECK(spFaultCount() == SP_FAULTS, "15 kept");
  press(K_RESUME);

  printf("specs: the checklist request\n");
  spHostPrompts(true);
  newFlight("Spec Test", 0x10); step();
  F.sit = 0x20; step(); tick(200);
  CHECK(spView().request == RQ_CHECKLIST && strstr(spView().rqText, "OPEN  PRO open"), "into orbit: CHECKLIST … OPEN (%s)", spView().rqText);
  shot("Request_Checklist");
  press(K_RESUME);
  CHECK(!spView().request, "RESUME: not now");
  runFor(300000, 1000); step(); tick(100);
  CHECK(!spView().request, "not asked again in this phase");
  newFlight("Spec Test 2", 0x10); step();
  F.sit = 0x20; step(); tick(200);
  CHECK(spView().request == RQ_CHECKLIST, "a new orbit asks again");
  press(K_PRO); tick(100);
  CHECK(dskyProgram() == 1 && clOpenList() == listOf("ORBIT"), "PRO: OPS 1 with ORBIT open");
  press(K_PAGE); ops(63);

  // AUTO PROG: OPS 63 follows the vessel down to SPEC 23
  settingsEdit().autoProg = true; settingsChanged();
  newFlight("Lander", 0x08); step(); tick(100);
  CHECK(dskyProgram() == 63, "OPS 63 while flying");
  F.sit = 0x01; step(); tick(200);
  CHECK(dskyProgram() == 23 && dskyView().ops == 63, "AUTO PROG: touchdown, SPEC 23 over OPS 63");
  spCancel(0);
  settingsEdit().autoProg = false; settingsChanged();
  spHostPrompts(false);
  ops(0); tick(200);
}

// The master options (0.13.0, E-48; master 0.20.0): SPEC 25 DAP, OPS 31 POINTING, ENG FAIL
static void opts(uint8_t flags, float pitch = 0, float hdg = 0, float roll = 0, float err = 0, uint8_t reason = 0, uint8_t age = 255,
                 std::initializer_list<float> a = { 100, 10, 0, 30 }, std::initializer_list<float> bset = { 40, 2, 3, 15 }) {
  std::vector<uint8_t> b(LEN_OPTIONS, 0);
  b[0] = SYNC_OPTIONS; b[1] = flags; b[2] = reason; b[3] = age;
  put(b, 4, pitch); put(b, 8, hdg); put(b, 12, roll); put(b, 16, err);
  int i = 0; for (float v : a) put(b, 20 + 4 * i++, v);
  i = 0; for (float v : bset) put(b, 36 + 4 * i++, v);
  mwrite(b);
}
static void testOptions() {
  printf("options: SPEC 25 DAP (0.13.0)\n");
  spCancel(0); orb60(0, 0, 0); summary(0, 0, 0, 0, 0); press(K_MSGRST);
  ops(0); tick(100);
  const uint8_t S25 = SPEC_BASE + 25;
  spec(25); tick(100);
  CHECK(dskyProgram() == S25 && !strcmp(dskyPageName(S25), "DAP") && dskyView().rowCount == 9, "SPEC 25 DAP: 9 rows");
  CHECK(!rs(S25, 1).hasValue, "no 0xB6 frame: no values");
  opts(OPT_ROLL_FREE); tick(100);
  CHECK(rs(S25, 0).text && !strcmp(rs(S25, 0).text, "A") && rs(S25, 1).value == 100 && rs(S25, 1).engaged == 1 &&
        rs(S25, 6).value == 2 && rs(S25, 6).engaged == -1, "the frame: A in use (its rows marked), B RATE 2");
  shot("SPEC25_DAP");
  ackAll();
  type("ITEM 6 +60 EXEC");
  CHECK(cmdIs(status(), 0x74, 60.0f), "ITEM 6 +60 EXEC: 0x74 60 (B AUTH)");
  ackAll();
  opts(OPT_ROLL_FREE, 0, 0, 0, 0, 0, 255, { 100, 10, 0, 30 }, { 60, 2, 3, 15 }); tick(100);
  CHECK(!dskyView().refused && rs(S25, 5).value == 60, "echoed: no REFUSED");
  type("ITEM 2 +5 EXEC");
  CHECK(dskyView().err && extQueued() == 0, "AUTH 5 %%: out of range, ERR");
  press(K_RESUME);
  type("ITEM 3 +2.5 +1.5 EXEC");
  bool chained = cmdIs(status(), 0x71, 2.5f); ackHead();
  CHECK(chained && cmdIs(status(), 0x72, 1.5f), "ITEM 3 +2.5 +1.5 EXEC: RATE A 2.5, MAX-G A 1.5");
  ackAll();
  opts(OPT_ROLL_FREE, 0, 0, 0, 0, 0, 255, { 100, 2.5f, 1.5f, 30 }, { 60, 2, 3, 15 }); tick(100);
  CHECK(!strcmp(dskySoftLabel(2), "A <> B"), "softkey C: A <> B");
  press(K_C);
  CHECK(cmdIs(status(), 0x68, 1.0f), "C: 0x68 1, B");
  ackAll();
  opts(OPT_ROLL_FREE | OPT_DAP_B); tick(100);
  CHECK(rs(S25, 0).text && !strcmp(rs(S25, 0).text, "B") && rs(S25, 5).engaged == 1, "B in use");
  act(1);
  CHECK(cmdIs(status(), 0x68, 0.0f), "ITEM 1 EXEC: 0x68 0, back to A");
  ackAll();

  printf("options: OPS 31 POINTING (0.13.0)\n");
  ops(31); tick(100);
  CHECK(dskyProgram() == 31 && dskyView().rowCount == 6 && !strcmp(dskyPageName(31), "POINTING"), "OPS 31 POINTING: 6 rows");
  CHECK(rs(31, 3).note[0] && !strcmp(rs(31, 3).note, "FREE") && rs(31, 5).text && !strcmp(rs(31, 5).text, "B"), "ROLL FREE; DAP B");
  type("ITEM 2 +10 +90 +0 EXEC");
  bool p1 = cmdIs(status(), 0x6B, 10.0f); ackHead();
  bool p2 = cmdIs(status(), 0x6C, 90.0f); ackHead();
  CHECK(p1 && p2 && cmdIs(status(), 0x6D, 0.0f), "ITEM 2 +10 +90 +0 EXEC: pitch, heading, roll");
  ackAll();
  type("ITEM 2 -95 EXEC");
  CHECK(dskyView().err && extQueued() == 0, "pitch -95: ERR");
  press(K_RESUME);
  act(1);
  CHECK(cmdIs(status(), 0x6A, 1.0f) && dskyView().pendingRow == 0, "ITEM 1 EXEC: 0x6A 1, pending");
  ackAll();
  opts(OPT_POINT | OPT_DAP_B, 10, 90, 0, 4.2f); summary(0, 0, 0, SUM_ORB_POINT, 0); tick(100);
  CHECK(dskyView().pendingRow < 0 && rs(31, 0).engaged == 1 && fabsf(rs(31, 0).value - 4.2f) < 1e-4f, "echoed: HOLD on, error 4.2");
  CHECK(rs(0, 8).engaged == 1 && rs(0, 7).engaged == 0, "the index shows POINTING engaged (summary bit 7)");
  shot("OPS31_Pointing");
  act(4);
  CHECK(cmdIs(status(), 0x6D, PT_ROLL_FREE), "ITEM 4 EXEC: ROLL FREE (1e9)");
  ackAll();
  opts(OPT_POINT | OPT_ROLL_FREE | OPT_DAP_B, 10, 90, 0, 1.0f); tick(100);
  CHECK(!dskyView().refused, "echoed");
  act(5);
  CHECK(cmdIs(status(), 0x6E, 1.0f), "ITEM 5 EXEC: NOW");
  ackAll();
  CHECK(!strcmp(dskySoftLabel(2), "DAP"), "softkey C: DAP");
  press(K_C);
  CHECK(dskyProgram() == S25 && dskyView().ops == 31, "C: SPEC 25 over OPS 31");
  press(K_RESUME);
  opts(OPT_ROLL_FREE | OPT_DAP_B, 10, 90, 0, 0, 22, 0); summary(0, 0, 0, 0, 0); tick(200);
  CHECK(spFaultCount() && !strcmp(spFaultAt(0).text, "A/P INHIB") && spFaultAt(0).src == 31, "dropped with A/P INHIB: a message from P31");
  press(K_MSGRST);
  opts(OPT_ROLL_FREE); tick(100);

  printf("options: ENG FAIL and FINISH (0.13.0)\n");
  ops(30); tick(100);
  orb60(0, BP_MODE_CIRC, BP_PHASE_ABORT, 1, 0, {}, 33, 0); opts(OPT_ROLL_FREE | OPT_FINISH); tick(200);
  CHECK(spFaultCount() && !strcmp(spFaultAt(0).text, "ENG"), "the burn stopped: ENG on the message line");
  CHECK(spView().request == RQ_FINISH && !strcmp(spView().rqText, "ENG FAIL  PRO stage + finish"), "the request: ENG FAIL  PRO stage + finish");
  ops(11); tick(100);
  CHECK(spView().request == RQ_FINISH, "on any page");
  ackAll();
  press(K_PRO);
  CHECK(cmdIs(status(), 0x67, 0.0f) && !spView().request, "PRO: 0x67 FINISH");
  ackAll();
  opts(OPT_ROLL_FREE | OPT_FINISH_ARMED); tick(200);
  CHECK(!spView().request && spFaultCount() && !strcmp(spFaultAt(0).text, "FINISH ARMED"), "re-planned for later: FINISH ARMED");
  opts(OPT_ROLL_FREE); tick(100);
  opts(OPT_ROLL_FREE | OPT_FINISH); tick(100);
  CHECK(spView().request == RQ_FINISH, "offered again");
  press(K_RESUME);
  tick(300);
  CHECK(!spView().request && extQueued() == 0, "RESUME declines: not asked again while the offer stands");
  opts(OPT_ROLL_FREE); tick(100); opts(OPT_ROLL_FREE | OPT_FINISH); tick(100);
  CHECK(spView().request == RQ_FINISH, "a new offer asks again");
  opts(OPT_ROLL_FREE); tick(100);
  CHECK(!spView().request, "the offer lapses: the request goes");
  press(K_MSGRST); orb60(0, 0, 0); ops(0); tick(100);
}

// AUTO CHUTE and AUTO GEAR on OPS 63 (0.14.0, E-39; master 0.21.0)
static void landing52(uint8_t flags, uint8_t opts, float mainAt, float gearAt, int len = LEN_LANDING,
                      uint8_t tgt = 0, float appr = 10, float dist = 0, float tilt = 0) {
  std::vector<uint8_t> b(len, 0); b[0] = SYNC_LANDING; b[1] = flags; b[2] = flags ? LP_MODE_DESC : 0; b[3] = tgt; b[5] = 0xFF; b[7] = (uint8_t)opts;
  float v[] = { -3.5f, 50, 0, 100, 10, 0, 0, 0, 0, mainAt, gearAt, appr, dist, tilt };
  for (int i = 0; i < (len - 8) / 4; i++) put(b, 8 + 4 * i, v[i]);
  mwrite(b);
}
static void testLandingOptions() {
  printf("landing options: OPS 63 AUTO CHUTE and AUTO GEAR (0.14.0)\n");
  spCancel(0); orb60(0, 0, 0); summary(0, 0, 0, 0, 0); press(K_MSGRST);
  ops(63); tick(100);
  CHECK(dskyView().rowCount == 11 && !strcmp(dskyRow(63, 8)->name, "AUTO CHUTE") && !strcmp(dskyRow(63, 9)->name, "AUTO GEAR"),
        "OPS 63: AUTO CHUTE and AUTO GEAR rows 9 and 10");
  landing52(0, 0, 1000, 200); tick(100);
  CHECK(rs(63, 8).text && !strcmp(rs(63, 8).text, "OFF") && rs(63, 8).value == 1000 && rs(63, 9).value == 200, "OFF, MAIN AT 1000, GEAR AT 200");
  ackAll();
  act(9);
  CHECK(cmdIs(status(), 0x54, 1.0f), "ITEM 9 EXEC: 0x54 1 (arm)");
  ackAll(); landing52(0, LO_CHUTE_ARMED | LO_CHUTE_SAFE, 1000, 200); tick(100);
  type("ITEM 9 +800 EXEC");
  CHECK(cmdIs(status(), 0x56, 800.0f), "ITEM 9 +800 EXEC: 0x56 800 (MAIN AT)");
  ackAll(); landing52(0, LO_CHUTE_ARMED | LO_CHUTE_SAFE, 800, 200); tick(100);
  type("ITEM 10 +5 EXEC");
  CHECK(dskyView().err && extQueued() == 0, "GEAR AT 5 m: out of range, ERR");
  press(K_RESUME);
  type("ITEM 10 +150 EXEC");
  CHECK(cmdIs(status(), 0x57, 150.0f), "ITEM 10 +150 EXEC: 0x57 150");
  ackAll(); landing52(0, LO_CHUTE_ARMED | LO_CHUTE_SAFE, 800, 150); tick(100);
  act(10);
  CHECK(cmdIs(status(), 0x55, 1.0f), "ITEM 10 EXEC: 0x55 1");
  ackAll();
  landing52(0, LO_CHUTE_ARMED | LO_CHUTE_SAFE | LO_GEAR_ARMED, 800, 150); tick(100);
  CHECK(rs(63, 8).engaged == 1 && !strcmp(rs(63, 8).text, "CHUTE SAFE") && rs(63, 8).warn && !strcmp(rs(63, 9).text, "ARMED"),
        "the echo: CHUTE SAFE (amber), GEAR ARMED");
  CHECK(!dskyView().refused && dskyView().pendingRow < 0, "echoed: nothing pending, no REFUSED");
  newFlight("Capsule", 0x10); F.alt = 1000; F.radar = 920; F.vv = -60; F.vsrf = 60; F.rho = 1.0f; step();
  landing52(0, LO_CHUTE_ARMED | LO_DROGUE_FIRED | LO_GEAR_ARMED, 800, 150); tick(200);
  CHECK(!strcmp(rs(63, 8).text, "DROGUE OUT"), "DROGUE OUT");
  shot("P63_AutoChute");
  act(9);
  CHECK(cmdIs(status(), 0x54, 0.0f), "ITEM 9 EXEC while armed: 0x54 0 (disarm)");
  ackAll();
  landing52(0, LO_DROGUE_FIRED | LO_MAIN_FIRED | LO_GEAR_FIRED, 800, 150); tick(200);
  CHECK(!strcmp(rs(63, 8).text, "DONE") && !strcmp(rs(63, 9).text, "DONE") && rs(63, 8).engaged == 0, "both fired: DONE");
  landing52(0, LO_CHUTE_ARMED | LO_GEAR_ARMED, 800, 150); tick(200);
  ops(30); tick(200);
  { char st[160]; screenStripText(st, sizeof st);
    CHECK(strstr(st, "LDG CHUTE  GEAR") != nullptr, "the status strip, with no landing mode engaged: LDG CHUTE  GEAR (%s)", st); }
  landing52(0, 0, 0, 0, LEN_LANDING_OLD); tick(200);
  CHECK(apFrames().landing.valid && apFrames().landing.opts == 0 && apFrames().landing.mainAt == 0, "a 44-byte frame (master 0.20.0): read, no options");
  ops(63); tick(100);
  CHECK(!rs(63, 8).hasValue && !strcmp(rs(63, 8).text, "OFF"), "then no MAIN AT shown");
  ops(0); tick(100);
}

// TGT on OPS 63 (0.15.0, E-36; master 0.22.0)
static void tgtSimpit(float d, float hdg, float below) {
  targetMessage tm{}; tm.distance = sqrtf(d * d + below * below); tm.heading = hdg; tm.pitch = -atan2f(below, d) * 57.2958f;
  stubSimpitDeliver(TARGETINFO_MESSAGE, tm);
}
static void testTgt() {
  printf("landing TGT: OPS 63 ITEM 11 (0.15.0)\n");
  newFlight("Lander", 0x08); F.flags = FLIGHT_IN_FLIGHT | FLIGHT_HAS_TARGET; F.radar = 400; F.alt = 1400; F.vv = -3; F.vsrf = 3; F.rho = 0; step();
  tgtSimpit(1000, 45, 400);
  ops(63); landing52(LND_ENGAGED, 0, 1000, 200); tick(200);
  CHECK(dskyView().rowCount == 11 && !strcmp(dskyRow(63, 10)->name, "TGT") && !strcmp(rs(63, 10).text, "OFF") && rs(63, 10).value == 10,
        "row 11 TGT: OFF, APPR SPD 10 m/s");
  ackAll();
  act(11);
  CHECK(cmdIs(status(), 0x5F, 1.0f), "ITEM 11 EXEC: 0x5F 1 (ON)");
  ackAll(); landing52(LND_ENGAGED, 0, 1000, 200, LEN_LANDING, LT_ON, 10, 1000, 20); tick(100);
  CHECK(!strcmp(rs(63, 10).text, "ON") && rs(63, 10).engaged == 1, "the echo: ON");
  act(11);
  CHECK(cmdIs(status(), 0x5F, 3.0f), "again: 0x5F 3 (BESIDE)");
  ackAll(); landing52(LND_ENGAGED, 0, 1000, 200, LEN_LANDING, LT_ON | LT_BESIDE, 10, 975, 20); tick(100);
  CHECK(!strcmp(rs(63, 10).text, "BESIDE"), "BESIDE");
  act(11);
  CHECK(cmdIs(status(), 0x5F, 0.0f), "again: 0x5F 0 (OFF)");
  ackAll(); landing52(LND_ENGAGED, 0, 1000, 200); tick(100);
  type("ITEM 11 +20 EXEC");
  CHECK(cmdIs(status(), 0x61, 20.0f), "ITEM 11 +20 EXEC: 0x61 20 (APPR SPD)");
  ackAll(); landing52(LND_ENGAGED, 0, 1000, 200, LEN_LANDING, 0, 20); tick(100);
  type("ITEM 11 +60 EXEC");
  CHECK(dskyView().err && extQueued() == 0, "60 m/s: out of range, ERR");
  press(K_RESUME);
  // FAR: beyond 5 km, from the expansion's own line of sight
  tgtSimpit(8000, 45, 400); tick(200);
  CHECK(!strcmp(rs(63, 10).text, "FAR") && rs(63, 10).warn && rs(63, 10).engaged == 0, "8 km: FAR in amber");
  act(11);
  CHECK(extQueued() == 0 && spView().request == RQ_TGT_FAR && !strcmp(spView().rqText, "TGT FAR?  PRO engage"), "EXEC asks TGT FAR? (%s)", spView().rqText);
  press(K_PRO);
  CHECK(cmdIs(status(), 0x5F, 5.0f), "PRO: 0x5F 5 (ON, FAR confirmed)");
  ackAll(); landing52(LND_ENGAGED, 0, 1000, 200, LEN_LANDING, LT_ON | LT_FAR, 20, 8000, 20); tick(100);
  CHECK(!strcmp(rs(63, 10).text, "FAR") && rs(63, 10).warn && rs(63, 10).engaged == 1, "engaged far: FAR in amber from the master");
  tgtSimpit(40, 45, 30);
  landing52(LND_ENGAGED, 0, 1000, 200, LEN_LANDING, LT_ON | LT_WAIT, 20, 40, 14); tick(100);
  CHECK(!strcmp(rs(63, 10).text, "WAIT") && !rs(63, 10).warn, "WAIT");
  mwrite({ SYNC_SUMMARY, 0, 0, 0, 0, LND_ENGAGED, LP_MODE_DESC, 0, 1 }); tick(100);
  { char st[160]; screenStripText(st, sizeof st);
    CHECK(strstr(st, "LDG DESC  TGT") != nullptr, "the strip: LDG DESC  TGT (%s)", st); }
  F.vsrf = 4; F.vv = -1; F.hdg = 45; step();
  tgtSimpit(120, 45, 300); F.radar = 300;
  landing52(LND_ENGAGED, 0, 1000, 200, LEN_LANDING, LT_ON, 10, 120, 12); tick(300);
  shot("P63_TgtPlan");
  landing52(LND_ENGAGED, 0, 1000, 200, LEN_LANDING, LT_ON | LT_OVER, 10, 1, 0); tick(200);
  CHECK(!strcmp(rs(63, 10).text, "OVER"), "OVER");
  landing52(LND_ENGAGED | 0, 0, 1000, 200, LEN_LANDING_52); tick(100);
  CHECK(apFrames().landing.tgt == 0 && apFrames().landing.apprSpd == 0 && apFrames().landing.mainAt == 1000, "a 52-byte frame (master 0.21.0): no TGT");
  landing52(LND_ENGAGED, 0, 0, 0, LEN_LANDING, LT_ON | 0x01, 10, 50, 5); tick(100);
  CHECK(apFrames().landing.entry == 1 && apFrames().landing.tgt == LT_ON, "byte 3: ENTRY's bit 0 apart from TGT's");
  summary(0, 0, 0, 0, 0);
  ops(0); tick(100);
}

/*------------------------------------------------------------------------------------
  0.17.0: OPS 82 TAKEOFF & LANDING (E-35, E-34)
------------------------------------------------------------------------------------*/
static void tlFrame(uint8_t toga, uint8_t land, float along, float cross, float slope, bool unstable = false, uint8_t item = 0) {
  std::vector<uint8_t> b(LEN_P82, 0);
  b[0] = SYNC_P82; b[1] = toga; b[2] = (uint8_t)(land | (unstable ? 0x80 : 0)); b[3] = item;
  float f[10] = { 60, 10, 15, 30, 15, 1.0f, 90, along, cross, slope };
  memcpy(&b[4], f, sizeof f); mwrite(b);
}
static void acftTl(uint8_t pitch, uint8_t lat, uint8_t thr, uint8_t tl, uint8_t reason = 0) {
  std::vector<uint8_t> b(LEN_AIRCRAFT, 0);
  b[0] = SYNC_AIRCRAFT; b[1] = (pitch || lat || thr) ? 1 : 0; b[2] = pitch; b[3] = lat; b[4] = thr; b[5] = reason; b[6] = 0; b[7] = tl;
  float f[10] = { 10, 3, 15, 2000, 0, 90, 70, 0.2f, 3, 1 };
  memcpy(&b[8], f, sizeof f); mwrite(b);
}
static void testTakeoff() {
  printf("takeoff and landing: OPS 82 (0.17.0)\n");
  ops(82); tick(200);
  CHECK(dskyProgram() == 82 && dskyView().rowCount == 9 && !strcmp(dskyRow(82, 0)->name, "TOGA") && !strcmp(dskyRow(82, 5)->name, "LAND")
        && !strcmp(dskyRow(82, 8)->name, "RWY HDG"), "OPS 82: 9 rows, TOGA, LAND, RWY HDG");
  tlFrame(0, 0, 0, 0, 0); acftTl(0, 0, 0, 0); tick(100);
  CHECK(!strcmp(rs(82, 0).text, "OFF") && rs(82, 1).hasValue && rs(82, 1).value == 60 && rs(82, 7).value == 1.0f, "TOGA OFF; VR 60, SINK 1.0 from 0xA2");
  ackAll();
  act(1);
  CHECK(cmdIs(status(), 0x17, 1.0f), "ITEM 1 EXEC: 0x17 1 (ENGAGE_TOGA)");
  ackAll();
  type("ITEM 2 +70 EXEC");
  CHECK(cmdIs(status(), 0x18, 70.0f), "ITEM 2 +70 EXEC: 0x18 70 (VR)");
  ackAll();
  type("ITEM 8 +1.5 EXEC");
  CHECK(cmdIs(status(), 0x1E, 1.5f), "ITEM 8 +1.5 EXEC: 0x1E 1.5 (SINK)");
  ackAll();
  type("ITEM 9 +270 EXEC");
  CHECK(cmdIs(status(), 0x1F, 270.0f), "ITEM 9 +270 EXEC: 0x1F 270 (RWY HDG)");
  ackAll();
  tlFrame(1, 0, 0, 0, 0); acftTl(1, 1, 3, 1); summary(0, ACF_ANY, 0, 0, 0); tick(100);
  CHECK(rs(82, 0).engaged == 1 && !strcmp(rs(82, 0).text, "ROLL"), "ROLL");
  { char st[160]; screenStripText(st, sizeof st); CHECK(strstr(st, "TOGA ROLL") != nullptr, "the strip: TOGA ROLL (%s)", st); }
  tick(1100);
  shot("P82_Toga");
  act(1);
  CHECK(cmdIs(status(), 0x17, 0.0f), "EXEC again: 0x17 0 (a rejected takeoff)");
  ackAll();
  tlFrame(0, 0, 0, 0, 0); acftTl(0, 0, 0, 0, 34); summary(0, 0, 0, 0, 0); tick(100);
  { bool rto = false; for (uint8_t i = 0; i < spFaultCount(); i++) if (!strcmp(spFaultAt(i).text, "RTO") && spFaultAt(i).src == 82) rto = true;
    CHECK(rto, "reason 34: the RTO fault message, on OPS 82"); }
  while (spFaultNew()) press(K_ACK);
  act(6);
  CHECK(cmdIs(status(), 0x1C, 1.0f), "ITEM 6 EXEC: 0x1C 1 (ENGAGE_LAND)");
  ackAll();
  tlFrame(0, 1, -2400, 18, 0.3f, true, 1); acftTl(5, 4, 1, 0x80 | 0x10); summary(0, ACF_ANY, 0, 0, 0); tick(100);
  RowState l = rs(82, 5);
  CHECK(l.engaged == 1 && !strcmp(l.text, "UNSTABLE") && l.warn, "LAND APPROACH, unstable: UNSTABLE in amber");
  tlFrame(0, 1, -2400, 6, 0.3f); acftTl(5, 4, 1, 0x10); tick(1100);
  CHECK(!strcmp(rs(82, 5).text, "APPROACH"), "stable again: APPROACH");
  { char st[160]; screenStripText(st, sizeof st); CHECK(strstr(st, "LAND") && strstr(st, "RWY"), "the strip: LAND ... RWY (%s)", st); }
  shot("P82_Land");
  tlFrame(0, 4, 900, 0, 0); acftTl(0, 0, 0, 0x40, 15); summary(0, 0, 0, 0, 0); tick(100);
  CHECK(!strcmp(rs(82, 5).text, "DONE") && rs(82, 5).engaged == 0, "DONE: not engaged");
  while (spFaultNew()) press(K_ACK);
  ops(0); tick(100);
}

/*------------------------------------------------------------------------------------
  The spaceplane (0.18.0, E-45): OPS 12's rows, the 0xA1 page-12 echo, ARM, P11 and P12
  showing each other's ARM, the faults from byte 3, the strip, the status line, the panel
------------------------------------------------------------------------------------*/
static void ascSp(uint8_t flags, uint8_t phase, uint8_t prof) {
  std::vector<uint8_t> b(LEN_ASCENT, 0); b[0] = SYNC_ASCENT; b[1] = flags; b[2] = phase; b[3] = prof;
  put(b, 4, 80000); put(b, 8, 0); put(b, 12, 1); put(b, 16, 0); put(b, 20, 3); mwrite(b);
}
static void spFrame(uint8_t phase, uint8_t prof, uint8_t eng, uint8_t intake, float accel, float skin, float q) {
  std::vector<uint8_t> b(LEN_WINDOW, 0); b[0] = SYNC_WINDOW; b[1] = 12; b[2] = phase; b[3] = prof; b[4] = eng; b[5] = intake;
  float v[9] = { 15, 10000, 40, 2.0f, 1500, 25, accel, skin, q }; memcpy(&b[8], v, sizeof v); mwrite(b);
}
// OPS 3 SEQUENCER (0.19.0, E-40): the list and the rule, the store, the upload, the frame
static void seqFrame(uint8_t flags, uint8_t count, uint16_t fired, uint16_t blocked, uint8_t last, uint16_t sum) {
  mwrite({ SYNC_SEQ, flags, count, (uint8_t)fired, (uint8_t)(fired >> 8), (uint8_t)blocked, (uint8_t)(blocked >> 8), last, (uint8_t)sum, (uint8_t)(sum >> 8) });
}
struct Sent2 { uint8_t op; float v; };
static std::vector<Sent2> drain() {                // every command, acknowledged, the pump refilling
  std::vector<Sent2> out;
  for (int i = 0; i < 80; i++) {
    auto st = status();
    if (st[4]) { float f; memcpy(&f, &st[6], 4); out.push_back({ st[5], f }); control(st[4]); }
    runFor(10);
    if (!extQueued() && i > 3) { runFor(20); if (!extQueued()) break; }
  }
  return out;
}
static void testSequencer() {
  printf("sequencer: OPS 3 (0.19.0)\n");
  ackAll(); press(K_RESUME); press(K_MSGRST);
  if (dskyView().menu) press(K_MENU);
  if (dskyView().info) press(K_INFO);
  seqStoreHostReset(); seqInit();
  flightStatusMessage fs{}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT; fs.vesselSituation = 0x04; fs.vesselType = 5;
  stubSimpitDeliver(FLIGHT_STATUS_MESSAGE, fs);
  stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)"Seq Test", 8);
  ops(3); tick(200);
  CHECK(dskyProgram() == 3 && dskyView().rowCount == 11 && !strcmp(dskyRow(3, 10)->name, "ARM") && !strcmp(rs(3, 10).note, "0 RULES"),
        "OPS 3: ten rule rows and ARM, no rules");
  act(11);
  CHECK(dskyView().err, "ARM with no rules: ERR");
  press(K_CLEAR);
  act(1);
  CHECK(seqEditing() && seqCount() == 1 && dskyView().rowCount == 8 && dskyView().highlight == 0, "EXEC on the first empty row: a new rule, open");
  CHECK(!strcmp(rs(3, 0).text, "ALT") && !strcmp(rs(3, 1).text, "ABOVE") && !strcmp(rs(3, 3).text, "CAG"), "the new rule: ALT ABOVE, CAG");
  act(2); act(2);
  CHECK(!strcmp(rs(3, 1).text, "RISES THRU"), "IS steps: RISES THRU");
  type("ITEM 3 +55000 EXEC");
  CHECK(rs(3, 2).hasValue && rs(3, 2).value == 55000, "ITEM 3 +55000 EXEC: VALUE 55,000 m");
  type("ITEM 5 +3 EXEC");
  CHECK(rs(3, 4).value == 3, "ITEM 5 +3 EXEC: CAG 3");
  type("ITEM 5 +11 EXEC");
  CHECK(dskyView().err, "CAG 11: ERR");
  press(K_CLEAR); press(K_CLEAR);
  type("ITEM 6 +2 EXEC");
  act(7);
  CHECK(rs(3, 5).value == 2 && dskyView().err, "AFTER 2 s; THEN NEXT on the first rule: ERR");
  press(K_CLEAR);
  shot("P03_Rule");
  press(K_PAGE);
  CHECK(!seqEditing() && dskyView().highlight == 0 && !strcmp(dskyRow(3, 0)->name, "ALT RISES 55 km") && !strcmp(rs(3, 0).note, "CAG 3"),
        "PAGE: the list, ALT RISES 55 km, CAG 3 (%s)", dskyRow(3, 0)->name);
  { char r[48]; seqRangeText(0, r, sizeof r); CHECK(!strcmp(r, "after 2 s"), "its range column: after 2 s"); }
  act(2);
  for (int i = 0; i < ST_SITUATION; i++) act(1);
  CHECK(!strcmp(rs(3, 0).text, "SITUATION") && !strcmp(rs(3, 1).text, "BECOMES") && !strcmp(rs(3, 2).text, "ORBIT"),
        "WHEN steps to SITUATION: BECOMES ORBIT");
  act(4); act(4); act(4);
  act(7);
  CHECK(!strcmp(rs(3, 3).text, "LIGHTS") && !strcmp(rs(3, 4).text, "ON") && !strcmp(rs(3, 6).text, "YES"), "THEN LIGHTS, WITH ON, THEN NEXT YES");
  press(K_A);
  CHECK(!seqEditing() && !strcmp(dskyRow(3, 1)->name, "BECOMES ORBIT") && !strcmp(rs(3, 1).note, "LIGHTS ON"), "softkey A LIST: rule 2 BECOMES ORBIT, LIGHTS ON");
  act(3); act(8);
  CHECK(spView().request == RQ_SEQ_DELETE, "DELETE asks");
  press(K_PRO);
  CHECK(seqCount() == 2 && !seqEditing(), "PRO: deleted, back to the list");
  act(2);
  CHECK(!strcmp(rs(3, 1).text, "OFF"), "EXEC on a rule: OFF");
  act(2);
  CHECK(!strcmp(rs(3, 1).text, "READY"), "again: on");
  tick(2500);
  CHECK(seqStoreHostFiles() == 1, "the list saved for the vessel");
  seqInit(); tick(200);
  CHECK(seqCount() == 2 && seqRule(1).trig == ST_SITUATION, "read back after a restart");
  shot("P03_List");
  // ARM: the upload
  act(11);
  CHECK(seqLoading() && !strcmp(rs(3, 10).text, "LOADING"), "ARM: LOADING");
  auto sent = drain();
  bool order = sent.size() == 8 && sent[0].op == SEQ_OP_CLEAR && sent[1].op == SEQ_OP_RULE_A && sent[2].op == SEQ_OP_RULE_B
               && sent[3].op == SEQ_OP_RULE_C && sent[7].op == SEQ_OP_ARM;
  CHECK(order, "CLEAR, A B C twice, ARM (%u commands)", (unsigned)sent.size());
  uint16_t sum = seqChecksum(&seqRule(0), 2);
  if (order) {
    CHECK(lroundf(sent[1].v) == (0 | (ST_ALT << 4) | (SC_RISES << 9) | (SA_CAG << 17)) && sent[2].v == 55000 && lroundf(sent[3].v) == (3 | (2 << 8)),
          "rule 1: ALT RISES CAG; 55000; CAG 3 after 2 s");
    CHECK(lroundf(sent[4].v) == (1 | (ST_SITUATION << 4) | ((SC_BECOMES | SC_CHAIN) << 9) | (SA_LIGHTS << 17)), "rule 2: SITUATION BECOMES with NEXT, LIGHTS");
    CHECK(lroundf(sent[7].v) == (long)(2 | ((uint32_t)sum << 4)), "ARM: 2 rules and the checksum");
  }
  act(1);
  CHECK(dskyView().err, "loading: a rule cannot change (ERR)");
  press(K_CLEAR);
  tick(100);
  seqFrame(SEQF_ARMED, 2, 0, 0, 0xFF, sum); tick(100);
  CHECK(!seqLoading() && rs(3, 10).engaged == 1 && !strcmp(rs(3, 10).note, "0 / 2"), "the frame: ARMED, 0 / 2");
  CHECK(!strcmp(rs(3, 0).text, "ARMED") && !strcmp(rs(3, 1).text, "WAIT"), "rule 1 ARMED, rule 2 WAIT for it");
  CHECK(rs(0, 11).engaged == 1, "the index: SEQUENCER ARMED");
  ops(11); tick(100);
  seqFrame(SEQF_ARMED, 2, 0x01, 0, 0, sum); tick(100);
  { char n[32]; CHECK(seqNotice(n, sizeof n) && !strcmp(n, "SEQ 1: CAG 3"), "a firing on another page: SEQ 1: CAG 3"); }
  shot("P11_SeqNotice");
  ops(3); tick(100);
  seqFrame(SEQF_ARMED, 2, 0x01, 0x02, 0, sum); tick(100);
  CHECK(!strcmp(rs(3, 0).text, "FIRED") && !strcmp(rs(3, 1).text, "BLOCKED") && rs(3, 1).warn, "FIRED, BLOCKED in amber");
  tick(3100);
  { char n[32]; CHECK(!seqNotice(n, sizeof n), "the notice gone after 3 s"); }
  ackAll();
  seqFrame(SEQF_ARMED, 2, 0x01, 0x02, 0, sum); tick(100);
  act(11);
  CHECK(cmdIs(status(), SEQ_OP_ARM, 0), "EXEC on ARM while armed: SEQ_ARM 0");
  ackAll();
  seqFrame(SEQF_DONE, 2, 0x03, 0, 1, sum); tick(100);
  CHECK(!strcmp(rs(3, 10).text, "DONE") && !strcmp(rs(3, 10).note, "2 / 2"), "DONE, 2 / 2");
  act(11); drain(); tick(100);
  seqFrame(SEQF_ERROR, 2, 0, 0, 0xFF, 0); tick(100);
  { bool e = false; for (uint8_t i = 0; i < spFaultCount(); i++) if (!strcmp(spFaultAt(i).text, "SEQ ERROR") && spFaultAt(i).src == 3) e = true;
    CHECK(e && !seqLoading() && !strcmp(rs(3, 10).text, "SEQ ERROR"), "SEQ ERROR: the message on OPS 3"); }
  stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)"Other", 5); tick(100);
  CHECK(seqCount() == 0, "another vessel: its own (empty) list");
  stubSimpitDeliverBytes(VESSEL_NAME_MESSAGE, (const uint8_t *)"Seq Test", 8); tick(100);
  CHECK(seqCount() == 2, "back: the list again");
  press(K_MSGRST);
  ops(0); tick(100);
}

static void testSpaceplane() {
  printf("spaceplane: OPS 12 (0.18.0)\n");
  ops(12); tick(200);
  CHECK(dskyProgram() == 12 && dskyView().rowCount == 11 && !strcmp(dskyRow(12, 2)->name, "CLIMB") && !strcmp(dskyRow(12, 10)->name, "ARM"),
        "OPS 12: 11 rows, CLIMB ... ARM");
  ascSp(0, 0, 0); spFrame(0, 0, 0, 0, 0, 0.2f, 1); tick(100);
  CHECK(rs(12, 2).hasValue && rs(12, 2).value == 15 && rs(12, 4).value == 40 && rs(12, 6).value == 1500, "CLIMB 15, RUN Q 40, SW SPEED 1500 from 0xA1 page 12");
  CHECK(!strcmp(rs(12, 8).note, "OFF") && !rs(12, 8).hasValue, "ENGINE AG 0: OFF");
  ackAll();
  type("ITEM 5 +50 EXEC");
  CHECK(cmdIs(status(), 0x09, 50.0f), "ITEM 5 +50 EXEC: 0x09 50 (RUN Q, kPa)");
  ackAll();
  type("ITEM 9 +3 EXEC");
  CHECK(cmdIs(status(), 0x0D, 3.0f), "ITEM 9 +3 EXEC: 0x0D 3 (ENGINE AG)");
  ackAll();
  type("ITEM 6 +9 EXEC");
  CHECK(dskyView().err, "FADE 9: out of range, ERR");
  press(K_CLEAR); press(K_CLEAR);
  act(11);
  CHECK(cmdIs(status(), 0x0F, 1.0f), "ITEM 11 EXEC: 0x0F 1 (ARM_SPACEPLANE)");
  ackAll();
  ascSp(ASC_ARMED, 9, SPF_SPACEPLANE | (SP_LOOP_AIR << 1)); spFrame(9, SPF_SPACEPLANE, 3, 0, 6.5f, 0.84f, 38);
  summary(ASC_ARMED, 0, 0, 0, 0);
  stubSimpitDeliver(ALTITUDE_MESSAGE, altitudeMessage{ 12400, 12300 });
  stubSimpitDeliver(VELOCITY_MESSAGE, velocityMessage{ 1200, 1030, 4 });
  tick(2100);
  CHECK(rs(12, 10).engaged == 1 && !strcmp(rs(12, 10).text, "SPEED RUN"), "ARM: SPEED RUN");
  CHECK(rs(11, 10).engaged == 0 && !strcmp(rs(11, 10).text, "ON OPS 12"), "P11's ARM: ON OPS 12");
  CHECK(rs(0, 1).engaged == 1 && rs(0, 0).engaged == 0, "the index: SPACEPLANE on, ASCENT off");
  { char st[160]; screenStripText(st, sizeof st); CHECK(strstr(st, "SPL") && strstr(st, "SPEED RUN"), "the strip: SPL SPEED RUN (%s)", st); }
  shot("P12_Spaceplane");
  ascSp(ASC_ARMED, 11, SPF_SPACEPLANE | (SP_LOOP_BLEND << 1) | SPF_HEAT); tick(100);
  { bool heat = false; for (uint8_t i = 0; i < spFaultCount(); i++) if (!strcmp(spFaultAt(i).text, "HEAT") && spFaultAt(i).src == 12) heat = true;
    CHECK(heat, "byte 3 HEAT: the HEAT message, on OPS 12"); }
  while (spFaultNew()) press(K_ACK);
  act(11);
  CHECK(cmdIs(status(), 0x0F, 0.0f), "EXEC again: 0x0F 0");
  ackAll();
  ascSp(0, 0, SPF_NO_THRUST); summary(0, 0, 0, 0, 0); tick(100);
  { bool nt = false; for (uint8_t i = 0; i < spFaultCount(); i++) if (!strcmp(spFaultAt(i).text, "NO THRUST")) nt = true;
    CHECK(nt, "byte 3 NO THRUST: the message"); }
  while (spFaultNew()) press(K_ACK);
  ascSp(ASC_ARMED, 2, 0); summary(ASC_ARMED, 0, 0, 0, 0); tick(100);
  CHECK(!strcmp(rs(12, 10).text, "ON OPS 11") && rs(11, 10).engaged == 1, "the rocket armed: P12 reads ON OPS 11");
  ascSp(0, 0, 0); summary(0, 0, 0, 0, 0); tick(100);
  ops(0); tick(100);
}

/*------------------------------------------------------------------------------------
  The launch window (0.16.0, E-37): P11's rows WINDOW, WIN AT, PHASE, LEAD; the steps,
  the NO PASS request, the 0xA1 frame, the strip and the panel
------------------------------------------------------------------------------------*/
static void asc(uint8_t flags, uint8_t phase, float inc = 28.5f, float az = 0, float tl = 0) {
  std::vector<uint8_t> b(LEN_ASCENT, 0); b[0] = SYNC_ASCENT; b[1] = flags; b[2] = phase;
  put(b, 4, 80000); put(b, 8, inc); put(b, 12, 1); put(b, 16, 0); put(b, 20, 3);
  put(b, 4 + 6 * 4, az); put(b, 4 + 8 * 4, tl); mwrite(b);
}
static void win(uint8_t mode, uint8_t side, uint8_t flags, float tWin, float az, float inc, float phase = 15, float ahead = 0, float err = 0, float left = 0) {
  std::vector<uint8_t> b(LEN_WINDOW, 0); b[0] = SYNC_WINDOW; b[1] = 11; b[2] = mode; b[3] = side; b[4] = flags;
  float v[10] = { ahead, phase, err, tWin, az, left, 0, 3, inc, NAN }; memcpy(&b[6], v, sizeof v); mwrite(b);
}
static void testWindow() {
  printf("launch window: OPS 11 (0.16.0)\n");
  ops(11); asc(0, 0); tick(200);
  CHECK(dskyView().rowCount == 11 && !strcmp(dskyRow(11, 3)->name, "WINDOW") && !strcmp(dskyRow(11, 10)->name, "ARM") &&
        !strcmp(rs(11, 3).text, "OFF") && !strcmp(rs(11, 5).text, "----"), "11 rows; WINDOW OFF, PHASE ----");
  ackAll();
  act(4);
  CHECK(extQueued() == 2 && cmdIs(status(), 0x3D, 0.0f), "ITEM 4 EXEC: 0x3D 0 (PLANE) ...");
  ackHead();
  CHECK(cmdIs(status(), 0x3B, 3.0f), "... then 0x3B 3 (the nearer)");
  ackAll();
  asc(ASC_WINDOW, 0); win(LW_PLANE, LW_AUTO, LWF_ON | LWF_VALID, 3725, 47.3f, 51.6f); tick(100);
  RowState w = rs(11, 3);
  CHECK(!strcmp(w.text, "PLANE") && w.hasValue && fabsf(w.value - 3725) < 0.5f && !strcmp(rs(11, 4).text, "AN") && !rs(11, 4).warn,
        "WINDOW PLANE, 3,725 s; WIN AT AN");
  CHECK(!strcmp(rs(11, 1).text, "TGT") && fabsf(rs(11, 1).value - 51.6f) < 0.01f, "INC reads the target's 51.6");
  tick(1100);
  shot("P11_Window");
  act(5);
  CHECK(cmdIs(status(), 0x3B, 2.0f), "ITEM 5 EXEC (WIN AT): 0x3B 2, the DN window");
  ackAll(); asc(ASC_WINDOW | ASC_WIN_DN, 0); win(LW_PLANE, LW_DN, LWF_ON | LWF_DN | LWF_VALID, 14000, 132.7f, 51.6f); tick(100);
  CHECK(!strcmp(rs(11, 4).text, "DN") && rs(11, 4).warn, "DN, amber: not the nearer");
  act(5);
  CHECK(cmdIs(status(), 0x3B, 3.0f), "again: back to the nearer");
  ackAll(); asc(ASC_WINDOW, 0); win(LW_PLANE, LW_AUTO, LWF_ON | LWF_VALID, 3700, 47.3f, 51.6f); tick(100);
  act(4);
  CHECK(cmdIs(status(), 0x3D, 1.0f), "WINDOW again: 0x3D 1 (PHASE)");
  ackAll(); asc(ASC_WINDOW | ASC_PHASE, 0); win(LW_PHASE, LW_AUTO, LWF_ON | LWF_PHASE | LWF_VALID, 30000, 47.3f, 51.6f, 15, 17, 2); tick(100);
  CHECK(!strcmp(rs(11, 3).text, "PHASE") && rs(11, 5).hasValue && rs(11, 5).value == 15, "PHASE: 15 deg");
  type("ITEM 6 -20 EXEC");
  CHECK(cmdIs(status(), 0x3E, -20.0f), "ITEM 6 -20 EXEC: 0x3E -20");
  ackAll();
  type("ITEM 7 +30 EXEC");
  CHECK(cmdIs(status(), 0x3C, 30.0f), "ITEM 7 +30 EXEC: 0x3C 30 (LEAD)");
  ackAll();
  // NO PHASE asks before ARM
  asc(ASC_WINDOW | ASC_PHASE | ASC_NOPHASE, 0); win(LW_PHASE, LW_AUTO, LWF_ON | LWF_PHASE | LWF_NOPHASE | LWF_VALID, 30000, 47.3f, 51.6f, 15, 60, 45); tick(100);
  CHECK(!strcmp(rs(11, 3).text, "NO PHASE") && rs(11, 3).warn, "NO PHASE in amber");
  act(11);
  CHECK(extQueued() == 0 && spView().request == RQ_WINDOW && !strcmp(spView().rqText, "NO PHASE?  PRO arm"), "ARM asks NO PHASE? (%s)", spView().rqText);
  press(K_PRO);
  CHECK(cmdIs(status(), 0x10, 2.0f), "PRO: 0x10 2 (ARM, confirmed)");
  ackAll();
  asc(ASC_ARMED | ASC_WINDOW, AP_PHASE_WAIT, 51.6f, 47.3f, 754); win(LW_PLANE, LW_AUTO, LWF_ON | LWF_VALID, 754, 47.3f, 51.6f);
  mwrite({ SYNC_SUMMARY, ASC_ARMED | ASC_WINDOW, 0, 0, 0, 0, 0, 0, 1 }); tick(300);
  { char st[160]; screenStripText(st, sizeof st);
    CHECK(strstr(st, "ASC WAIT") != nullptr, "the strip: ASC WAIT (%s)", st); }
  shot("P11_WindowWait");
  act(4);
  CHECK(cmdIs(status(), 0x3D, 1.0f), "WINDOW in PLANE: 0x3D 1 (the master holds it in the last 30 s)");
  ackAll(); asc(ASC_WINDOW | ASC_PHASE, 0); tick(100);
  act(4);
  CHECK(cmdIs(status(), 0x3B, 0.0f), "WINDOW in PHASE: 0x3B 0 (OFF)");
  ackAll();
  { std::vector<uint8_t> b(LEN_WINDOW, 0); b[0] = SYNC_WINDOW; b[1] = 11; b[4] = LWF_ON | LWF_PHASE | LWF_VALID;
    float v[10] = { 15, 15, 0, 0, 47, 0, 0, 1, 51.6f, 3.2f }; memcpy(&b[6], v, sizeof v); mwrite(b); }
  asc(ASC_ARMED | ASC_WINDOW | ASC_PHASE, 5); mwrite({ SYNC_SUMMARY, ASC_ARMED | ASC_WINDOW | ASC_PHASE, 0, 0, 0, 0, 0, 0, 1 }); tick(100);
  CHECK(apFrames().window.insertion == 3.2f, "the 0xA1 frame's insertion angle: +3.2 (P11's status line at COMPLETE)");
  asc(0, 0); mwrite({ SYNC_SUMMARY, 0, 0, 0, 0, 0, 0, 0, 1 }); tick(100);
  CHECK(!strcmp(rs(11, 3).text, "OFF") && !strcmp(rs(11, 1).text ? rs(11, 1).text : "", ""), "WINDOW off: INC its own again");
  ops(0); tick(100);
}

int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  spHostPrompts(false);                          // the checklist request is tested in testSpecs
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
  testSpecs();
  testOptions();
  testLandingOptions();
  testTgt();
  testWindow();
  testTakeoff();
  testSpaceplane();
  testSequencer();
  printf(g_fails ? "selftest: %d of %d checks FAILED\n" : "selftest: all %d checks passed\n", g_fails ? g_fails : g_checks, g_checks);
  return g_fails != 0;
}
