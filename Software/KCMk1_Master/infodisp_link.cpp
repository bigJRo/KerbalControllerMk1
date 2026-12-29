/***************************************************************************************
   infodisp_link.cpp — Info Display 2 (0x13) autopilot console link for the master.
   Ported from Controller_Main (design §11): the protocol is unchanged; it now goes
   through the master's I2C layer, takes its control byte from carriers.cpp (which also
   releases both displays from their boot hold), and applies the master's engage rules
   (idlApply): nothing engages under A/P INHIB, nothing that uses the throttle engages
   unless the ENGINE is ARMED, and a console autopilot engaging releases HOLD.

   Byte-level contract: Documents/Developer/Ascent_Autopilot_Interface.md (transport,
   ascent opcodes, 40-byte ascent status) and Hold_Mode_Autopilot.md §8 (hold-mode
   opcodes, 44-byte aircraft status, 28-byte rover status).

     Poll  (every IDL_POLL_MS)  : read the 10-byte outbound packet; a non-zero cmdSeq that
                                  differs from the last executed one, with a good XOR
                                  checksum, is applied ONCE and then acknowledged.
     ACK   (2-byte control write): controlByte carries the master's mode bits; byte 1 is
                                  the sequence just executed (0 = nothing to ack).
     Push  (every IDL_PUSH_MS)  : the status frame the console on screen needs, chosen by
                                  the activeScreen byte -- or, on any other screen, the
                                  frame of the autopilot that is flying (0.12.0), for the
                                  phase screen's overlays -- AND the 9-byte summary (0xAA) to
                                  BOTH displays. Skipped while the display is in demo mode
                                  (it generates its own status then).

   Why a summary: the full frames go to Info Display 2 only, for the console on screen,
   so outside a console the displays' autopilot flags froze -- the green A/P key, the
   mission ladder's return to the console that is flying, and POWERED DESCENT's VERT
   indicator all read stale state, and Info Display 1 never had any (#83). The summary
   carries exactly the flag bytes those need, packed by the same helpers as the full
   frames, so the two can never disagree.

   Info Display 1 (0x12) never carries a command (its console is compiled out), so only
   the mission panel is polled. It does get the aircraft frame (0xA6) while an aircraft
   mode is engaged, for the AIRCRAFT screen's targets (expansion spec E-23, master 0.15.0).

   The displays' summary is 10 bytes (0.15.0): byte 9 counts the MARKs taken on the
   expansion (expansion spec E-22, mod 256), which Information Display 2 drops on the ROVER
   MAP at the rover's position. Sent every cycle, a lost write loses no mark. The
   expansion's own summary stays 9 bytes (I2C spec §15.5).

   The expansion (ext_link.cpp, I2C spec §15.5) is the second console: it sends the same
   command frame, which goes through idlApply, and gets the same frames, built here by
   idlBuildFrame, so the two consoles cannot disagree.
****************************************************************************************/
#include "control_links.h"
#include "ascent_autopilot.h"
#include "hold_autopilot.h"
#include "burn_autopilot.h"
#include "landing_autopilot.h"
#include "landing_options.h"
#include "launch_window.h"
#include "point_autopilot.h"
#include "config.h"
#include "state.h"
#include "debug.h"
#include "i2c_bus.h"
#include "carriers.h"
#include "interlocks.h"
#include "hold.h"
#include "cag.h"
#include "infodisp_link.h"
#include <string.h>

static const uint32_t IDL_POLL_MS = 50;
static const uint32_t IDL_PUSH_MS = 100;

static const uint8_t IDL_SYNC_OUT      = 0xAE;   // InfoDisp -> master framing byte
static const uint8_t IDL_LEN_ASCENT    = 40;
static const uint8_t IDL_LEN_AIRCRAFT  = 48;   // grew from 44: gs angle (Mission_Autopilot.md §8.1)
static const uint8_t IDL_LEN_ROVER     = 36;   // grew from 28: followRange, stopDist
static const uint8_t IDL_LEN_ORBITAL   = 60;     // 0.18.0: floats [11] [12], the closest approach; the expansion takes all 60
static const uint8_t IDL_LEN_ORBITAL_ID = 52;    // the Information Displays take the first 52 (their check is == 52 before 1.30.0)
static const uint8_t IDL_LEN_LANDING   = 64;     // 0.21.0: floats [9] MAIN AT, [10] GEAR AT (E-39); 0.22.0: [11] APPR SPD, [12] TGT distance, [13] TGT tilt (E-36); the expansion takes all 64
static const uint8_t IDL_LEN_LANDING_ID = 44;    // the Information Displays take the first 44 (their check is == 44)
static const uint8_t IDL_LEN_SUMMARY   = 9;    // the expansion's
static const uint8_t IDL_LEN_SUMMARY_ID = 10;  // the displays': + the MARK count (0.15.0)

// InfoDisp ScreenType values for the three consoles (KCMk1_InfoDisp.h)
static const uint8_t IDL_SCREEN_LNCHAP = 12;
static const uint8_t IDL_SCREEN_ACFTAP = 14;
static const uint8_t IDL_SCREEN_ROVRAP = 15;
static const uint8_t IDL_SCREEN_ORBTAP = 16;
static const uint8_t IDL_SCREEN_LNDGAP = 17;

