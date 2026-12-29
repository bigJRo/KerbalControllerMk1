// Stage 15 selftest: TOGA and LAND (0.24.0, expansion spec E-35, E-34;
// Expansion_Autopilot_Modes.md §6, §8). The telemetry is scripted phase by phase and the
// checks read what the master does: TOGA's ROLL (full throttle, brakes off, the wheels),
// VR to ROTATE, lift-off to CLIMB, GEAR UP to the hand-over on P81's setpoints; the
// rejected takeoff (brakes, stall, A/P off) idling the throttle; the go-around from the
// air; LAND's runway from the threshold, the gear at 300 m, the 100 m check, UNSTABLE's
// go-around at 50 m, FLARE, ROLLOUT with the brakes after 2 s, DONE; the lost target;
// NOT LINED UP; the opcodes, the aircraft frame's byte 7 and the 0xA2 frame.
#include "harness.h"
#include "hold_autopilot.h"
#include "infodisp_link.h"
#include "ksp_frame.h"
#include "panels.h"
#include <math.h>

static const uint32_t SG1_AP = 1u << 21, SG1_ENGINE = 1u << 22;
static void preset(Bench &b) { b.m(MOD_FUNCTION).state = SG1_AP | SG1_ENGINE; }

struct Ac {                     // the aircraft and its target, as Simpit sends them
  float radar = 0, alt = 70, ias = 0, gs = 0, vs = 0, hdg = 90, pitch = 2, roll = 0;
  uint8_t sit = 1;              // LANDED
  bool  brakes = true, gear = true, atmo = true;
  bool  has = false; float tDist = 0, tHdg = 0, tPitch = 0;
};
static Ac A;
static void send() {
  altitudeMessage a = { A.alt, A.radar };                         inbound(ALTITUDE_MESSAGE, &a, sizeof a);
  velocityMessage v = { A.gs + 170.0f, A.gs, A.vs };               inbound(VELOCITY_MESSAGE, &v, sizeof v);
  airspeedMessage s = { A.ias, A.ias / 340.0f, 1.0f };             inbound(AIRSPEED_MESSAGE, &s, sizeof s);
  vesselPointingMessage p = { A.hdg, A.pitch, A.roll, A.hdg, 0, A.hdg, 0 }; inbound(ROTATION_DATA_MESSAGE, &p, sizeof p);
  atmoConditionsMessage c = {}; c.atmoCharacteristics = A.atmo ? (HAS_ATMOSPHERE | IS_IN_ATMOSPHERE) : 0; c.airDensity = 1.2f;
  inbound(ATMO_CONDITIONS_MESSAGE, &c, sizeof c);
  byte act = (A.brakes ? BRAKES_ACTION : 0) | (A.gear ? GEAR_ACTION : 0); inbound(ACTIONSTATUS_MESSAGE, &act, 1);
  flightStatusMessage fs = {}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT | (A.has ? FLIGHT_HAS_TARGET : 0);
  fs.vesselSituation = A.sit; fs.vesselType = 7;                   inbound(FLIGHT_STATUS_MESSAGE, &fs, sizeof fs);
  if (A.has) { targetMessage t = { A.tDist, 0, A.tHdg, A.tPitch, 0, 0 }; inbound(TARGETINFO_MESSAGE, &t, sizeof t); }
}
static void fly(uint32_t ms = 200) { for (uint32_t t = 0; t < ms; t += 50) { send(); runFor(50); } }
// The threshold `d` m away horizontally on bearing `brg`, `below` m lower
static void tgtAt(float d, float brg, float below) {
  A.has = true; A.tDist = sqrtf(d * d + below * below); A.tHdg = brg; A.tPitch = -atan2f(below, d) / 0.0174532925f;
}
static bool near(float a, float b, float tol) { return fabsf(a - b) <= tol; }
static bool sentAction(uint8_t type, uint8_t bit) {
  for (auto &x : stubSimpit().sent) if (x.type == type && !x.b.empty() && (x.b[0] & bit)) return true;
  return false;
}
static float sentThrottle() {
  float t = -1;
  for (auto &x : stubSimpit().sent) if (x.type == THROTTLE_MESSAGE && x.b.size() >= 2) t = (int16_t)(x.b[0] | x.b[1] << 8) / 32767.0f;
  return t;
}

