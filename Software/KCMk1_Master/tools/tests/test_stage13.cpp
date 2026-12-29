// Stage 13 selftest: landing TGT (0.22.0, expansion spec E-36, Expansion_Autopilot_Modes.md
// §10): the lateral law (the speed profile, the lean cap, the hold); the aim from the
// target's line of sight and BESIDE's point 25 m short, held against the target; the
// engage rules (HOVR when nothing flies the vertical, ENTRY, no target, FAR and its
// confirmation, BRAKE armed); WAIT, OVER, the last 10 m; the lost target and the stick
// ending it; the opcodes and the landing frame's byte 3 and floats 11 to 13.
#include "harness.h"
#include "landing_autopilot.h"
#include "infodisp_link.h"
#include "hold_autopilot.h"
#include "ksp_frame.h"
#include <math.h>

static const uint32_t SG1_AP = 1u << 21, SG1_ENGINE = 1u << 22;
static void preset(Bench &b) { b.m(MOD_FUNCTION).state = SG1_AP | SG1_ENGINE; }

struct Tg {                     // the vessel and its target, as Simpit sends them
  float radar = 300, vh = 0, vhHdg = 0, vs = -3, pitch = 90, hdg = 0;
  bool  has = true; float tDist = 200, tHdg = 0, tPitch = -56.3f;
  uint8_t sit = 8;
};
static Tg T;
static void send() {
  altitudeMessage a = { T.radar + 100.0f, T.radar };              inbound(ALTITUDE_MESSAGE, &a, sizeof a);
  const float v = sqrtf(T.vh * T.vh + T.vs * T.vs);
  velocityMessage w = { v + 50.0f, v, T.vs };                      inbound(VELOCITY_MESSAGE, &w, sizeof w);
  vesselPointingMessage p = { T.hdg, T.pitch, 0, 0, 0, T.vhHdg, v > 0 ? atan2f(T.vs, T.vh) / 0.0174532925f : 0 };
  inbound(ROTATION_DATA_MESSAGE, &p, sizeof p);
  flightStatusMessage fs = {}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT | (T.has ? FLIGHT_HAS_TARGET : 0);
  fs.vesselSituation = T.sit; fs.vesselType = 2;                   inbound(FLIGHT_STATUS_MESSAGE, &fs, sizeof fs);
  if (T.has) { targetMessage t = { T.tDist, 0, T.tHdg, T.tPitch, 0, 0 }; inbound(TARGETINFO_MESSAGE, &t, sizeof t); }
}
static void fly(uint32_t ms = 200) { for (uint32_t t = 0; t < ms; t += 50) { send(); runFor(50); } }
// The target `d` m away horizontally on bearing `hdg`, `below` m lower
static void tgtAt(float d, float hdg, float below) {
  T.tDist = sqrtf(d * d + below * below); T.tHdg = hdg; T.tPitch = -atan2f(below, d) / 0.0174532925f;
}
static bool near(float a, float b, float tol) { return fabsf(a - b) <= tol; }