// requestType nibble (I2C Protocol Specification §15.3)
static const uint8_t IDL_REQ_PROCEED = 0x2;

// Command opcodes (Ascent_Autopilot_Interface.md §4, Hold_Mode_Autopilot.md §8.1)
enum {
  IDL_CMD_SET_TARGET_ALT = 0x01, IDL_CMD_SET_INCLINATION = 0x02, IDL_CMD_SET_LAUNCH_DIR = 0x03,
  IDL_CMD_SET_LOFT = 0x04, IDL_CMD_SET_ROLL = 0x05, IDL_CMD_SET_MAXG = 0x06,
  // The spaceplane profile (0.25.0, Expansion_Autopilot_Modes.md §7.8): from the expansion
  IDL_CMD_SET_CLIMB_PITCH = 0x07, IDL_CMD_SET_RUN_ALT = 0x08, IDL_CMD_SET_RUN_Q = 0x09, IDL_CMD_SET_FADE = 0x0A,
  IDL_CMD_SET_SW_SPEED = 0x0B, IDL_CMD_SET_ZOOM = 0x0C, IDL_CMD_SET_ENGINE_AG = 0x0D, IDL_CMD_SET_INTAKE_AG = 0x0E,
  IDL_CMD_ARM_SPACEPLANE = 0x0F,
  IDL_CMD_ARM = 0x10, IDL_CMD_DISARM = 0x11,
  IDL_CMD_HOLD_AP_OFF = 0x12, IDL_CMD_HOLD_LVL = 0x13,
  IDL_CMD_ENGAGE_ATT = 0x20, IDL_CMD_ENGAGE_AOA, IDL_CMD_ENGAGE_VS, IDL_CMD_ENGAGE_ALT,
  IDL_CMD_ENGAGE_ROLL, IDL_CMD_ENGAGE_HDG, IDL_CMD_ENGAGE_IAS, IDL_CMD_ENGAGE_MACH,
  IDL_CMD_SET_ATT = 0x28, IDL_CMD_SET_AOA, IDL_CMD_SET_VS, IDL_CMD_SET_ALT,
  IDL_CMD_SET_HROLL, IDL_CMD_SET_HDG, IDL_CMD_SET_IAS, IDL_CMD_SET_MACH,
  IDL_CMD_ENGAGE_CRUISE = 0x30, IDL_CMD_ENGAGE_RHDG, IDL_CMD_ENGAGE_RTGT,
  IDL_CMD_SET_CRUISE = 0x33, IDL_CMD_SET_RHDG, IDL_CMD_SET_MAXSPD, IDL_CMD_SET_MAXSLOPE, IDL_CMD_SET_MAXROLL,
  // Mission autopilot (Mission_Autopilot.md §8)
  IDL_CMD_ENGAGE_NAV = 0x14, IDL_CMD_ENGAGE_GS = 0x15, IDL_CMD_SET_GS = 0x16,
  // TOGA and LAND (0.24.0, Expansion_Autopilot_Modes.md §6.5, §8.6): from the expansion
  IDL_CMD_ENGAGE_TOGA = 0x17, IDL_CMD_SET_VR = 0x18, IDL_CMD_SET_ROTATE = 0x19, IDL_CMD_SET_CLIMB_VS = 0x1A, IDL_CMD_SET_GEAR_UP = 0x1B,
  IDL_CMD_ENGAGE_LAND = 0x1C, IDL_CMD_SET_FLARE = 0x1D, IDL_CMD_SET_SINK = 0x1E, IDL_CMD_SET_RWY_HDG = 0x1F,
  IDL_CMD_ENGAGE_FOLLOW = 0x38, IDL_CMD_SET_FOLLOW_RANGE = 0x39, IDL_CMD_SET_STOP_DIST = 0x3A,
  // The launch window (0.23.0, Expansion_Autopilot_Modes.md §9.5): from the expansion
  IDL_CMD_SET_WINDOW = 0x3B, IDL_CMD_SET_LEAD = 0x3C, IDL_CMD_SET_WINDOW_MODE = 0x3D, IDL_CMD_SET_PHASE = 0x3E,
  IDL_CMD_ARM_NODE = 0x40, IDL_CMD_ARM_AP, IDL_CMD_ARM_PE, IDL_CMD_ARM_INC, IDL_CMD_ENGAGE_APPR = 0x44,
  // The rendezvous modes (0.18.0, Expansion_Autopilot_Modes.md §2.5, §3.5, §5.5, §11.5): from the expansion
  IDL_CMD_ARM_CIRC = 0x45, IDL_CMD_ARM_MATCH = 0x46, IDL_CMD_ARM_KILL = 0x47, IDL_CMD_ARM_TRANSFER = 0x62,
  IDL_CMD_SET_AP = 0x48, IDL_CMD_SET_PE, IDL_CMD_SET_INC, IDL_CMD_SET_APPR_RATE, IDL_CMD_SET_APPR_DIST,
  IDL_CMD_SET_WARP = 0x4D, IDL_CMD_SET_AUTOSTAGE = 0x4E, IDL_CMD_EXEC = 0x4F,
  IDL_CMD_ENGAGE_DESC = 0x50, IDL_CMD_ENGAGE_HOVR, IDL_CMD_ENGAGE_BRAKE, IDL_CMD_ENGAGE_ENTRY,
  IDL_CMD_SET_DESC_RATE = 0x58, IDL_CMD_SET_HOVR_ALT, IDL_CMD_SET_TWR, IDL_CMD_SET_MARGIN, IDL_CMD_SET_ENTRY_AOA, IDL_CMD_SET_ENTRY_ROLL,
  IDL_CMD_SET_ATT_REF = 0x5E,
  // Landing options (0.21.0, Expansion_Autopilot_Modes.md §4.7): from the expansion
  IDL_CMD_ENGAGE_AUTO_CHUTE = 0x54, IDL_CMD_ENGAGE_AUTO_GEAR = 0x55, IDL_CMD_SET_MAIN_AT = 0x56, IDL_CMD_SET_GEAR_AT = 0x57,
  // Landing TGT (0.22.0, Expansion_Autopilot_Modes.md §10.6): from the expansion
  IDL_CMD_ENGAGE_TGT = 0x5F, IDL_CMD_SET_APPR_SPD = 0x61
};

