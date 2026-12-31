/********************************************************************************************************************************
  Ascent Autopilot — Kerbal Controller Mk1 (Master Teensy 4.1)

  A self-contained guidance module that flies a launch-to-orbit profile through the master controller's KerbalSimpit link:
  vertical climb -> gravity turn (targeting a commanded inclination) -> coast to apoapsis -> circularization burn.

  DESIGN NOTES
  ------------
  - Self-contained: this module keeps its OWN telemetry snapshot (ApTelemetry), fed by the apIngest*() calls that the Simpit
    message handler invokes. It deliberately does NOT depend on the master's loose telemetry globals, so it compiles and runs
    independently of the in-progress Controller_Main integration.
  - Outgoing control: sends ROTATION_MESSAGE (pitch/yaw/roll) and THROTTLE_MESSAGE, plus STAGE_ACTION / SAS_ACTION and
    setSASMode() — all already proven in this firmware.
  - Steering assumes KSP1 + KerbalSimpit. Control-axis full-scale is +/-INT16_MAX; throttle full-scale is 0..INT16_MAX.

  Licensed under the GNU General Public License v3.0 (GPL-3.0).
  Written for Jeb's Controller Works.
********************************************************************************************************************************/
#ifndef ASCENT_AUTOPILOT_H
#define ASCENT_AUTOPILOT_H

#include <Arduino.h>

/***************************************************************************************
   Flight-phase state machine
****************************************************************************************/
enum AscentPhase {
  AP_PHASE_IDLE = 0,     // Disarmed — pilot has control, module sends nothing
  AP_PHASE_VERTICAL,     // Straight-up climb until the turn-start trigger
  AP_PHASE_GRAVITY_TURN, // Pitch program + azimuth steering + managed throttle
  AP_PHASE_COAST,        // Engines off, coasting to apoapsis (optionally SAS prograde)
  AP_PHASE_CIRCULARIZE,  // Prograde burn near apoapsis to raise periapsis to target
  AP_PHASE_COMPLETE,     // Target orbit achieved — control handed back to pilot
  AP_PHASE_ABORT,        // Failsafe tripped (e.g. telemetry loss) — throttle cut
  // 0.25.0 (E-45): the spaceplane profile's own phases
  AP_PHASE_TAKEOFF = 7, AP_PHASE_CLIMB = 8, AP_PHASE_SPEED_RUN = 9, AP_PHASE_SWITCH = 10, AP_PHASE_ZOOM = 11,
  AP_PHASE_WAIT = 12     // 0.23.0 (E-37): on the pad, waiting for the launch window
};

/***************************************************************************************
   Tunable configuration — the pilot-facing surface.
   Fetch a mutable reference with apGetConfig() and edit before apArm(), or use the
   apSet*() convenience helpers. apDefaultConfig() supplies ~80 km equatorial LKO from
   KSC defaults.
****************************************************************************************/
struct AscentConfig {
  // --- Mission targets ---
  float    targetApoapsis;      // m    Desired orbit altitude (also the target periapsis for a circular orbit)
  float    targetInclination;   // deg  Desired inclination, 0..180
  bool     launchSoutherly;     // Use the supplementary (southerly/descending-node) azimuth solution
  float    launchLatitude;      // deg  Launch-site latitude for the azimuth calculation (KSC ~= 0)
  float    headingBias;         // deg  Manual trim added to the computed launch azimuth

  // --- Body / sphere-of-influence handling ---
  bool     autoBodyProfile;        // On entering a new SoI, adopt that body's defaults and adapt to its atmosphere
  float    turnEndAtmoFraction;    // Atmospheric body: pitch reaches finalPitch at this fraction of atmosphere top
  float    turnEndAirlessFraction; // Airless body: pitch reaches finalPitch at this fraction of target apoapsis
  bool     enforceMinSafeAltitude; // Raise the target apoapsis to the body's minimum safe altitude on arm

  // --- Ascent / gravity-turn shape ---
  float    turnStartAltitude;   // m    Surface (AGL) altitude at which the pitch-over begins
  float    turnStartVelocity;   // m/s  OR surface speed to begin the turn, whichever comes first (0 disables)
  float    turnEndAltitude;     // m    Manual turn-end altitude — used only when autoBodyProfile is false
  float    loft;                // -    Pitch-schedule exponent (turn aggressiveness): <1 aggressive, >1 lofted/gentle
  float    initialPitchKick;    // deg  Immediate pitch-over applied at turn start to commit the turn
  float    finalPitch;          // deg  Pitch above horizon held until engine cutoff (0..15)

