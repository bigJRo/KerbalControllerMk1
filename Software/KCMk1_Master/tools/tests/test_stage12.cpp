// Stage 12 selftest: AUTO CHUTE and AUTO GEAR (0.21.0, expansion spec E-39,
// Expansion_Autopilot_Modes.md §4): a capsule falling through the chute envelope, the
// drogue and the main each once through the Vehicle Control's state machines, CHUTE SAFE,
// a chute already out, the gear below GEAR AT with SWITCH ERR looking away from GEAR, the
// disarms, both beside DESC, the opcodes and the landing frame's byte 7 and floats.
#include "harness.h"
#include "landing_options.h"
#include "landing_autopilot.h"
#include "infodisp_link.h"
#include "switches.h"
#include "flight_rules.h"
#include <math.h>

static const uint32_t SG1_AP = 1u << 21, SG1_ENGINE = 1u << 22;
static const uint32_t SG2_CHUTE = 1u << 16, SG2_GEAR = 1u << 17;
static uint32_t g_sg2;
static void preset(Bench &b) { b.m(MOD_FUNCTION).state = SG1_AP | SG1_ENGINE; b.m(MOD_VEHICLE).state = g_sg2; }

static int sentCag(byte type, int n) {
  int c = 0;
  for (auto &s : stubSimpit().sent) if (s.type == type && !s.b.empty() && s.b[0] == n) c++;
  return c;
}
static int sentAg(byte type, uint8_t action) {
  int n = 0;
  for (auto &s : stubSimpit().sent) if (s.type == type && s.b.size() == 1 && s.b[0] == action) n++;
  return n;
}
static void actions(uint8_t a) { byte m = a; inbound(ACTIONSTATUS_MESSAGE, &m, 1); }
static void cags(std::initializer_list<int> on) {
  uint8_t st[32] = { 0 };
  for (int n : on) st[n / 8] |= (uint8_t)(1u << (n % 8));
  inbound(CAGSTATUS_MESSAGE, st, 32);
}

// One telemetry step: radar altitude, surface speed, vertical speed, air density, situation.
static void fall(float radar, float v, float vs, float rho = 1.2f, uint8_t sit = 8 /* FLYING */) {
  altitudeMessage a = { radar + 50.0f, radar };            inbound(ALTITUDE_MESSAGE, &a, sizeof a);
  velocityMessage w = { v + 100.0f, v, vs };               inbound(VELOCITY_MESSAGE, &w, sizeof w);
  atmoConditionsMessage c = {}; c.atmoCharacteristics = (byte)(rho > 0 ? HAS_ATMOSPHERE | IS_IN_ATMOSPHERE : HAS_ATMOSPHERE);
  c.airDensity = rho;                                      inbound(ATMO_CONDITIONS_MESSAGE, &c, sizeof c);
  flightStatusMessage fs = {}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT; fs.vesselSituation = sit; fs.vesselType = 2;
  inbound(FLIGHT_STATUS_MESSAGE, &fs, sizeof fs);
  runFor(50);
}
static float speedAtQ(float q, float rho) { return sqrtf(2.0f * q / rho); }

static void bootFly(Bench &b, uint32_t sg2) {
  g_sg2 = sg2;
  powerOnBoot(b, 1, preset);
  enterFlight();
  actions(0); cags({}); runFor(100);
  stubSimpit().sent.clear();
}