static uint8_t  g_idlLastSeq    = 0;
static uint8_t  g_idlAckPending = 0;
static uint8_t  g_idlScreen     = 0xFF;
static bool     g_idlDemo       = false;
static uint32_t g_idlLastPollMs = 0, g_idlLastPushMs = 0;

static void idlWrite(uint8_t addr, const uint8_t *buf, uint8_t n) { busWrite(addr, buf, n); }

// The ACK rides on the display's ordinary 2-byte control write (with PROCEED, which a
// display past its boot hold ignores), so it goes out at once.
static void idlSendControl(uint8_t addr, uint8_t reqType, uint8_t ackSeq) {
  uint8_t c[2] = { carrierInfoDispControl(reqType), ackSeq };
  idlWrite(addr, c, 2);
}

void idlInit() {
  g_idlLastSeq = g_idlAckPending = 0;
  g_idlScreen = 0xFF;
  g_idlDemo = false;
  g_idlLastPollMs = g_idlLastPushMs = millis();
}

uint8_t idlScreen() { return g_idlScreen; }

/***************************************************************************************
   The master's engage rules (design §8.2, §11.3)
****************************************************************************************/
// Commands that engage or arm something (a disengage is always allowed).
static bool idlEngages(uint8_t op, float v) {
  switch (op) {
    case IDL_CMD_ARM: case IDL_CMD_HOLD_LVL: case IDL_CMD_EXEC: return true;
    case IDL_CMD_ENGAGE_ATT: case IDL_CMD_ENGAGE_AOA: case IDL_CMD_ENGAGE_VS: case IDL_CMD_ENGAGE_ALT:
    case IDL_CMD_ENGAGE_ROLL: case IDL_CMD_ENGAGE_HDG: case IDL_CMD_ENGAGE_IAS: case IDL_CMD_ENGAGE_MACH:
    case IDL_CMD_ENGAGE_CRUISE: case IDL_CMD_ENGAGE_RHDG: case IDL_CMD_ENGAGE_RTGT:
    case IDL_CMD_ENGAGE_NAV: case IDL_CMD_ENGAGE_GS: case IDL_CMD_ENGAGE_FOLLOW:
    case IDL_CMD_ARM_NODE: case IDL_CMD_ARM_AP: case IDL_CMD_ARM_PE: case IDL_CMD_ARM_INC: case IDL_CMD_ENGAGE_APPR:
    case IDL_CMD_ARM_CIRC: case IDL_CMD_ARM_MATCH: case IDL_CMD_ARM_KILL: case IDL_CMD_ARM_TRANSFER:
    case IDL_CMD_ENGAGE_DESC: case IDL_CMD_ENGAGE_HOVR: case IDL_CMD_ENGAGE_BRAKE: case IDL_CMD_ENGAGE_ENTRY:
    case IDL_CMD_ENGAGE_TGT: case IDL_CMD_ENGAGE_TOGA: case IDL_CMD_ENGAGE_LAND: case IDL_CMD_ARM_SPACEPLANE:
      return v != 0.0f;
  }
  return false;
}

// Modes that drive the throttle (or the rover's wheel throttle).
static bool idlUsesThrottle(uint8_t op) {
  switch (op) {
    case IDL_CMD_ARM: case IDL_CMD_EXEC: case IDL_CMD_ENGAGE_IAS: case IDL_CMD_ENGAGE_MACH:
    case IDL_CMD_ENGAGE_CRUISE: case IDL_CMD_ENGAGE_FOLLOW:
    case IDL_CMD_ARM_NODE: case IDL_CMD_ARM_AP: case IDL_CMD_ARM_PE: case IDL_CMD_ARM_INC:
    case IDL_CMD_ARM_CIRC: case IDL_CMD_ARM_MATCH: case IDL_CMD_ARM_KILL: case IDL_CMD_ARM_TRANSFER:
    case IDL_CMD_ENGAGE_DESC: case IDL_CMD_ENGAGE_HOVR: case IDL_CMD_ENGAGE_BRAKE:
    case IDL_CMD_ENGAGE_TGT:              // HOVR, when nothing flies the vertical
    case IDL_CMD_ENGAGE_TOGA: case IDL_CMD_ENGAGE_LAND: case IDL_CMD_ARM_SPACEPLANE:
      return true;
  }
  return false;
}