static void testLaw() {
  printf("TGT: the lateral law\n");
  float tilt, brg; const float g = 1.63f;          // the Mun
  lpTgtLaw(1000, 0, 0, 0, g, 10, 20, false, &tilt, &brg);
  CHECK(near(tilt, 20, 0.01f) && near(brg, 0, 0.01f), "1 km north, at rest: the full 20 deg toward the aim (%.2f at %.1f)", tilt, brg);
  lpTgtLaw(0, 1000, 0, 10, g, 10, 20, false, &tilt, &brg);
  CHECK(tilt < 0.01f, "at APPR SPD toward it: upright (%.3f)", tilt);
  lpTgtLaw(0, 1000, 0, 9, g, 10, 20, false, &tilt, &brg);
  CHECK(near(tilt, atanf(0.5f / g) / 0.0174533f, 0.05f) && near(brg, 90, 0.1f), "1 m/s short: a = 0.5 m/s2 east (%.2f deg)", tilt);
  // 20 m out at rest: sqrt(2 * (g tan20 / 2) * 20) = 3.44 m/s wanted, 1.72 m/s2 asked, the cap 0.593
  lpTgtLaw(20, 0, 0, 0, g, 10, 20, false, &tilt, &brg);
  CHECK(near(tilt, 20, 0.01f), "20 m out: the stopping profile still asks more than the cap");
  lpTgtLaw(2, 0, 0.5f, 0, g, 10, 20, false, &tilt, &brg);
  // 2 m: min(10, sqrt(0.593 * 2) = 1.089, 0.6) = 0.6 wanted; a = 0.05 north
  CHECK(near(tilt, atanf(0.05f / g) / 0.0174533f, 0.02f) && near(brg, 0, 0.5f), "2 m out at 0.5 m/s: the 0.3 d closing (%.3f deg)", tilt);
  lpTgtLaw(2, 0, 3, 0, g, 10, 20, false, &tilt, &brg);
  CHECK(near(tilt, 20, 0.01f) && near(brg, 180, 0.1f), "overshooting: full lean back (%.1f)", brg);
  lpTgtLaw(500, 0, 0, 1, g, 10, 5, true, &tilt, &brg);
  CHECK(near(tilt, 5, 0.01f) && near(brg, 270, 0.1f), "hold (the last 10 m): only the drift nulled, under 5 deg, whatever the aim");
  lpTgtLaw(0, 0, 0, 0.2f, g, 10, 5, true, &tilt, &brg);
  CHECK(near(tilt, atanf(0.1f / g) / 0.0174533f, 0.01f), "a small drift: a small lean (%.2f)", tilt);
}

static void boot(Bench &b) {
  powerOnBoot(b, 1, preset);
  enterFlight();
  T = Tg();
  const char mun[] = "Mun"; inbound(SOI_MESSAGE, (const byte *)mun, 3);
  fly(300);
}

static void testEngage(Bench &b) {
  printf("TGT: engaging\n");
  boot(b);
  T.has = false; fly();
  CHECK(!lpEngageTgt(LP_TGT_CMD_ON) && lpGetStatus().reason == HP_REASON_NO_TARGET && !lpAnyEngaged(), "no target: refused, NO TARGET");
  T.has = true; tgtAt(6000, 0, 300); fly();
  CHECK(!lpEngageTgt(LP_TGT_CMD_ON) && lpGetStatus().reason == HP_REASON_FAR && !lpAnyEngaged(), "6 km: refused, FAR");
  CHECK(lpEngageTgt(LP_TGT_CMD_ON | LP_TGT_CMD_FAR_OK), "with FAR confirmed: engaged");
  LandingStatus s = lpGetStatus();
  CHECK(s.mode == LP_MODE_HOVR && (s.tgt & LP_TGT_ON) && near(s.hovrAlt, 300, 1), "nothing flew the vertical: HOVR at 300 m first");
  fly();
  s = lpGetStatus();
  CHECK((s.tgt & LP_TGT_FAR) && near(s.tgtDist, 6000, 2) && near(s.tgtTilt, 20, 0.1f), "flying 6 km out: FAR, 6,000 m, leaning 20 deg (%.0f, %.1f)", s.tgtDist, s.tgtTilt);
  lpEngageTgt(0);
  CHECK(lpGetStatus().tgt == 0 && lpGetStatus().mode == LP_MODE_HOVR, "off: TGT ends, HOVR stays");
  lpEngage(LP_MODE_HOVR, false);
  T.vs = -400; fly(); lpEngageEntry(true); tgtAt(200, 0, 300); fly();
  CHECK(lpGetStatus().entry && !lpEngageTgt(LP_TGT_CMD_ON) && lpGetStatus().tgt == 0, "ENTRY engaged: refused");
  lpEngageEntry(false); T.vs = -3; fly();
  lpEngage(LP_MODE_DESC, true); lpEngageTgt(LP_TGT_CMD_ON); fly();
  CHECK(lpGetStatus().tgt & LP_TGT_ON, "with DESC");
  lpEngageEntry(true);
  CHECK(lpGetStatus().tgt == 0, "ENTRY engaged afterwards: TGT ends");
  lpDisconnectAll(HP_REASON_PILOT);
  // BRAKE armed: TGT rides it and starts at the hand-over
  T.radar = 3000; T.vs = -60; tgtAt(400, 90, 3000); fly();
  lpSetTwr(3.0f);
  CHECK(lpEngage(LP_MODE_BRAKE, true) && lpEngageTgt(LP_TGT_CMD_ON), "BRAKE armed: TGT accepted");
  fly();
  s = lpGetStatus();
  CHECK(s.brakeArmed && (s.tgt & LP_TGT_ON) && s.tgtTilt == 0.0f, "not steered while BRAKE waits");
  lpEngage(LP_MODE_DESC, true); fly();
  s = lpGetStatus();
  CHECK(s.mode == LP_MODE_DESC && (s.tgt & LP_TGT_ON) && near(s.tgtTilt, 20, 0.1f) && s.vertHold, "on DESC: the vertical hold, leaning toward it");
  lpDisconnectAll(HP_REASON_PILOT); lpSetTwr(0);
  CHECK(lpGetStatus().tgt == 0, "everything off: TGT off");
}

