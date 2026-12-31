// Stage 16 selftest: the spaceplane ascent (0.25.0, expansion spec E-45;
// Expansion_Autopilot_Modes.md §7). The telemetry is scripted phase by phase: ARM refused in
// the air; TAKEOFF's roll, VR and the gear; CLIMB turning onto the launch azimuth above 500 m;
// SPEED RUN's q law, its floor and the heat guard; the fade with gravity's share removed;
// SW SPEED; SWITCH firing ENGINE AG then INTAKE AG 0.5 s later; NO THRUST; ENGINE AG OFF;
// ZOOM to the prograde and COAST; the loop hand-over at 5 and 2 kPa, one way; the aborts;
// the opcodes 0x07-0x0F and the frames.
#include "harness.h"
#include "ascent_autopilot.h"
#include "hold_autopilot.h"
#include "infodisp_link.h"
#include "ksp_frame.h"
#include <math.h>

static const uint32_t SG1_AP = 1u << 21, SG1_ENGINE = 1u << 22;
static void preset(Bench &b) { b.m(MOD_FUNCTION).state = SG1_AP | SG1_ENGINE; }

struct Sp {
  float radar = 0, alt = 70, v = 0, vs = 0, hdg = 90, pitch = 2, roll = 0, rho = 1.2f, ap = 0, pe = -600000;
  uint8_t sit = 1, skin = 20;     // LANDED; skin %
  bool brakes = true, gear = true;
};
static Sp S;
static void send() {
  altitudeMessage a = { S.alt, S.radar };                      inbound(ALTITUDE_MESSAGE, &a, sizeof a);
  velocityMessage v = { S.v + 170.0f, S.v, S.vs };              inbound(VELOCITY_MESSAGE, &v, sizeof v);
  airspeedMessage s = { S.v, S.v / 340.0f, 1.0f };              inbound(AIRSPEED_MESSAGE, &s, sizeof s);
  float gam = S.v > 1 ? asinf(fminf(1.0f, S.vs / S.v)) / 0.0174532925f : 0;
  vesselPointingMessage p = { S.hdg, S.pitch, S.roll, S.hdg, gam - 2, S.hdg, gam }; inbound(ROTATION_DATA_MESSAGE, &p, sizeof p);
  atmoConditionsMessage c = {}; c.atmoCharacteristics = HAS_ATMOSPHERE | IS_IN_ATMOSPHERE; c.airDensity = S.rho;
  inbound(ATMO_CONDITIONS_MESSAGE, &c, sizeof c);
  apsidesMessage ap = { S.pe, S.ap };                           inbound(APSIDES_MESSAGE, &ap, sizeof ap);
  tempLimitMessage t = { 0, S.skin };                           inbound(TEMP_LIMIT_MESSAGE, &t, sizeof t);
  byte act = (S.brakes ? BRAKES_ACTION : 0) | (S.gear ? GEAR_ACTION : 0); inbound(ACTIONSTATUS_MESSAGE, &act, 1);
  flightStatusMessage fs = {}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT; fs.vesselSituation = S.sit; fs.vesselType = 7;
  inbound(FLIGHT_STATUS_MESSAGE, &fs, sizeof fs);
}
// `ms` of flight, the speed changing `acc` m/s per second
static void fly(uint32_t ms = 200, float acc = 0) { for (uint32_t t = 0; t < ms; t += 50) { S.v += acc * 0.05f; send(); runFor(50); } }
static bool near(float a, float b, float tol) { return fabsf(a - b) <= tol; }
static int sentCag(uint8_t g) {
  int n = 0; for (auto &x : stubSimpit().sent) if (x.type == CAGTOGGLE_MESSAGE && !x.b.empty() && x.b[0] == g) n++;
  return n;
}
static bool sentAction(uint8_t type, uint8_t bit) {
  for (auto &x : stubSimpit().sent) if (x.type == type && !x.b.empty() && (x.b[0] & bit)) return true;
  return false;
}
static AscentPhase ph() { return apGetPhase(); }

static void boot(Bench &b) {
  powerOnBoot(b, 1, preset);
  enterFlight();
  S = Sp();
  hpSetVr(60); hpSetRotate(10); hpSetGearUp(30);   // P82's, as stage 15 left them otherwise
  spSetEngineAg(1); spSetIntakeAg(0);
  fly(300);
}
// Straight to SPEED RUN at 12 km, 600 m/s
static void toRun() {
  S.sit = 8; S.radar = 12000; S.alt = 12000; S.v = 600; S.vs = 5; S.pitch = 3; S.gear = false; S.rho = 0.22f; fly(200);
  S.vs = 0; fly(4000);
}