static void testChute(Bench &b) {
  printf("AUTO CHUTE (0.21.0, E-39)\n");
  bootFly(b, SG2_CHUTE);
  CHECK(!loAnyArmed() && loMainAt() == 1000.0f && loGearAt() == 200.0f, "power-up: neither armed, MAIN AT 1000 m, GEAR AT 200 m");
  CHECK(!loSetMainAt(50) && !loSetMainAt(6000) && !loSetGearAt(10) && !loSetGearAt(2500), "heights out of range: refused");
  idlApply(0x56, 800.0f); idlApply(0x54, 1.0f);
  CHECK(loMainAt() == 800.0f && (loFlags() & LO_CHUTE_ARMED), "0x56 800, 0x54 1: armed, MAIN AT 800");
  const float rho = 1.2f, vRed = speedAtQ(KCM_CHUTE_DROGUE_MAX_Q, rho) + 20, vYel = speedAtQ(KCM_CHUTE_DROGUE_MAX_Q, rho) - 20,
              vGrn = speedAtQ(KCM_CHUTE_MAIN_MAX_Q, rho) - 10;
  fall(9000, vRed, -vRed * 0.7f, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 23) == 0 && sentCag(CAGACTIVATE_MESSAGE, 21) == 0, "above the drogue's q: nothing");
  fall(8000, vYel, -vYel * 0.7f, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 23) == 1 && sentCag(CAGACTIVATE_MESSAGE, 21) == 0 && (loFlags() & LO_DROGUE_FIRED),
        "within the drogue's limit: the drogue (CAG 23), not the main");
  cags({ 23 });
  fall(3000, vGrn, -vGrn, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 21) == 0, "safe for the main but above MAIN AT: no main");
  fall(900, vGrn, -vGrn, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 21) == 0, "900 m: still above 800");
  fall(790, vGrn, -vGrn, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 21) == 1 && sentCag(CAGACTIVATE_MESSAGE, 23) == 1, "below MAIN AT and GREEN: the main (CAG 21), once each");
  CHECK(!(loFlags() & LO_CHUTE_ARMED) && (loFlags() & (LO_DROGUE_FIRED | LO_MAIN_FIRED)) == (LO_DROGUE_FIRED | LO_MAIN_FIRED),
        "then disarmed: DONE (both fired)");
  cags({ 21, 23 });
  fall(500, 8, -8, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 21) == 1, "nothing more");

  printf("AUTO CHUTE: CHUTE SAFE, a chute already out, a drogue too fast at the main's height\n");
  bootFly(b, 0);                                   // CHUTE SAFE
  loArmChute(true);
  fall(2000, 100, -100, rho);
  CHECK((loFlags() & LO_CHUTE_SAFE) && sentCag(CAGACTIVATE_MESSAGE, 23) == 0, "CHUTE SAFE: armed, waiting, nothing sent");
  ModuleSim &v = b.m(MOD_VEHICLE);
  v.press(SG2_CHUTE); runFor(150);
  fall(1900, 100, -100, rho);
  CHECK(!(loFlags() & LO_CHUTE_SAFE) && sentCag(CAGACTIVATE_MESSAGE, 23) == 1, "CHUTE to ARM: the drogue goes");
  bootFly(b, SG2_CHUTE);
  cags({ 21 });                                    // the main already deployed by hand
  loArmChute(true);
  fall(500, 50, -50, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 21) == 0 && sentCag(CAGACTIVATE_MESSAGE, 22) == 0 && !(loFlags() & LO_CHUTE_ARMED),
        "a main already out: left alone (not cut), DONE");
  bootFly(b, SG2_CHUTE);
  loArmChute(true);
  fall(500, vYel, -vYel, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 23) == 1 && sentCag(CAGACTIVATE_MESSAGE, 21) == 0, "below MAIN AT but only YELLOW: the drogue alone");
  fall(450, 300, -10, rho);
  fall(440, 300, 2, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 21) == 0, "climbing: nothing");
  fall(430, vGrn, -20, rho);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 21) == 1, "GREEN and descending: the main");
}

static void testGear(Bench &b) {
  printf("AUTO GEAR (0.21.0, E-39)\n");
  bootFly(b, SG2_CHUTE);                           // GEAR switch UP
  idlApply(0x57, 150.0f); idlApply(0x55, 1.0f);
  CHECK(loGearAt() == 150.0f && (loFlags() & LO_GEAR_ARMED), "0x57 150, 0x55 1: armed");
  fall(400, 20, -6);
  fall(160, 20, -6);
  CHECK(sentAg(AGACTIVATE_MESSAGE, GEAR_ACTION) == 0, "above GEAR AT: nothing");
  fall(140, 20, -0.5f);
  CHECK(sentAg(AGACTIVATE_MESSAGE, GEAR_ACTION) == 0, "below, sinking at 0.5 m/s: nothing");
  fall(130, 20, -3);
  CHECK(sentAg(AGACTIVATE_MESSAGE, GEAR_ACTION) == 1 && !(loFlags() & LO_GEAR_ARMED) && (loFlags() & LO_GEAR_FIRED),
        "below 150 m sinking at 3 m/s: gear down once, DONE");
  actions(GEAR_ACTION);
  for (int i = 0; i < 30; i++) fall(120 - i, 20, -3);
  CHECK(!switchErr(SW_GEAR) && !g_panel.switchErr && sentAg(AGACTIVATE_MESSAGE, GEAR_ACTION) == 1,
        "the switch says UP, the gear is down: no SWITCH ERR (the exception), nothing more");
  ModuleSim &v = b.m(MOD_VEHICLE);
  v.press(SG2_GEAR); runFor(100);
  v.release(SG2_GEAR); runFor(20);
  actions(0); runFor(1200);
  CHECK(!switchErr(SW_GEAR), "set DOWN and back UP (the gear followed): they agree");
  actions(GEAR_ACTION); runFor(1200);
  CHECK(switchErr(SW_GEAR), "the switch set DOWN ended the exception: UP with the gear down is SWITCH ERR again");

  printf("AUTO GEAR: gear already down, the gear raised another way\n");
  bootFly(b, SG2_CHUTE | SG2_GEAR);
  actions(GEAR_ACTION);
  loArmGear(true);
  fall(100, 10, -4);
  CHECK(sentAg(AGACTIVATE_MESSAGE, GEAR_ACTION) == 0 && (loFlags() & LO_GEAR_FIRED), "already down: nothing sent, DONE");
  bootFly(b, SG2_CHUTE);
  loArmGear(true);
  fall(100, 10, -4);
  actions(GEAR_ACTION); runFor(1200);
  CHECK(!switchErr(SW_GEAR), "lowered by AUTO GEAR: excepted");
  actions(0); runFor(100);
  actions(GEAR_ACTION); runFor(1200);
  CHECK(switchErr(SW_GEAR), "raised another way: the exception ends, a gear down again with the switch UP is an error");
}