static bool idlAllowed(uint8_t op, float v) {
  if (!idlEngages(op, v)) return true;
  if (!g_panel.apArm) {
    dbg(DBG_AP, "console command %02X refused: A/P INHIB", op);
    kspPrint("A/P INHIB: autopilot not engaged");
    return false;
  }
  if (idlUsesThrottle(op) && !interlockThrottleLive()) {
    dbg(DBG_AP, "console command %02X refused: ENGINE SAFE", op);
    kspPrint("ENGINE SAFE: autopilot not engaged");
    return false;
  }
  holdRelease("a console autopilot engaged");
  return true;
}

/***************************************************************************************
   Apply one console command
****************************************************************************************/
void idlApply(uint8_t op, float v) {
  if (!idlAllowed(op, v)) return;
  dbg(DBG_AP, "console command %02X %s", op, fstr(v, 2));
  switch (op) {
    // ---- Ascent autopilot ----
    case IDL_CMD_SET_TARGET_ALT:  apSetTargetAltitude(v); break;
    case IDL_CMD_SET_INCLINATION: apSetTargetInclination(v); break;
    case IDL_CMD_SET_LAUNCH_DIR:  apSetLaunchSoutherly(v != 0.0f); break;
    case IDL_CMD_SET_LOFT:        apSetLoft(v); break;
    case IDL_CMD_SET_ROLL:        if (v >= 1.0e8f) apSetRoll(false, 0.0f); else apSetRoll(true, v); break;
    case IDL_CMD_SET_MAXG:        apSetMaxG(v); break;
    case IDL_CMD_ARM:             apArmWith(v); break;          // with WINDOW on: WAIT (0.23.0)
    case IDL_CMD_DISARM:          apDisarm(); break;
    // ---- Hold-mode autopilot ----
    case IDL_CMD_HOLD_AP_OFF:     holdRelease("console A/P OFF"); arbAllOff(); break;   // everything, HOLD in every mode too
    case IDL_CMD_HOLD_LVL:        hpLevel(); break;
    case IDL_CMD_ENGAGE_ATT:      hpEngage(HP_MODE_ATT,    v != 0.0f); break;
    case IDL_CMD_ENGAGE_AOA:      hpEngage(HP_MODE_AOA,    v != 0.0f); break;
    case IDL_CMD_ENGAGE_VS:       hpEngage(HP_MODE_VS,     v != 0.0f); break;
    case IDL_CMD_ENGAGE_ALT:      hpEngage(HP_MODE_ALT,    v != 0.0f); break;
    case IDL_CMD_ENGAGE_ROLL:     hpEngage(HP_MODE_ROLL,   v != 0.0f); break;
    case IDL_CMD_ENGAGE_HDG:      hpEngage(HP_MODE_HDG,    v != 0.0f); break;
    case IDL_CMD_ENGAGE_IAS:      hpEngage(HP_MODE_IAS,    v != 0.0f); break;
    case IDL_CMD_ENGAGE_MACH:     hpEngage(HP_MODE_MACH,   v != 0.0f); break;
    case IDL_CMD_SET_ATT:         hpSetAtt(v); break;
    case IDL_CMD_SET_AOA:         hpSetAoa(v); break;
    case IDL_CMD_SET_VS:          hpSetVs(v); break;
    case IDL_CMD_SET_ALT:         hpSetAlt(v); break;
    case IDL_CMD_SET_HROLL:       hpSetRoll(v); break;
    case IDL_CMD_SET_HDG:         hpSetHdg(v); break;
    case IDL_CMD_SET_IAS:         hpSetIas(v); break;
    case IDL_CMD_SET_MACH:        hpSetMach(v); break;
    case IDL_CMD_ENGAGE_CRUISE:   hpEngage(HP_MODE_CRUISE, v != 0.0f); break;
    case IDL_CMD_ENGAGE_RHDG:     hpEngage(HP_MODE_RHDG,   v != 0.0f); break;
    case IDL_CMD_ENGAGE_RTGT:     hpEngage(HP_MODE_RTGT,   v != 0.0f); break;
    case IDL_CMD_SET_CRUISE:      hpSetCruise(v); break;
    case IDL_CMD_SET_RHDG:        hpSetRoverHdg(v); break;
    case IDL_CMD_SET_MAXSPD:      hpSetMaxSpeed(v); break;
    case IDL_CMD_SET_MAXSLOPE:    hpSetMaxSlope(v); break;
    case IDL_CMD_SET_MAXROLL:     hpSetMaxRoll(v); break;
    // ---- Mission autopilot ----
    case IDL_CMD_ENGAGE_NAV:      hpEngage(HP_MODE_NAV, v != 0.0f); break;
    case IDL_CMD_ENGAGE_GS:       hpEngage(HP_MODE_GS,  v != 0.0f); break;
    case IDL_CMD_SET_GS:          hpSetGs(v); break;
    case IDL_CMD_ENGAGE_TOGA:     hpEngageToga(v != 0.0f); break;
    case IDL_CMD_SET_VR:          hpSetVr(v); break;
    case IDL_CMD_SET_ROTATE:      hpSetRotate(v); break;
    case IDL_CMD_SET_CLIMB_VS:    hpSetClimb(v); break;
    case IDL_CMD_SET_GEAR_UP:     hpSetGearUp(v); break;
    case IDL_CMD_ENGAGE_LAND:     hpEngageLand(v != 0.0f); break;
    case IDL_CMD_SET_FLARE:       hpSetFlare(v); break;
    case IDL_CMD_SET_SINK:        hpSetSink(v); break;
    case IDL_CMD_SET_RWY_HDG:     hpSetRwyHdg(v); break;
    case IDL_CMD_SET_CLIMB_PITCH: spSetClimb(v); break;
    case IDL_CMD_SET_RUN_ALT:     spSetRunAlt(v); break;
    case IDL_CMD_SET_RUN_Q:       spSetRunQ(v); break;       // kPa
    case IDL_CMD_SET_FADE:        spSetFade(v); break;
    case IDL_CMD_SET_SW_SPEED:    spSetSwSpeed(v); break;
    case IDL_CMD_SET_ZOOM:        spSetZoom(v); break;
    case IDL_CMD_SET_ENGINE_AG:   spSetEngineAg(v); break;   // 0 OFF
    case IDL_CMD_SET_INTAKE_AG:   spSetIntakeAg(v); break;
    case IDL_CMD_ARM_SPACEPLANE:  apArmSpaceplane(v != 0.0f); break;
    case IDL_CMD_ENGAGE_FOLLOW:   hpEngage(HP_MODE_FOLLOW, v != 0.0f); break;
    case IDL_CMD_SET_FOLLOW_RANGE: hpSetFollowRange(v); break;
    case IDL_CMD_SET_STOP_DIST:   hpSetStopDist(v); break;
    case IDL_CMD_SET_WINDOW:      lwSetWindow((uint8_t)(v + 0.5f)); break;
    case IDL_CMD_SET_LEAD:        lwSetLead(v); break;
    case IDL_CMD_SET_WINDOW_MODE: lwSetMode((uint8_t)(v + 0.5f)); break;
    case IDL_CMD_SET_PHASE:       lwSetPhase(v); break;
    case IDL_CMD_ARM_NODE:        bpArm(BP_MODE_NODE, v != 0.0f); break;
    case IDL_CMD_ARM_AP:          bpArm(BP_MODE_AP,   v != 0.0f); break;
    case IDL_CMD_ARM_PE:          bpArm(BP_MODE_PE,   v != 0.0f); break;
    case IDL_CMD_ARM_INC:         bpArm(BP_MODE_INC,  v != 0.0f); break;
    case IDL_CMD_ARM_CIRC:        bpArmCirc((uint8_t)v); break;          // 0 off, 1 at Ap, 2 at Pe
    case IDL_CMD_ARM_MATCH:       bpArmMatch((uint8_t)v); break;         // 0 off, 1 AN, 2 DN
    case IDL_CMD_ARM_KILL:        bpArmKill((uint8_t)v); break;          // 0 off, 1 arm, 2 arm with FAR confirmed
    case IDL_CMD_ARM_TRANSFER:    bpArmTransfer((uint8_t)v); break;      // 0 off, 1 arm, 2 arm with MATCH FIRST confirmed
    case IDL_CMD_ENGAGE_APPR:     bpEngageApproach(v != 0.0f); break;
    case IDL_CMD_SET_AP:          bpSetTargetAp(v); break;
    case IDL_CMD_SET_PE:          bpSetTargetPe(v); break;
    case IDL_CMD_SET_INC:         bpSetTargetInc(v); break;
    case IDL_CMD_SET_APPR_RATE:   bpSetApprRate(v); break;
    case IDL_CMD_SET_APPR_DIST:   bpSetApprDist(v); break;
    case IDL_CMD_SET_WARP:        bpSetAutoWarp(v != 0.0f); break;
    case IDL_CMD_SET_AUTOSTAGE:   asSetEnabled(v != 0.0f); break;
    case IDL_CMD_EXEC:            bpExecute(); break;
    case IDL_CMD_ENGAGE_DESC:     lpEngage(LP_MODE_DESC,  v != 0.0f); break;
    case IDL_CMD_ENGAGE_HOVR:     lpEngage(LP_MODE_HOVR,  v != 0.0f); break;
    case IDL_CMD_ENGAGE_BRAKE:    lpEngage(LP_MODE_BRAKE, v != 0.0f); break;
    case IDL_CMD_ENGAGE_ENTRY:    lpEngageEntry(v != 0.0f); break;
    case IDL_CMD_SET_DESC_RATE:   lpSetDescRate(v); break;
    case IDL_CMD_SET_HOVR_ALT:    lpSetHovrAlt(v); break;
    case IDL_CMD_SET_TWR:         lpSetTwr(v); break;
    case IDL_CMD_SET_MARGIN:      lpSetMargin(v); break;
    case IDL_CMD_SET_ENTRY_AOA:   lpSetEntryAoa(v); break;
    case IDL_CMD_SET_ENTRY_ROLL:  lpSetEntryRoll(v); break;
    case IDL_CMD_SET_ATT_REF:     lpSetAttRef(v != 0.0f); break;
    case IDL_CMD_ENGAGE_TGT:      lpEngageTgt((uint8_t)(v + 0.5f)); break;   // bits: on, BESIDE, FAR confirmed
    case IDL_CMD_SET_APPR_SPD:    lpSetApprSpd(v); break;
    case IDL_CMD_ENGAGE_AUTO_CHUTE: loArmChute(v != 0.0f); break;   // A/P INHIB refused there; HOLD is not released: it flies nothing
    case IDL_CMD_ENGAGE_AUTO_GEAR:  loArmGear(v != 0.0f); break;
    case IDL_CMD_SET_MAIN_AT:     loSetMainAt(v); break;
    case IDL_CMD_SET_GEAR_AT:     loSetGearAt(v); break;
    default: break;
  }
}