static void boot(Bench &b) {
  powerOnBoot(b, 1, preset);
  enterFlight();
  A = Ac();
  fly(300);
}

static void testToga(Bench &b) {
  printf("TOGA: the takeoff\n");
  boot(b);
  A.gs = 8; fly();
  CHECK(!hpEngageToga(true) && hpGetStatus().reason == HP_REASON_REFUSED && hpTlStatus().toga == TG_OFF, "rolling at 8 m/s: refused");
  A.gs = 0; A.atmo = false; fly();
  CHECK(!hpEngageToga(true), "no atmosphere: refused");
  A.atmo = true; fly();
  hpEngage(HP_MODE_ALT, true); hpSetAlt(2000); hpSetHdg(45); hpSetIas(150); hpEngage(HP_MODE_ALT, false);
  stubSimpit().sent.clear();
  CHECK(hpEngageToga(true), "at rest on the runway, heading 91: engaged");
  fly(100);
  TlStatus t = hpTlStatus(); HoldStatus h = hpGetStatus();
  CHECK(t.toga == TG_ROLL && t.rwyHdg == 90 && h.pitchMode == HP_PITCH_ATT && h.latMode == HP_LAT_ROLL && h.thrMode == HP_THR_TOGA,
        "ROLL: the runway heading 90 (the heading at engage), ATT and ROLL held, the throttle TOGA");
  CHECK(sentAction(AGDEACTIVATE_MESSAGE, BRAKES_ACTION), "the brakes released");
  A.brakes = false;
  for (int i = 0; i < 20; i++) { A.ias += 1.5f; A.gs = A.ias; fly(250); }
  CHECK(near(sentThrottle(), 1.0f, 0.01f) && hpTlStatus().toga == TG_ROLL, "the throttle slewed to full (%.2f); 30 m/s, still ROLL", sentThrottle());
  bool wheels = false; for (auto &x : stubSimpit().sent) if (x.type == WHEEL_MESSAGE) wheels = true;
  CHECK(wheels, "the wheel steering sent");
  A.ias = 61; A.gs = 61; fly();
  CHECK(hpTlStatus().toga == TG_ROTATE, "VR 60 passed: ROTATE");
  fly(1000);
  h = hpGetStatus();
  CHECK(h.att > 4.0f && h.att < 6.0f, "ROTATE: the pitch setpoint up 3 deg/s from 2 (%.1f after 1 s)", h.att);
  fly(3000);
  CHECK(near(hpGetStatus().att, 10, 0.01f), "held at ROTATE 10");
  A.sit = 8; A.radar = 5; fly();
  CHECK(hpTlStatus().toga == TG_ROTATE, "flying, 5 m: still ROTATE");
  A.radar = 12; A.vs = 8; fly();
  t = hpTlStatus(); h = hpGetStatus();
  CHECK(t.toga == TG_CLIMB && h.pitchMode == HP_PITCH_VS && near(h.vs, 15, 0.01f) && h.latMode == HP_LAT_HDG && near(h.hdg, 90, 0.01f),
        "12 m: CLIMB, V/S 15 on HDG 90");
  stubSimpit().sent.clear();
  A.radar = 31; A.alt = 101; fly();
  t = hpTlStatus(); h = hpGetStatus();
  CHECK(sentAction(AGDEACTIVATE_MESSAGE, GEAR_ACTION), "GEAR UP 30 passed: the gear raised");
  CHECK(t.toga == TG_OFF && h.pitchMode == HP_PITCH_ALT && near(h.alt, 2000, 0.1f) && h.latMode == HP_LAT_HDG && near(h.hdg, 45, 0.1f)
        && h.thrMode == HP_THR_IAS && near(h.ias, 150, 0.1f), "the hand-over: ALT 2000, HDG 45, IAS 150 (P81's setpoints)");
  hpDisconnectAll(HP_REASON_PILOT);
}

