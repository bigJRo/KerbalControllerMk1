/***************************************************************************************
   ap_frames.h — the autopilot status the master sends (I2C spec §15.5): the frames
   Information Display 2 gets, byte for byte, decoded. Layouts: the master's
   infodisp_link.cpp idlBuild*().
****************************************************************************************/
#pragma once
#include <Arduino.h>

// Master enums the frames carry (hold_autopilot.h, burn_autopilot.h, landing_autopilot.h)
enum : uint8_t { HP_PITCH_OFF = 0, HP_PITCH_ATT, HP_PITCH_AOA, HP_PITCH_VS, HP_PITCH_ALT, HP_PITCH_GS };
enum : uint8_t { HP_LAT_OFF = 0, HP_LAT_ROLL, HP_LAT_HDG, HP_LAT_NAV, HP_LAT_RWY };   // RWY: LAND's centreline (0.17.0)
enum : uint8_t { HP_THR_OFF = 0, HP_THR_IAS, HP_THR_MACH, HP_THR_TOGA };              // TOGA: TOGA's and LAND's fixed throttle
enum : uint8_t { BP_MODE_NONE = 0, BP_MODE_NODE, BP_MODE_AP, BP_MODE_PE, BP_MODE_INC,
                 BP_MODE_CIRC, BP_MODE_MATCH, BP_MODE_KILL, BP_MODE_TRANSFER };   // 5–8: 0.10.0 (E-33, E-31, E-32, E-38)
enum : uint8_t { BP_PHASE_IDLE = 0, BP_PHASE_PLANNED, BP_PHASE_ALIGN, BP_PHASE_WARP_READY,
                 BP_PHASE_WARP, BP_PHASE_BURN, BP_PHASE_DONE, BP_PHASE_ABORT };
enum : uint8_t { LP_MODE_OFF = 0, LP_MODE_DESC, LP_MODE_HOVR, LP_MODE_BRAKE };

struct AscentFrame   { bool valid; uint8_t flags, phase, prof;   // prof: byte 3 (0.18.0, master 0.25.0): the spaceplane's bits
                       float targetAp, inc, loft, roll, maxG, cmdPitch, cmdHeading, cmdThrottle, dynPressure; };
struct AircraftFrame { bool valid; uint8_t flags, pitchMode, latMode, thrMode, reason, reasonAge, tl;   // tl: byte 7 (0.17.0): TOGA bits 0-2, LAND 4-6, bit 7 UNSTABLE
                       float att, aoa, vs, alt, roll, hdg, ias, mach, gs, cmdThrottle; };
struct RoverFrame    { bool valid; uint8_t flags, reason, reasonAge;
                       float cruise, hdg, maxSpeed, maxSlope, maxRoll, followRange, stopDist, cmdWheel; };
// The orbital frame (0.10.0, 60 bytes; 52 from a master before 0.18.0): byte 6 `sub`, the
// mode's choice (CIRC 1 Ap / 2 Pe; MATCH 1 AN / 2 DN; KILL bit 1 FAR, bit 2 KILL NOW, bit 3
// the RCS finish; TRANSFER bit 0 lowering, bit 1 MATCH FIRST); byte 7 `flags2` (bit 0 KILL
// REL armed by TRANSFER); floats [11] [12] the closest approach (m) and the time to it (s)
struct OrbitalFrame  { bool valid; uint8_t flags, mode, phase, reason, reasonAge, sub, flags2;
                       float targetAp, targetPe, targetInc, apprRate, apprDist, dvTotal, dvRemaining,
                             tIgnition, burnDuration, accelEst, cmdThrottle, caDist, caTime; };