static void testFly(Bench &b) {
  printf("TGT: near the ground\n");
  boot(b);
  T.radar = 40; T.vs = -2; tgtAt(50, 0, 40); fly();
  lpEngage(LP_MODE_DESC, true); lpEngageTgt(LP_TGT_CMD_ON); fly();
  LandingStatus s = lpGetStatus();
  CHECK((s.tgt & LP_TGT_WAIT) && near(s.tgtDist, 50, 0.5f), "under 50 m, 50 m off: WAIT");
  const float thrWait = s.cmdThrottle;
  tgtAt(8, 0, 40); fly();
  s = lpGetStatus();
  CHECK(!(s.tgt & LP_TGT_WAIT) && !(s.tgt & LP_TGT_OVER), "within 10 m: no WAIT; moving: not OVER");
  T.vh = 0.2f; tgtAt(2, 0, 40); fly();
  s = lpGetStatus();
  CHECK(s.tgt & LP_TGT_OVER, "2 m, 0.2 m/s: OVER");
  T.radar = 8; T.vh = 2; T.vhHdg = 90; tgtAt(30, 0, 8); fly();
  s = lpGetStatus();
  CHECK(s.tgtTilt <= 5.001f && s.tgtTilt > 0.0f, "under 10 m: the drift nulled at no more than 5 deg (%.2f)", s.tgtTilt);
  (void)thrWait;
  // the lean's feedforward: the throttle over the base by 1/cos(tilt)
  T.radar = 200; T.vh = 0; tgtAt(1000, 0, 200); fly(400);
  s = lpGetStatus();
  CHECK(near(s.tgtTilt, 20, 0.1f), "far: 20 deg");

  printf("TGT: BESIDE\n");
  lpEngageTgt(LP_TGT_CMD_ON | LP_TGT_CMD_BESIDE); tgtAt(200, 0, 200); fly();
  s = lpGetStatus();
  CHECK((s.tgt & (LP_TGT_ON | LP_TGT_BESIDE)) == (LP_TGT_ON | LP_TGT_BESIDE) && near(s.tgtDist, 175, 0.5f),
        "ON to BESIDE: 25 m short on the side approached, fixed then");
  lpEngageTgt(0); lpEngageTgt(LP_TGT_CMD_ON | LP_TGT_CMD_BESIDE); fly();
  s = lpGetStatus();
  CHECK(near(s.tgtDist, 175, 0.5f), "BESIDE from off, 200 m north: aim 25 m short (%.1f)", s.tgtDist);
  tgtAt(100, 90, 200); fly();
  s = lpGetStatus();
  CHECK(near(s.tgtDist, sqrtf(25 * 25 + 100 * 100), 0.5f), "the target now east: the aim stays 25 m south of it (%.1f)", s.tgtDist);
}

