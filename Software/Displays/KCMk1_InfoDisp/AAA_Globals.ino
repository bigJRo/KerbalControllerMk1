/***************************************************************************************
   AAA_Globals.ino -- Variable definitions for Kerbal Controller Mk1 Information Display
   All global variable instances are owned here.
****************************************************************************************/
#include "KCMk1_InfoDisp.h"


/***************************************************************************************
   DISPLAY AND TOUCH
****************************************************************************************/
KCM_TFT     infoDisp  = KCM_TFT(KCM_TFT_RS, KCM_TFT_CS, KCM_TFT_RESET);
TouchResult lastTouch;
KCMDoubleBuffer infoDB;


/***************************************************************************************
   SIMPIT OBJECT
   Moved here from SimpitHandler.ino (#9) — owned in globals alongside other
   shared objects. SerialUSB1 is the second USB COM port, dedicated to KSP telemetry.
****************************************************************************************/
KerbalSimpit simpit(SerialUSB1);


/***************************************************************************************
   SCREEN STATE
****************************************************************************************/
ScreenType activeScreen = SCREEN_HOME;   // per-unit home screen (KCMk1_InfoDisp.h)
ScreenType prevScreen   = screen_COUNT;  // sentinel -- forces chrome on first loop


/***************************************************************************************
   FLIGHT STATE
****************************************************************************************/
bool simpitConnected = false;  // true after Simpit handshake succeeds
bool _pendingContextSwitch = false;  // set on vessel change; cleared when FLIGHT_STATUS arrives
bool _pendingDockCheck     = false;  // set after context switch; cleared when TARGETINFO arrives
uint32_t _lastTargetInfoMs = 0;      // millis() of the last TARGETINFO; 0 = none since vessel switch
bool flightScene     = false;  // true when KSP is in a flight scene
bool idleState       = false;  // true when master wants standby when not in flight


/***************************************************************************************
   CELESTIAL BODY (derived from gameSOI — not stored in AppState)
   Updated whenever state.gameSOI changes. Access radius via currentBody.radius.
   Initialised to Kerbin so screens work before first Simpit or demo SOI update.
****************************************************************************************/
BodyParams currentBody;


/***************************************************************************************
   APPLICATION STATE
****************************************************************************************/
AppState state;


/***************************************************************************************
   SWITCH TO SCREEN
   Sets activeScreen and forces a full chrome redraw on the next loop pass by
   resetting prevScreen to the sentinel value screen_COUNT.
   Always use this function — never set activeScreen directly.
****************************************************************************************/
void switchToScreen(ScreenType s) {
  activeScreen     = s;
  prevScreen       = screen_COUNT;
}


/***************************************************************************************
   CONTEXT SCREEN SELECTION
   Returns the most operationally relevant screen for the current vessel state.
   Evaluated every frame by updateContextScreen() below, and directly at the
   vessel-change and flight-scene-entry boundaries in SimpitHandler.ino.

   The single-display ladder this replaces interleaved two unrelated questions —
   "what am I flying?" (vessel type) and "what phase am I in?" (mission situation) —
   and had to rank one above the other. Vessel type won, so the phase rules below it
   were masked: a spaceplane on the pad never saw the pre-launch board, and neither a
   spaceplane nor a rover closing on a target ever auto-routed to DOCKING. That was
   not a bug in the ordering; it is what happens when one screen must answer both
   questions. With two panels each ladder gets its own display and neither masks the
   other, so both are complete.

     Info Display 1 (panel A1) — vehicle-type ladder. Holds the PFD family.
     Info Display 2 (panel B1) — mission-phase ladder. Holds the plan/target views.

   contextScreen() is the single entry point; it dispatches on INFO_DISP_UNIT so the
   call sites in SimpitHandler.ino stay unit-agnostic.
****************************************************************************************/

/***************************************************************************************
   THE LADDER'S OWN PREVIOUS ANSWER
   Several mission rules widen their threshold once their screen has been chosen, so the
   panel does not oscillate while a vessel sits on a boundary -- DOCKING is entered at
   200 m and left at 250, MANEUVER at 600 s and left at 700, and so on.

   Those bands used to be keyed on `activeScreen`, which was wrong in a way that made a
   sidebar press undo itself. switchToScreen() sets activeScreen, so pressing away from
   an auto-chosen screen COLLAPSED its band in the same frame: parked at 220 m the panel
   shows DOCKING (inside the 250 m release limit), you press PFD, activeScreen is no
   longer DOCK, the limit snaps back to 200, 220 no longer qualifies, and the ladder's
   answer changes -- which releases the manual latch that press had just set against it,
   and the router switches you somewhere else on the very same pass. Nothing in the
   telemetry had to move. Every band had such a trap: 200-250 m on DOCKING, 600-700 s on
   MANEUVER, 10-12 km on POWERED DESCENT, 150-200 and 2000-2400 m on TARGET, and 0 to
   -20 m/s of vertical speed on LAUNCH, which is where anything coasting near apoapsis
   sits.

   Keying them on what the LADDER last recommended instead makes contextScreen() a
   function of telemetry and its own history and nothing else -- where the pilot has
   navigated cannot perturb it, so a latch stays pinned to a snapshot that is still
   valid. It also fixes the quieter half of the same bug: with the old test the
   hysteresis did nothing at all while the pilot was parked on a manually chosen screen,
   so the ladder's answer could oscillate across a threshold on its own and release
   latches with no press involved at all.

   screen_COUNT means "no previous answer" -- the entry thresholds apply, which is what
   must happen on the first evaluation and after a vessel change.
****************************************************************************************/
static ScreenType _lastContextWant = screen_COUNT;
// Info Display 1 runs the mission ladder too, in the background, with its own history:
// SPACECRAFT shows descent rows while the mission panel has a descent up (1.23.0). Both
// panels see the same telemetry, so this is the other panel's automatic answer. It does
// not see the other panel's manual picks, its dwell, or the autopilot frames (sent to
// Info Display 2 only), which is why rule 0 never fires here.
static ScreenType _missionShadowWant = screen_COUNT;

