/********************************************************************************************************************************
  Burn Autopilot — Kerbal Controller Mk1 (Master Teensy 4.1)

  The ORBITAL AUTOPILOT console's module: one burn executor and its planners (maneuver node, apsis change, plane change;
  from 0.18.0 CIRC, MATCH PLANE, KILL REL and rendezvous TRANSFER), plus the rendezvous approach-rate hold.
  Design: Documents/Developer/Mission_Autopilot.md §4, §7.1, §7.3; Expansion_Autopilot_Modes.md §2, §3, §5, §11.

  Burns are two-step (review decision q.3): ARM runs the planner and publishes the plan; EXEC starts the executor. Once
  aligned, with the WARP option on, a second EXEC warps to ignition minus the lead. The executor never warps unasked.

  Phases:  IDLE -arm-> PLANNED -EXEC-> ALIGN -aligned-> WARP READY -EXEC-> WARP -T-ign-> BURN -cut-> DONE
           any abort test -> ABORT (throttle 0, SAS stability assist)
  A plan that changes materially after EXEC drops back to PLANNED so nothing warps on a plan the pilot has not seen.

  Licensed under the GNU General Public License v3.0 (GPL-3.0).
  Written for Jeb's Controller Works.
********************************************************************************************************************************/
#ifndef BURN_AUTOPILOT_H
#define BURN_AUTOPILOT_H

#include <Arduino.h>

enum BpMode  : uint8_t { BP_MODE_NONE = 0, BP_MODE_NODE, BP_MODE_AP, BP_MODE_PE, BP_MODE_INC,
                         BP_MODE_CIRC, BP_MODE_MATCH, BP_MODE_KILL, BP_MODE_TRANSFER };   // 5..8 from 0.18.0
enum BpPhase : uint8_t { BP_PHASE_IDLE = 0, BP_PHASE_PLANNED, BP_PHASE_ALIGN, BP_PHASE_WARP_READY,
                         BP_PHASE_WARP, BP_PHASE_BURN, BP_PHASE_DONE, BP_PHASE_ABORT };

struct BurnConfig {
  float    alignTolDeg;        // pointing error to call aligned
  float    alignSettleRate;    // deg/s — attitude rates below this ...
  uint32_t alignSettleMs;      // ... for this long (settle backstop)
  uint32_t alignTimeoutMs;     // not aligned within this -> ABORT (ALIGN)
  float    alignLeadS;         // warp target = ignition minus this
  float    taperS;             // taper the throttle over the last N seconds of delta-V
  float    throttleFloor;      // taper floor
  float    cutDv;              // m/s remaining at which the burn cuts
  float    minBurnS;           // overshoot test is armed after this long
  float    replanDvFrac;       // plan changed if delta-V moves by this fraction ...
  float    replanDvMin;        // ... or this many m/s, or
  float    replanTignS;        // ... ignition moves by this many seconds
  float    apprKa, apprKl;     // approach: along-LOS and lateral translation gains
  float    apprDeadband;       // m/s
  float    apprRateDivisor;    // rate setpoint limited to range / this
  float    apprAbortDivisor;   // closing faster than range / this -> disconnect
  float    trnSignX, trnSignY, trnSignZ;   // translation axis sign conventions (+1 / -1)
  uint32_t telemetryTimeout;
  // KILL REL and TRANSFER (0.18.0)
  float    killCutDv;          // m/s relative speed at which the engine cuts
  float    killRcsDone;        // m/s at which the RCS finish ends
  uint32_t killRcsTimeoutMs;   // the RCS finish gives up after this
  float    killFreezeSpeed;    // m/s: below this the pointing reference is held, not followed
  float    killMaxDeflection;  // the attitude loop's stick limit
  float    matchWarnDeg;       // TRANSFER: relative inclination over this needs a confirmation (MATCH FIRST) ...
  float    matchMaxDeg;        // ... and over this is refused
  float    xferMinLeadS;       // TRANSFER: the burn at least this far ahead
  float    apMin, apMax, peMin, peMax, incMin, incMax, apprRateMin, apprRateMax, apprDistMin, apprDistMax;
};

// A planner's output (in the header so the Arduino prototype pass sees the type).
struct BurnPlan {
  uint8_t sasMode;      // AP_MANEUVER / AP_PROGRADE / AP_RETROGRADE / AP_NORMAL / AP_ANTINORMAL
  float   dvTotal;      // m/s (signed for apsis: + prograde, - retrograde)
  float   tIgnition;    // s from now, includes the half-duration lead
  float   duration;     // s
  uint8_t warpInstant;  // TIMEWARP_TO_*
  float   warpDelay;    // s relative to the instant
  bool    valid;
  uint32_t madeMs;      // when it was made: tIgnition counts from here
  float   aux;          // MATCH: the relative inclination it was made for, deg
};
static const uint8_t BP_SAS_OWN = 0xFF;   // BurnPlan::sasMode: the master's own attitude loop, SAS off (KILL REL)

