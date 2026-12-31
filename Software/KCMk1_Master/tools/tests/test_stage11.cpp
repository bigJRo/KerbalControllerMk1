// Stage 11 selftest: the master options of 0.20.0 (Expansion_Master_Options_Design.md):
// DAP A and B (their defaults, ranges, what they set in the autopilots, EEPROM), and
// POINTING (the hold, the slew at the DAP's RATE, roll FREE, NOW, the drops). FINISH and
// the flameout check fly in stage 10's orbit simulator; the opcodes and the 0xB6 frame in
// stage 9.
#include "harness.h"
#include "dap.h"
#include "point_autopilot.h"
#include "ascent_autopilot.h"
#include "hold_autopilot.h"
#include "control_links.h"
#include "attitude_controller.h"
#include <EEPROM.h>
#include <math.h>

static const uint32_t SG1_AP = 1u << 21, SG1_ENGINE = 1u << 22;
static void preset(Bench &b) { b.m(MOD_FUNCTION).state = SG1_AP | SG1_ENGINE; }

static void testDap(Bench &b) {
  printf("DAP: A and B, their defaults, ranges and EEPROM (0.20.0)\n");
  stubEepromReset();
  powerOnBoot(b, 1, preset);
  CHECK(dapInUse() == 0 && dapAuth() == 1.0f && dapRate() == 10.0f && dapMaxG() == 0.0f && dapBank() == 30.0f,
        "blank EEPROM: A in use, A = 100 %%, 10 deg/s, MAX-G off, 30 deg (the values before 0.20.0)");
  CHECK(dapGet(1, DAP_AUTH) == 40.0f && dapGet(1, DAP_RATE) == 2.0f && dapGet(1, DAP_MAXG) == 3.0f && dapGet(1, DAP_BANK) == 15.0f,
        "B = 40 %%, 2 deg/s, 3 g, 15 deg");
  CHECK(apGetConfig().maxG == 0.0f && hpGetConfig().bankMax == 30.0f, "the ascent's MAX-G and the bank limit from A");
  CHECK(!dapSet(0, DAP_AUTH, 5.0f) && !dapSet(0, DAP_RATE, 25.0f) && !dapSet(1, DAP_BANK, 61.0f) && !dapSet(2, DAP_AUTH, 50.0f),
        "out of range, or no such set: refused");
  CHECK(dapSelect(1) && dapInUse() == 1 && fabsf(dapAuth() - 0.4f) < 1e-6f && apGetConfig().maxG == 3.0f && hpGetConfig().bankMax == 15.0f,
        "B selected: AUTH 0.4, the ascent's MAX-G 3, bank 15");
  CHECK(apSetMaxG(4.5f) && dapGet(1, DAP_MAXG) == 4.5f && dapGet(0, DAP_MAXG) == 0.0f, "OPS 11's MAX-G sets the set in use (B), not A");
  CHECK(dapSet(0, DAP_BANK, 45.0f) && hpGetConfig().bankMax == 15.0f, "A's bank changed while B is in use: the autopilot keeps B's");
  uint32_t w = stubEepromWrites();
  runFor(1500);
  CHECK(stubEepromWrites() == w, "nothing written within 2 s of the last change");
  runFor(700);
  CHECK(stubEepromWrites() > w && EEPROM.read(64) == 'D' && EEPROM.read(65) == 'P' && EEPROM.read(67) == 1, "written 2 s after: block at 64, B in use");
  powerOnBoot(b, 1, preset);
  CHECK(dapInUse() == 1 && dapGet(1, DAP_MAXG) == 4.5f && dapGet(0, DAP_BANK) == 45.0f && apGetConfig().maxG == 4.5f,
        "after a restart: B in use, the values kept");
  EEPROM.write(64 + 10, EEPROM.read(64 + 10) ^ 0x55);
  powerOnBoot(b, 1, preset);
  CHECK(dapInUse() == 0 && dapGet(0, DAP_BANK) == 30.0f, "a bad checksum: the defaults");
  Serial.out.clear();
  consoleExec("dap B AUTH 60");
  CHECK(dapGet(1, DAP_AUTH) == 60.0f && serialHas("DAP B") && serialHas("AUTH 60"), "console: dap B AUTH 60");
  consoleExec("dap b");
  CHECK(dapInUse() == 1, "console: dap b selects B");
  dapSelect(0); dapSet(1, DAP_AUTH, 40.0f); runFor(2100);
}

/***************************************************************************************
   POINTING against a simple vessel: the rotation command turns it at up to 40 deg/s
   per axis at full deflection, in the navball frame.
****************************************************************************************/
struct AttSim {
  float hdg = 90, pitch = 0, roll = 0;
  float p = 0, y = 0, r = 0;
  bool sasOn = true;
  void send() {
    vesselPointingMessage m = { hdg, pitch, roll, hdg, pitch, hdg, pitch };
    inbound(ROTATION_DATA_MESSAGE, &m, sizeof m);
    flightStatusMessage fs = {}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT; fs.vesselSituation = 32; fs.vesselType = 2;
    inbound(FLIGHT_STATUS_MESSAGE, &fs, sizeof fs);
  }
  void read(float h) {
    auto i16 = [](const SimpitSent &x, int o) { return (int16_t)(x.b[o] | x.b[o + 1] << 8) / 32767.0f; };
    for (auto &x : stubSimpit().sent) {
      if (x.type == ROTATION_MESSAGE && x.b.size() >= 6) { p = i16(x, 0); r = i16(x, 2); y = i16(x, 4); }
      if (x.type == AGDEACTIVATE_MESSAGE && !x.b.empty() && (x.b[0] & SAS_ACTION)) sasOn = false;
      if (x.type == AGACTIVATE_MESSAGE && !x.b.empty() && (x.b[0] & SAS_ACTION)) sasOn = true;
    }
    stubSimpit().sent.clear();
    if (sasOn) return;
    pitch += 40.0f * p * h; if (pitch > 89.5f) pitch = 89.5f; if (pitch < -89.5f) pitch = -89.5f;
    hdg = fmodf(hdg + 40.0f * y * h / fmaxf(0.05f, cosf(pitch * 0.0174533f)) + 360.0f, 360.0f);
    roll += 40.0f * r * h; if (roll > 180) roll -= 360; if (roll < -180) roll += 360;
  }
  void fly(float secs) { for (float t = 0; t < secs; t += 0.05f) { send(); runFor(50); read(0.05f); } }
};

