static void ctl(uint8_t cb) { uint8_t c[2] = { cb, 0 }; processI2CCommand(c); }
static void blStandby_() { scene(1); }
static void blFlight_() { scene(0); }
int main(int, char **) {
  simpitConnected = true;
  scene(0); frames(2);
  CHECK(flightScene && !demoMode, "live: in flight");
  ctl(0x20 | 0x02); frames(3);
  uint8_t sc = activeScreen;
  scene(1); frames(3);
  CHECK(demoMode, "demo: a scene change does not clear demo");
  CHECK(!flightScene && activeScreen == sc, "demo: leaving flight tracked, screen kept");
  scene(0); frames(2);
  uint8_t vs = 1; feed(VESSEL_CHANGE_MESSAGE, &vs, 1); frames(2);
  CHECK(demoMode && flightScene, "demo: back in flight tracked, still demo");
  ctl(0x20); frames(2);
  CHECK(!demoMode && flightScene && _pendingContextSwitch, "demo off in flight: fresh start, waits for the real vessel");
  ctl(0x20 | 0x02); frames(2); scene(1); frames(2); ctl(0x20); frames(2);
  CHECK(!demoMode && !flightScene && activeScreen == SCREEN_HOME, "demo off out of flight: standby on the home screen");
  backlightChecks(blStandby_, blFlight_);
  rstChecks();

#if INFO_DISP_UNIT == 1   // the input test screen is unit 1's alone (InputTest.ino)
  SECTION("input test screen");
  ctl(ST_PROCEED); scene(0); frames(4);
  uint8_t pk[10];
  auto pull = [](uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, int16_t d) {
    touch2(x0, y0, x1, y1); frames(2);
    touch2(x0 - d / 2, y0 + d / 2, x1 - d / 2, y1 + d / 2); frames(2);
    touch2(x0 - d, y0 + d, x1 - d, y1 + d); frames(2);
    touchAt(x0 - d, y0 + d); frames(1); untouch(); frames(3);   // fingers lift one at a time
  };
  uint8_t before = activeScreen;
  pull(900, 60, 980, 110, 200);
  fillI2CPacketBuffer(pk);
  CHECK(inputTestIsOpen() && pk[2] == 18, "two-finger pull from top-right: open, status byte 2 = 18");
  CHECK(activeScreen == before, "the screen underneath is kept");
  uint8_t f0[40] = { 0xAB, 0 }; f0[2] = 0xFF; f0[3] = 0x1F; f0[4] = 0xFF; f0[5] = 0x1F; f0[6] = 0xFF; f0[7] = 0x1F;
  f0[13] = 0x08; f0[25] = 50; f0[34] = 42; f0[38] = 2; f0[39] = 2;
  inputTestFrame(f0, 40); frames(2);
  CHECK(_itHaveIn && _itIn[13] == 0x08 && _itIn[34] == 42, "a page 0 frame is taken");
  ctl(ST_PROCEED | ST_DEMO); frames(2);
  f0[34] = 77;
  memcpy((void *)pushBuf, f0, 40); pushLen = 40; pushReady = true; frames(2);   // the I2C receive path
  CHECK(_itIn[34] == 77, "and in demo too (through the I2C receive buffer)");
  ctl(ST_PROCEED); frames(2);
  uint8_t bad[40] = { 0xAB, 0 }; bad[34] = 99; inputTestFrame(bad, 39); frames(1);
  CHECK(_itIn[34] == 77, "a frame of the wrong length is dropped");
  uint8_t f1[24] = { 0xAB, 1 }; f1[19] = 0x08;   // module 1 (FUNCTION) DISABLED
  inputTestFrame(f1, 24); frames(1);
  CHECK(_itHaveMod && _itMod[19] == 0x08, "page 1 (24 bytes, with the lifecycles) is taken");
  uint8_t f1old[20] = { 0xAB, 1 }; f1old[2] = 0x33;
  inputTestFrame(f1old, 20); frames(1);
  CHECK(_itMod[2] != 0x33, "the old 20-byte page 1 is dropped");
  uint8_t f2[24] = { 0xAB, 2, 0x0B }; f2[12] = 0x09; f2[13] = 7;
  inputTestFrame(f2, 24); frames(1);
  CHECK(_itHaveDsp && _itDsp[2] == 0x0B && _itDsp[13] == 7, "page 2 (the four displays) is taken");
  frames(40);
  CHECK(_itHaveDsp && stubMillis() - _itDspMs >= 1500, "no page 2 for 1.5 s: the DISPLAYS rows go to \"--\"");
  tap(60, 100);
  CHECK(inputTestIsOpen() && activeScreen == before, "a tap while open does nothing");
  pull(700, 60, 780, 110, 200);
  CHECK(inputTestIsOpen(), "two fingers outside the corner zone: no gesture");
  pull(900, 60, 980, 110, 60);
  CHECK(inputTestIsOpen(), "too short a pull: no gesture");
  uint32_t lt = lastTouchTime;
  pull(900, 60, 980, 110, 200);
  fillI2CPacketBuffer(pk);
  CHECK(!inputTestIsOpen() && pk[2] == activeScreen, "the same pull closes it");
  CHECK(lastTouchTime == lt, "the fingers lifting one at a time are not taken as a tap");
  CHECK(prevScreen == activeScreen, "and the screen underneath is repainted in full");
  scene(1); frames(3);
  pull(900, 60, 980, 110, 200);
  CHECK(inputTestIsOpen(), "available on standby too");
  frames(40);
  CHECK(!(_itHaveIn && stubMillis() - _itInMs < 1500), "no frames for 1.5 s: NO DATA");
  pull(900, 60, 980, 110, 200);
  CHECK(!inputTestIsOpen(), "closed again on standby");
#endif

  SECTION("mission ladder: routing gaps (1.22.0)");
  {
    // The mission ladder (Info Display 2) evaluated directly; _lastContextWant stands in
    // for the screen the panel already holds, which is what the release bands and holds read.
    auto set = [](const char *body, uint8_t type, uint8_t sit, bool atmo, float radar, float vv,
                  float pe, float mach, float thr, float burn, float tgt) {
      currentBody = getBodyParams(body);
      state.vesselType = (VesselType)type; state.situation = (VesselSituation)sit; state.inAtmo = atmo;
      state.radarAlt = radar; state.verticalVel = vv; state.periapsis = pe; state.apoapsis = radar + 1000.0f;
      state.machNumber = mach; state.throttle = thr; state.stageBurnTime = burn; state.surfaceVel = 0.0f;
      state.targetAvailable = tgt > 0.0f; state.tgtDistance = tgt > 0.0f ? tgt : 0.0f; _lastTargetInfoMs = 0;
      state.mnvrTime = 0.0f; state.mnvrDeltaV = 0.0f; state.mnvrDuration = 0.0f;
      state.apArmed = false; state.obFlags = state.ldFlags = state.hpFlags = state.rvFlags = 0;
      _lastContextWant = screen_ORB;
    };
    set("Kerbin", type_Ship, sit_SubOrb, true, 40000, -150, -580000, 1.5f, 0, 10, 0);
    CHECK(missionContextScreen() == screen_LNDGRE, "G1: a capsule falling back at Mach 1.5 gets RE-ENTRY (was ORBIT)");
    set("Kerbin", type_Ship, sit_Flying, true, 1000, -6, -600000, 0.02f, 0, 0, 0);
    CHECK(missionContextScreen() == screen_LNDGRE, "G1: under parachutes, RE-ENTRY (was POWERED DESCENT)");
    set("Duna", type_Probe, sit_Flying, true, 3000, -60, -300000, 0.2f, 0.6f, 60, 0);
    CHECK(missionContextScreen() == screen_LNDG, "G1: engines thrusting in the air is a powered descent");
    _lastContextWant = screen_LNDG; state.throttle = 0.0f;
    CHECK(missionContextScreen() == screen_LNDG, "G1: a pulsed landing burn does not flip back to RE-ENTRY");
    set("Kerbin", type_Plane, sit_Flying, true, 3000, -20, -590000, 0.5f, 0.3f, 100, 0);
    CHECK(missionContextScreen() == screen_NAV, "G1: a descending aircraft keeps NAVIGATION");
    set("Kerbin", type_Ship, sit_Flying, true, 5000, 250, -590000, 1, 1, 30, 0);
    CHECK(missionContextScreen() == screen_LNCH, "G1: a rocket climbing out keeps LAUNCH");
    set("Kerbin", type_Rover, sit_Landed, true, 0.5f, 0, -600000, 0, 0, 0, 120);
    CHECK(missionContextScreen() == screen_MAP, "G3: a rover 120 m from its target gets the ROVER MAP (1.27.0; was DOCKING, then TARGET)");
    set("Mun", type_Rover, sit_Flying, false, 8, 3, -200000, 0, 0, 0, 0);
    CHECK(missionContextScreen() == screen_MAP, "G4: a rover airborne off a crest keeps its map (was ORBIT, then VEHICLE INFO)");
    set("Mun", type_Rover, sit_Flying, false, 8, -9, -200000, 0, 0, 0, 900);
    CHECK(missionContextScreen() == screen_MAP, "G4: dropping back with a target set, the map (was POWERED DESCENT, then TARGET)");
    set("Mun", type_Rover, sit_SubOrb, false, 2000, -40, -200000, 0, 0, 0, 0);
    CHECK(missionContextScreen() == screen_LNDG, "G4: a rover-typed vessel 2 km up follows the ordinary rules");
  }

  SECTION("mission ladder: DE-ORBIT (1.23.0, gap G2)");
  {
    auto set = [](const char *body, uint8_t type, float radar, float vv, float pe, float thr, float burn,
                  ScreenType held) {
      currentBody = getBodyParams(body);
      state.vesselType = (VesselType)type; state.situation = sit_SubOrb; state.inAtmo = false;
      state.radarAlt = radar; state.altitude = radar + 1000.0f; state.verticalVel = vv;
      state.periapsis = pe; state.apoapsis = radar + 5000.0f;
      state.machNumber = 0; state.throttle = thr; state.stageBurnTime = burn; state.surfaceVel = 0.0f;
      state.targetAvailable = false; state.tgtDistance = 0; _lastTargetInfoMs = 0;
      state.mnvrTime = 0.0f; state.mnvrDeltaV = 0.0f; state.mnvrDuration = 0.0f;
      state.apArmed = false; state.obFlags = state.ldFlags = state.hpFlags = state.rvFlags = 0;
      _lastContextWant = held;
    };
    set("Mun", type_Lander, 20000, -120, -45000, 0, 70, screen_ORB);
    CHECK(missionContextScreen() == screen_LNDGRE, "a lander falling from 20 km onto the Mun gets DE-ORBIT (was ORBIT)");
    set("Mun", type_Lander, 30000, -8, 25000, 0, 70, screen_ORB);
    CHECK(missionContextScreen() == screen_ORB, "a low but safe Mun orbit (Pe above the highest terrain) keeps ORBIT");
    set("Mun", type_Lander, 12000, -150, -45000, 0, 70, screen_LNDGRE);
    CHECK(missionContextScreen() == screen_LNDGRE, "DE-ORBIT holds below POWERED DESCENT's 10 km entry");
    stubMillis() += 1000; state.throttle = 1.0f;
    CHECK(missionContextScreen() == screen_LNDGRE, "a burn under 2 s (a trim) does not hand over");
    stubMillis() += 2500;
    CHECK(missionContextScreen() == screen_LNDG, "the braking burn hands over to POWERED DESCENT");
    stubMillis() += 100; state.throttle = 0.0f; _lastContextWant = screen_COUNT; deorbBrakingBurn();
    set("Mun", type_Lander, 450, -40, -45000, 0, 70, screen_LNDGRE);
    CHECK(missionContextScreen() == screen_LNDG, "below 500 m DE-ORBIT hands over to POWERED DESCENT");
    set("Mun", type_Lander, 60, -1, -190000, 0.4f, 70, screen_LNDG);
    CHECK(missionContextScreen() == screen_LNDG, "POWERED DESCENT holds through a hover on the Mun (was ORBIT)");
    set("Mun", type_Lander, 300, 15, -190000, 1, 70, screen_LNDG);
    CHECK(missionContextScreen() != screen_LNDG, "climbing away releases the hold");
    set("Mun", type_Lander, 13000, -8, -60000, 0, 70, screen_LNCH);
    CHECK(missionContextScreen() == screen_LNCH, "a late circularisation over the top stays on LAUNCH");
    set("Mun", type_EVA, 3000, -30, -190000, 0, 0, screen_ORB);
    CHECK(missionContextScreen() != screen_LNDGRE, "a Kerbal on EVA is not de-orbiting");
    set("Kerbin", type_Ship, 90000, -50, 20000, 0, 0, screen_ORB);
    state.inAtmo = false;
    CHECK(missionContextScreen() != screen_LNDG, "airless rules only: a Kerbin return is RE-ENTRY's business");
  }

  SECTION("autopilot flying: the phase screen stays (1.24.0)");
  {
    currentBody = getBodyParams("Kerbin");
    state.vesselType = type_Plane; state.situation = sit_Flying; state.inAtmo = true;
    state.radarAlt = 4300; state.altitude = 4500; state.verticalVel = 0; state.periapsis = -598000; state.apoapsis = 5200;
    state.machNumber = 0.6f; state.throttle = 0.7f; state.stageBurnTime = 0; state.targetAvailable = false; _lastTargetInfoMs = 0;
    state.apArmed = false; state.obFlags = state.ldFlags = state.rvFlags = 0;
    state.hpFlags = 0x01; state.hpPitchMode = 4; state.hpLatMode = 2; state.hpThrMode = 1; _lastContextWant = screen_NAV;
    CHECK(missionContextScreen() == screen_NAV, "aircraft autopilot engaged: NAVIGATION stays (was the console)");
    CHECK(apConsoleEngaged() == screen_ACFTAP, "the A/P key's first press finds the aircraft console");
#if INFO_DISP_IS_MISSION_UNIT
    { char b[48]; bool ab; CHECK(apAnnunciation(b, sizeof b, ab) && strcmp(b, "A/P  ALT  HDG  IAS") == 0, "annunciator: A/P  ALT  HDG  IAS"); }
#endif
    state.hpFlags = 0;
    currentBody = getBodyParams("Mun"); state.vesselType = type_Lander; state.situation = sit_SubOrb; state.inAtmo = false;
    state.radarAlt = 18400; state.altitude = 20000; state.verticalVel = -110; state.periapsis = -66700; state.throttle = 0;
    state.ldFlags = 0x03; state.ldMode = 3; _lastContextWant = screen_ORB;
    CHECK(missionContextScreen() == screen_LNDGRE, "BRAKE armed while falling onto the Mun: DE-ORBIT (was the console)");
#if INFO_DISP_IS_MISSION_UNIT
    { char b[48]; bool ab; CHECK(apAnnunciation(b, sizeof b, ab) && strcmp(b, "A/P  BRAKE") == 0, "annunciator: A/P  BRAKE"); }
#endif
    state.ldFlags = 0; state.ldMode = 0;
    { char b[48]; bool ab; CHECK(!apAnnunciation(b, sizeof b, ab), "nothing engaged: no annunciator"); }
  }

  SECTION("ASCENT profile: downrange and the path flown (1.25.0)");
  {
    const bool fs = flightScene; flightScene = true;
    currentBody = getBodyParams("Kerbin");
    state.situation = sit_PreLaunch; state.altitude = 70; state.surfaceVel = 0; state.verticalVel = 0;
    lnchProfileService();
    CHECK(_lpCount == 0 && _lpDownrange == 0.0f, "on the pad: no path, no downrange");
    state.situation = sit_Flying; state.surfaceVel = 500.0f; state.verticalVel = 300.0f;   // 400 m/s across
    for (int i = 0; i < 100; i++) { stubMillis() += 100; state.altitude += 30.0f; lnchProfileService(); }
    CHECK(fabsf(_lpDownrange - 4000.0f) < 50.0f, "10 s at 400 m/s across: 4 km downrange");
    CHECK(_lpCount >= 5 && _lpCount <= 7, "a point every 2 s");
    for (int i = 0; i < 2600; i++) { stubMillis() += 100; lnchProfileService(); }
    CHECK(_lpCount <= LP_N && _lpCount > LP_N / 2, "a long flight halves the history instead of dropping its start");
    CHECK(_lpDr[0] == 0.0f || _lpDr[0] < 1000.0f, "the path still starts at the pad");
    stubMillis() += 5000; const float d0 = _lpDownrange; lnchProfileService();
    CHECK(_lpDownrange == d0, "no integration across a 5 s gap");
    state.situation = sit_Landed; lnchProfileService();
    CHECK(_lpCount == 0 && _lpDownrange == 0.0f, "back on the ground: reset");
    flightScene = fs;
  }

  SECTION("ASCENT prediction and ideal turn (1.25.0)");
  {
    currentBody = getBodyParams("Kerbin"); state.apArmed = false; _lpLiftH = 0.0f;
    float X[LP_SIM_N], H[LP_SIM_N]; int8_t meco; bool out, apex;
    // Straight up at 200 m/s from 10 km, engine off: v^2 / 2g at g(10 km) = 9.49 -> +2,107 m.
    uint8_t n = _lpSimulate(0, 10000, 0, 200, 0, 0, 0, false, 1.0f, 80000, X, H, meco, out, apex);
    CHECK(apex && meco < 0 && fabsf(H[n - 1] - 12107.0f) < 150.0f, "a vertical coast tops out where v^2/2g says");
    // Prograde at 20 m/s^2 from 20 km with plenty of dV: cut at the target, coast to ~80 km.
    n = _lpSimulate(0, 20000, 600, 300, 175, 20.0f, 3000, false, 1.0f, 80000, X, H, meco, out, apex);
    CHECK(meco > 0 && !out && apex && H[n - 1] > 76000.0f && H[n - 1] < 90000.0f, "powered prograde: MECO at the target apoapsis, apex near it");
    n = _lpSimulate(0, 20000, 600, 300, 175, 20.0f, 200, false, 1.0f, 80000, X, H, meco, out, apex);
    CHECK(meco > 0 && out && H[n - 1] < 76000.0f, "a short stage: STAGE OUT before the target, apex below it");
    // The ideal turn from the pad at 15 m/s^2.
    n = _lpSimulate(0, 0, 0, 0, 175, 15.0f, 1.0e9f, true, 1.0f, 80000, X, H, meco, out, apex);
    CHECK(apex && H[n - 1] > 76000.0f && H[n - 1] < 95000.0f && X[n - 1] > 50000.0f, "the ideal turn from the pad reaches the target downrange");
  }

  SECTION("ORBIT planned orbit (1.26.0)");
  {
    currentBody = getBodyParams("Kerbin"); state.gameSOI = "Kerbin";
    state.situation = sit_Orbit; state.apoapsis = 125000; state.periapsis = 115000;
    state.semiMajorAxis = 720000; state.eccentricity = 0.0069f; state.inclination = 6;
    state.argOfPe = 118; state.trueAnomaly = 200; state.orbitalPeriod = 2043;
    state.obFlags = 0; state.obMode = 0; state.obDvTotal = 0;
    state.mnvrDeltaV = 0; state.mnvrTime = 0; state.mnvrDuration = 0;
    OrbScene sc; _orbComputeScene(sc);
    CHECK(!sc.hasPlan && sc.a_px == (float)ORB_MAX_R && sc.cx == ORB_PCX && sc.cy == ORB_CY,
          "no plan: the view is the unplanned one, unchanged");
    const OrbSceneSig s0 = _orbSceneSig(sc);
    const float R = 600000.0f, rad = PI / 180.0f;
    state.mnvrDeltaV = 842; state.mnvrTime = 185; state.mnvrDuration = 48; _orbComputeScene(sc);
    CHECK(sc.hasPlan && sc.planKsp && sc.burnValid && !sc.planShape
          && fabsf(_orbWrap2Pi(sc.burnNu_rad) - 232.6f * rad) < 1.0f * rad,
          "by hand, a KSP node is marked 185 s on (32.6 deg of a 2,043 s orbit), on either unit");
    state.mnvrDeltaV = 0; state.mnvrTime = 0; state.mnvrDuration = 0;
    state.obFlags = 0x01; state.obMode = 2; state.obTargetAp = 250000; state.obTargetPe = 30000;
    state.obTargetInc = 0; state.obDvTotal = 112;
    _orbComputeScene(sc);
#if INFO_DISP_IS_MISSION_UNIT
    CHECK(sc.hasPlan && sc.planShape && sc.burnValid && sc.burnNu_rad == 0.0f, "Ap plan: a planned orbit, burning at Pe");
    CHECK(fabsf(sc.planRap_m - R - 250000) < 1 && fabsf(sc.planRpe_m - R - 115000) < 1
          && fabsf(sc.planArgPe_rad - 118 * rad) < 1e-3f, "Ap plan: Pe stays, Ap goes to the target");
    CHECK(_orbSceneSig(sc) != s0, "arming a plan repaints the scene");
    {
      bool inside = true;
      for (int i = 0; i < 120; i++) {
        float t = i * 2 * PI / 120;
        for (int k = 0; k < 2; k++) {
          float a = k ? sc.planA_px : sc.a_px, e = k ? sc.planEcc : sc.ecc, w = k ? sc.planArgPe_rad : sc.argOfPe_rad;
          float cx = k ? sc.planCx : sc.cx, cy = k ? sc.planCy : sc.cy, b = a * sqrtf(1 - e * e);
          float x = cx + a * cosf(t) * cosf(w) - b * sinf(t) * sinf(w);
          float y = cy - (a * cosf(t) * sinf(w) + b * sinf(t) * cosf(w));
          if (x < PLAN_X0 || x > PLAN_X1 || y < HDR_Y1 || y > PLAN_Y1) inside = false;
        }
      }
      CHECK(inside && sc.planA_px <= ORB_MAX_R + 0.5f, "both orbits fit the panel, below the PLAN line");
    }
    state.obTargetAp = 11400000; _orbComputeScene(sc);
    CHECK(sc.planA_px <= ORB_MAX_R + 0.5f && sc.a_px < 40.0f, "a Mun-altitude Ap: the view scales to the planned orbit");
    state.obTargetAp = 90000; _orbComputeScene(sc);
    CHECK(fabsf(sc.planRap_m - R - 115000) < 1 && fabsf(sc.planRpe_m - R - 90000) < 1
          && fabsf(sc.planArgPe_rad - (118 + 180) * rad) < 1e-3f, "Ap below Pe: the burn point becomes Ap");
    CHECK(sc.planCol == TFT_SKY, "a plan clear of the atmosphere is sky blue");
    state.obMode = 3; _orbComputeScene(sc);
    CHECK(fabsf(sc.burnNu_rad - (float)PI) < 1e-5f && fabsf(sc.planRpe_m - R - 30000) < 1 && fabsf(sc.planRap_m - R - 125000) < 1,
          "Pe plan: burn at Ap, Pe to the target");
    CHECK(sc.planCol == TFT_YELLOW, "a planned Pe in the atmosphere is yellow, like the orbit");
    state.obMode = 4; _orbComputeScene(sc);
    CHECK(sc.planIncl && !sc.planShape && sc.burnAtAN && fabsf(sc.planIncl_deg) < 1e-3f,
          "INC plan: the plane edge-on, at the nearer node (AN 42 deg ahead, DN 222)");
    state.obMode = 1; state.mnvrTime = 185; _orbComputeScene(sc);
    CHECK(sc.burnValid && !sc.planKsp && fabsf(_orbWrap2Pi(sc.burnNu_rad) - 232.6f * rad) < 1.0f * rad,
          "NODE armed: the autopilot's plan, at the node point");
    state.mnvrTime = 0; _orbComputeScene(sc);
    CHECK(sc.hasPlan && !sc.burnValid, "NODE without a time: the PLAN line only");
    state.obMode = 2; state.obDvTotal = 0; _orbComputeScene(sc);
    CHECK(!sc.hasPlan, "no plan sent (dV 0): nothing drawn");
    state.obDvTotal = 112; state.eccentricity = 1.2f; state.apoapsis = -1; _orbComputeScene(sc);
    CHECK(!sc.hasPlan, "an escape trajectory takes no plan");
    state.eccentricity = 0.0069f; state.apoapsis = 125000;
#else
    CHECK(!sc.hasPlan, "unit 1 draws no autopilot plan: it receives no 0xA8 targets");
#endif
    state.obFlags = 0; state.obMode = 0; state.obDvTotal = 0;
  }

  SECTION("orbital modes 5-8 (1.30.0, master 0.18.0)");
  {
    // the frame: 52 bytes as the master sends this display, 60 as it sends the expansion
    bool lensOk = true;
    for (uint8_t len : { (uint8_t)56, (uint8_t)60, (uint8_t)52 }) {
      uint8_t b[60] = {}; b[0] = 0xA8; b[1] = 0x01; b[2] = 5; b[3] = 1; b[6] = 2;
      float dv = 85; memcpy(&b[8 + 5 * 4], &dv, 4);
      state.obMode = 0; state.obSub = 0;
      processStatusPush(b, len);
      if ((len == 56) != (state.obMode == 0)) lensOk = false;
    }
    CHECK(lensOk, "0xA8: 52 and 60 bytes read, 56 dropped");
    CHECK(state.obMode == 5 && state.obSub == 2, "mode 5, byte 6 = 2 (Pe)");
    struct { uint8_t m, s; const char *n; } names[] = { { 5, 1, "CIRC Ap" }, { 5, 2, "CIRC Pe" }, { 6, 1, "MATCH AN" }, { 6, 2, "MATCH DN" },
                                                       { 7, 0, "KILL REL" }, { 8, 0, "TRANSFER" }, { 2, 0, "Ap" }, { 9, 0, "BURN" } };
    bool ok = true;
    for (auto &n : names) { state.obMode = n.m; state.obSub = n.s; if (strcmp(obModeName(), n.n)) { ok = false; printf("  mode %u: %s\n", n.m, obModeName()); } }
    CHECK(ok, "the ORBITAL AP banner names modes 5-8, and never reads past its list");
    state.obMode = 7;
    CHECK(!obArmedMode(0) && !obArmedMode(1) && !obArmedMode(2) && !obArmedMode(3), "KILL REL armed: none of the four burn buttons lit");
    CHECK(!strcmp(hpReasonLabel(HP_REASON_TOO_CLOSE), "TOO CLOSE") && HP_REASON_TOO_CLOSE == 25 && HP_REASON_PE_ATMO == 32
          && !strcmp(hpReasonLabel(HP_REASON_PE_ATMO), "Pe IN ATMOSPHERE") && !strcmp(hpReasonLabel(HP_REASON_MATCH_FIRST), "MATCH FIRST"),
          "reasons 25-32 have their labels");
#if INFO_DISP_IS_MISSION_UNIT
    currentBody = getBodyParams("Kerbin"); state.gameSOI = "Kerbin";
    state.situation = sit_Orbit; state.apoapsis = 125000; state.periapsis = 85000;
    state.semiMajorAxis = 705000; state.eccentricity = 0.0284f; state.inclination = 6;
    state.argOfPe = 118; state.trueAnomaly = 200; state.orbitalPeriod = 1900;
    state.mnvrDeltaV = 0; state.mnvrTime = 0;
    state.obFlags = 0x01; state.obMode = 5; state.obSub = 1; state.obDvTotal = 22;
    OrbScene sc; _orbComputeScene(sc);
    const float R = 600000.0f;
    CHECK(sc.hasPlan && sc.planShape && fabsf(sc.burnNu_rad - (float)PI) < 1e-5f && sc.planEcc < 1e-4f
          && fabsf(sc.planRap_m - R - 125000) < 1, "CIRC Ap: a circle at Ap's radius, burning at Ap");
    state.obSub = 2; _orbComputeScene(sc);
    CHECK(sc.planShape && sc.burnNu_rad == 0.0f && fabsf(sc.planRpe_m - R - 85000) < 1 && sc.planEcc < 1e-4f,
          "CIRC Pe: a circle at Pe's radius, burning at Pe");
    state.obMode = 6; state.obSub = 1; _orbComputeScene(sc);
    CHECK(sc.hasPlan && !sc.planShape && !sc.burnValid && !sc.planIncl, "MATCH: the PLAN line, the orbit unchanged");
    state.obMode = 8; _orbComputeScene(sc);
    CHECK(!sc.hasPlan, "TRANSFER: no plan drawn here");
#endif
    state.obFlags = 0; state.obMode = 0; state.obSub = 0; state.obDvTotal = 0;
  }

#if INFO_DISP_UNIT == 1
  SECTION("AIRCRAFT autopilot targets (1.28.0, E-23)");
  {
    const bool fs = flightScene; flightScene = true; ctl(ST_PROCEED);
    uint8_t ac[48] = { 0xA6, 0x01, 4, 2, 1, 0, 255, 0 };
    float f[10] = { 5.0f, 3.0f, 0.0f, 4500.0f, 0.0f, 280.0f, 190.0f, 0.62f, 3.0f, 0.7f };
    memcpy(&ac[8], f, sizeof f);
    processStatusPush(ac, 48);
    CHECK(state.hpFlags == 0x01 && state.hpPitchMode == 4 && state.hpAlt == 4500.0f && state.hpHdg == 280.0f,
          "unit 1 takes the aircraft frame the master now sends it");
    char b[48]; bool ab = false;
    CHECK(apAnnunciation(b, sizeof b, ab) && strcmp(b, "A/P  ALT  HDG  IAS") == 0 && !ab, "title bar: A/P  ALT  HDG  IAS");
    switchToScreen(screen_ACFT); setManualScreenLatch(); frames(3);
    CHECK(_acftTgtShown[0] == "4,500 m" && _acftTgtShown[1] == "190 m/s" && _acftPrevHdgBug == 280.0f,
          "the ALT and IAS targets under their labels, the HDG bug on the tape");
    uint8_t sm[10] = { 0xAA, 0, 0, 0, 0, 0, 0, 0, 1, 0 };
    processSummary(sm, 10); frames(2);
    CHECK(!apAnnunciation(b, sizeof b, ab) && _acftTgtShown[0] == "" && _acftPrevHdgBug < -9000.0f,
          "disengaged (the summary's flags): no modes, no targets");
    flightScene = fs;
  }
#endif

  SECTION("ROVER MAP (1.27.0)");
  {
    const bool fs = flightScene; flightScene = true;
    currentBody = getBodyParams("Mun"); state.vesselType = type_Rover; state.situation = sit_Landed;
    state.radarAlt = 1.5f; state.targetAvailable = false; state.rvFlags = 0;
    state.surfaceVel = 10.0f; state.verticalVel = 0.0f; state.srfVelHeading = 0.0f; state.heading = 0.0f;
    rovrMapClear(); rovrMapService();
    CHECK(_rmCount == 1 && _rmX[0] == 0.0f && _rmY[0] == 0.0f, "the trail starts where the rover is");
    for (int i = 0; i < 200; i++) { stubMillis() += 500; rovrMapService(); }
    CHECK(fabsf(_rmPy - 1000.0f) < 2.0f && fabsf(_rmPx) < 0.5f && fabsf(_rmTrail - 1000.0f) < 2.0f,
          "100 s north at 10 m/s: 1 km north, 1 km driven");
    CHECK(_rmCount <= RM_N && _rmCount > RM_N / 2 && _rmX[0] == 0.0f && _rmY[0] == 0.0f,
          "past 256 points the trail halves and keeps its start");
    state.verticalVel = 6.0f; float y0 = _rmPy;
    for (int i = 0; i < 20; i++) { stubMillis() += 500; rovrMapService(); }
    CHECK(fabsf(_rmPy - y0 - 80.0f) < 1.0f, "only the horizontal speed counts (10 m/s with 6 down: 8 m/s)");
    state.verticalVel = 0.0f; y0 = _rmPy;
    stubMillis() += 5000; rovrMapService();
    CHECK(_rmPy == y0, "no integration across a 5 s gap");
    state.situation = sit_Flying; state.radarAlt = 120.0f; y0 = _rmPy; const uint16_t n0 = _rmCount;
    for (int i = 0; i < 10; i++) { stubMillis() += 500; rovrMapService(); }
    CHECK(_rmPy == y0 && _rmCount == n0, "120 m up off a crest: paused, not cleared");
    state.situation = sit_Landed; state.radarAlt = 1.5f;
    state.srfVelHeading = 90.0f; state.heading = 90.0f;
    for (int i = 0; i < 20; i++) { stubMillis() += 500; rovrMapService(); }
    CHECK(fabsf(_rmPx - 95.0f) < 1.0f, "back down and east: 95 m in 10 s (the first step after a pause restarts the clock)");
    {
      const float brg = _rmWrap360(atan2f(-_rmPx, -_rmPy) * (180.0f / PI));
      CHECK(fabsf(brg - 185.0f) < 1.0f, "HOME: back to the start bears 185 deg");
      printf("    rover at %.1f E %.1f N, trail %.0f m, %u points\n", _rmPx, _rmPy, _rmTrail, (unsigned)_rmCount);
    }
    _rmRing = 4; _rmPickRing();
    CHECK(RM_RINGS[_rmRing] == 500.0f, "no target: rings of 500 m hold the 1.1 km trail");
    state.targetAvailable = true; state.tgtDistance = 110.0f; state.tgtHeading = 60.0f; _rmPickRing();
    CHECK(RM_RINGS[_rmRing] == 50.0f, "a target 110 m off: rings of 50 m");
    state.tgtDistance = 850.0f; _rmPickRing();
    CHECK(RM_RINGS[_rmRing] == 500.0f, "and 850 m off: rings of 500 m");
    state.tgtDistance = 700.0f; _rmPickRing();
    CHECK(RM_RINGS[_rmRing] == 500.0f, "coming closer, the scale holds until well inside the next one down");
#if INFO_DISP_IS_MISSION_UNIT
    {   // E-22: MARKs from the expansion, counted in byte 9 of the master's summary
      uint8_t sm[10] = { 0xAA, 0, 0, 0, 0, 0, 0, 0, 1, 7 };
      _rmMarkBaseValid = false;
      processSummary(sm, 10);
      CHECK(rovrMapMarkCount() == 0, "MARK: the first summary only sets the base");
      sm[9] = 8; processSummary(sm, 10);
      CHECK(rovrMapMarkCount() == 1 && _rmMx[0] == _rmPx && _rmMy[0] == _rmPy && _rmMn[0] == 1,
            "MARK: one step of the count drops mark 1 at the rover");
      processSummary(sm, 10);
      CHECK(rovrMapMarkCount() == 1, "MARK: the same count again (every cycle) adds nothing");
      sm[9] = 10; processSummary(sm, 10);
      CHECK(rovrMapMarkCount() == 3 && _rmMn[2] == 3, "MARK: two steps (one summary lost) drop two");
      sm[9] = 200; processSummary(sm, 10);
      CHECK(rovrMapMarkCount() == 3, "MARK: a jump (a master restart) only takes a new base");
      for (int i = 0; i < 20; i++) { sm[9]++; processSummary(sm, 10); }
      CHECK(rovrMapMarkCount() == RM_MARKS && _rmMn[0] == 23 - RM_MARKS + 1, "MARK: the last 16 are kept");
      processSummary(sm, 9);
      CHECK(rovrMapMarkCount() == RM_MARKS, "MARK: a 9-byte summary (older master) changes nothing");
      sm[9]++; sm[0] = 0xAA; processSummary(sm, 10); frames(1);
      switchToScreen(screen_MAP); frames(2);
      CHECK(activeScreen == screen_MAP, "the map draws with its marks");
    }
#endif
    { uint8_t vs = 1; feed(VESSEL_CHANGE_MESSAGE, &vs, 1); }
    CHECK(_rmCount == 0 && _rmTrail == 0.0f, "a vessel change clears the trail");
    CHECK(rovrMapMarkCount() == 0, "and its marks");
    state.vesselType = type_Ship; rovrMapService();
    CHECK(_rmCount == 0, "a ship on the ground starts no trail");
    state.vesselType = type_Rover; state.targetAvailable = false;
#if INFO_DISP_IS_MISSION_UNIT && !INFO_DISP_MAP_ON_KEY6
    switchToScreen(screen_NAV); setManualScreenLatch(); frames(2);
    tap(SIDEBAR_X + SIDEBAR_W / 2, 3 * (SCREEN_H / SB_BTN_COUNT) + 50);
    CHECK(activeScreen == screen_MAP, "the TGT key's ring: NAV, then the map");
    tap(SIDEBAR_X + SIDEBAR_W / 2, 3 * (SCREEN_H / SB_BTN_COUNT) + 50);
    CHECK(activeScreen == screen_TGT, "and back round to TARGET");
    switchToScreen(screen_NAV); setManualScreenLatch(); frames(2);
    tap(SIDEBAR_X + SIDEBAR_W / 2, 5 * (SCREEN_H / SB_BTN_COUNT) + 50);
    CHECK(activeScreen == screen_ROVRAP, "key 6 is A/P: a rover on the ground gets its console");
    CHECK(strcmp(SB_BTN_IDS[5], "A/P") == 0, "key 6 reads A/P");
#endif
#if INFO_DISP_MAP_ON_KEY6
    SECTION("the expansion has the consoles (INFO_DISP_EXPANSION_CONSOLE = 1, E-16)");
    CHECK(SB_BTN_SCREEN[5] == screen_MAP && strcmp(SB_BTN_IDS[5], "MAP") == 0, "key 6 is MAP");
    switchToScreen(screen_NAV); setManualScreenLatch(); frames(2);
    tap(SIDEBAR_X + SIDEBAR_W / 2, 5 * (SCREEN_H / SB_BTN_COUNT) + 50);
    CHECK(activeScreen == screen_MAP && screenToButton(screen_MAP) == 5, "key 6: the ROVER MAP, lit on key 6");
    tap(SIDEBAR_X + SIDEBAR_W / 2, 5 * (SCREEN_H / SB_BTN_COUNT) + 50);
    CHECK(activeScreen == screen_MAP, "a repeat press stays on the map (single-mode)");
    switchToScreen(screen_NAV); setManualScreenLatch(); frames(2);
    tap(SIDEBAR_X + SIDEBAR_W / 2, 3 * (SCREEN_H / SB_BTN_COUNT) + 50);
    CHECK(activeScreen == screen_TGT, "the TGT ring is TGT, DOCK, NAV again");
    state.hpFlags = 0x01; state.hpPitchMode = 4; frames(2);
    bool anyConsole = false;
    for (uint8_t b = 0; b < SB_BTN_COUNT; b++) {
      tap(SIDEBAR_X + SIDEBAR_W / 2, b * (SCREEN_H / SB_BTN_COUNT) + 50);
      for (int r = 0; r < 4; r++) {
        if (_isConsoleScreen(activeScreen)) anyConsole = true;
        tap(SIDEBAR_X + SIDEBAR_W / 2, b * (SCREEN_H / SB_BTN_COUNT) + 50);
      }
    }
    CHECK(!anyConsole, "no key, first press or repeat, reaches an autopilot console");
    char ab[48]; bool abo = false;
    CHECK(apAnnunciation(ab, sizeof ab, abo) && strncmp(ab, "A/P  ALT", 8) == 0, "an engaged autopilot is still annunciated");
    state.hpFlags = 0; state.hpPitchMode = 0;
#endif
    flightScene = fs;
  }

  SECTION("DE-ORBIT braking plan");
  {
    currentBody = getBodyParams("Mun");
    // 480 m/s across and 110 down at 20 km: just after a de-orbit burn from 30 km.
    state.situation = sit_SubOrb; state.radarAlt = 18400; state.altitude = 20000; state.verticalVel = -110;
    state.surfaceVel = 492.4f; state.stageDeltaV = 780; state.stageBurnTime = 70; state.ldFlags = 0;
    DeorbPlan p; _doComputePlan(p);
    printf("    plan: impact %.0f s, ign %.0f s at %.0f m, burn %.0f s to %.0f m, touch %.0f s, stop dV %.0f\n",
           p.tImpact, p.tIgn, p.hIgn, p.tBurn, p.hEnd, p.tTouch, p.stopDv);
    CHECK(p.falling && p.tImpact > 60 && p.tImpact < 240, "no-burn impact in a plausible window");
    CHECK(p.tIgn > 0 && p.tIgn < p.tImpact && !p.late, "the ignition point is ahead, before the impact");
    CHECK(p.hIgn > p.margin, "ignition is above the margin");
    CHECK(p.stopDv > 480 && p.stopDv < 1000, "stopping costs at least the speed, and a plausible gravity loss");
    CHECK(p.hEnd >= p.margin, "the planned burn ends above the margin");
    state.stageDeltaV = 0; state.stageBurnTime = 0; _doComputePlan(p);
    CHECK(p.tIgn < 0 && p.a == 0, "no thrust on the stage: no ignition point");
    state.stageDeltaV = 780; state.stageBurnTime = 70;
    state.ldFlags = 0x03; state.ldAccelEst = 15.0f; state.ldAccelSource = 1; state.ldMargin = 300; state.ldDescRate = -4;
    _doComputePlan(p);
    CHECK(p.ap && p.margin == 300 && p.a == 15.0f, "with BRAKE armed the autopilot's figures are used");
    state.ldFlags = 0;
  }

  SECTION("SPACECRAFT STAGE cue (1.23.0)");
  {
    _missionShadowWant = screen_COUNT; _lastContextWant = screen_COUNT;   // no mission screen held
    state.situation = sit_Flying; state.throttle = 1.0f; state.stageDeltaV = 0.2f; state.totalDeltaV = 2400;
    CHECK(_scftStageCue(), "a spent stage under power with dV above it: STAGE");
    state.totalDeltaV = 0.2f;
    CHECK(!_scftStageCue(), "nothing left to stage to: no cue");
    state.totalDeltaV = 2400; state.throttle = 0.0f;
    CHECK(!_scftStageCue(), "throttle closed: no cue");
    state.throttle = 1.0f; state.situation = sit_PreLaunch;
    CHECK(!_scftStageCue(), "not on the pad");
    state.situation = sit_Flying; state.stageDeltaV = 900;
    CHECK(!_scftStageCue(), "a stage with dV: no cue");
    state.stageDeltaV = 0.2f; currentBody = getBodyParams("Kerbin"); state.apoapsis = 40000;
    _missionShadowWant = screen_LNCH; _lastContextWant = screen_LNCH;
    CHECK(!_scftStageCue(), "not while ASCENT shows its own STAGE indicator");
    state.apoapsis = 80000;
    CHECK(_scftStageCue(), "but on CIRCULARIZATION, which has none");
    _missionShadowWant = screen_COUNT; _lastContextWant = screen_COUNT;
  }
  printf("Status byte 1 bit 3: AUTO (1.29.0, the checklists)\n");
  {
    uint8_t pk[I2C_PACKET_SIZE];
    clearManualScreenLatch(); fillI2CPacketBuffer(pk);
    CHECK(pk[1] & 0x08, "no screen latched by hand: AUTO set");
    setManualScreenLatch(); fillI2CPacketBuffer(pk);
    CHECK(!(pk[1] & 0x08), "a screen picked by hand: AUTO clear");
    clearManualScreenLatch(); fillI2CPacketBuffer(pk);
    CHECK(pk[1] & 0x08, "the latch released: AUTO again");
  }
  return stDone();
}