/***************************************************************************************
   Poll the console's outbound packet
****************************************************************************************/
static void idlPoll() {
  uint8_t buf[10];
  if (busRead(ADDR_INFODISP_2, buf, 10) != BUS_OK || buf[0] != IDL_SYNC_OUT) return;

  g_idlDemo   = (buf[1] & 0x04) != 0;
  g_idlScreen = buf[2];

  uint8_t seq = buf[3];
  if (seq != 0 && seq != g_idlLastSeq) {
    uint8_t xs = 0;
    for (uint8_t i = 3; i < 9; i++) xs ^= buf[i];
    if (xs == buf[9]) {
      float payload;
      memcpy(&payload, &buf[5], 4);
      idlApply(buf[4], payload);
      g_idlLastSeq    = seq;
      g_idlAckPending = seq;
    }
  }
  if (g_idlAckPending) {
    idlSendControl(ADDR_INFODISP_2, IDL_REQ_PROCEED, g_idlAckPending);
    g_idlAckPending = 0;
  }
}

/***************************************************************************************
   Status pushes
****************************************************************************************/
// Flag bytes, one helper per autopilot, shared by the full frames and the summary.
static uint8_t idlAscentFlags(const AscentStatus &s, const AscentConfig &c) {
  // 0.23.0 (E-37): bit 3 WINDOW on, 4 the DN window, 5 NO PASS, 6 PHASE mode, 7 PHASE not met
  const uint8_t w = lwFlags();
  return (s.armed ? 0x01 : 0) | (c.launchSoutherly ? 0x02 : 0) | (c.rollControlEnabled ? 0x04 : 0) |
         ((w & LWF_ON) ? 0x08 : 0) | ((w & LWF_DN) ? 0x10 : 0) | ((w & LWF_NOPASS) ? 0x20 : 0) |
         ((w & LWF_PHASE) ? 0x40 : 0) | ((w & LWF_NOPHASE) ? 0x80 : 0);
}
static uint8_t idlAircraftFlags(const HoldStatus &s) {
  return (s.anyEngaged ? 0x01 : 0) | (s.thrustEngaged ? 0x02 : 0) | (s.leverTouched ? 0x04 : 0) |
         (s.leverDriven ? 0x08 : 0) | (s.ascentArmed ? 0x10 : 0);
}
static uint8_t idlRoverFlags(const HoldStatus &s) {
  return (s.cruise ? 0x01 : 0) | (s.rhdg ? 0x02 : 0) | (s.rtgt ? 0x04 : 0) | (s.brakes ? 0x08 : 0) |
         (s.slopeGuard ? 0x10 : 0) | (s.targetAvailable ? 0x20 : 0) | (s.follow ? 0x40 : 0);
}
static uint8_t idlOrbitalFlags(const BurnStatus &s) {
  return (s.armed ? 0x01 : 0) | (s.executing ? 0x02 : 0) | (s.autoWarp ? 0x04 : 0) | (s.autoStage ? 0x08 : 0) |
         (s.targetAvailable ? 0x10 : 0) | (s.nodeAvailable ? 0x20 : 0) | (s.apprEngaged ? 0x40 : 0);
}
static uint8_t idlLandingFlags(const LandingStatus &s) {
  return (s.engaged ? 0x01 : 0) | (s.brakeArmed ? 0x02 : 0) | (s.brakeFiring ? 0x04 : 0) | (s.attRefVert ? 0x08 : 0) |
         (s.autoStage ? 0x10 : 0) | (s.landed ? 0x20 : 0) | (s.brakeMarginal ? 0x40 : 0) | (s.vertHold ? 0x80 : 0);
}

