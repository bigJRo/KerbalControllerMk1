// Stage 9 selftest: the expansion on EXT (Wire1; I2C spec §15.5) — the boot probe and
// its line, the status read, a command through the shared engage rules with its ACK
// (and the fast read on EXT_INT_1), the frames by program and the every-fifth-cycle
// frame of a different autopilot, demo, HOLD_AP_OFF and MARK, a bad checksum, the
// BACKLIGHT frame, absence and the re-probe, and that nothing reaches the main bus.
#include "harness.h"
#include "ext_link.h"
#include "hold_autopilot.h"
#include "infodisp_link.h"
#include "switches.h"
#include "sysinfo.h"
#include "keys.h"
#include "ksp_frame.h"
#include "dap.h"
#include "point_autopilot.h"
#include "burn_autopilot.h"

#if KCM_EXPANSION


static const uint32_t SG1_AP = 1u << 21, SG1_ENGINE = 1u << 22;
static const uint8_t  OP_AP_OFF = 0x12, OP_ENG_ALT = 0x23, OP_ENG_HDG = 0x25, OP_MARK = 0x60;

struct ExpansionSim : SimDevice {
  uint8_t flags = 0x0B, program = 81, fw[3] = { 0, 3, 1 };
  struct Cmd { uint8_t seq, op; float v; };
  std::vector<Cmd> q;
  uint8_t nextSeq = 1;
  bool corrupt = false;                        // its reads carry a wrong checksum while set
  int acked = 0;
  std::vector<std::vector<uint8_t>> rx;
  void intLine() { stubPin(PIN_EXT_INT_1) = q.empty() ? HIGH : LOW; }
  void command(uint8_t op, float v) { q.push_back({ nextSeq, op, v }); nextSeq = nextSeq == 255 ? 1 : nextSeq + 1; intLine(); }
  bool onWrite(const uint8_t *b, int n, bool) override {
    rx.push_back(std::vector<uint8_t>(b, b + n));
    if (n == 2 && !q.empty() && b[1] == q.front().seq) { q.erase(q.begin()); acked++; intLine(); }
    return true;
  }
  int onRead(uint8_t *b, int n) override {
    uint8_t p[EXP_STATUS_LEN] = { SYNC_EXPANSION, flags, program, (uint8_t)q.size() };
    if (!q.empty()) { p[4] = q.front().seq; p[5] = q.front().op; memcpy(p + 6, &q.front().v, 4); }
    for (int i = 4; i < 10; i++) p[10] ^= p[i];
    if (corrupt) p[10] ^= 0xFF;
    memcpy(p + 11, fw, 3);
    int k = n < EXP_STATUS_LEN ? n : EXP_STATUS_LEN; memcpy(b, p, k); return k;
  }
  int count(uint8_t sync, int len) const { int c = 0; for (auto &f : rx) if ((int)f.size() == len && f[0] == sync) c++; return c; }
  const std::vector<uint8_t> *last(uint8_t sync) const {
    for (auto it = rx.rbegin(); it != rx.rend(); ++it) if (it->size() > 2 && (*it)[0] == sync) return &*it;
    return nullptr;
  }
};

static ExpansionSim g_exp;
static bool g_attach;
static void preset(Bench &b) {
  b.m(MOD_FUNCTION).state = SG1_AP | SG1_ENGINE;
  for (int a = 0; a < 128; a++) Wire1.detach(a);
  if (g_attach) Wire1.attach(ADDR_EXPANSION, &g_exp);
  Wire1.log.clear();
  g_exp.rx.clear();
  g_exp.intLine();
}