// Switch dwell, declared here rather than beside updateContextScreen() because
// resetContextRouting() below has to see it and the Arduino builder hoists function
// prototypes but not variables. See updateContextScreen() for what the two dwells are
// for and why a press gets the longer one.
static uint32_t _lastSwitchMs        = 0;
static bool     _lastSwitchWasManual = false;

// Everything the router remembers belongs to the vessel and scene it was learned in: the
// ladder's previous answer, and the pilot's last press. A vessel change retires both, in
// the same breath as the manual latch it already released.
void resetContextRouting() {
  _lastContextWant     = screen_COUNT;
  _missionShadowWant   = screen_COUNT;
  _lastSwitchWasManual = false;
}


// ── Info Display 1: vehicle-type ladder ─────────────────────────────────────────────
// Answers "what am I flying?" and nothing else. This is pfdContextScreen() plus the
// recoverable-vessel rule: a piece of debris or a spent probe has no useful attitude
// display, so VEHICLE INFO is the right PFD-family member for it.
//
// The pre-launch exclusion is load-bearing. KSP reports a vessel on the pad as
// recoverable — you can recover it without launching — so a bare isRecoverable test
// puts VEHICLE INFO up on the pad, which is exactly where the pilot wants the PFD.
// The old combined ladder never hit this because its pre-launch rule sat above its
// recoverable rule and shielded it; splitting the ladders moved the pre-launch rule
// to the other panel and left this one exposed. The shield is restored explicitly
// rather than by ordering, since there is no longer a pre-launch rule here to hide
// behind. Landed-and-recoverable after a flight still routes to VEHICLE INFO, which
// is the case the rule was written for.
ScreenType vehicleContextScreen() {
  // This panel answers one question and admits no exceptions: what am I flying? The
  // answer is always an instrument for the vehicle — rover, aircraft or spacecraft.
  //
  // VEHICLE INFO used to be routed here for a recoverable vessel, and it is a status
  // summary rather than an instrument, so it belongs to the mission panel — which now
  // routes to it from the surface rule. Keeping it on both produced the one pairing
  // where the two panels showed the same screen (a capsule down and awaiting
  // recovery), and, until the precedence fix, replaced the rover screen with a static
  // summary while the rover was being driven. It remains one press away on this
  // panel's own VEH key.
  return pfdContextScreen();   // rover -> ROVR, plane in atmosphere -> ACFT, else SCFT
}

// ── Info Display 2: mission-phase ladder ────────────────────────────────────────────
// Answers "what phase am I in?" and nothing else, highest priority first. An engaged
// autopilot does not change the answer (1.24.0): its console is one press of A/P away.
//   1. Pre-launch                        -> LAUNCH (pre-launch board)
//  1a. Rover on or just off the ground   -> ROVER MAP (1.27.0; was TARGET or VEHICLE INFO)
//   2. Descending into an atmosphere     -> RE-ENTRY (fast, or unpowered at any speed)
//  2c. Falling onto an airless body      -> DE-ORBIT (RE-ENTRY's airless mode), then
//                                           POWERED DESCENT from the braking burn
//   3. Descending close to the ground    -> POWERED DESCENT
//   4. Aircraft flying in an atmosphere  -> NAVIGATION
//   5. Target inside docking range       -> DOCKING
//   6. Landed or splashed                -> TARGET if one is set, else VEHICLE INFO
//   7. Climbing towards an orbit yet to exist -> LAUNCH (ascent / circularisation)
//   8. Burn imminent (or running)        -> MANEUVER
//   9. Target in the approach window     -> TARGET
//  10. On EVA                            -> TARGET
//  11. Everything else                   -> ORBIT
//
// ORBIT as the resting state is the change that the second panel pays for. The
// single-display ladder deliberately never auto-selected it ("Orbit is manual-select
// from the sidebar") because doing so would have stolen the pilot's attitude
// reference. Info Display 1 now holds that permanently, so the plan view is free to
// be where this panel sits when nothing more urgent is happening.
//
// Rules 4 and 5 are new for the same reason, and both are bounded rather than bare
// existence tests — see TGT_CONTEXT_MAX_M / MNVR_CONTEXT_LEAD_S in AAA_Config.ino.
// No propellant on board: neither liquid fuel nor oxidizer anywhere on the vessel. Only
// once an LF/OX message has arrived for this vessel (KSP1 needs Alternate Resource Panel
// for those channels), so a setup without the mod behaves exactly as before.
bool noPropellant() {
  return state.propSeen && state.lfAmount < PROP_EMPTY_UNITS && state.oxAmount < PROP_EMPTY_UNITS;
}

// Applied after a stage readout has picked its colour: with no propellant the readout
// does not apply, so it takes the neutral "not applicable" dark grey and no warning tier.
void propNeutral(uint16_t &fg, uint16_t &bg) {
  if (noPropellant()) { fg = TFT_DARK_GREY; bg = TFT_BLACK; }
}

// Is there a target? targetAvailable alone is not enough -- KSP can report false while
// TARGETINFO is still arriving (observed in KSP1) -- and tgtDistance alone is worse: it
// is never cleared, so a target dropped inside 200 m kept the panel on DOCKING, showing
// NO TARGET SET, for the rest of the flight. Either signal counts while it is current.
bool targetPresent() {
  return state.targetAvailable ||
         (_lastTargetInfoMs != 0 && millis() - _lastTargetInfoMs < TGT_INFO_FRESH_MS);
}