static void testRto(Bench &b) {
  printf("TOGA: rejected takeoff, go-around\n");
  boot(b);
  hpEngageToga(true); A.brakes = false;
  for (int i = 0; i < 8; i++) { A.ias += 2; fly(250); }
  A.brakes = true; stubSimpit().sent.clear(); fly(100);
  HoldStatus h = hpGetStatus();
  CHECK(hpTlStatus().toga == TG_OFF && !h.anyEngaged && h.reason == HP_REASON_RTO, "the brakes in ROLL: RTO, everything off");
  CHECK(thrOwner() == THR_OWNER_HOLD && near(sentThrottle(), 0.0f, 0.01f), "the throttle held at idle (%.2f)", sentThrottle());
  fly(1600);
  CHECK(thrOwner() == THR_OWNER_NONE, "after 1.5 s: the lever has it");
  A.brakes = false; A.ias = 0; fly();
  hpEngageToga(true);
  for (int i = 0; i < 6; i++) { A.ias += 2; fly(250); }
  fly(5200);
  CHECK(hpGetStatus().reason == HP_REASON_RTO && hpTlStatus().toga == TG_OFF, "the IAS stalled 5 s short of VR: RTO");
  fly(1600);
  A.ias = 0; fly();
  hpEngageToga(true); fly();
  idlApply(0x12, 0.0f); fly();
  CHECK(hpGetStatus().reason == HP_REASON_RTO && thrOwner() == THR_OWNER_HOLD, "A/P OFF in ROLL: RTO, idle");
  fly(1600);
  // the go-around from the air: CLIMB on the heading at engage, full throttle
  A.sit = 8; A.radar = 80; A.alt = 150; A.ias = 70; A.hdg = 263; A.vs = -3; fly();
  CHECK(hpEngageToga(true), "in the air: engaged");
  fly();
  TlStatus t = hpTlStatus(); HoldStatus g = hpGetStatus();
  CHECK(t.toga == TG_CLIMB && g.pitchMode == HP_PITCH_VS && near(g.vs, 15, 0.01f) && near(g.hdg, 263, 0.01f) && g.thrMode == HP_THR_TOGA,
        "the go-around: CLIMB at V/S 15 on 263, TOGA thrust");
  A.radar = 120; A.vs = 10; fly();
  CHECK(hpTlStatus().toga == TG_OFF && hpGetStatus().pitchMode == HP_PITCH_ALT, "climbing past GEAR UP: the hand-over");
  hpEngage(HP_MODE_VS, true); fly();
  CHECK(hpGetStatus().pitchMode == HP_PITCH_VS, "a hold mode after: no TOGA in the way");
  hpDisconnectAll(HP_REASON_PILOT);
}

static void approach(float d, float brg) {       // on a 3 deg slope `d` m from the threshold
  A.sit = 8; A.gear = false; A.brakes = false; A.ias = 70; A.gs = 70; A.vs = -3.7f; A.pitch = 2;
  A.radar = d * tanf(3.0f * 0.0174533f); A.alt = A.radar + 70; A.hdg = brg;
  tgtAt(d, brg, A.radar);
}