static void telemetry() {
  flightStatusMessage fs = {};
  fs.flightStatusFlags = FLIGHT_IN_FLIGHT; fs.vesselSituation = 8; fs.vesselType = 8;
  inbound(FLIGHT_STATUS_MESSAGE, &fs, sizeof fs);
  altitudeMessage alt = { 1500.0f, 1400.0f };           inbound(ALTITUDE_MESSAGE, &alt, sizeof alt);
  velocityMessage vel = { 2300.0f, 120.0f, 0.0f };      inbound(VELOCITY_MESSAGE, &vel, sizeof vel);
  airspeedMessage as = { 120.0f, 0.35f, 1.0f };         inbound(AIRSPEED_MESSAGE, &as, sizeof as);
  vesselPointingMessage vp = { 90.0f, 2.0f, 0.0f, 90.0f, 0.0f, 90.0f, 0.0f };
  inbound(ROTATION_DATA_MESSAGE, &vp, sizeof vp);
  atmoConditionsMessage at = {}; at.atmoCharacteristics = HAS_ATMOSPHERE | IS_IN_ATMOSPHERE; at.airDensity = 1.0f;
  inbound(ATMO_CONDITIONS_MESSAGE, &at, sizeof at);
}
static void fly(uint32_t ms) { for (uint32_t t = 0; t < ms; t += 50) { telemetry(); runFor(50); } }

static bool mainBusTouched() { for (auto &r : Wire.log) if (r.addr == ADDR_EXPANSION) return true; return false; }

static void testAbsent(Bench &b) {
  printf("expansion: none at boot\n");
  g_attach = false;
  powerOnBoot(b, 1, preset);
  CHECK(b.rig.si.shows("EXPANSION NONE") && b.rig.si.sevOf("EXPANSION NONE") == 0, "boot line EXPANSION NONE, as information");
  CHECK(Wire1.begun && Wire1.clock == 400000, "EXT on Wire1 at 400 kHz");
  CHECK(!extStatus().present && !g_master.expansionPresent && extStatus().badReads == 0, "absent, and no error counted");
  Wire1.log.clear();
  runFor(4000);
  CHECK(Wire1.log.empty(), "nothing written while absent");
  runFor(1100);
  CHECK(!Wire1.log.empty() && Wire1.log.back().read, "re-probed after 5 s (a read only)");
  CHECK(!mainBusTouched(), "the main bus never addresses 0x15");
}