// The engines are thrusting, and have been for DEORB_BURN_CONFIRM_MS: the braking burn
// has started (rule 2c). A short trim burn on the way down is not one.
bool deorbBrakingBurn() {
  static uint32_t since = 0;
  static bool     on    = false;
  const bool thrust = (state.throttle > REENTRY_HOLD_THROTTLE && state.stageBurnTime > 0.0f);
  if (!thrust) { on = false; return false; }
  const uint32_t now = millis();
  if (!on) { on = true; since = now; }
  return (now - since) >= DEORB_BURN_CONFIRM_MS;
}

ScreenType missionContextScreen() {
  // (No rule 0 since 1.24.0. It routed to the console of an engaged autopilot, so the
  //  phase screen -- and every mark an autopilot adds to it -- vanished while the
  //  autopilot flew. The panel now stays on the phase screen, which carries the
  //  autopilot's mode annunciator in its title bar and its marks where it has them; the
  //  A/P key's first press goes straight to the engaged console. Pairing review,
  //  2026-12-05.)

  // 1. Pre-launch -> launch screen (shows the pre-launch board). Unlike the old
  //    combined ladder this is reached by planes and rovers too: their vessel-type
  //    routing now happens on the other panel and no longer masks the phase.
  if (state.situation & sit_PreLaunch)
    return screen_LNCH;

  // 1a. A rover on the ground, or just off it -> TARGET when one is set, otherwise
  //     VEHICLE INFO (the surface rule, 6, answered early). A rover is a ground vehicle:
  //     airborne off a crest it is not "landed", and the rules below sent it to POWERED
  //     DESCENT as it dropped or to ORBIT (gap G4); within 200 m of its target the
  //     docking rule gave it port alignment for a waypoint flag (gap G3). Rule 5 also
  //     excludes rovers, for a rover-typed vessel flying above ROVR_CTX_HOP_M.
  //     From 1.27.0 both are the ROVER MAP, with or without a target: the rendezvous
  //     scope and the recovery summary stay one press away on their keys.
  if (state.vesselType == type_Rover &&
      ((state.situation & (sit_Landed | sit_Splashed)) ||
       (state.radarAlt > 0.0f && state.radarAlt < ROVR_CTX_HOP_M)))
    return screen_MAP;

  // 2. Coming down under an atmosphere -> RE-ENTRY. The test is the RE-ENTRY screen's
  //    own corridor classifier, so the rule and the screen cannot disagree about what
  //    counts as a re-entry, and it fires before entry interface — which is when the
  //    pilot wants the corridor tape, not after. The speed gate is what keeps it off
  //    an aircraft in level flight, whose periapsis is far underground and therefore
  //    "in the corridor" by the bare test.
  //
  //    Once chosen it HOLDS to the ground. The Mach 3 gate used to release it mid-
  //    descent: a capsule then sat on ORBIT from Mach 3 down to 10 km and spent its whole
  //    parachute phase on POWERED DESCENT, whose fuel rows read white on red for a
  //    vessel with no engine, while the chute states it needed were on this screen.
  //    The hold ends on touchdown, on climbing away (a skip that clearly leaves), on
  //    leaving the atmosphere, or when the engines thrust -- a powered landing, which
  //    rule 3 then takes. Planes are excluded: below Mach 3 a spaceplane is an aircraft
  //    again and wants NAVIGATION (rule 4), as the landing autopilot's ENTRY hands over.
  if (_lastContextWant == screen_LNDGRE && currentBody.hasAtmo && state.inAtmo &&
      state.vesselType != type_Plane &&
      !(state.situation & (sit_Landed | sit_Splashed)) &&
      state.verticalVel < REENTRY_HOLD_CLIMB_MS &&
      !(state.throttle > REENTRY_HOLD_THROTTLE && state.stageBurnTime > 0.0f))
    return screen_LNDGRE;
  if (currentBody.hasAtmo && state.verticalVel < 0.0f) {
    ReCorridor corr = _reCorridor();
    int8_t reg = _rePeRegime(corr, state.periapsis);
    bool comingIn = (!state.inAtmo || state.machNumber > REENTRY_CTX_MACH);
    if ((reg == 0 || reg == 1) && comingIn) return screen_LNDGRE;
  }
  //    2b. An UNPOWERED descent inside the atmosphere -> RE-ENTRY too (1.22.0, gap G1).
  //    The corridor test above needs Mach 3 or a start outside the atmosphere, so a slow
  //    return -- a suborbital capsule falling back at Mach 1.5 -- never qualified: it sat
  //    on ORBIT on the way down and reached POWERED DESCENT under parachutes, whose fuel
  //    rows read red for a vessel with no engine. Once chosen, the hold above carries it
  //    to touchdown. Not once a powered descent has started (the engines in use, rule 3
  //    owns it): a pulsed landing burn must not flip the panel between the two screens.
  if (currentBody.hasAtmo && state.inAtmo &&
      state.vesselType != type_Plane && state.vesselType != type_EVA &&
      !(state.situation & (sit_Landed | sit_Splashed)) &&
      state.verticalVel < REENTRY_CTX_FALL_MS &&
      _lastContextWant != screen_LNDG &&
      !(state.throttle > REENTRY_HOLD_THROTTLE && state.stageBurnTime > 0.0f))
    return screen_LNDGRE;

  // 2c. Falling from orbit onto a body with no atmosphere -> DE-ORBIT (RE-ENTRY's airless
  //     mode, 1.23.0, gap G2). Rule 7's "no orbit yet" test turned upside down: the
  //     periapsis is below the highest terrain (minSafe) and the vessel is coming down.
  //     Until now nothing watched this stretch: a lander leaving Mun orbit sat on ORBIT
  //     until POWERED DESCENT took it at 10 km, after the braking burn should have been
  //     planned. DE-ORBIT holds until the braking burn starts (engines thrusting for
  //     DEORB_BURN_CONFIRM_MS) or the radar altitude is down to DEORB_HANDOVER_M, then
  //     hands over to POWERED DESCENT, which on an airless body holds from there to the
  //     ground: rule 3 needs -5 m/s, and dropped a lander that slowed to hover onto
  //     ORBIT. Either hold ends on climbing away (an abort or a hop). Entry waits for
  //     LAUNCH to let go (it holds to -20 m/s over the top of the arc), so a late
  //     circularisation is not taken for a de-orbit.
  if (!currentBody.hasAtmo && currentBody.hasSurface &&
      state.vesselType != type_Rover && state.vesselType != type_EVA &&
      !(state.situation & (sit_Landed | sit_Splashed)) &&
      state.periapsis < currentBody.minSafe) {
    const bool braking = deorbBrakingBurn();
    const bool wasDeorb = (_lastContextWant == screen_LNDGRE);
    if ((wasDeorb || _lastContextWant == screen_LNDG) && state.verticalVel < DEORB_HOLD_CLIMB_MS)
      return (wasDeorb && !braking && state.radarAlt > DEORB_HANDOVER_M) ? screen_LNDGRE : screen_LNDG;
    const float fall = (_lastContextWant == screen_LNCH) ? LNCH_CTX_VVERT_RELEASE_MS : DEORB_CTX_FALL_MS;
    if (state.verticalVel < fall && !braking && state.radarAlt > DEORB_HANDOVER_M)
      return screen_LNDGRE;
  }

  // 3. Powered terminal descent -> POWERED DESCENT. Gated on proximity and a real
  //    descent rate rather than on vessel type: the old `type_Lander && sit_SubOrb`
  //    test missed every Ship landing on the Mun, and sub-orbital is also what a
  //    rocket looks like on the way up. A plane in atmosphere is excluded — its
  //    approach instrument is the AIRCRAFT screen on the other panel.
  {
    const float lndgAlt = (_lastContextWant == screen_LNDG) ? LNDG_CTX_ALT_RELEASE_M
                                                        : LNDG_CTX_ALT_M;
    const bool planeInAir = (state.vesselType == type_Plane && state.inAtmo);
    if (!planeInAir && state.verticalVel < LNDG_CTX_VVERT_MS &&
        state.radarAlt > 0.0f && state.radarAlt < lndgAlt)
      return screen_LNDG;
  }

  // 4. An aircraft flying inside an atmosphere -> NAVIGATION. ORBIT is the right
  //    resting state for something in orbit and says nothing to an aircraft: apoapsis,
  //    periapsis, inclination and period are not numbers you fly a jet on.
  //
  //    NAVIGATION is a navigation display, and a navigation display exists to pair with
  //    an attitude display. The condition is therefore exactly the one the other panel
  //    uses to put AIRCRAFT up: NAV appears if and only if its partner PFD is the
  //    aircraft PFD, and the two panels are the standard airliner pair or they are not
  //    paired at all. An aircraft that KSP does not know is an aircraft gets neither.
  //
  //    Stating it that way rather than as "in an atmosphere" is what keeps a rocket
  //    out. A booster a kilometre off the pad is also in an atmosphere with a trivial
  //    apoapsis, and the first form of this rule handed it a compass rose during ascent
  //    -- then swapped to ORBIT mid-burn, the moment apoapsis crossed the top of the
  //    atmosphere. The apoapsis test stays and does the remaining work: a spaceplane on
  //    the way up is still an aircraft by type and still in the atmosphere, but it has
  //    already thrown its apoapsis into space and wants exactly what ORBIT shows.
  //
  //    It sits this high because nothing below it is an aircraft instrument. TARGET and
  //    DOCKING outranked it from the bottom of the ladder, so a plane cruising to a
  //    waypoint 1.5 km ahead got the rendezvous scope, and one at 150 m got the
  //    docking-port alignment reticle -- exactly when the navigation display is most
  //    wanted. Above it sit the only two rules that legitimately beat a compass: the
  //    pre-launch board, and the re-entry corridor, which is what a spaceplane at Mach
  //    6 needs and NAV is not.
  //
  //    Landed and splashed are excluded. Rollout and taxi belong to the surface rule,
  //    which routes to the recovery summary; this rule is about flying.
  if (state.vesselType == type_Plane && state.inAtmo &&
      !(state.situation & (sit_Landed | sit_Splashed)) &&
      currentBody.hasAtmo && currentBody.lowSpace > 0.0f &&
      state.apoapsis < currentBody.lowSpace)
    return screen_NAV;

  // 5. Target within docking range -> docking screen.
  //    targetPresent(), not targetAvailable — KSP may report targetAvailable=false even
  //    while actively sending TARGETINFO with a valid distance (observed in KSP1).
  //    The limit widens once DOCKING owns the screen: holding station at exactly
  //    200 m must not oscillate the panel. Same pattern in rules 7, 8 and 9.
  const float dockLim = (_lastContextWant == screen_DOCK) ? DOCK_CTX_RELEASE_M : DOCK_DIST_WARN_M;
  if (state.vesselType != type_Rover &&
      targetPresent() && state.tgtDistance > 0.0f && state.tgtDistance <= dockLim)
    return screen_DOCK;

  // 6. On the surface -> TARGET when one is set, otherwise VEHICLE INFO. ORBIT was the
  //    fallback for everything, which meant a rover parked on Duna got apoapsis,
  //    periapsis, inclination and period — every one of them meaningless on the ground.
  //    This sits above the MANEUVER and approach-window rules deliberately: a landed
  //    vessel is not flying a burn, and a rover's target is a waypoint at any range, so
  //    it wants TARGET whether or not the range falls in the flight approach window.
  //    It also owns aircraft rollout and taxi, which rule 4 hands back to it.
  if (state.situation & (sit_Landed | sit_Splashed))
    return state.targetAvailable ? screen_TGT : screen_VEH;

  // 7. Climbing towards an orbit that does not exist yet -> LAUNCH.
  //
  //    LAUNCH owns the whole arc from liftoff to orbit insertion, not just the pad.
  //    Before this rule the ladder routed to it on `sit_PreLaunch` alone, so the screen
  //    vanished the instant the clamps released and the mission panel spent the entire
  //    ascent on ORBIT -- a plan view of an orbit that does not exist yet, while the
  //    ascent readout it does have (ApA, T+Ap, T.Burn, dV.Stg) sat one press away.
  //    Worse, a circularisation node pulled it to MANEUVER, which is the generic burn
  //    reticle rather than the screen built for this specific burn.
  //
  //    Two tests, and between them they say "going up, and not there yet":
  //
  //      periapsis < the orbit-safe altitude -- there is no orbit yet. That altitude is
  //      max(minSafe, lowSpace), which body_params.h already defines as the boundary
  //      between an orbit and an aerobrake: the top of the atmosphere where there is
  //      one, the highest terrain where there is not. Kerbin 70 km, Mun 7.1 km.
  //
  //      vertical speed positive -- still climbing. This is what keeps the rule off a
  //      descent, which matters on an airless body where neither RE-ENTRY nor POWERED
  //      DESCENT is watching: a lander coming down from Mun orbit also has a periapsis
  //      below the surface, and without this test it would read LAUNCH all the way down.
  //
  //    The release band lets the second test survive apoapsis. Vertical speed passes
  //    through zero at the top of the coast, which is the middle of the arc rather than
  //    the end of it, so once LAUNCH owns the screen it holds until the vessel is coming
  //    down in earnest (LNCH_CTX_VVERT_RELEASE_MS).
  //
  //    The screen picks its own mode within the arc -- pre-launch board, ascent, or
  //    circularisation -- so this rule only has to decide that the vessel is launching.
  //
  //    Rovers and Kerbals are excluded: a rover cresting a hill and a Kerbal on a
  //    jetpack are both briefly climbing with no periapsis, and neither is launching.
  {
    const bool  canLaunch    = (state.vesselType != type_Rover && state.vesselType != type_EVA);
    const float orbitSafeAlt = (currentBody.minSafe > currentBody.lowSpace)
                                 ? currentBody.minSafe : currentBody.lowSpace;
    const float ascVv = (_lastContextWant == screen_LNCH) ? LNCH_CTX_VVERT_RELEASE_MS : 0.0f;
    if (canLaunch && orbitSafeAlt > 0.0f &&
        state.verticalVel > ascVv && state.periapsis < orbitSafeAlt)
      return screen_LNCH;
  }

  // 8. Maneuver node with an imminent burn -> MANEUVER. Time-to-ignition is measured
  //    to the start of the burn (half the burn duration ahead of the node), matching
  //    the T+Ign the MANEUVER screen itself shows. A negative value means the burn
  //    should already be running, which still belongs on this screen; KSP clears the
  //    node when the burn completes, which drops the rule.
  bool hasMnvr = (state.mnvrTime > 0.0f || state.mnvrDeltaV > 0.0f);
  const float mnvrLead = (_lastContextWant == screen_MNVR) ? MNVR_CTX_RELEASE_S : MNVR_CONTEXT_LEAD_S;
  if (hasMnvr && (state.mnvrTime - state.mnvrDuration * 0.5f) < mnvrLead)
    return screen_MNVR;

  // 9. Target in the approach window -> TARGET (the RPOD scope). Bounded at both
  //    ends: inside DOCK_DIST_WARN_M rule 5 has already taken it, and past
  //    TGT_CONTEXT_MAX_M the scope has nothing useful to show yet.
  const bool tgtActive = (_lastContextWant == screen_TGT);
  const float tgtLo = tgtActive ? TGT_CTX_RELEASE_MIN_M : DOCK_DIST_WARN_M;
  const float tgtHi = tgtActive ? TGT_CTX_RELEASE_MAX_M : TGT_CONTEXT_MAX_M;
  if (state.targetAvailable && state.tgtDistance > tgtLo && state.tgtDistance < tgtHi)
    return screen_TGT;

  // 10. On EVA -> TARGET. A Kerbal outside the craft is doing exactly one thing: getting
  //    to something. The rules above already cover it once a target is set and close
  //    (DOCKING inside 200 m, TARGET out to 2 km); this catches the rest, including the
  //    case that matters most -- no target selected, where TARGET's "NO TARGET SET"
  //    fullscreen is honest advice rather than a dead end. ORBIT was the alternative,
  //    and a Kerbal has an apoapsis in the same sense a thrown wrench does.
  //
  //    Below the surface rule deliberately: a Kerbal standing on the Mun is not on an
  //    approach, and rule 6 already answers for them.
  if (state.vesselType == type_EVA)
    return screen_TGT;

  // 11. Everything else -> ORBIT (Apsides).
  return screen_ORB;
}