static void testArm(Bench &b) {
  printf("Spaceplane: ARM and TAKEOFF\n");
  boot(b);
  S.sit = 8; S.radar = 200; fly();
  CHECK(!apArmSpaceplane(true) && !apIsArmed() && (spGetStatus().flags & SPF_AIRBORNE), "in the air: refused, AIRBORNE");
  S.sit = 1; S.radar = 0; fly();
  stubSimpit().sent.clear();
  CHECK(apArmSpaceplane(true) && ph() == AP_PHASE_TAKEOFF && apProfile() == AP_PROFILE_SPACEPLANE, "on the runway: TAKEOFF");
  CHECK((spGetStatus().flags & 0x07) == SPF_SPACEPLANE && !(spGetStatus().flags & SPF_AIRBORNE), "byte 3: SPACEPLANE, the aircraft loop");
  CHECK(sentAction(AGDEACTIVATE_MESSAGE, BRAKES_ACTION), "the brakes released");
  S.brakes = false;
  for (int i = 0; i < 20; i++) fly(250, 12);
  CHECK(ph() == AP_PHASE_TAKEOFF && near(thrCurrentThrottle(), 1.0f, 0.01f), "the roll at full throttle (%.0f m/s)", S.v);
  bool wheels = false; for (auto &x : stubSimpit().sent) if (x.type == WHEEL_MESSAGE) wheels = true;
  CHECK(wheels, "the wheels steered");
  S.v = 62; fly(1000);
  CHECK(apGetStatus().cmdPitch > 4.0f && apGetStatus().cmdPitch < 6.0f, "VR passed: rotating 3 deg/s (%.1f)", apGetStatus().cmdPitch);
  S.sit = 8; S.radar = 20; S.vs = 5; fly();
  CHECK(ph() == AP_PHASE_TAKEOFF, "20 m: still TAKEOFF");
  stubSimpit().sent.clear();
  S.radar = 40; fly();
  CHECK(ph() == AP_PHASE_CLIMB && sentAction(AGDEACTIVATE_MESSAGE, GEAR_ACTION), "GEAR UP 30 passed: the gear up, CLIMB");
  fly(5000);
  CHECK(near(apGetStatus().cmdPitch, 15, 0.01f) && near(apGetStatus().cmdHeading, 90, 0.01f), "CLIMB PITCH 15 on the runway heading");
  apDisarm();
  apSetTargetInclination(30); S.radar = 600; S.alt = 650; fly();
  S.sit = 1; S.radar = 0; S.v = 0; fly();
  apArmSpaceplane(true); S.brakes = false;
  S.sit = 8; S.radar = 600; S.alt = 650; S.v = 150; S.vs = 30; fly(400);
  // into CLIMB by the gear: then over 500 m, the azimuth for 30 deg
  CHECK(ph() == AP_PHASE_CLIMB && near(apGetStatus().cmdHeading, 60, 0.5f), "above 500 m: the launch azimuth (%.1f)", apGetStatus().cmdHeading);
  S.alt = 10001; fly();
  CHECK(ph() == AP_PHASE_SPEED_RUN, "RUN ALT 10000: SPEED RUN");
  apDisarm(); apSetTargetInclination(0);
  fly(1600);
}

static void testRun(Bench &b) {
  printf("Spaceplane: SPEED RUN\n");
  boot(b);
  apArmSpaceplane(true); S.brakes = false; toRun();
  S.alt = 10500; fly();
  CHECK(ph() == AP_PHASE_SPEED_RUN, "SPEED RUN");
  // q = 0.5 * 0.22 * 600^2 = 39.6 kPa ~ RUN Q 40: hold; then 60 kPa: climb
  CHECK(near(spGetStatus().vsCmd, -0.8f, 0.3f), "q 39.6 kPa, RUN Q 40: about level (V/S %.1f)", spGetStatus().vsCmd);
  S.rho = 0.333f; fly(500, 5);
  float hi = spGetStatus().vsCmd;
  S.rho = 0.11f; fly(500, 5);
  float lo = spGetStatus().vsCmd;
  CHECK(hi > 15 && lo < -15, "60 kPa climbs (V/S %.1f), 20 kPa descends (%.1f)", hi, lo);
  S.rho = 1.0f; fly(500, 5);
  CHECK(near(spGetStatus().vsCmd, 50, 0.01f), "the V/S command held to 50");
  S.alt = 9800; S.rho = 0.05f; fly(500, 5);
  CHECK(near(spGetStatus().vsCmd, 0, 0.01f), "under RUN ALT: the floor, V/S 0 (%.1f)", spGetStatus().vsCmd);
  S.alt = 10500; S.rho = 0.22f;
  S.skin = 85; fly(500, 5);
  float warm = spGetStatus().vsCmd;
  CHECK(warm > 45 && ph() == AP_PHASE_SPEED_RUN, "85 %% skin: +10 m/s per 1 %% over 80 (V/S %.1f)", warm);
  S.skin = 92; fly(2000, 5);
  CHECK(ph() == AP_PHASE_SPEED_RUN, "92 %% for 2 s: still SPEED RUN");
  fly(1200, 5);
  CHECK(ph() == AP_PHASE_ZOOM && (spGetStatus().flags & SPF_HEAT), "92 %% for 3 s: ZOOM, HEAT");
  apDisarm();
}