// 9-byte summary: [0] 0xAA, [1] ascent flags, [2] aircraft flags, [3] rover flags,
// [4] orbital flags, [5] landing flags, [6] landing mode, [7] landing entry,
// [8] control group 1–6 (the displays offset their CAG indicators by it, cag.h).
static uint8_t idlBuildSummary(uint8_t *st) {
  HoldStatus h = hpGetStatus();
  LandingStatus l = lpGetStatus();
  st[0] = IDL_SYNC_SUMMARY;
  st[1] = idlAscentFlags(apGetStatus(), apGetConfig());
  st[2] = idlAircraftFlags(h);
  st[3] = idlRoverFlags(h);
  st[4] = (uint8_t)(idlOrbitalFlags(bpGetStatus()) | (ptEngaged() ? 0x80 : 0));   // bit 7 POINT (0.20.0), summary only
  st[5] = idlLandingFlags(l);
  st[6] = l.mode;
  st[7] = l.entry ? 1 : 0;
  st[8] = (g_panel.ctrlGrp >= 1 && g_panel.ctrlGrp <= CAG_GROUPS) ? g_panel.ctrlGrp : 1;
  return IDL_LEN_SUMMARY;
}

static uint8_t idlBuildAscent(uint8_t *st) {
  AscentStatus s = apGetStatus();
  AscentConfig &c = apGetConfig();
  memset(st, 0, IDL_LEN_ASCENT);
  st[0] = IDL_SYNC_ASCENT;
  st[1] = idlAscentFlags(s, c);
  st[2] = (uint8_t)s.phase;
  st[3] = spGetStatus().flags;   // 0.25.0: the profile bit 0, the loop bits 1-2
  float f[9] = { c.targetApoapsis, c.targetInclination, c.loft, c.targetRoll, c.maxG,
                 s.cmdPitch, s.cmdHeading, s.cmdThrottle, s.dynPressure };
  memcpy(&st[4], f, sizeof(f));
  return IDL_LEN_ASCENT;
}