ScreenType contextScreen() {
#if INFO_DISP_IS_PFD_UNIT
  return vehicleContextScreen();
#else
  return missionContextScreen();
#endif
}


/***************************************************************************************
   MANUAL SELECTION LATCH
   Set by a sidebar press that changes the screen (TouchEvents.ino). An override means
   "not this, now" — not "never again" — so it releases three ways:

     - the situation it was set against passes. _latchedAgainst records what the ladder
       was recommending at the moment of the press; once the ladder's answer changes,
       the pilot's objection is about a situation that no longer exists. Parking on
       ORBIT during a rendezvous therefore holds until the target actually comes inside
       docking range, and then the panel takes over again.
     - the pilot presses the button owning the screen the ladder currently wants, which
       is an explicit "back to auto".
     - vessel change or flight-scene entry, as before.

   Without a release rule, continuous evaluation would mean one exploratory press
   disables automatic routing for the rest of the flight.
****************************************************************************************/
bool       _manualScreenLatch = false;
ScreenType _latchedAgainst    = screen_COUNT;   // ladder's answer when the pilot pressed

void clearManualScreenLatch() {
  _manualScreenLatch = false;
  _latchedAgainst    = screen_COUNT;
}

void setManualScreenLatch() {
  _manualScreenLatch = true;
  _latchedAgainst    = contextScreen();
}