static void testLink(Bench &b) {
  printf("expansion: boot, status, frames\n");
  g_attach = true; g_exp = ExpansionSim();
  powerOnBoot(b, 1, preset);
  CHECK(b.rig.si.shows("EXPANSION v0.3.1") && b.rig.si.sevOf("EXPANSION v0.3.1") == 1, "boot line EXPANSION v0.3.1");
  CHECK(!g_exp.rx.empty() && g_exp.rx.front().size() == 2 && (g_exp.rx.front()[0] >> 4) == 0x2,
        "first write is CONTROL with PROCEED (releases its boot hold)");
  enterFlight();
  fly(300);
  const ExtStatus &e = extStatus();
  CHECK(e.present && e.program == 81 && e.fw[1] == 3, "status read: program P81, firmware");
  CHECK(g_exp.last(0xAA) && g_exp.last(0xAA)->size() == 9, "summary 0xAA");
  CHECK(g_exp.last(0xA6) && g_exp.last(0xA6)->size() == 48, "P81: aircraft frame 0xA6");
  CHECK(g_exp.last(SYNC_BACKLIGHT) && g_exp.last(SYNC_BACKLIGHT)->size() == BACKLIGHT_LEN, "BACKLIGHT frame");
  g_panel.trim = true; fly(200);
  bool bit2 = false; for (auto &f : g_exp.rx) if (f.size() == 2 && (f[0] & 0x04)) bit2 = true;
  CHECK(!bit2, "control byte bit 2 (reserved) stays 0 with trim on");
  g_panel.trim = false;

  printf("expansion: a command through the engage rules, ACKed at once\n");
  g_exp.command(OP_ENG_ALT, 1.0f);
  telemetry(); runFor(25);
  CHECK(hpGetStatus().pitchMode == HP_PITCH_ALT, "ENGAGE ALT from the expansion: the hold autopilot holds altitude");
  CHECK(g_exp.acked == 1 && g_exp.q.empty() && stubPin(PIN_EXT_INT_1) == HIGH, "ACKed once, within 25 ms (read on EXT_INT_1)");
  fly(300);
  CHECK(e.commands == 1, "applied once");
  b.rig.id2.command(OP_ENG_HDG, 1.0f); g_exp.command(OP_ENG_HDG, 0.0f);   // both consoles, seq 1 and 2
  fly(200);
  CHECK(b.rig.id2.acked == 1 && g_exp.acked == 2, "each console's sequence is its own");

  printf("expansion: HOLD_AP_OFF ignored, MARK acknowledged\n");
  g_exp.command(OP_AP_OFF, 0.0f); fly(150);
  CHECK(hpAnyEngaged() && g_exp.acked == 3, "HOLD_AP_OFF: ACKed, nothing disengaged");
  const auto *sm = b.rig.id2.lastFrame(0xAA);
  uint8_t marks0 = (sm && sm->size() == 10) ? (*sm)[9] : 0xFF;
  g_exp.command(OP_MARK, 0.0f); fly(150);
  CHECK(hpAnyEngaged() && g_exp.acked == 4, "MARK: ACKed");
  sm = b.rig.id2.lastFrame(0xAA);
  CHECK(sm && sm->size() == 10 && (*sm)[9] == (uint8_t)(marks0 + 1), "MARK: counted in byte 9 of Info Display 2's summary (E-22)");
  CHECK(g_exp.last(0xAA) && g_exp.last(0xAA)->size() == 9, "the expansion's summary stays 9 bytes");

  printf("expansion: a bad checksum is dropped, then read again\n");
  uint32_t n = e.commands;
  g_exp.corrupt = true; g_exp.command(OP_ENG_HDG, 1.0f);
  fly(150);
  CHECK(e.badXsum >= 2 && g_exp.acked == 4 && e.commands == n, "bad XOR: dropped on every read, not applied, not ACKed");
  CHECK(e.present, "a bad checksum is not a bad read");
  g_exp.corrupt = false; fly(150);
  CHECK(e.commands == n + 1 && g_exp.acked == 5 && hpGetStatus().latMode == HP_LAT_HDG, "the next read applies it once");

  printf("expansion: frames by program\n");
  g_exp.program = 91; g_exp.rx.clear(); fly(1000);
  int rover = g_exp.count(0xA7, 36), air = g_exp.count(0xA6, 48);
  CHECK(rover >= 7 && air >= 1 && air <= 3, "P91 with the aircraft autopilot flying: rover frames, every fifth the aircraft's (%d / %d)", rover, air);
  g_exp.program = 35; g_exp.rx.clear(); fly(500);
  CHECK(g_exp.count(0xA8, 60) >= 4, "P35 RENDEZVOUS: the orbital frame, 60 bytes to the expansion (0.18.0)");
  g_exp.program = 0; g_exp.rx.clear(); fly(500);
  CHECK(g_exp.count(0xA6, 48) >= 4 && g_exp.count(0xA7, 36) == 0, "P00: the frame of the autopilot that is flying");
  g_exp.flags |= EXT_FLAG_DEMO; fly(200); g_exp.rx.clear(); fly(500);
  CHECK(g_exp.count(0xAA, 9) == 0 && g_exp.count(0xA6, 48) == 0 && !g_exp.rx.empty(), "demo: CONTROL only, no status frames");
  g_exp.flags &= ~EXT_FLAG_DEMO;

  printf("expansion: absent after three bad reads, back on the re-probe\n");
  Wire1.detach(ADDR_EXPANSION);
  fly(400);
  CHECK(!e.present && !g_master.expansionPresent, "three failed reads: absent");
  Wire1.log.clear(); fly(2000);
  CHECK(Wire1.log.empty(), "nothing written while absent");
  g_exp = ExpansionSim(); g_exp.nextSeq = 5;      // restarted; its next sequence number is one the master has used
  Wire1.attach(ADDR_EXPANSION, &g_exp);
  fly(3200);
  CHECK(e.present, "answers the re-probe");
  CHECK(g_exp.rx.size() >= 2 && g_exp.rx[0].size() == 2 && g_exp.rx[1].size() == BACKLIGHT_LEN && g_exp.rx[1][0] == SYNC_BACKLIGHT,
        "CONTROL and BACKLIGHT at once");
  g_exp.command(OP_ENG_HDG, 0.0f); fly(150);
  CHECK(g_exp.acked == 1 && hpGetStatus().latMode != HP_LAT_HDG, "its sequence starts again (seq 5 applied)");
  CHECK(!mainBusTouched(), "the main bus never addresses 0x15");
  leaveFlight();
  Wire1.detach(ADDR_EXPANSION);
}