static float nose(const AttSim &s, float th, float tp) {
  auto v = [](float h, float p, float o[3]) { float a = p * 0.0174533f, b = h * 0.0174533f; o[0] = cosf(a) * cosf(b); o[1] = cosf(a) * sinf(b); o[2] = sinf(a); };
  float a[3], c[3]; v(s.hdg, s.pitch, a); v(th, tp, c);
  float d = a[0] * c[0] + a[1] * c[1] + a[2] * c[2]; d = fmaxf(-1.0f, fminf(1.0f, d));
  return acosf(d) * 57.29578f;
}

static void testPoint(Bench &b) {
  printf("POINTING: hold, the slew at the DAP's RATE, roll FREE, NOW, the drops (0.20.0)\n");
  powerOnBoot(b, 1, preset);
  enterFlight();
  AttSim s; s.hdg = 90; s.pitch = 10; s.roll = 0;
  s.fly(0.5);
  CHECK(!ptEngaged() && ptGetStatus().rollFree, "off at boot, ROLL FREE");
  CHECK(ptEngage(true) && ptEngaged(), "engaged with nothing keyed ...");
  PointStatus p = ptGetStatus();
  CHECK(fabsf(p.pitch - 10.0f) < 0.5f && fabsf(p.heading - 90.0f) < 0.5f, "... it holds where it is (pitch %.1f hdg %.1f)", p.pitch, p.heading);
  s.fly(0.3);
  CHECK(!s.sasOn && arbAttitudeOwner() == AP_OWNER_POINT, "SAS off, the attitude its own");
  CHECK(ptSetPitch(40.0f) && ptSetHeading(180.0f) && ptSetRoll(30.0f), "targets: pitch 40, hdg 180, roll 30");
  float e0 = nose(s, 180, 40);
  s.fly(3.0f);
  float e3 = nose(s, 180, 40);
  CHECK(e0 - e3 > 20.0f && e0 - e3 < 36.0f, "DAP A: it turns at about RATE 10 deg/s (%.1f deg in 3 s)", e0 - e3);
  s.fly(12.0f);
  p = ptGetStatus();
  CHECK(nose(s, 180, 40) < 1.5f && fabsf(s.roll - 30.0f) < 2.0f && p.error < 2.0f,
        "on target: nose %.2f deg off, roll %.1f, error %.2f", nose(s, 180, 40), s.roll, p.error);
  dapSelect(1);
  ptSetHeading(220.0f);
  float a0 = nose(s, 220, 40);
  s.fly(3.0f);
  float a3 = nose(s, 220, 40);
  CHECK(a0 - a3 > 3.0f && a0 - a3 < 8.0f, "DAP B: about RATE 2 deg/s (%.1f deg in 3 s)", a0 - a3);
  dapSelect(0);
  s.fly(10.0f);
  CHECK(ptSetRoll(PT_ROLL_FREE) && ptGetStatus().rollFree, "ROLL FREE");
  s.fly(0.5f);
  CHECK(fabsf(s.r) < 1e-3f, "roll free: no roll command");
  ptSetPitch(0.0f); s.fly(1.0f);
  ptNow();
  p = ptGetStatus();
  CHECK(fabsf(p.pitch - s.pitch) < 0.5f && fabsf(p.heading - s.hdg) < 0.5f, "NOW: the targets take the present attitude");

  // The drops
  arbAllOffReason(HP_REASON_AP_DISC);
  CHECK(!ptEngaged() && ptGetStatus().reason == HP_REASON_AP_DISC, "the A/P disconnect drops it, reason A/P DISC");
  s.fly(0.3f);
  CHECK(s.sasOn && arbAttitudeOwner() == AP_OWNER_NONE, "SAS back on, the attitude free");
  ptEngage(true); s.fly(0.3f);
  arbTakeAttitude(AP_OWNER_HOLD);
  CHECK(!ptEngaged() && ptGetStatus().reason == HP_REASON_OTHER_AP, "another autopilot takes the attitude: OTHER AP");
  arbReleaseAttitude(AP_OWNER_HOLD);
  ptEngage(true); s.fly(0.3f);
  for (int i = 0; i < 60; i++) runFor(50);         // no attitude for 3 s
  CHECK(!ptEngaged() && ptGetStatus().reason == HP_REASON_TELEMETRY, "no attitude for 2 s: TELEMETRY");
  CHECK(!ptSetPitch(95.0f) && !ptSetRoll(-181.0f) && !ptSetHeading(361.0f), "out of range: refused");
  s.fly(0.3f);
  ptEngage(true); s.fly(0.3f);
  leaveFlight();
  CHECK(!ptEngaged(), "leaving flight drops it");
  Serial.out.clear();
  consoleExec("point");
  CHECK(serialHas("POINT off"), "console: point STATUS");
}

void runStage11() {
  Bench b;
  testDap(b);
  testPoint(b);
}