bool contextSwitchAllowed() {
  return !_manualScreenLatch;
}


/***************************************************************************************
   TWO-STATE MODE OVERRIDE -- see the header for the release rule and why it exists.
****************************************************************************************/
void modeClearOverride(ModeOverride &m) { m.manual = false; }

bool modeResolve(ModeOverride &m, bool autoValue) {
  // The situation the pilot objected to has passed: auto now says something different
  // from what it was saying when they pinned, so the objection no longer applies.
  if (m.manual && autoValue != m.against) m.manual = false;
  return m.manual ? m.pinned : autoValue;
}

void modeToggle(ModeOverride &m, bool autoValue) {
  const bool next = !modeResolve(m, autoValue);
  if (next == autoValue) { m.manual = false; return; }   // explicit back to auto
  m.manual  = true;
  m.pinned  = next;
  m.against = autoValue;
}


/***************************************************************************************
   CONTINUOUS CONTEXT ROUTING
   Called once per frame. Previously the ladders ran only at vessel/scene boundaries,
   which meant the panels did not follow the mission: liftoff, reaching orbit, a node
   coming due, a target closing and re-entry all passed without either panel
   reconsidering, and the MANEUVER and TARGET rules were effectively unreachable.

   The dwell is deliberately checked after the latch release, so a change in the
   ladder's answer frees a held override immediately even if the switch itself waits.
****************************************************************************************/
// A DELIBERATE PRESS OUTRANKS AN AUTOMATIC ONE, so the two carry separate dwells and
// the last switch decides which applies. The dwell used to be recorded only when the
// router itself switched, which meant a manual selection got no protection at all: the
// moment the latch released for any reason, the gap since the last AUTOMATIC switch was
// usually already spent and the router fired on the same frame. A press that is undone
// 100 ms later reads as a broken panel whatever the routing logic thinks it is doing.
//
// The latch is still what carries the meaning -- "not this, now", released when the
// situation it was set against passes. This is only the floor underneath it, for the
// cases where the latch legitimately releases straight away: long enough that a press
// is never visually undone, short enough that a real phase change is not held off.
// (_lastSwitchMs / _lastSwitchWasManual are declared with _lastContextWant near the top
// of this file, for the hoisting reason noted there.)