static void testSwitch(Bench &b) {
  printf("Spaceplane: the fade and SWITCH\n");
  boot(b);
  spSetEngineAg(3); spSetIntakeAg(4);
  apArmSpaceplane(true); S.brakes = false; toRun(); S.alt = 10500;
  fly(2000, 10);
  CHECK(ph() == AP_PHASE_SPEED_RUN && spGetStatus().accel > 8, "accelerating 10 m/s2 (%.1f): SPEED RUN", spGetStatus().accel);
  S.vs = 150; S.v = 600; fly(6000, 0.6f);     // a steep climb: 3 m/s2 of thrust less g sin(14.5) = 2.45: no fade
  CHECK(ph() == AP_PHASE_SPEED_RUN && spGetStatus().accel > 1.9f, "a steep climb at constant thrust is no fade (%.1f)", spGetStatus().accel);
  S.vs = 0; stubSimpit().sent.clear();
  fly(2500, 1.0f);
  CHECK(ph() == AP_PHASE_SPEED_RUN, "1 m/s2 for 2.5 s: not yet");
  fly(800, 1.0f);
  CHECK(ph() == AP_PHASE_SWITCH && sentCag(3) == 1 && sentCag(4) == 0, "under FADE 3 s: SWITCH, ENGINE AG 3 fired");
  fly(600, 1.0f);
  CHECK(sentCag(4) == 1, "INTAKE AG 4 0.5 s later");
  fly(1000, 6.0f);
  CHECK(ph() == AP_PHASE_ZOOM, "the rockets lit: ZOOM");
  apDisarm(); fly(100);
  // SW SPEED as the backstop; ENGINE AG OFF; NO THRUST
  spSetEngineAg(0); spSetIntakeAg(0);
  S = Sp(); fly(); apArmSpaceplane(true); S.brakes = false; toRun(); S.alt = 10500;
  stubSimpit().sent.clear();
  S.v = 1490; fly(1500, 8);
  CHECK(ph() == AP_PHASE_SWITCH && sentCag(0) + sentCag(1) + sentCag(3) == 0, "SW SPEED 1500 passed at 8 m/s2: SWITCH, OFF fires nothing");
  apDisarm(); fly(100);
  S = Sp(); fly(); apArmSpaceplane(true); S.brakes = false; toRun(); S.alt = 10500;
  fly(3000, 0);
  CHECK(ph() == AP_PHASE_SWITCH, "the jets faded: SWITCH");
  fly(5200, 0);
  CHECK(!apIsArmed() && (spGetStatus().flags & SPF_NO_THRUST), "no acceleration 5 s: NO THRUST, disarmed");
}

static void testZoom(Bench &b) {
  printf("Spaceplane: ZOOM, the loops, COAST\n");
  boot(b);
  apSetTargetAltitude(80000);
  apArmSpaceplane(true); S.brakes = false; toRun(); S.alt = 10500;
  S.v = 1490; fly(3500, 8);
  CHECK(ph() == AP_PHASE_ZOOM, "ZOOM");
  float p0 = apGetStatus().cmdPitch; fly(1000, 8);
  CHECK(near(apGetStatus().cmdPitch - p0, 2.0f, 0.3f), "up 2 deg/s (%.1f)", apGetStatus().cmdPitch - p0);
  CHECK((spGetStatus().flags & 0x06) == 0, "q %.0f kPa: the aircraft loop", spGetStatus().q / 1000);
  S.rho = 0.0035f; fly(100, 8);                       // q ~ 4 kPa
  CHECK(((spGetStatus().flags >> 1) & 3) == SP_LOOP_BLEND, "under 5 kPa: BLEND");
  fly(2000, 8);
  CHECK(((spGetStatus().flags >> 1) & 3) == SP_LOOP_BLEND, "2 s on: still BLEND");
  S.rho = 0.001f; fly(100, 8);
  CHECK(((spGetStatus().flags >> 1) & 3) == SP_LOOP_ROCKET, "under 2 kPa: ROCKET");
  S.rho = 0.02f; fly(500, 8);
  CHECK(((spGetStatus().flags >> 1) & 3) == SP_LOOP_ROCKET, "q back up: no return");
  S.vs = 800; S.v = 1700; S.rho = 0.0001f; fly(1000, 8);
  float pg = apGetStatus().cmdPitch;
  CHECK(near(pg, asinf(800.0f / S.v) / 0.0174532925f - 2, 1.5f), "at ZOOM 25: the prograde (%.1f)", pg);
  S.ap = 80001; fly();
  CHECK(ph() == AP_PHASE_COAST, "TGT Ap reached: COAST");
  apDisarm();
}