static void testLand(Bench &b) {
  printf("LAND: the approach, flare and rollout\n");
  boot(b);
  approach(60000, 92); fly();
  CHECK(!hpEngageLand(true) && hpGetStatus().reason == HP_REASON_FAR, "60 km: refused, FAR");
  A.has = false; fly();
  CHECK(!hpEngageLand(true) && hpGetStatus().reason == HP_REASON_NO_TARGET, "no target: refused");
  approach(6000, 92); fly();
  hpSetIas(70);
  CHECK(hpEngageLand(true), "6 km out on 92: engaged");
  fly();
  TlStatus t = hpTlStatus(); HoldStatus h = hpGetStatus();
  CHECK(t.land == LD_APPROACH && t.rwyHdg == 90 && h.pitchMode == HP_PITCH_GS && h.latMode == HP_LAT_RWY && h.thrMode == HP_THR_IAS,
        "APPROACH: RWY HDG 90 (the bearing rounded), GS, the centreline, IAS");
  CHECK(near(t.along, -6000 * cosf(2 * 0.0174533f), 1) && near(t.cross, -6000 * sinf(2 * 0.0174533f), 1),
        "the runway: %.0f m along, %.0f m across (left)", t.along, t.cross);
  CHECK(!hpSetRwyHdg(130) && hpGetStatus().reason == HP_REASON_NOT_LINED_UP && hpTlStatus().rwyHdg == 90, "RWY HDG 130: NOT LINED UP, refused");
  CHECK(hpSetRwyHdg(100) && hpTlStatus().rwyHdg == 100 && hpSetRwyHdg(90), "RWY HDG 100: taken (8 deg off)");
  stubSimpit().sent.clear();
  approach(6000, 90); fly();
  CHECK(!sentAction(AGACTIVATE_MESSAGE, GEAR_ACTION), "314 m: no gear yet");
  approach(5600, 90); A.radar = 290; fly();
  CHECK(sentAction(AGACTIVATE_MESSAGE, GEAR_ACTION), "under 300 m: the gear lowered");
  A.gear = true;
  approach(1700, 90); A.gear = true; fly();
  CHECK(!hpTlStatus().unstable, "100 m, on the slope and the centreline, the gear down: stable");
  approach(800, 90); A.gear = true; fly();
  approach(280, 90); A.gear = true; A.radar = 14; fly();
  t = hpTlStatus(); h = hpGetStatus();
  CHECK(t.land == LD_FLARE && h.pitchMode == HP_PITCH_VS && h.latMode == HP_LAT_ROLL && h.thrMode == HP_THR_TOGA, "FLARE 15 passed: FLARE, V/S, wings level, idle");
  CHECK(h.vs < -1.0f && h.vs > -3.8f, "the sink between the approach's and SINK (%.2f)", h.vs);
  A.radar = 1; fly();
  CHECK(near(hpGetStatus().vs, -1.0f - (3.7f - 1.0f) / 15.0f, 0.02f), "1 m: nearly SINK (%.2f)", hpGetStatus().vs);
  stubSimpit().sent.clear();
  A.sit = 1; A.radar = 0; A.vs = 0; tgtAt(50, 270, 0); fly();
  t = hpTlStatus(); h = hpGetStatus();
  CHECK(t.land == LD_ROLLOUT && h.pitchMode == HP_PITCH_ATT && near(h.att, 0, 0.01f), "touchdown: ROLLOUT, the nose down");
  CHECK(!vehicleBrakeHeldBy(BRAKE_SRC_LAND), "the brakes not yet");
  fly(2100);
  CHECK(vehicleBrakeHeldBy(BRAKE_SRC_LAND) && sentAction(AGACTIVATE_MESSAGE, BRAKES_ACTION), "2 s after: the brakes (BRAKE_SRC_LAND)");
  A.gs = 0.5f; A.ias = 0.5f; fly();
  t = hpTlStatus(); h = hpGetStatus();
  CHECK(t.land == LD_DONE && !h.anyEngaged && h.reason == HP_REASON_LANDED && vehicleBrakeHeldBy(BRAKE_SRC_LAND), "stopped: DONE, LANDED, the brakes held");
  CHECK((hpTlByte() & 0x70) == (LD_DONE << 4), "byte 7: LAND DONE");
  vehicleBrakeHold(BRAKE_SRC_BUTTON, true); vehicleBrakeHold(BRAKE_SRC_BUTTON, false);
  CHECK(!vehicleBrakeHeldBy(BRAKE_SRC_LAND), "BRAKES pressed: the crew has them");
  hpEngageLand(false);
  CHECK(hpTlStatus().land == LD_OFF, "LAND off: cleared");
}