static void testPanelState(Bench &b) {
  printf("expansion: the panel-state frame 0xA3 (checklists, 0.16.0)\n");
  g_attach = true; g_exp = ExpansionSim();
  powerOnBoot(b, 1, preset);
  enterFlight();
  b.rig.id1.screen = 2;  b.rig.id1.flags = 0x0B;     // SPACECRAFT, on its automatic choice
  b.rig.id2.screen = 0;  b.rig.id2.flags = 0x03;     // LAUNCH, latched by hand
  b.rig.res.len = 4;                                 // a Resource Display from before 3.18.0
  uint8_t cs[32] = {}; cs[15 / 8] |= 1 << (15 % 8); cs[25 / 8] |= 1 << (25 % 8);
  inbound(CAGSTATUS_MESSAGE, cs, 32);
  fly(1200);
  const auto *f = g_exp.last(SYNC_PANEL_STATE);
  CHECK(f && f->size() == PANEL_STATE_LEN, "0xA3, 21 bytes, every cycle");
  if (!f) return;
  CHECK(((*f)[1] & (1 << (SW_AP - 1))) && ((*f)[1] & (1 << (SW_ENGINE - 1))) && !((*f)[2] & 0x01), "switches: A/P and ENGINE on, CHUTE off");
  CHECK(((*f)[3] & 0x03) == 0x03, "known: switches read, CAGs reported");
  uint32_t cags; memcpy(&cags, f->data() + 5, 4);
  CHECK(cags == ((1ul << (15 - 13)) | (1ul << (25 - 13))), "CAG 15 (SOLAR ARRAY) and 25 (LES) at control group 1");
  CHECK((((*f)[4] >> 4) & 7) == 1, "control group 1");
  CHECK((*f)[17] == 2 && (*f)[18] == 0 && ((*f)[19] & 0x0F) == 0x0D, "Info Displays: screens 2 and 0, ID1 AUTO, ID2 not, both answering");
  CHECK(!((*f)[19] & 0x10) && (*f)[20] == 0, "a 4-byte Resource Display: no preset known");
  b.rig.res.len = 5; b.rig.res.preset = 4;           // 3.18.0 on ACFT
  fly(1200);
  f = g_exp.last(SYNC_PANEL_STATE);
  CHECK(f && ((*f)[19] & 0x10) && (*f)[20] == 4, "a 5-byte Resource Display: preset ACFT");
  b.rig.res.preset = 0xFF; fly(1200);
  f = g_exp.last(SYNC_PANEL_STATE);
  CHECK(f && !((*f)[19] & 0x10), "a padded byte (0xFF) reads as no preset");
  g_exp.flags |= EXT_FLAG_DEMO; fly(200); g_exp.rx.clear(); fly(300);
  CHECK(g_exp.count(SYNC_PANEL_STATE, PANEL_STATE_LEN) >= 2, "sent in demo too");
  g_exp.flags &= ~EXT_FLAG_DEMO;
  b.rig.res.len = 4; b.rig.res.preset = 0;
  leaveFlight();
  Wire1.detach(ADDR_EXPANSION);
}