struct LandingFrame  { bool valid; uint8_t flags, mode, entry, reason, reasonAge, accelSource;
                       float descRate, hovrAlt, twr, margin, entryAoa, entryRoll, ignitionAlt, accelEst, cmdThrottle;
                       uint8_t opts; float mainAt, gearAt;     // 0.14.0 (E-39): byte 7, floats 9 and 10; 0 from a 44-byte frame
                       uint8_t tgt; float apprSpd, tgtDist, tgtTilt; };   // 0.15.0 (E-36): byte 3 bits 1-5, floats 11-13; 0 from shorter frames
// TGT's bits in the landing frame's byte 3 (bit 0 is ENTRY)
static const uint8_t LT_ON = 0x02, LT_BESIDE = 0x04, LT_WAIT = 0x08, LT_OVER = 0x10, LT_FAR = 0x20;
static const float   TGT_FAR_M = 5000.0f;      // beyond this an engage asks first (the master refuses it unconfirmed)
struct SummaryFrame  { bool valid; uint8_t ascent, aircraft, rover, orbital, landing, landingMode, landingEntry, ctrlGroup; };

// The options frame 0xB6 (0.13.0, master 0.20.0; Expansion_Master_Options_Design.md §5.3)
struct OptionsFrame  { bool valid; uint8_t flags, reason, reasonAge;
                       float pitch, heading, roll, error; float set[2][4]; uint32_t ms; };
static const uint8_t OPT_DAP_B = 0x01, OPT_POINT = 0x02, OPT_ROLL_FREE = 0x04, OPT_FINISH = 0x08, OPT_FINISH_ARMED = 0x10;
enum : uint8_t { DAP_AUTH = 0, DAP_RATE, DAP_MAXG, DAP_BANK };
static const float PT_ROLL_FREE = 1.0e9f;       // ROLL FREE, sent as the roll
static const uint8_t SUM_ORB_POINT = 0x80;      // summary byte 4 bit 7: POINT engaged

// The launch window frame 0xA1 (0.16.0, master 0.23.0; Expansion_Autopilot_Modes.md §9.6), sent
// while P11 (or P12) is on screen with WINDOW on
struct WindowFrame   { bool valid; uint8_t page, mode, side, flags;
                       float angleAt, phase, phaseErr, tWindow, azimuth, leftover, lead, searched, inc, insertion; uint32_t ms; };
static const uint8_t LW_OFF = 0, LW_AN = 1, LW_DN = 2, LW_AUTO = 3, LW_PLANE = 0, LW_PHASE = 1;
static const uint8_t LWF_ON = 0x01, LWF_DN = 0x02, LWF_NOPASS = 0x04, LWF_PHASE = 0x08, LWF_NOPHASE = 0x10,
                     LWF_ANYTIME = 0x20, LWF_LATE = 0x40, LWF_VALID = 0x80;
static const uint8_t AP_PHASE_WAIT = 12;       // the ascent's phase while waiting for the window

// TOGA and LAND's frame 0xA2 (0.17.0, master 0.24.0; Expansion_Autopilot_Modes.md §6.6, §8.7), sent while OPS 82 is on screen
struct TlFrame { bool valid; uint8_t toga, land, item; bool unstable;
                 float vr, rotate, climb, gearUp, flare, sink, rwy, along, cross, slopeErr; uint32_t ms; };
enum : uint8_t { TG_OFF = 0, TG_ROLL, TG_ROTATE, TG_CLIMB, TG_HANDOVER };
enum : uint8_t { LD_OFF = 0, LD_APPROACH, LD_FLARE, LD_ROLLOUT, LD_DONE };
enum : uint8_t { US_NONE = 0, US_CROSS, US_SLOPE, US_SINK, US_SPEED, US_GEAR };

// The spaceplane (0.18.0, master 0.25.0; Expansion_Autopilot_Modes.md §7.8): the 0xA1 frame with
// page byte 12, sent while OPS 12 is on screen; its byte 3 is the ascent frame's byte 3
struct SpFrame { bool valid; uint8_t phase, prof, engineAg, intakeAg;
                 float climb, runAlt, runQ, fade, swSpeed, zoom, accel, skin, q; uint32_t ms; };   // runQ, q in kPa