// Called by the sidebar tap handler for every press that changes the screen.
void noteManualScreenSwitch() {
  _lastSwitchMs        = millis();
  _lastSwitchWasManual = true;
}

// The mission ladder's current answer, on either panel.
ScreenType missionLadderWant() {
#if INFO_DISP_IS_PFD_UNIT
  return _missionShadowWant;
#else
  return _lastContextWant;
#endif
}

// A descent is up on the mission panel: DE-ORBIT, RE-ENTRY or POWERED DESCENT.
bool missionDescentUp() {
  const ScreenType w = missionLadderWant();
  return w == screen_LNDGRE || w == screen_LNDG;
}

void updateContextScreen() {
#if INFO_DISP_IS_PFD_UNIT
  {
    const ScreenType own = _lastContextWant;
    _lastContextWant   = _missionShadowWant;
    _missionShadowWant = missionContextScreen();
    _lastContextWant   = own;
  }
#endif
  const ScreenType want = contextScreen();

  // Release an override whose situation has passed (see the latch notes above).
  if (_manualScreenLatch && want != _latchedAgainst) clearManualScreenLatch();

  // Advance the ladder's own history AFTER the latch test and BEFORE any early return,
  // so the hysteresis bands track what the ladder wants on every frame -- including the
  // frames where the pilot holds an override and nothing switches. Keying them on this
  // rather than on activeScreen is the whole point; see the note at the top of the file.
  _lastContextWant = want;

  if (!contextSwitchAllowed()) return;
  if (want == activeScreen) return;

  const uint32_t now = millis();
  const uint32_t dwell = _lastSwitchWasManual ? MANUAL_DWELL_MS : CONTEXT_DWELL_MS;
  if (now - _lastSwitchMs < dwell) return;
  _lastSwitchMs        = now;
  _lastSwitchWasManual = false;
  switchToScreen(want);
}


/***************************************************************************************
   PFD BUTTON (SPACECRAFT / AIRCRAFT / ROVER / VEHICLE)
   The single PFD sidebar button shows one of four screens. By default the choice is
   made from vessel context; cycling the PFD sidebar button steps through them and
   latches a manual override (mirrors the LNCH ASCENT/CIRC sidebar toggle). VEH is
   only reachable by manual cycle — it is never chosen by context.
****************************************************************************************/
bool    _pfdManualOverride = false;   // true once the pilot cycles PFD via sidebar
uint8_t _pfdManualSel      = 0;       // 0 = SCFT, 1 = ACFT, 2 = ROVR, 3 = VEH