// The expansion's command verbs (0.19.0): opcodes 0x63-0x66 and the versions frame 0xB5
static const SimpitSent *lastSent(byte type) {
  auto &v = stubSimpit().sent;
  for (auto it = v.rbegin(); it != v.rend(); ++it) if (it->type == type) return &*it;
  return nullptr;
}
static size_t sentCount() { return stubSimpit().sent.size(); }
static void testVerbs(Bench &b) {
  printf("expansion: the verbs' opcodes 0x63-0x66, the versions frame (0.19.0)\n");
  g_attach = true; g_exp = ExpansionSim();
  powerOnBoot(b, 1, preset);
  const auto *v = g_exp.last(SYNC_VERSIONS);
  CHECK(v && v->size() == VERSIONS_LEN, "0xB5 on finding it, 19 bytes");
  if (v) CHECK((*v)[1] == KCM_MASTER_VERSION_MAJOR && (*v)[2] == KCM_MASTER_VERSION_MINOR && (*v)[3] == KCM_MASTER_VERSION_PATCH
               && (*v)[4] == 0xFF && (*v)[13] == 0xFF, "the master's own version; units it does not read 0xFF");
  { uint8_t f[VERSIONS_LEN]; extBuildVersions(f);
    uint8_t want[3] = { 0xFF, 0xFF, 0xFF }; const char *s = siFirmware();
    if (s[0] >= '0' && s[0] <= '9') { unsigned a = 0, c = 0, d = 0; sscanf(s, "%u.%u.%u", &a, &c, &d); want[0] = a; want[1] = c; want[2] = d; }
    CHECK(!memcmp(f + 16, want, 3), "the Sys Info Display's version (%s)", s); }
  enterFlight(); g_exp.rx.clear(); fly(2100);
  CHECK(g_exp.count(SYNC_VERSIONS, VERSIONS_LEN) == 1, "and every 2 s");

  stubSimpit().sent.clear();
  g_exp.command(0x63, 1.0f); fly(150);
  const SimpitSent *s = lastSent(TIMEWARP_TO_MESSAGE);
  CHECK(s && s->b.size() == 5 && s->b[0] == TIMEWARP_TO_APOAPSIS, "0x63 1: TIMEWARP_TO Ap");
  g_exp.command(0x63, -900.0f); fly(150);
  s = lastSent(TIMEWARP_TO_MESSAGE);
  float d = 0; if (s) memcpy(&d, &s->b[1], 4);
  CHECK(s && s->b[0] == TIMEWARP_TO_NOW && d == 900.0f, "0x63 -900: NOW + 900 s (%.0f)", d);
  g_exp.command(0x64, 3.0f); fly(150);
  s = lastSent(CAMERA_CONTROL_MODE);
  CHECK(s && s->b.size() == 1 && s->b[0] == FLIGHT_CAMERA_FREE, "0x64 3: camera FREE");
  g_exp.command(0x64, 0.0f); fly(150);
  s = lastSent(CAMERA_CONTROL_MODE);
  CHECK(s && s->b[0] == CAMERA_NEXT_MODE, "0x64 0: the next mode");
  size_t n = sentCount();
  g_exp.command(0x64, 9.0f); fly(150);
  CHECK(sentCount() == n && g_exp.q.empty(), "0x64 9: no such mode, nothing sent, ACKed");
  g_exp.command(0x65, 100.0f); fly(150);
  s = lastSent(12);
  CHECK(s && s->b[0] == 100, "0x65 100: CAG 100 toggled as numbered");
  g_panel.ctrlGrp = 2;
  g_exp.command(0x65, -5.0f); fly(150);
  s = lastSent(12);
  CHECK(s && s->b[0] == 45, "0x65 -5 in control group 2: CAG 45 (%u)", s ? s->b[0] : 0);
  g_panel.ctrlGrp = 1;
  n = sentCount();
  g_exp.command(0x65, -41.0f); fly(150);
  CHECK(sentCount() == n, "0x65 -41: outside a control group, nothing sent");
  g_exp.command(0x66, (float)0x14); fly(150);
  s = lastSent(KEYBOARD_EMULATOR);
  CHECK(s && s->b.size() == 3 && s->b[0] == 0 && s->b[1] == 0x14, "0x66 Caps Lock: a tap");
  g_exp.command(0x66, (float)(0x58 | 0x400)); fly(150);
  s = lastSent(KEYBOARD_EMULATOR);
  CHECK(s && s->b[0] == ALT_MOD && s->b[1] == 0x58, "0x66 Alt+X: the modifier");
  thrAutoThrottle(THR_OWNER_HOLD, 0.5f); runFor(40);
  n = sentCount();
  g_exp.command(0x66, (float)0x58); fly(150);
  bool key = false; for (size_t i = n; i < stubSimpit().sent.size(); i++) if (stubSimpit().sent[i].type == KEYBOARD_EMULATOR) key = true;
  CHECK(!key, "0x66 X (THR CUT) refused while an autopilot holds the throttle");
  thrAutoRelease(THR_OWNER_HOLD); runFor(40);
  g_exp.command(0x66, (float)(0x78 | 0x800)); fly(150);
  s = lastSent(KEYBOARD_EMULATOR);
  CHECK(s && s->b[0] == KEY_DOWN_MOD && s->b[1] == 0x78 && keyHeld(0x78), "0x66 F9 held: KEY_DOWN");
  fly(1000);
  s = lastSent(KEYBOARD_EMULATOR);
  CHECK(s && s->b[0] == KEY_UP_MOD && !keyHeld(0x78), "let go 1 s later: KEY_UP");
  leaveFlight();
  n = sentCount();
  g_exp.command(0x65, 3.0f); runFor(200);
  CHECK(sentCount() == n && g_exp.q.empty(), "out of flight: nothing sent, ACKed");
  Wire1.detach(ADDR_EXPANSION);
}

