// Stage 17 selftest: the event sequencer (0.26.0, expansion spec E-40;
// Expansion_Autopilot_Modes.md §12). Lists sent as the expansion sends them (0x78-0x7C);
// the triggers against their telemetry, ABOVE and BELOW at once, the crossings needing both
// sides, SITUATION, ATMO and SOI; the delay; the chain; once only; the actions through their
// calls; ENGINE SAFE blocking STAGE and THROTTLE and firing later; A/P INHIB, the vessel and
// the scene disarming; DONE; the checksum; the resource channels; the frame.
#include "harness.h"
#include "sequencer.h"
#include "infodisp_link.h"
#include "landing_options.h"
#include "burn_autopilot.h"
#include "hold_autopilot.h"
#include <math.h>
#include <vector>

static const uint32_t SG1_AP = 1u << 21, SG1_ENGINE = 1u << 22;
static void preset(Bench &b) { b.m(MOD_FUNCTION).state = SG1_AP | SG1_ENGINE; }

struct Tm {
  float alt = 100, radar = 100, orb = 200, srf = 100, vs = 0, ap = 1000, pe = -600000, tAp = 60, tPe = 1000, mach = 0.3f, rho = 1.0f;
  uint8_t sit = 8; bool atmo = true; const char *soi = "Kerbin";
  float lf = 100, ec = 100;
};
static Tm S;
static void send() {
  altitudeMessage a = { S.alt, S.radar };                   inbound(ALTITUDE_MESSAGE, &a, sizeof a);
  velocityMessage v = { S.orb, S.srf, S.vs };                inbound(VELOCITY_MESSAGE, &v, sizeof v);
  apsidesMessage ap = { S.pe, S.ap };                        inbound(APSIDES_MESSAGE, &ap, sizeof ap);
  apsidesTimeMessage at = { (int32_t)S.tPe, (int32_t)S.tAp }; inbound(APSIDESTIME_MESSAGE, &at, sizeof at);
  airspeedMessage s = { S.srf, S.mach, 1.0f };               inbound(AIRSPEED_MESSAGE, &s, sizeof s);
  atmoConditionsMessage c = {}; c.atmoCharacteristics = HAS_ATMOSPHERE | (S.atmo ? IS_IN_ATMOSPHERE : 0); c.airDensity = S.rho;
  inbound(ATMO_CONDITIONS_MESSAGE, &c, sizeof c);
  flightStatusMessage fs = {}; fs.flightStatusFlags = FLIGHT_IN_FLIGHT; fs.vesselSituation = S.sit; fs.vesselType = 5;
  inbound(FLIGHT_STATUS_MESSAGE, &fs, sizeof fs);
  inbound(SOI_MESSAGE, S.soi, (byte)strlen(S.soi));
  resourceMessage lf = { 400, 4 * S.lf };                    inbound(LF_STAGE_MESSAGE, &lf, sizeof lf);
  resourceMessage ec = { 200, 2 * S.ec };                    inbound(ELECTRIC_MESSAGE, &ec, sizeof ec);
  byte act = 0;                                              inbound(ACTIONSTATUS_MESSAGE, &act, 1);
}
static void fly(uint32_t ms = 300) { for (uint32_t t = 0; t < ms; t += 50) { send(); runFor(50); } }

// A rule as the expansion holds it
static SeqRule rule(uint8_t trig, uint8_t cmp, float value, uint8_t act, uint8_t arg = 0, uint8_t delay = 0) {
  SeqRule r; r.trig = trig; r.cmp = cmp; r.value = value; r.act = act; r.arg = arg; r.delay = delay; return r;
}
// Sent with the opcodes, then armed; `lose` drops that rule's part B
static void upload(const std::vector<SeqRule> &L, int lose = -1, bool armIt = true) {
  seqCommand(SEQ_OP_CLEAR, 0);
  for (size_t i = 0; i < L.size(); i++) {
    const SeqRule &r = L[i];
    seqCommand(SEQ_OP_RULE_A, (float)(i | (r.trig << 4) | (r.cmp << 9) | ((uint32_t)r.act << 17)));
    if ((int)i != lose) seqCommand(SEQ_OP_RULE_B, r.value);
    seqCommand(SEQ_OP_RULE_C, (float)(r.arg | (r.delay << 8)));
  }
  if (armIt) seqCommand(SEQ_OP_ARM, (float)(L.size() | ((uint32_t)seqChecksum(L.data(), (uint8_t)L.size()) << 4)));
}
static uint16_t fired()   { uint8_t f[SEQ_FRAME_LEN]; seqBuildFrame(f); return (uint16_t)(f[3] | f[4] << 8); }
static uint16_t blocked() { uint8_t f[SEQ_FRAME_LEN]; seqBuildFrame(f); return (uint16_t)(f[5] | f[6] << 8); }
static uint8_t  flags()   { uint8_t f[SEQ_FRAME_LEN]; seqBuildFrame(f); return f[1]; }
static int sentCag(uint8_t g) {
  int n = 0; for (auto &x : stubSimpit().sent) if (x.type == CAGTOGGLE_MESSAGE && !x.b.empty() && x.b[0] == g) n++;
  return n;
}
static int sentAction(uint8_t type, uint8_t bit) {
  int n = 0; for (auto &x : stubSimpit().sent) if (x.type == type && !x.b.empty() && (x.b[0] & bit)) n++;
  return n;
}
static bool registered(byte c) { for (byte x : stubSimpit().registered) if (x == c) return true; return false; }