// Context-appropriate PFD screen: rover → ROVR, plane in atmosphere → ACFT,
// everything else → SCFT (spacecraft — the default).
ScreenType pfdContextScreen() {
  if (state.vesselType == type_Rover) return screen_ROVR;
  if (state.vesselType == type_Plane && state.inAtmo) return screen_ACFT;
  return screen_SCFT;
}

// Map a PFD sub-selection index to its screen.
ScreenType pfdScreenForSel(uint8_t sel) {
  return (sel == 3) ? screen_VEH  :
         (sel == 2) ? screen_ROVR :
         (sel == 1) ? screen_ACFT : screen_SCFT;
}

// The PFD screen to show when the PFD button is tapped: the manual selection if the
// pilot has cycled it on the sidebar, otherwise the context screen.
ScreenType pfdSelectedScreen() {
  return _pfdManualOverride ? pfdScreenForSel(_pfdManualSel) : pfdContextScreen();
}


/***************************************************************************************
   STANDBY SCREEN
   Shown when not in a flight scene (menus, tracking station, etc.).
   Displays the shared splash BMP used by all KCMk1 panels.
****************************************************************************************/
void drawStandbyScreen(KCM_TFT &tft) {
  // Present the full-screen splash through the double buffer: draw it to the
  // hidden page, then flip. During standby the loop returns early (no further
  // flips), so this held image stays on screen.
  infoDB.beginFrame(tft);
  // Own screen per unit (1.21.0); KDC falls back to the shared splash on an older card.
  drawStandbySplash(tft, INFO_DISP_UNIT == 1 ? "/Standby_InfoDisp1_1024x600.bmp" : "/Standby_InfoDisp2_1024x600.bmp");
  infoDB.flip(tft);
}


/***************************************************************************************
   TIME-TO-GROUND ESTIMATION
   Shared by the powered-descent and re-entry landing screens. Replaces the naive
   radarAlt/|verticalVel| estimate with a regime-aware calculation:
     - coasting in vacuum / thin atmosphere -> Keplerian time to the ground radius
     - under thrust or in dense atmosphere  -> kinematic projection using the
       measured vertical acceleration (captures thrust braking and drag)
     - degenerate / near-surface            -> naive constant-velocity fallback
   Returns seconds to ground, or -1.0 when not applicable (caller shows "---").
****************************************************************************************/

// Low-pass-filtered vertical acceleration (m/s^2), owned at module scope so the
// estimate functions can READ it without advancing it.
static float _ttgAccel = 0.0f;

// Advance the vertical-acceleration filter by one sample. MUST be called exactly
// once per frame, before any estimate*() call that reads _ttgAccel. Advancing it
// more than once per frame corrupts the estimate: the extra call sees an unchanged
// verticalVel over a real dt, computes dv/dt = 0, and decays the filter toward
// zero — which made T+Grnd oscillate and its colour flicker green<->yellow.
void ttgAdvanceAccel() {
  static float    prevVv = 0.0f;
  static uint32_t prevMs = 0;
  static bool     have   = false;
  // Only take a new derivative sample when the velocity telemetry actually changed.
  // KSP updates verticalVel slower than our frame rate; sampling on every frame
  // injected dv/dt = 0 on the stale frames, which made the filter ring (decay then
  // spike) and the kinematic time-to-ground jitter. Sampling on change gives a clean
  // dv/dt over the real inter-sample interval.
  if (state.verticalVel != prevVv) {
    uint32_t now = millis();
    if (have) {
      float dt = (float)(now - prevMs) / 1000.0f;
      if (dt > 0.01f && dt < 2.0f)
        _ttgAccel += 0.15f * ((state.verticalVel - prevVv) / dt - _ttgAccel);  // heavy smoothing
    }
    prevVv = state.verticalVel;
    prevMs = now;
    have   = true;
  }
}

// Smallest positive root of  0.5*a*t^2 + v*t + h = 0  (h>0 AGL, v<0 descending).
// Returns -1 if the vessel would arrest its descent before reaching the ground.
static float _ttgKinematic(float h, float v, float a) {
  if (fabsf(a) < 0.05f) return (v < 0.0f) ? (h / -v) : -1.0f;   // ~constant velocity
  float disc = v * v - 2.0f * a * h;
  if (disc < 0.0f) return -1.0f;
  float sq = sqrtf(disc);
  float t1 = (-v - sq) / a, t2 = (-v + sq) / a, t = -1.0f;
  if (t1 > 0.0f)                          t = t1;
  if (t2 > 0.0f && (t < 0.0f || t2 < t))  t = t2;
  return t;
}

// Keplerian time from the current (descending) point to a target orbital radius,
// from the received orbit elements. Valid for elliptical coasting arcs (0 <= e < 1).
// Returns -1 if periapsis is above the target (won't reach it) or elements unusable.
static float _ttgKeplerianToRadius(float r_target) {
  float e = state.eccentricity, a = state.semiMajorAxis, period = state.orbitalPeriod;
  if (a <= 0.0f || period <= 0.0f || e < 0.0f || e >= 1.0f) return -1.0f;
  if (a * (1.0f - e) > r_target) return -1.0f;             // periapsis above target

  float p      = a * (1.0f - e * e);
  float cosNu  = constrain((p / r_target - 1.0f) / e, -1.0f, 1.0f);
  float nu     = acosf(cosNu);                             // [0, PI]
  float Ecc    = 2.0f * atan2f(sqrtf(1.0f - e) * sinf(nu * 0.5f),
                               sqrtf(1.0f + e) * cosf(nu * 0.5f));
  float M      = Ecc - e * sinf(Ecc);                      // mean anomaly from periapsis
  float dtToPe = M / (TWO_PI / period);                    // target crossing -> periapsis
  float t      = state.timeToPe - dtToPe;                  // now -> target crossing
  return (t > 0.0f) ? t : -1.0f;
}