static void testDisarm(Bench &b) {
  printf("AUTO CHUTE / GEAR: disarming, beside DESC, the frame\n");
  bootFly(b, SG2_CHUTE);
  loArmChute(true); loArmGear(true);
  fall(3000, 300, -50);
  fall(5, 3, -3, 1.2f, KSP_SIT_LANDED);
  CHECK(!loAnyArmed(), "touchdown: both disarmed");
  loArmChute(true); runFor(100);
  CHECK(loAnyArmed(), "armed on the ground (a hop from the pad): kept until a touchdown");
  fall(100, 10, -1);
  b.m(MOD_FUNCTION).release(SG1_AP); runFor(150);
  CHECK(!loAnyArmed(), "A/P INHIB: disarmed");
  idlApply(0x54, 1.0f);
  CHECK(!loAnyArmed(), "and refused while A/P INHIB");
  b.m(MOD_FUNCTION).press(SG1_AP); runFor(150);
  loArmChute(true); loArmGear(true);
  idlApply(0x12, 0.0f);
  CHECK(!loAnyArmed(), "HOLD_AP_OFF: disarmed");
  loArmGear(true);
  byte vc = 1; inbound(VESSEL_CHANGE_MESSAGE, &vc, 1); runFor(20);
  CHECK(!loAnyArmed() && loFlags() == 0, "a vessel change: disarmed, nothing fired");
  loArmChute(true);
  leaveFlight(); runFor(100);
  CHECK(!loAnyArmed(), "leaving flight: disarmed");
  enterFlight(); actions(0); cags({}); runFor(100);

  fall(3000, 120, -60);
  CHECK(lpEngage(LP_MODE_DESC, true) && lpAnyEngaged(), "DESC engaged");
  idlApply(0x54, 1.0f); idlApply(0x55, 1.0f); idlApply(0x56, 1200.0f); runFor(100);
  CHECK(lpAnyEngaged() && loAnyArmed(), "arming the options leaves DESC engaged (they fly nothing)");
  uint8_t f[IDL_FRAME_MAX];
  uint8_t n = idlBuildFrame(0xA9, f);
  float mainAt, gearAt; memcpy(&mainAt, f + 44, 4); memcpy(&gearAt, f + 48, 4);
  CHECK(n == 64 && f[7] == (LO_CHUTE_ARMED | LO_DROGUE_FIRED | LO_GEAR_ARMED) && mainAt == 1200.0f && gearAt == 200.0f,
        "landing frame: 64 bytes (52 in 0.21.0), byte 7 both armed and the drogue out, MAIN AT and GEAR AT in floats 9 and 10");
  b.rig.id2.cmds.clear(); runFor(300);
  const auto *ld = b.rig.id2.lastFrame(0xA9);
  CHECK(ld && ld->size() == 44 && (*ld)[7] == (LO_CHUTE_ARMED | LO_DROGUE_FIRED | LO_GEAR_ARMED), "Information Display 2 gets the first 44, byte 7 included");
  lpEngage(LP_MODE_DESC, false); runFor(300);
  b.rig.id2.cmds.clear(); runFor(300);
  CHECK(b.rig.id2.lastFrame(0xA9) != nullptr, "with only the options armed, the landing frame still goes (for the banner)");
  fall(700, 40, -40);
  CHECK(sentCag(CAGACTIVATE_MESSAGE, 21) >= 1, "and they still fire with nothing engaged");
  loDisarmAll();
  CHECK(frChuteEnvelope(true, 1.2f, speedAtQ(KCM_CHUTE_MAIN_MAX_Q, 1.2f) - 1) == FR_CHUTE_GREEN &&
        frChuteEnvelope(true, 1.2f, speedAtQ(KCM_CHUTE_DROGUE_MAX_Q, 1.2f) + 1) == FR_CHUTE_RED &&
        frChuteEnvelope(false, 1.2f, 10) == FR_CHUTE_OFF, "flight_rules.h: the envelope");
}

void runStage12() {
  Bench b;
  testChute(b);
  testGear(b);
  testDisarm(b);
}