struct BurnStatus {
  uint8_t mode, phase, reason, reasonAge;
  bool    armed, executing, autoWarp, autoStage, targetAvailable, nodeAvailable, apprEngaged;
  float   targetAp, targetPe, targetInc, apprRate, apprDist;
  float   dvTotal, dvRemaining, tIgnition, burnDuration, accelEst, cmdThrottle;
  // 0.18.0: the frame's byte 6 (sub) and byte 7 (flags2), floats [11] to [13]
  uint8_t sub;          // CIRC 1 Ap / 2 Pe; MATCH 1 AN / 2 DN; KILL bit1 FAR, bit2 KILL NOW, bit3 RCS finish;
                        // TRANSFER bit0 lowering, bit1 MATCH FIRST (over the warning)
  uint8_t flags2;       // bit0 KILL REL armed by TRANSFER at its DONE
  float   caDist, caTime;   // KILL / TRANSFER: the closest approach, m, and the time to it, s (0 = none)
  float   relInc;           // the relative inclination to the target, deg (0 = no target)
  // 0.20.0 (Expansion_Master_Options_Design.md §2): the engine-fail restart
  bool    finishOffered;    // a burn stopped on FUEL or ENG: FINISH may be sent
  bool    finishArmed;      // FINISH re-planned the burn for later: armed, EXEC goes on
};

BurnConfig  bpDefaultConfig();
void        bpInit();
BurnConfig &bpGetConfig();

bool        bpArm(BpMode mode, bool on);           // plan (true = planned; false = refused, reason in status)
bool        bpArmCirc(uint8_t at);                  // 0 disarm, 1 at Ap, 2 at Pe
bool        bpArmMatch(uint8_t at);                 // 0 disarm, 1 AN, 2 DN
bool        bpArmKill(uint8_t how);                 // 0 disarm, 1 arm, 2 arm with FAR confirmed
bool        bpArmTransfer(uint8_t how);             // 0 disarm, 1 arm, 2 arm with MATCH FIRST confirmed
bool        bpExecute();                            // EXEC (from PLANNED) or WARP (from WARP READY)
void        bpAbort(uint8_t reason);                // any phase -> ABORT / disarm
bool        bpEngageApproach(bool on);
void        bpArbiterDrop();                        // another module took attitude or throttle
bool        bpFinish();                             // FINISH (0x67): stage once, re-plan, burn or arm (0.20.0)

bool        bpSetTargetAp(float m);
bool        bpSetTargetPe(float m);
bool        bpSetTargetInc(float deg);
bool        bpSetApprRate(float mps);
bool        bpSetApprDist(float m);
void        bpSetAutoWarp(bool on);

bool        bpArmed();
bool        bpExecuting();                          // ALIGN .. BURN
bool        bpAnyEngaged();                         // armed, executing or approach hold
BurnStatus  bpGetStatus();
const char *bpPhaseName(uint8_t phase);
void        bpUpdate();
bool        bpConsoleLine(const char *line);        // "ARM NODE|AP|PE|INC", "ARM CIRC AP|PE", "ARM MATCH AN|DN", "ARM KILL [FAR]",
                                                    // "ARM XFER [OK]", "EXEC", "APPR 1", "SET AP 250000", "OFF", "STATUS"

// Telemetry ingest
void bpIngestNode(float timeTo, float dv, float duration, float heading, float pitch);
void bpIngestOrbit(float ecc, float sma, float inc, float lan, float argPe, float trueAnom, float period);
void bpIngestApsides(float apoapsis, float periapsis);
void bpIngestApsidesTime(float toAp, float toPe);
void bpIngestVelocity(float orbital);
void bpIngestAttitude(float heading, float pitch, float roll, float orbVelHeading, float orbVelPitch);
// velHeading / velPitch: the direction of the TARGET's velocity relative to the vessel (the caller
// reverses Simpit's ship_tgtVelocity), so a component along the line of sight > 0 = opening.
void bpIngestTarget(bool available, float distance, float velocity, float heading, float pitch,
                    float velHeading, float velPitch);
void bpIngestBody(float radius, float gravity, const char *name);
void bpIngestRcs(bool on);
void bpIngestHasTarget(bool has);                   // FLIGHT_STATUS: a cleared target is gone at once
void bpIngestBodyLimits(float safeAlt, float soiRadius);   // body table: the CIRC safe height, the SOI                          // the RCS action group's state (ACTIONSTATUS)
void bpVesselChanged();

#endif  // BURN_AUTOPILOT_H