  // --- Throttle management ---
  float    launchThrottle;      // 0..1 Throttle for the powered ascent
  bool     autoLaunch;          // Fire STAGE_ACTION once on arm to ignite the first stage
  float    maxQ;                // Pa   Dynamic-pressure limit; throttle backs off above it (0 = disabled)
  float    maxQThrottleFloor;   // 0..1 Lowest throttle the max-Q limiter will command
  float    maxG;                // g    Acceleration limit; throttle backs off above it (0 = disabled)
  float    maxGThrottleFloor;   // 0..1 Lowest throttle the max-G limiter will command
  float    skinTempLimit;       // 0..1 Throttle back above this skin-temperature fraction (0 = disabled)
  float    apoTaperStart;       // 0..1 Begin throttle taper when apoapsis >= this fraction of target
  float    apoTaperFloor;       // 0..1 Minimum throttle during the apoapsis taper before cutoff

  // --- Steering / control authority ---
  float    aoaLimit;            // deg  Max angle between commanded pitch and surface prograde (0 = disabled)
  float    pitchKp, pitchKi, pitchKd;
  float    yawKp,   yawKi,   yawKd;
  float    rollKp,  rollKi,  rollKd;
  bool     rollControlEnabled;  // Actively hold targetRoll during ascent
  float    targetRoll;          // deg  Roll angle to hold when roll control is enabled
  float    maxControlDeflection;// 0..1 Clamp on commanded axis magnitude (control-authority / precision limit)

  // --- Staging ---
  bool     autoStage;           // Auto-fire STAGE_ACTION when the active stage is spent
  float    stageDVThreshold;    // m/s  Stage when stage delta-V drops below this
  uint32_t stageMinInterval;    // ms   Lockout between successive auto-stagings

  // --- Circularization ---
  bool     circularize;         // Perform a circularization burn at apoapsis after coast
  float    circStartLeadTime;   // s    Begin the circularization burn when time-to-apoapsis falls below this
  float    circPeTolerance;     // m    Stop the burn when |target - periapsis| is within this

  // --- Safety / behaviour ---
  uint32_t telemetryTimeout;    // ms   Cut throttle + disarm if no telemetry arrives for this long
  bool     useStockSASForCoast; // Use stock SAS prograde hold during coast instead of active steering
};

/***************************************************************************************
   Live status readout — everything a console panel needs to render the autopilot.
****************************************************************************************/
// The spaceplane profile (0.25.0, expansion spec E-45; Expansion_Autopilot_Modes.md §7)
enum : uint8_t { AP_PROFILE_ROCKET = 0, AP_PROFILE_SPACEPLANE = 1 };
enum : uint8_t { SP_LOOP_AIR = 0, SP_LOOP_BLEND = 1, SP_LOOP_ROCKET = 2 };
// The ascent frame's byte 3 and the P12 frame's byte 3: bit 0 the profile, bits 1-2 the loop,
// bit 3 HEAT (SPEED RUN left early), bit 4 NO THRUST (the last abort), bit 5 AIRBORNE (the last ARM refused),
// bit 6 RTO (the last takeoff rejected)
static const uint8_t SPF_SPACEPLANE = 0x01, SPF_HEAT = 0x08, SPF_NO_THRUST = 0x10, SPF_AIRBORNE = 0x20, SPF_RTO = 0x40;
struct SpConfig {
  float   climbPitch, runAlt, runQ, fade, swSpeed, zoom;   // deg, m, Pa, m/s2, m/s, deg
  uint8_t engineAg, intakeAg;                              // 0 OFF, 1..10
};
struct SpStatus {
  uint8_t  flags;              // as the frames' byte 3
  float    vsCmd;              // m/s SPEED RUN's V/S command
  float    accel;              // m/s2 along the path, gravity's share removed
  float    skinFrac;           // 0..1
  float    q;                  // Pa
};

struct AscentStatus {
  bool         armed;
  AscentPhase  phase;
  const char  *phaseName;     // Human-readable phase ("GRAVITY TURN", ...) — never null
  const char  *body;          // Current SoI body name ("" if unknown)
  float        targetApoapsis;// m    Commanded target orbit altitude
  float        apoapsis;      // m    Actual apoapsis
  float        periapsis;     // m    Actual periapsis
  float        cmdPitch;      // deg  Commanded pitch (above horizon)
  float        cmdHeading;    // deg  Commanded heading / launch azimuth
  float        cmdThrottle;   // 0..1 Commanded throttle
  float        gForce;        // g    Current felt acceleration
  float        dynPressure;   // Pa   Current dynamic pressure estimate
};