// Sticky display value: hold the previously shown value until the smoothed input
// has moved by at least ~1 s, so a residual sub-second wobble can't make the
// 1-second-resolution readout dither between adjacent values. `shown` is the
// caller's retained state (seeded to <0 for "no value yet").
static float _ttgSticky(float value, float &shown) {
  if (shown < 0.0f || fabsf(value - shown) >= 1.0f) shown = value;
  return shown;
}

// Seconds to the ground, or -1 when not applicable.
// Reads the shared vertical-accel filter; call ttgAdvanceAccel() once per frame first.
float estimateTimeToGround() {
  float aVert = _ttgAccel;
  static float ema = -1.0f;   // smoothed output; <0 means "no valid sample yet"

  static float shown = -1.0f;   // sticky display value (deadbanded)

  // situation is a bitmask (multiple bits can be set) — test with & like contextScreen()
  bool inOrbitOrEscape = (state.situation & (sit_Orbit | sit_Escaping)) != 0;
  if (inOrbitOrEscape || state.radarAlt <= 0.0f || state.verticalVel >= -0.05f) {
    ema = -1.0f; shown = -1.0f;
    return -1.0f;
  }

  bool powered = (state.throttle > 0.02f);
  bool draggy  = (state.inAtmo && state.airDensity > 0.05f);
  float raw = (powered || draggy)
                ? _ttgKinematic(state.radarAlt, state.verticalVel, aVert)
                : _ttgKeplerianToRadius(currentBody.radius + (state.altitude - state.radarAlt));
  if (raw < 0.0f) raw = fabsf(state.radarAlt / state.verticalVel);   // naive fallback

  // Low-pass the final estimate. The kinematic term is sensitive to the (noisy)
  // acceleration, and it can jump ~2x when the arrest boundary flips it to the
  // naive fallback; smoothing keeps the displayed value and its colour band from
  // flickering frame-to-frame. Call ttgAdvanceAccel() once per frame so this
  // advances at the frame rate.
  ema = (ema < 0.0f) ? raw : ema + 0.25f * (raw - ema);
  return _ttgSticky(ema, shown);
}

// Seconds until the vessel descends into the atmosphere (crosses the atmosphere
// top), or -1 when not applicable (airless body, already in atmo, not descending,
// or periapsis above the atmosphere so it won't enter). Same regime split as
// estimateTimeToGround, minus the drag branch (we are above the atmosphere here).
float estimateTimeToAtmosphere() {
  float atmoAlt = currentBody.lowSpace;                    // atmosphere top (0 = airless)
  static float ema   = -1.0f;
  static float shown = -1.0f;
  if (atmoAlt <= 0.0f || state.inAtmo ||
      state.verticalVel >= -0.05f ||                       // not descending
      state.altitude <= atmoAlt ||                         // already at/below the boundary
      state.periapsis > atmoAlt) {                         // periapsis above atmo -> won't enter
    ema = -1.0f; shown = -1.0f;
    return -1.0f;
  }

  float aVert = _ttgAccel;
  bool  powered = (state.throttle > 0.02f);
  float raw = powered
                ? _ttgKinematic(state.altitude - atmoAlt, state.verticalVel, aVert)
                : _ttgKeplerianToRadius(currentBody.radius + atmoAlt);
  if (raw < 0.0f) raw = fabsf((state.altitude - atmoAlt) / state.verticalVel);   // naive fallback

  ema = (ema < 0.0f) ? raw : ema + 0.25f * (raw - ema);
  return _ttgSticky(ema, shown);
}

// Map a time-to-ground (s) to T+Grnd foreground/background colours with hysteresis.
// Escalates to a more urgent band immediately, but relaxes to a calmer band only
// once the estimate clears the threshold by LNDG_TGRND_HYST_S — so an estimate that
// hovers on a boundary can't flip-flop the colour (e.g. green<->yellow) every frame.
// t < 0 => not applicable: returns grey and resets the retained band.
//   band 0 = alarm (white on red), 1 = warn (yellow), 2 = safe (dark green)
void lndgTGroundColors(float t, uint16_t &fg, uint16_t &bg) {
  static uint8_t band = 2;
  const float A = LNDG_TGRND_ALARM_S, W = LNDG_TGRND_WARN_S, H = LNDG_TGRND_HYST_S;

  if (t < 0.0f) { band = 2; fg = TFT_DARK_GREY; bg = TFT_BLACK; return; }

  if (band == 0) {                                  // alarm -> relax needs +H
    band = (t >= A + H) ? ((t >= W + H) ? 2 : 1) : 0;
  } else if (band == 1) {                           // warn
    if      (t < A)      band = 0;                  // escalate immediately
    else if (t >= W + H) band = 2;                  // relax to green needs +H
  } else {                                          // safe / green
    if      (t < A) band = 0;
    else if (t < W) band = 1;                       // escalate immediately
  }

  switch (band) {
    case 0:  fg = TFT_WHITE;      bg = TFT_RED;   break;
    case 1:  fg = TFT_YELLOW;     bg = TFT_BLACK; break;
    default: fg = TFT_DARK_GREEN; bg = TFT_BLACK; break;
  }
}