static void testUnstable(Bench &b) {
  printf("LAND: UNSTABLE, lost target\n");
  boot(b);
  approach(6000, 90); fly();
  hpSetIas(70); hpEngageLand(true); fly();
  approach(1900, 89); A.gear = true; A.radar = 95; fly();     // 33 m right of the centreline
  TlStatus t = hpTlStatus();
  CHECK(t.unstable && t.unstableItem == US_CROSS && (hpTlByte() & 0x80), "100 m, 33 m off the centreline: UNSTABLE (CROSS)");
  approach(1900, 89); A.gear = true; A.radar = 48; fly();
  t = hpTlStatus(); HoldStatus h = hpGetStatus();
  CHECK(t.land == LD_OFF && t.toga == TG_CLIMB && h.reason == HP_REASON_UNSTABLE && near(h.hdg, 90, 0.01f) && h.thrMode == HP_THR_TOGA,
        "still unstable at 50 m: the go-around on RWY HDG, UNSTABLE");
  hpDisconnectAll(HP_REASON_PILOT);
  approach(6000, 90); fly();
  hpEngageLand(true); fly();
  A.has = false; fly();
  t = hpTlStatus(); h = hpGetStatus();
  CHECK(t.land == LD_OFF && h.reason == HP_REASON_NO_TARGET && h.pitchMode == HP_PITCH_VS && near(h.vs, 0, 0.01f) && h.latMode == HP_LAT_HDG
        && near(h.hdg, 90, 0.01f), "the target lost: NO TARGET, level on RWY HDG");
  hpDisconnectAll(HP_REASON_PILOT);
}

static void testLink(Bench &b) {
  printf("TOGA/LAND: opcodes and the frames\n");
  boot(b);
  idlApply(0x18, 70); idlApply(0x19, 12); idlApply(0x1A, 20); idlApply(0x1B, 50);
  idlApply(0x1D, 20); idlApply(0x1E, 1.5f); idlApply(0x1F, 270);
  TlStatus t = hpTlStatus();
  CHECK(t.vr == 70 && t.rotate == 12 && t.climb == 20 && t.gearUp == 50 && t.flare == 20 && t.sink == 1.5f && t.rwyHdg == 270,
        "0x18-0x1B, 0x1D-0x1F: the settings");
  CHECK(!hpSetVr(10) && !hpSetRotate(30) && !hpSetSink(0.2f) && !hpSetGearUp(600), "out of range: refused");
  idlApply(0x17, 1); fly();
  CHECK(hpTlStatus().toga == TG_ROLL && (hpTlByte() & 0x07) == TG_ROLL, "0x17 1: ROLL; byte 7 bits 0-2");
  uint8_t f[IDL_FRAME_MAX];
  uint8_t n = idlBuildFrame(0xA6, f);
  CHECK(n > 8 && f[7] == TG_ROLL, "the aircraft frame: byte 7 = %u", f[7]);
  n = idlBuildP82(f);
  float vr, rwy; memcpy(&vr, f + 4, 4); memcpy(&rwy, f + 28, 4);
  CHECK(n == 44 && f[0] == 0xA2 && f[1] == TG_ROLL && f[2] == 0 && vr == 70 && rwy == 90, "0xA2: 44 bytes, TOGA ROLL, VR 70, RWY 90 (the heading at engage)");
  idlApply(0x17, 0); fly();
  CHECK(hpTlStatus().toga == TG_OFF && hpGetStatus().reason == HP_REASON_RTO, "0x17 0 in ROLL: RTO");
  fly(1600);
  consoleExec("hp TL VR 80");
  CHECK(hpTlStatus().vr == 80, "console: hp TL VR 80");
}

void runStage15() {
  Bench b;
  testToga(b);
  testRto(b);
  testLand(b);
  testUnstable(b);
  testLink(b);
}