static void testAborts(Bench &b) {
  printf("Spaceplane: aborts\n");
  boot(b);
  apArmSpaceplane(true); fly(300); S.brakes = false;
  for (int i = 0; i < 4; i++) fly(250, 8);
  S.brakes = true; fly(100);
  CHECK(!apIsArmed() && (spGetStatus().flags & SPF_RTO) && thrOwner() == THR_OWNER_ASCENT && thrCurrentThrottle() < 0.01f,
        "the brakes in the roll: RTO, idle");
  fly(1600);
  CHECK(thrOwner() == THR_OWNER_NONE, "1.5 s on: the lever has it");
  S = Sp(); fly(); apArmSpaceplane(true); S.brakes = false; toRun(); S.alt = 10500; fly(500);
  apDisarm(); fly();
  HoldStatus h = hpGetStatus();
  CHECK(h.latMode == HP_LAT_ROLL && h.pitchMode == HP_PITCH_VS && near(h.vs, 0, 0.01f), "off on the aircraft loop: LVL");
  hpDisconnectAll(HP_REASON_PILOT); fly();
  S = Sp(); fly(); apArmSpaceplane(true); S.brakes = false; toRun(); S.alt = 10500;
  S.v = 1490; fly(2000, 8); S.rho = 0.0001f; fly(200, 8);
  stubSimpit().sent.clear();
  apDisarm(); fly();
  CHECK(!hpGetStatus().anyEngaged && sentAction(AGACTIVATE_MESSAGE, SAS_ACTION), "off on the rocket loop: the ascent's release, SAS on");
}

static void testLink(Bench &b) {
  printf("Spaceplane: opcodes and frames\n");
  boot(b);
  idlApply(0x07, 20); idlApply(0x08, 12000); idlApply(0x09, 50); idlApply(0x0A, 1.5f);
  idlApply(0x0B, 1700); idlApply(0x0C, 30); idlApply(0x0D, 5); idlApply(0x0E, 6);
  SpConfig &c = spGetConfig();
  CHECK(c.climbPitch == 20 && c.runAlt == 12000 && c.runQ == 50000 && c.fade == 1.5f && c.swSpeed == 1700 && c.zoom == 30
        && c.engineAg == 5 && c.intakeAg == 6, "0x07-0x0E: the settings");
  CHECK(!spSetClimb(40) && !spSetRunAlt(2000) && !spSetRunQ(90) && !spSetFade(6) && !spSetSwSpeed(500) && !spSetZoom(50)
        && !spSetEngineAg(11), "out of range: refused");
  idlApply(0x0F, 1); fly();
  CHECK(ph() == AP_PHASE_TAKEOFF, "0x0F 1: armed");
  uint8_t f[IDL_FRAME_MAX];
  uint8_t n = spBuildFrame(f);
  float climb, q; memcpy(&climb, f + 8, 4); memcpy(&q, f + 40, 4);
  CHECK(n == 46 && f[0] == 0xA1 && f[1] == 12 && f[2] == AP_PHASE_TAKEOFF && f[3] == SPF_SPACEPLANE && f[4] == 5 && f[5] == 6 && climb == 20,
        "0xA1 page 12: phase, flags, the groups, CLIMB 20");
  n = idlBuildFrame(0xA5, f);
  CHECK(n > 3 && f[2] == AP_PHASE_TAKEOFF && f[3] == SPF_SPACEPLANE, "the ascent frame: phase 7, byte 3 SPACEPLANE");
  idlApply(0x10, 1); fly();
  CHECK(apProfile() == AP_PROFILE_ROCKET && ph() == AP_PHASE_VERTICAL, "the rocket ARM takes over: P11 and P12 arm each other off");
  apDisarm();
  consoleExec("ap SP ZOOM 20");
  CHECK(spGetConfig().zoom == 20, "console: ap SP ZOOM 20");
}

void runStage16() {
  Bench b;
  testArm(b);
  testRun(b);
  testSwitch(b);
  testZoom(b);
  testAborts(b);
  testLink(b);
}