static void boot(Bench &b) {
  powerOnBoot(b, 1, preset);
  enterFlight();
  S = Tm();
  fly();
  stubSimpit().sent.clear();
}

static void testTriggers(Bench &b) {
  printf("Sequencer: triggers\n");
  boot(b);
  upload({ rule(ST_ALT, SC_RISES, 55000, SA_CAG, 3), rule(ST_RADAR, SC_BELOW, 2000, SA_LIGHTS, 1),
           rule(ST_ALT, SC_ABOVE, 50, SA_CAG, 4), rule(ST_SRF_SPD, SC_FALLS, 50, SA_CAG, 5) });
  fly(300);
  CHECK(seqArmed() && (flags() & SEQF_ARMED), "armed");
  CHECK(fired() == 0x06 && sentAction(AGACTIVATE_MESSAGE, LIGHT_ACTION) == 1 && sentCag(4) == 1,
        "BELOW and ABOVE fire at once on arming (fired %03X)", fired());
  CHECK(sentCag(3) == 0 && sentCag(5) == 0, "the crossings wait for both sides");
  S.alt = 54000; fly(); S.alt = 56000; fly();
  CHECK(sentCag(3) == 1 && (fired() & 0x01), "ALT RISES THRU 55 km: CAG 3");
  S.alt = 54000; fly(); S.alt = 56000; fly();
  CHECK(sentCag(3) == 1, "once only");
  S.srf = 40; fly();
  CHECK(sentCag(5) == 1 && !seqArmed() && (flags() & SEQF_DONE), "SRF SPD FALLS THRU 50, every rule fired: DONE, disarmed");
  uint8_t fr[SEQ_FRAME_LEN]; seqBuildFrame(fr);
  CHECK(fr[7] == 3, "the frame names the rule that fired last (4)");

  boot(b);
  S.sit = 8; S.atmo = true;
  upload({ rule(ST_SITUATION, SC_BECOMES, 4, SA_CAG, 1), rule(ST_ATMO, SC_LEAVES, 0, SA_CAG, 2),
           rule(ST_SOI, SC_CHANGES, 0, SA_CAG, 6), rule(ST_Q, SC_ABOVE, 20, SA_CAG, 7), rule(ST_T_AP, SC_BELOW, 30, SA_CAG, 8) });
  fly();
  CHECK(fired() == 0, "SITUATION, ATMO, SOI, Q (0.5 kPa) and T-Ap (60 s) not yet");
  S.srf = 250; fly();
  CHECK(sentCag(7) == 1, "Q ABOVE 20 kPa (31 kPa at 250 m/s)");
  S.atmo = false; fly();
  CHECK(sentCag(2) == 1, "ATMO LEAVES");
  S.sit = 32; fly();
  CHECK(sentCag(1) == 1, "SITUATION BECOMES ORBIT");
  S.tAp = 20; fly();
  CHECK(sentCag(8) == 1, "T-Ap BELOW 30 s");
  S.soi = "Mun"; fly();
  CHECK(sentCag(6) == 1 && !seqArmed(), "SOI CHANGES; DONE");

  boot(b);
  S.sit = 32;
  upload({ rule(ST_SITUATION, SC_BECOMES, 4, SA_CAG, 1), rule(ST_LF_STAGE, SC_BELOW, 1, SA_CAG, 2), rule(ST_EC, SC_BELOW, 20, SA_CAG, 3) });
  CHECK(registered(LF_STAGE_MESSAGE) && registered(ELECTRIC_MESSAGE) && !registered(MONO_MESSAGE), "the resource channels registered at arming");
  fly();
  CHECK(sentCag(1) == 0, "BECOMES: already in ORBIT at arming does not fire");
  S.lf = 0.5f; fly();
  CHECK(sentCag(2) == 1, "LF STAGE BELOW 1 %%");
  S.ec = 10; fly();
  S.sit = 16; fly(); S.sit = 32; fly();
  CHECK(sentCag(3) == 1 && sentCag(1) == 1 && !seqArmed(), "EC %%; SITUATION after another: DONE");
  CHECK(!registered(LF_STAGE_MESSAGE) && !registered(ELECTRIC_MESSAGE), "released at disarm");
}