/***************************************************************************************
   Public API
****************************************************************************************/
AscentConfig apDefaultConfig();            // Sane LKO defaults
void         apInit();                     // Initialise module state (call in setup)
AscentConfig &apGetConfig();               // Mutable reference to the active config
void         apSetConfig(const AscentConfig &cfg);

void         apSetTargets(float apoapsisM, float inclinationDeg, float loft);  // Quick mission set (locks target)
const char  *apCurrentBody();              // Name of the current SoI body (from SOI_MESSAGE)

/***************************************************************************************
   Console-facing setters — the parameters a panel exposes to the pilot.
   Each applies ONLY while the autopilot is DISARMED and returns true if applied
   (false, no change, if armed) so mission parameters can't be edited mid-ascent.
   Setting altitude or inclination locks the target against auto body-profile changes.
****************************************************************************************/
bool         apSetTargetAltitude(float meters);        // >= 0 (raised to body min-safe on arm)
bool         apSetTargetInclination(float deg);        // 0..180
bool         apSetLaunchSoutherly(bool southerly);     // descending-node / southerly azimuth
bool         apSetLoft(float exponent);                // ~0.5..2.0 (<1 aggressive, >1 lofted)
bool         apSetRoll(bool enabled, float deg);       // hold roll at deg (-180..180) when enabled
bool         apSetMaxG(float g);                       // acceleration cap in g (0 = off)

const char  *apPhaseName(AscentPhase phase);           // Human-readable phase label

void         apArm();                      // Engage the autopilot from the current state
bool         apArmWith(float v);           // ARM from a console: with WINDOW on, into WAIT (v 2 = NO PASS / NO PHASE confirmed)
void         apDisarm();                   // Hand control back to the pilot (zeroes commands)
void         apVesselChanged();            // vessel / scene change: disarm silently
bool         apIsArmed();
void         apArbiterDrop();              // another autopilot took attitude or throttle (ap_arbiter.cpp)
AscentPhase  apGetPhase();
AscentStatus apGetStatus();                // Full readout for a console/display panel

void         apUpdate();                    // Run guidance + emit commands — call every loop()

// Optional bench-test console: parses simple commands on the primary Serial port
// (ARM, DISARM, STATUS, ALT <m>, INC <deg>, LOFT <x>, ROLL <deg>, ROLLOFF, MAXG <g>,
// SOUTH <0|1>). Exercises the same guarded setters a panel uses. Call from loop().
bool         apConsoleLine(const char *line);   // bench console (`ap` command); false = not understood

/***************************************************************************************
   Telemetry ingest — call these from the Simpit message handler as packets arrive.
   Each call refreshes the module's snapshot and stamps the freshness timestamp.
****************************************************************************************/
void apIngestFlightStatus(bool inFlight);
void apIngestAltitude(float sealevel, float surface);
void apIngestVelocity(float orbital, float surface, float vertical);
void apIngestApsides(float apoapsis, float periapsis);
void apIngestApsidesTime(float timeToApoapsis, float timeToPeriapsis);
void apIngestOrbit(float inclinationDeg);
void apIngestAttitude(float heading, float pitch, float roll,
                      float srfVelHeading, float srfVelPitch,
                      float orbVelHeading, float orbVelPitch);
void apIngestAtmo(float airDensity, bool hasAtmosphere, bool inAtmosphere);
void apIngestGForce(float gForce);               // felt acceleration in g (AIRSPEED_MESSAGE)
void apIngestSkinTemp(float skinTempFraction);   // 0..1 (skinTempLimitPercentage / 100)
void apIngestStageDeltaV(float stageDeltaV);
void apIngestSOI(const char *bodyName);          // Current sphere-of-influence body name (SOI_MESSAGE)

// The spaceplane profile (0.25.0)
bool     apArmSpaceplane(bool on);               // ARM_SPACEPLANE: on the ground, the takeoff; 0 disarms
SpConfig &spGetConfig();
bool     spSetClimb(float deg);
bool     spSetRunAlt(float m);
bool     spSetRunQ(float kPa);
bool     spSetFade(float mps2);
bool     spSetSwSpeed(float mps);
bool     spSetZoom(float deg);
bool     spSetEngineAg(float g);
bool     spSetIntakeAg(float g);
SpStatus spGetStatus();
uint8_t  apProfile();
uint8_t  spBuildFrame(uint8_t *buf);             // the 46-byte 0xA1 frame for P12
void     apIngestAirspeed(float ias);
void     apIngestSituation(uint8_t situation);
void     apIngestBrakes(bool on);

#endif  // ASCENT_AUTOPILOT_H