// The master options (0.20.0): the opcodes 0x67-0x77 and the 0xB6 frame.
static void dapReset() { DapSet a, c; dapDefaults(a, c); dapSelect(0); for (int i = 0; i < DAP_FIELDS; i++) { dapSet(0, i, a.v[i]); dapSet(1, i, c.v[i]); } }
static float frameF(const std::vector<uint8_t> &f, int o) { float v; memcpy(&v, &f[o], 4); return v; }
static void testOptions(Bench &b) {
  printf("expansion: DAP, POINTING and FINISH opcodes, the 0xB6 frame (0.20.0)\n");
  g_attach = true; g_exp = ExpansionSim();
  powerOnBoot(b, 1, preset);
  dapReset();
  enterFlight(); fly(300);
  const auto *f = g_exp.last(SYNC_OPTIONS);
  CHECK(f && f->size() == OPTIONS_LEN && g_exp.count(SYNC_OPTIONS, OPTIONS_LEN) >= 3, "0xB6 every cycle, 52 bytes");
  if (f) CHECK((*f)[1] == 0x04 && frameF(*f, 20) == 100.0f && frameF(*f, 24) == 10.0f && frameF(*f, 36) == 40.0f && frameF(*f, 48) == 15.0f,
               "flags: ROLL FREE only; set A at 20, set B at 36");
  g_exp.command(0x68, 1.0f); fly(150);
  CHECK(dapInUse() == 1 && ((*g_exp.last(SYNC_OPTIONS))[1] & 0x01), "0x68 1: DAP B, flag bit 0");
  g_exp.command(0x72, 2.5f); g_exp.command(0x77, 20.0f); fly(200);
  CHECK(dapGet(0, DAP_MAXG) == 2.5f && dapGet(1, DAP_BANK) == 20.0f && frameF(*g_exp.last(SYNC_OPTIONS), 28) == 2.5f,
        "0x72 A MAX-G 2.5, 0x77 B BANK 20, in the frame");
  int n = g_exp.acked;
  g_exp.command(0x70, 5.0f); fly(150);
  CHECK(dapGet(0, DAP_AUTH) == 100.0f && g_exp.acked == n + 1, "0x70 5 %%: out of range, refused, ACKed");
  g_exp.command(0x6B, 20.0f); g_exp.command(0x6C, 45.0f); g_exp.command(0x6D, 0.0f); fly(200);
  f = g_exp.last(SYNC_OPTIONS);
  CHECK(frameF(*f, 4) == 20.0f && frameF(*f, 8) == 45.0f && frameF(*f, 12) == 0.0f && !((*f)[1] & 0x04), "0x6B-0x6D: pitch, hdg, roll in the frame");
  b.m(MOD_FUNCTION).release(SG1_AP); runFor(100);   // A/P INHIB
  g_exp.command(0x6A, 1.0f); fly(150);
  CHECK(!g_panel.apArm && !ptEngaged(), "0x6A 1 under A/P INHIB: refused");
  b.m(MOD_FUNCTION).press(SG1_AP); runFor(100);
  g_exp.command(0x6A, 1.0f); fly(150);
  f = g_exp.last(SYNC_OPTIONS);
  CHECK(ptEngaged() && ((*f)[1] & 0x02), "0x6A 1: POINT engaged, flag bit 1");
  const auto *sm = g_exp.last(0xAA);
  CHECK(sm && ((*sm)[4] & 0x80), "summary byte 4 bit 7: POINT");
  g_exp.command(0x6E, 0.0f); fly(150);
  CHECK(fabsf(frameF(*g_exp.last(SYNC_OPTIONS), 4) - 2.0f) < 0.5f, "0x6E NOW: the pitch now (2 deg)");
  g_exp.command(0x6A, 0.0f); fly(150);
  CHECK(!ptEngaged() && !((*g_exp.last(SYNC_OPTIONS))[1] & 0x02), "0x6A 0: off");
  n = g_exp.acked;
  g_exp.command(0x67, 1.0f); fly(150);
  CHECK(g_exp.acked == n + 1 && !bpGetStatus().finishOffered && bpGetStatus().reason == HP_REASON_REFUSED, "0x67 with nothing offered: refused, ACKed");
  b.rig.id2.command(0x68, 0.0f); fly(150);
  CHECK(dapInUse() == 1, "Information Display 2 cannot send them");
  dapReset();
  leaveFlight();
  Wire1.detach(ADDR_EXPANSION);
}

void runStage9() {
  Bench b;
  testAbsent(b);
  testLink(b);
  testPanelState(b);
  testVerbs(b);
  testOptions(b);
}

#else   // KCM_EXPANSION 0: nothing of the link is built

static void preset(Bench &) { Wire1.log.clear(); }

void runStage9() {
  Bench b;
  printf("expansion: not built (KCM_EXPANSION 0)\n");
  powerOnBoot(b, 1, preset);
  CHECK(b.rig.si.shows("EXPANSION NOT BUILT") && b.rig.si.sevOf("EXPANSION NOT BUILT") == 0,
        "boot line EXPANSION NOT BUILT, as information");
  CHECK(!Wire1.begun && Wire1.log.empty(), "Wire1 never started");
  runFor(6000);
  CHECK(Wire1.log.empty() && !extStatus().present && !g_master.expansionPresent, "no probe, no frames");
  Serial.out.clear();
  consoleExec("ext");
  CHECK(Serial.out.find("not built") != std::string::npos, "the ext command says it is not built");
}

#endif