static void testEnd(Bench &b) {
  printf("TGT: lost target, stick\n");
  boot(b);
  T.radar = 200; T.vs = -2; tgtAt(300, 0, 200); fly();
  lpEngage(LP_MODE_DESC, true); lpEngageTgt(LP_TGT_CMD_ON); fly();
  T.has = false; T.vh = 3; T.vhHdg = 0; fly();
  LandingStatus s = lpGetStatus();
  CHECK((s.tgt & LP_TGT_ON) && near(s.tgtTilt, 20, 0.1f), "target lost, drifting 3 m/s: still on, leaning back (%.1f)", s.tgtTilt);
  T.vh = 0.2f; fly();
  s = lpGetStatus();
  CHECK(s.tgt == 0 && s.reason == HP_REASON_NO_TARGET && s.mode == LP_MODE_DESC, "drift nulled: TGT off, NO TARGET, DESC stays");
  T.has = true; fly();
  lpEngageTgt(LP_TGT_CMD_ON); fly();
  frameSetPilotRotation(0.5f, 0, 0); fly(100);
  s = lpGetStatus();
  CHECK(s.tgt == 0 && s.reason == HP_REASON_STICK && s.mode == LP_MODE_DESC, "the stick: TGT off, STICK, DESC stays");
  frameSetPilotRotation(0, 0, 0);
  lpEngageTgt(LP_TGT_CMD_ON); fly();
  T.sit = 1; fly();
  CHECK(lpGetStatus().tgt == 0 && !lpAnyEngaged(), "touchdown: everything off");
}

static void testLink(Bench &b) {
  printf("TGT: opcodes and the frame\n");
  boot(b);
  T.radar = 200; tgtAt(300, 0, 200); fly();
  CHECK(lpSetApprSpd(1) && lpSetApprSpd(50) && !lpSetApprSpd(0.5f) && !lpSetApprSpd(51), "APPR SPD 1 to 50");
  idlApply(0x61, 20.0f); idlApply(0x5F, 3.0f); fly();
  LandingStatus s = lpGetStatus();
  CHECK(s.apprSpd == 20.0f && (s.tgt & LP_TGT_BESIDE) && s.mode == LP_MODE_HOVR, "0x61 20, 0x5F 3: BESIDE at 20 m/s, on HOVR");
  uint8_t f[IDL_FRAME_MAX];
  uint8_t n = idlBuildFrame(0xA9, f);
  float appr, dist, tilt; memcpy(&appr, f + 52, 4); memcpy(&dist, f + 56, 4); memcpy(&tilt, f + 60, 4);
  CHECK(n == 64 && (f[3] & 0x3E) == (LP_TGT_ON | LP_TGT_BESIDE) && !(f[3] & 1) && appr == 20.0f && near(dist, 275, 0.5f) && near(tilt, 20, 0.1f),
        "landing frame: 64 bytes; byte 3 ON and BESIDE above ENTRY's bit; floats 11-13 (%u, 0x%02X, %.1f)", n, f[3], dist);
  b.rig.id2.cmds.clear(); runFor(300);
  const auto *ld = b.rig.id2.lastFrame(0xA9);
  CHECK(ld && ld->size() == 44 && ((*ld)[3] & LP_TGT_ON), "Information Display 2: the first 44, byte 3 included");
  idlApply(0x5F, 0.0f); fly();
  CHECK(lpGetStatus().tgt == 0 && lpGetStatus().mode == LP_MODE_HOVR, "0x5F 0: off");
  T.has = true; tgtAt(7000, 0, 200); fly();
  idlApply(0x5F, 1.0f); fly();
  CHECK(lpGetStatus().tgt == 0 && lpGetStatus().reason == HP_REASON_FAR, "7 km without bit 2: refused FAR");
  idlApply(0x5F, 5.0f); fly();
  CHECK(lpGetStatus().tgt & LP_TGT_ON, "0x5F 5 (FAR confirmed): engaged");
}

void runStage13() {
  Bench b;
  testLaw();
  testEngage(b);
  testFly(b);
  testEnd(b);
  testLink(b);
}