static void testTiming(Bench &b) {
  printf("Sequencer: delay, chain, staleness\n");
  boot(b);
  upload({ rule(ST_ALT, SC_ABOVE, 50, SA_CAG, 1, 2), rule(ST_ALT, SC_ABOVE, 50, SA_CAG, 2), rule(ST_ALT, SC_ABOVE, 0, SA_CAG, 3) });
  uint8_t c1 = SC_ABOVE | SC_CHAIN;
  upload({ rule(ST_ALT, SC_ABOVE, 50, SA_CAG, 1, 2), rule(ST_ALT, c1, 50, SA_CAG, 2), rule(ST_ALT, SC_ABOVE | SC_OFF, 0, SA_CAG, 3) }, -1, false);
  CHECK(seqArmed(), "a new list refused while armed (the old one runs)");
  seqCommand(SEQ_OP_ARM, 0);
  CHECK(!seqArmed(), "DISARM");
  upload({ rule(ST_ALT, SC_ABOVE, 50, SA_CAG, 1, 2), rule(ST_ALT, c1, 50, SA_CAG, 2), rule(ST_ALT, SC_ABOVE | SC_OFF, 0, SA_CAG, 3) });
  fly(1500);
  CHECK(sentCag(1) == 0 && sentCag(2) == 0, "AFTER 2 s: not yet at 1.5 s; the chained rule waits");
  fly(800);
  CHECK(sentCag(1) == 1, "fired after 2 s");
  fly(300);
  CHECK(sentCag(2) == 1 && sentCag(3) == 0 && !seqArmed() && (flags() & SEQF_DONE), "THEN NEXT after it; an OFF rule skipped; DONE");

  boot(b);
  upload({ rule(ST_ALT, SC_ABOVE, 500, SA_CAG, 1) });
  for (int i = 0; i < 80; i++) runFor(50);         // 4 s with no telemetry
  S.alt = 600;
  runFor(200);
  CHECK(sentCag(1) == 0, "stale data: not checked");
  fly();
  CHECK(sentCag(1) == 1, "fresh: fired");
}