static const uint8_t SPF_SPACEPLANE = 0x01, SPF_HEAT = 0x08, SPF_NO_THRUST = 0x10, SPF_AIRBORNE = 0x20, SPF_RTO = 0x40;
enum : uint8_t { SP_LOOP_AIR = 0, SP_LOOP_BLEND, SP_LOOP_ROCKET };
enum : uint8_t { AP_PHASE_TAKEOFF = 7, AP_PHASE_CLIMB, AP_PHASE_SPEED_RUN, AP_PHASE_SWITCH, AP_PHASE_ZOOM };
static inline bool ascSpaceplane(uint8_t prof) { return prof & SPF_SPACEPLANE; }

struct ApFrames {
  AscentFrame ascent; AircraftFrame aircraft; RoverFrame rover;
  OrbitalFrame orbital; LandingFrame landing; SummaryFrame summary;
  OptionsFrame options; WindowFrame window; TlFrame tl; SpFrame sp;
  uint32_t lastMs[6];          // millis() of the last frame of each kind (0xA5 … 0xAA)
};

// Flag bits (the master's idl*Flags helpers)
static const uint8_t ASC_ARMED = 0x01, ASC_SOUTH = 0x02, ASC_ROLL = 0x04;
// 0.16.0 (master 0.23.0): the launch window's bits
static const uint8_t ASC_WINDOW = 0x08, ASC_WIN_DN = 0x10, ASC_NOPASS = 0x20, ASC_PHASE = 0x40, ASC_NOPHASE = 0x80;
static const uint8_t ACF_ANY = 0x01;
static const uint8_t ROV_CRUISE = 0x01, ROV_RHDG = 0x02, ROV_RTGT = 0x04, ROV_TGT_AVAIL = 0x20, ROV_FOLLOW = 0x40;
static const uint8_t ORB_ARMED = 0x01, ORB_EXEC = 0x02, ORB_WARP = 0x04, ORB_STAGE = 0x08, ORB_APPR = 0x40;
static const uint8_t ORB_KILL_FAR = 0x02, ORB_KILL_NOW = 0x04, ORB_KILL_RCS = 0x08;      // sub, KILL REL
static const uint8_t ORB_XFER_LOWER = 0x01, ORB_XFER_MATCH_FIRST = 0x02;               // sub, TRANSFER
static const uint8_t ORB2_KILL_BY_XFER = 0x01;                                        // flags2
static const uint8_t LND_ENGAGED = 0x01, LND_BRAKE_ARMED = 0x02, LND_ATT_VERT = 0x08;
// Landing frame byte 7: AUTO CHUTE and AUTO GEAR (0.14.0, E-39; master 0.21.0)
static const uint8_t LO_CHUTE_ARMED = 0x01, LO_DROGUE_FIRED = 0x02, LO_MAIN_FIRED = 0x04, LO_GEAR_ARMED = 0x08,
                     LO_GEAR_FIRED = 0x10, LO_CHUTE_SAFE = 0x20;

bool apfIngest(const uint8_t *b, uint8_t n);     // one frame from the master; false = wrong length or sync
bool apfIngestOptions(const uint8_t *b, uint8_t n);   // the 0xB6 frame (0.13.0)
bool apfOptionsFresh();
bool apfIngestWindow(const uint8_t *b, uint8_t n);    // the 0xA1 frame (0.16.0)
bool apfIngestTl(const uint8_t *b, uint8_t n);        // the 0xA2 frame (0.17.0)
bool apfTlFresh();                                    // one within 3 s
bool apfSpFresh();                                    // a 0xA1 page 12 within 3 s (0.18.0)
const char *apfAscentPhaseName(uint8_t phase);        // the master's apPhaseName()
bool apfWindowFresh();                          // one within 3 s, with WINDOW on in the ascent frame                         // one within 3 s
const ApFrames &apFrames();
void apfReset();