static uint8_t idlBuildAircraft(uint8_t *st) {
  HoldStatus s = hpGetStatus();
  memset(st, 0, IDL_LEN_AIRCRAFT);
  st[0] = IDL_SYNC_AIRCRAFT;
  st[1] = idlAircraftFlags(s);
  st[2] = s.pitchMode; st[3] = s.latMode; st[4] = s.thrMode;
  st[5] = s.reason;    st[6] = s.reasonAge; st[7] = hpTlByte();   // 0.24.0: TOGA bits 0-2, LAND bits 4-6, bit 7 UNSTABLE
  float f[10] = { s.att, s.aoa, s.vs, s.alt, s.roll, s.hdg, s.ias, s.mach, s.gs, s.cmdThrottle };
  memcpy(&st[8], f, sizeof(f));
  return IDL_LEN_AIRCRAFT;
}

static uint8_t idlBuildRover(uint8_t *st) {
  HoldStatus s = hpGetStatus();
  memset(st, 0, IDL_LEN_ROVER);
  st[0] = IDL_SYNC_ROVER;
  st[1] = idlRoverFlags(s);
  st[2] = s.roverReason; st[3] = s.roverReasonAge;
  float f[8] = { s.cruiseSp, s.rhdgSp, s.maxSpeed, s.maxSlope, s.maxRoll, s.followRange, s.stopDist, s.cmdWheel };
  memcpy(&st[4], f, sizeof(f));
  return IDL_LEN_ROVER;
}

static uint8_t idlBuildOrbital(uint8_t *st) {
  BurnStatus s = bpGetStatus();
  memset(st, 0, IDL_LEN_ORBITAL);
  st[0] = IDL_SYNC_ORBITAL;
  st[1] = idlOrbitalFlags(s);
  st[2] = s.mode; st[3] = s.phase; st[4] = s.reason; st[5] = s.reasonAge;
  st[6] = s.sub; st[7] = s.flags2;                 // 0.18.0: the rendezvous modes' choice and flags
  float f[13] = { s.targetAp, s.targetPe, s.targetInc, s.apprRate, s.apprDist, s.dvTotal, s.dvRemaining,
                  s.tIgnition, s.burnDuration, s.accelEst, s.cmdThrottle, s.caDist, s.caTime };
  memcpy(&st[8], f, sizeof(f));
  return IDL_LEN_ORBITAL;
}

static uint8_t idlBuildLanding(uint8_t *st) {
  LandingStatus s = lpGetStatus();
  memset(st, 0, IDL_LEN_LANDING);
  st[0] = IDL_SYNC_LANDING;
  st[1] = idlLandingFlags(s);
  st[2] = s.mode; st[3] = (uint8_t)((s.entry ? 1 : 0) | s.tgt); st[4] = s.reason; st[5] = s.reasonAge; st[6] = s.accelSource;
  st[7] = loFlags();                               // 0.21.0: AUTO CHUTE / AUTO GEAR (E-39)
  float f[14] = { s.descRate, s.hovrAlt, s.twrOverride, s.margin, s.entryAoa, s.entryRoll, s.ignitionAlt, s.accelEst, s.cmdThrottle,
                  loMainAt(), loGearAt(), s.apprSpd, s.tgtDist, s.tgtTilt };
  memcpy(&st[8], f, sizeof(f));
  return IDL_LEN_LANDING;
}

