/***************************************************************************************
   ap_frames.h — the autopilot status the master sends (I2C spec §15.5): the frames
   Information Display 2 gets, byte for byte, decoded. Layouts: the master's
   infodisp_link.cpp idlBuild*().
****************************************************************************************/
#pragma once
#include <Arduino.h>

// Master enums the frames carry (hold_autopilot.h, burn_autopilot.h, landing_autopilot.h)
enum : uint8_t { HP_PITCH_OFF = 0, HP_PITCH_ATT, HP_PITCH_AOA, HP_PITCH_VS, HP_PITCH_ALT, HP_PITCH_GS };
enum : uint8_t { HP_LAT_OFF = 0, HP_LAT_ROLL, HP_LAT_HDG, HP_LAT_NAV };
enum : uint8_t { HP_THR_OFF = 0, HP_THR_IAS, HP_THR_MACH };
enum : uint8_t { BP_MODE_NONE = 0, BP_MODE_NODE, BP_MODE_AP, BP_MODE_PE, BP_MODE_INC };
enum : uint8_t { BP_PHASE_IDLE = 0, BP_PHASE_PLANNED, BP_PHASE_ALIGN, BP_PHASE_WARP_READY,
                 BP_PHASE_WARP, BP_PHASE_BURN, BP_PHASE_DONE, BP_PHASE_ABORT };
enum : uint8_t { LP_MODE_OFF = 0, LP_MODE_DESC, LP_MODE_HOVR, LP_MODE_BRAKE };

struct AscentFrame   { bool valid; uint8_t flags, phase;
                       float targetAp, inc, loft, roll, maxG, cmdPitch, cmdHeading, cmdThrottle, dynPressure; };
struct AircraftFrame { bool valid; uint8_t flags, pitchMode, latMode, thrMode, reason, reasonAge;
                       float att, aoa, vs, alt, roll, hdg, ias, mach, gs, cmdThrottle; };
struct RoverFrame    { bool valid; uint8_t flags, reason, reasonAge;
                       float cruise, hdg, maxSpeed, maxSlope, maxRoll, followRange, stopDist, cmdWheel; };
struct OrbitalFrame  { bool valid; uint8_t flags, mode, phase, reason, reasonAge;
                       float targetAp, targetPe, targetInc, apprRate, apprDist, dvTotal, dvRemaining,
                             tIgnition, burnDuration, accelEst, cmdThrottle; };
struct LandingFrame  { bool valid; uint8_t flags, mode, entry, reason, reasonAge, accelSource;
                       float descRate, hovrAlt, twr, margin, entryAoa, entryRoll, ignitionAlt, accelEst, cmdThrottle; };
struct SummaryFrame  { bool valid; uint8_t ascent, aircraft, rover, orbital, landing, landingMode, landingEntry, ctrlGroup; };

struct ApFrames {
  AscentFrame ascent; AircraftFrame aircraft; RoverFrame rover;
  OrbitalFrame orbital; LandingFrame landing; SummaryFrame summary;
  uint32_t lastMs[6];          // millis() of the last frame of each kind (0xA5 … 0xAA)
};

// Flag bits (the master's idl*Flags helpers)
static const uint8_t ASC_ARMED = 0x01, ASC_SOUTH = 0x02, ASC_ROLL = 0x04;
static const uint8_t ACF_ANY = 0x01;
static const uint8_t ROV_CRUISE = 0x01, ROV_RHDG = 0x02, ROV_RTGT = 0x04, ROV_TGT_AVAIL = 0x20, ROV_FOLLOW = 0x40;
static const uint8_t ORB_ARMED = 0x01, ORB_EXEC = 0x02, ORB_WARP = 0x04, ORB_STAGE = 0x08, ORB_APPR = 0x40;
static const uint8_t LND_ENGAGED = 0x01, LND_BRAKE_ARMED = 0x02, LND_ATT_VERT = 0x08;

bool apfIngest(const uint8_t *b, uint8_t n);     // one frame from the master; false = wrong length or sync
const ApFrames &apFrames();
void apfReset();