static void testActions(Bench &b) {
  printf("Sequencer: actions and the panel's rules\n");
  boot(b);
  ModuleSim &f = b.m(MOD_FUNCTION), &thr = b.m(MOD_THROTTLE);
  f.release(SG1_ENGINE); runFor(100);
  upload({ rule(ST_ALT, SC_ABOVE, 50, SA_STAGE), rule(ST_ALT, SC_RISES, 1000, SA_THROTTLE, 50) });
  fly();
  CHECK(sentAction(AGACTIVATE_MESSAGE, STAGE_ACTION) == 0 && (blocked() & 0x01) && seqArmed(), "STAGE at ENGINE SAFE: BLOCKED, armed");
  S.alt = 1100; fly();
  CHECK(blocked() == 0x03, "THROTTLE at ENGINE SAFE: BLOCKED");
  f.press(SG1_ENGINE); thr.thrPos = 0; thr.signal(); fly(1500);
  CHECK(sentAction(AGACTIVATE_MESSAGE, STAGE_ACTION) == 1 && (fired() & 0x01), "ENGINE ARM: STAGE fires while ALT still ABOVE");
  CHECK((fired() & 0x02) && thr.thrTarget > 16000 && thr.thrTarget < 16800, "THROTTLE 50 %%: the lever set once (%u)", thr.thrTarget);

  boot(b);
  f.release(SG1_ENGINE); runFor(100);
  upload({ rule(ST_ALT, SC_ABOVE, 500, SA_STAGE), rule(ST_ALT, SC_BELOW, 50, SA_CAG, 9) });
  S.alt = 600; fly();
  CHECK(blocked() == 0x01, "BLOCKED");
  S.alt = 300; fly();
  f.press(SG1_ENGINE); fly(1500);
  CHECK(sentAction(AGACTIVATE_MESSAGE, STAGE_ACTION) == 0 && blocked() == 0 && !(fired() & 0x01), "the condition gone: not fired at ARM, waits again");
  seqCommand(SEQ_OP_ARM, 0);

  boot(b);
  upload({ rule(ST_ALT, SC_ABOVE, 50, SA_GEAR, 1), rule(ST_ALT, SC_ABOVE, 50, SA_BRAKES, 0), rule(ST_ALT, SC_ABOVE, 50, SA_RCS, 1),
           rule(ST_ALT, SC_ABOVE, 50, SA_SAS, 1), rule(ST_ALT, SC_ABOVE, 50, SA_SAS_MODE, AP_PROGRADE),
           rule(ST_ALT, SC_ABOVE, 50, SA_STOP_WARP), rule(ST_ALT, SC_ABOVE, 50, SA_AUTOPILOT, SAP_AUTO_CHUTE) });
  fly();
  bool mode = false, warp = false;
  for (auto &x : stubSimpit().sent) {
    if (x.type == SAS_MODE_MESSAGE && !x.b.empty() && x.b[0] == AP_PROGRADE) mode = true;
    if (x.type == TIMEWARP_MESSAGE && !x.b.empty() && x.b[0] == TIMEWARP_X1) warp = true;
  }
  CHECK(sentAction(AGACTIVATE_MESSAGE, GEAR_ACTION) == 1 && sentAction(AGDEACTIVATE_MESSAGE, BRAKES_ACTION) == 1 &&
        sentAction(AGACTIVATE_MESSAGE, RCS_ACTION) == 1 && sentAction(AGACTIVATE_MESSAGE, SAS_ACTION) == 1, "GEAR, BRAKES, RCS, SAS");
  CHECK(mode && warp, "SAS MODE PROGRADE, STOP WARP");
  CHECK(loAnyArmed(), "AUTOPILOT: AUTO CHUTE armed through the consoles' rules");
  CHECK(!seqArmed() && fired() == 0x7F, "all seven: DONE");
  loArmChute(false);

  boot(b);
  hpEngage(HP_MODE_IAS, true); fly();
  upload({ rule(ST_ALT, SC_ABOVE, 50, SA_THROTTLE, 80) });
  fly();
  CHECK(blocked() == 0x01, "THROTTLE while an autopilot owns the throttle: BLOCKED (OTHER AP)");
  hpEngage(HP_MODE_IAS, false); fly(1200);
  CHECK(fired() == 0x01, "the autopilot off: fired");
}

static void testDisarm(Bench &b) {
  printf("Sequencer: disarming, the checksum, the frame\n");
  boot(b);
  std::vector<SeqRule> L = { rule(ST_ALT, SC_ABOVE, 5000, SA_CAG, 1), rule(ST_ALT, SC_ABOVE, 6000, SA_CAG, 2) };
  upload(L, 1);
  CHECK(!seqArmed() && (flags() & SEQF_ERROR), "a lost part: SEQ ERROR, not armed");
  upload({ rule(ST_ALT, SC_ENTERS, 5000, SA_CAG, 1) });
  CHECK(!seqArmed() && (flags() & SEQF_ERROR), "ALT ENTERS: not a valid rule");
  upload({ rule(ST_ALT, SC_ABOVE, 5000, SA_CAG, 11) });
  CHECK(!seqArmed(), "CAG 11: not valid");
  upload(L);
  CHECK(seqArmed() && !(flags() & SEQF_ERROR), "the whole list: armed");
  uint8_t fr[SEQ_FRAME_LEN];
  CHECK(seqBuildFrame(fr) == 10 && fr[0] == 0xA0 && fr[2] == 2 && fr[7] == 0xFF &&
        (uint16_t)(fr[8] | fr[9] << 8) == seqChecksum(L.data(), 2), "0xA0: armed, 2 rules, the checksum");
  b.m(MOD_FUNCTION).release(SG1_AP); runFor(150);
  CHECK(!seqArmed(), "A/P INHIB: disarmed");
  upload(L);
  CHECK(!seqArmed() && (flags() & SEQF_REFUSED), "armed under A/P INHIB: refused");
  b.m(MOD_FUNCTION).press(SG1_AP); runFor(150);
  upload(L);
  byte one = 1;
  inbound(VESSEL_CHANGE_MESSAGE, &one, 1); runFor(20);
  CHECK(!seqArmed(), "a vessel change: disarmed");
  upload(L);
  byte scene = 1;
  inbound(SCENE_CHANGE_MESSAGE, &scene, 1); runFor(20);
  CHECK(!seqArmed(), "a scene change: disarmed");
  enterFlight(); fly();
  upload(L);
  consoleExec("seq OFF");
  CHECK(!seqArmed(), "console: seq OFF");
}

void runStage17() {
  Bench b;
  testTriggers(b);
  testTiming(b);
  testActions(b);
  testDisarm(b);
}