// No console on screen: push the frame of the autopilot that is flying, if any (0.12.0).
// Info Display 2 stays on the flight-phase screen while an autopilot flies and draws that
// autopilot's marks over it (the heading bug and AUTOPILOT box on NAVIGATION, the
// ignition point on DE-ORBIT, the mode annunciator in every title bar), which needs the
// targets and modes as well as the summary's flags. One frame per cycle, in the order
// Info Display 2 picks the console for the A/P key: orbital, landing, aircraft, rover,
// ascent.
uint8_t idlEngagedSync() {
  if (idlOrbitalFlags(bpGetStatus()) & 0x43)               return IDL_SYNC_ORBITAL;
  if ((idlLandingFlags(lpGetStatus()) & 0x01) || loAnyArmed()) return IDL_SYNC_LANDING;   // the options too (E-39)
  const HoldStatus h = hpGetStatus();
  if (idlAircraftFlags(h) & 0x01)                          return IDL_SYNC_AIRCRAFT;
  if (idlRoverFlags(h) & 0x47)                             return IDL_SYNC_ROVER;
  if (idlAscentFlags(apGetStatus(), apGetConfig()) & 0x01) return IDL_SYNC_ASCENT;
  return 0;
}

static uint8_t g_idlMarks = 0;                   // MARKs from the expansion, mod 256 (E-22)
void idlMark() { g_idlMarks++; }

// The P82 frame 0xA2 (0.24.0): TOGA and LAND's settings and live numbers, for the expansion
uint8_t idlBuildP82(uint8_t *st) {
  TlStatus t = hpTlStatus();
  memset(st, 0, IDL_LEN_P82);
  st[0] = IDL_SYNC_P82; st[1] = t.toga; st[2] = (uint8_t)(t.land | (t.unstable ? 0x80 : 0)); st[3] = t.unstableItem;
  float f[10] = { t.vr, t.rotate, t.climb, t.gearUp, t.flare, t.sink, t.rwyHdg, t.along, t.cross, t.slopeErr };
  memcpy(st + 4, f, sizeof f);
  return IDL_LEN_P82;
}

uint8_t idlBuildFrame(uint8_t sync, uint8_t *buf) {
  switch (sync) {
    case IDL_SYNC_SUMMARY:  return idlBuildSummary(buf);
    case IDL_SYNC_ASCENT:   return idlBuildAscent(buf);
    case IDL_SYNC_AIRCRAFT: return idlBuildAircraft(buf);
    case IDL_SYNC_ROVER:    return idlBuildRover(buf);
    case IDL_SYNC_ORBITAL:  return idlBuildOrbital(buf);
    case IDL_SYNC_LANDING:  return idlBuildLanding(buf);
  }
  return 0;
}

static void idlPush(uint8_t sync) {
  uint8_t buf[IDL_FRAME_MAX];
  uint8_t n = idlBuildFrame(sync, buf);
  if (sync == IDL_SYNC_ORBITAL && n > IDL_LEN_ORBITAL_ID) n = IDL_LEN_ORBITAL_ID;   // the display's 52 bytes
  if (sync == IDL_SYNC_LANDING && n > IDL_LEN_LANDING_ID) n = IDL_LEN_LANDING_ID;   // and 44
  if (n) idlWrite(ADDR_INFODISP_2, buf, n);
}

void idlService() {
  uint32_t now = millis();
  if (now - g_idlLastPollMs >= IDL_POLL_MS) { g_idlLastPollMs = now; idlPoll(); }
  if (now - g_idlLastPushMs >= IDL_PUSH_MS) {
    g_idlLastPushMs = now;
    if (g_idlDemo) return;                       // display drives its own status in demo
    uint8_t sum[IDL_LEN_SUMMARY_ID];
    idlBuildSummary(sum);                        // both displays, every cycle (#83)
    sum[IDL_LEN_SUMMARY] = g_idlMarks;           // byte 9: the MARK count (E-22)
    idlWrite(ADDR_INFODISP_1, sum, IDL_LEN_SUMMARY_ID);
    idlWrite(ADDR_INFODISP_2, sum, IDL_LEN_SUMMARY_ID);
    // Info Display 1's AIRCRAFT screen draws the aircraft autopilot's targets (E-23).
    if (idlAircraftFlags(hpGetStatus()) & 0x01) {
      uint8_t ac[IDL_LEN_AIRCRAFT];
      idlBuildAircraft(ac);
      idlWrite(ADDR_INFODISP_1, ac, IDL_LEN_AIRCRAFT);
    }
    switch (g_idlScreen) {
      case IDL_SCREEN_LNCHAP: idlPush(IDL_SYNC_ASCENT);   break;
      case IDL_SCREEN_ACFTAP: idlPush(IDL_SYNC_AIRCRAFT); break;
      case IDL_SCREEN_ROVRAP: idlPush(IDL_SYNC_ROVER);    break;
      case IDL_SCREEN_ORBTAP: idlPush(IDL_SYNC_ORBITAL);  break;
      case IDL_SCREEN_LNDGAP: idlPush(IDL_SYNC_LANDING);  break;
      default:                idlPush(idlEngagedSync());  break;   // a phase screen: its overlays
    }
  }
}
