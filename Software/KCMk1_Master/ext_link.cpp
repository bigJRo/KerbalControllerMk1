/***************************************************************************************
   ext_link.cpp — the Expansion Module (0x15), the controller's second autopilot console,
   on its own bus: EXT, Wire1 (SDA 17 / SCL 16), through the Ctrl Module's second
   LTC4311, the Extension board and the RJ45 link. Byte-level contract: I2C Protocol
   Specification §15.5; the expansion itself: Expansion_Module_Spec.md.

     Read   (every EXT_CYCLE_MS, and at once while EXT_INT_1 is low, at most every
             EXT_INT_READ_MS): the 14-byte status [0xA4, flags, program, queued, cmdSeq,
             cmdOp, float32, xsum, fw x3]. Bytes 4–10 are Information Display 2's command
             frame; a new cmdSeq with a good XOR goes through idlApply (the same engage
             rules) once, and is ACKed at once. A bad XOR is dropped: the expansion keeps
             the command until it is ACKed, so the next read gets it again.
     CONTROL [controlByte, ackSeq] every cycle and for each ACK; requestType PROCEED,
             bit 2 reserved (0).
     Frames  every cycle, after the read: the 0xAA summary and one full frame, chosen by
             the program on screen (P11 ascent, P30 orbital, P63 landing, P81 aircraft,
             P91 rover; any other program: the frame of the autopilot that is flying). On
             an autopilot program while a different autopilot flies, every fifth cycle
             carries the flying one's frame instead, for the status strip. None while the
             expansion reports demo.
     Panel   every cycle, demo too: the 21-byte panel-state frame 0xA3 (the switches, mode,
             control group, CAG 13–39, SAS mode, warp, GPWS, Pre-Warp, trim, actions, the
             Info Displays' screens and AUTO bits, the Resource Display's preset), which
             the expansion's checklists read (Expansion_Checklists.md §7; 0.16.0).
     BACKLIGHT with the 7" displays' (carriers.cpp), at once on a change and every 2 s.

     Versions every 20th cycle and on finding it: the 19-byte frame 0xB5, the firmware
             versions this master knows (its own and the Sys Info Display's; 0xFF for a
             unit it does not read) for the expansion's V91 (0.19.0).

   Four opcodes are the expansion's own (its verbs, Expansion_Verbs.md §8; 0.19.0), sent
   to KSP only in flight with the link up (never in demo), ACKed either way:
     0x63 WARP_TO       v 1 Ap, 2 Pe, 3 the next node, 4 the SOI change, 5 morning; v < 0
                        −seconds from now (TIMEWARP_TO)
     0x64 CAMERA        v 0 the next mode, else Simpit's flight camera mode 2..6
     0x65 ACTION_GROUP  v 1..255 toggles that custom action group; v −1..−40 toggles
                        that group within the panel's control group (cagNumber)
     0x66 KEY           v = vk | modifier << 8 | 0x800 for a 1 s hold; X and Z alone
                        (THR CUT, THR FULL) are refused while an autopilot holds the
                        throttle

   Two opcodes differ from Information Display 2: 0x12 HOLD_AP_OFF is ACKed and ignored
   (the expansion has no A/P OFF, expansion spec D8), and 0x60 MARK is counted in the
   Information Displays' summary (byte 9), which puts a mark on the ROVER MAP (expansion
   spec E-22, 0.15.0).

   The expansion is optional. No answer at boot is information (EXPANSION NONE), not an
   error. EXT_FAILS_ABSENT bad reads in a row make it absent: nothing more is written,
   and it is re-probed every EXT_REPROBE_MS, with a stuck-bus recovery on EXT first. When
   it answers again its sequence number is reset and CONTROL and BACKLIGHT go out at
   once. Nothing here touches the main bus.

   Built only with KCM_EXPANSION 1 (config.h, the default). Built with 0, for a controller
   that will never have one, the functions below are empty and the `ext` command says so.
****************************************************************************************/
#include "ext_link.h"
#include "launch_window.h"
#include "ascent_autopilot.h"
#include "config.h"
#include "state.h"
#include "debug.h"
#include "i2c_bus.h"
#include "carriers.h"
#include "infodisp_link.h"
#include "switches.h"
#include "cag.h"
#include "panels.h"
#include "ksp_out.h"
#include "ksp_frame.h"
#include "keys.h"
#include "sysinfo.h"
#include "burn_autopilot.h"
#include "point_autopilot.h"
#include "hold.h"
#include "interlocks.h"
#include "dap.h"
#include "sequencer.h"
#include <string.h>
#include <stdlib.h>

#if KCM_EXPANSION

static const uint8_t EXT_REQ_PROCEED  = 0x2;      // requestType (I2C spec §15.3)
static const uint8_t EXT_OP_AP_OFF    = 0x12;
static const uint8_t EXT_OP_MARK      = 0x60;
static const uint8_t EXT_ALT_EVERY    = 5;        // every fifth cycle: the flying autopilot's frame
static const uint8_t EXT_OP_WARP_TO   = 0x63;     // the expansion's verbs (0.19.0)
static const uint8_t EXT_OP_CAMERA    = 0x64;
static const uint8_t EXT_OP_ACTION_GROUP = 0x65;
static const uint8_t EXT_OP_KEY       = 0x66;
static const uint8_t EXT_OP_FINISH    = 0x67;     // the master options (0.20.0; Expansion_Master_Options_Design.md §5.4)
static const uint8_t EXT_OP_DAP_SELECT = 0x68;
static const uint8_t EXT_OP_POINT     = 0x6A;
static const uint8_t EXT_OP_POINT_PITCH = 0x6B, EXT_OP_POINT_HDG = 0x6C, EXT_OP_POINT_ROLL = 0x6D, EXT_OP_POINT_NOW = 0x6E;
static const uint8_t EXT_OP_DAP_FIRST = 0x70, EXT_OP_DAP_LAST = 0x77;   // A AUTH, RATE, MAXG, BANK, then B
static const uint8_t EXT_VERSIONS_EVERY = 20;     // cycles between versions frames (2 s)
static const uint32_t EXT_KEY_HOLD_MS = 1000;     // V27's held keys (LOAD)
static const uint8_t EXT_CTRL_GROUP_MAX = 40;     // V38's slots in a control group

static ExtStatus g_ext;
static uint8_t   g_lastSeq;
static uint8_t   g_fails;
static uint8_t   g_cycle;
static uint32_t  g_lastCycleMs, g_lastIntReadMs, g_lastProbeMs;
static uint8_t   g_bl[BACKLIGHT_LEN];
static bool      g_haveBl;

const ExtStatus &extStatus() { return g_ext; }

// The expansion's control byte: the Info Displays' with bit 2 (their trim bit) clear.
static uint8_t controlByte() { return (uint8_t)(carrierInfoDispControl(EXT_REQ_PROCEED) & ~0x04); }

static void sendControl(uint8_t ackSeq) {
  uint8_t c[2] = { controlByte(), ackSeq };
  extBusWrite(ADDR_EXPANSION, c, 2);
}

// Status read. True when the sync is right; the fields are stored.
static bool readStatus(uint8_t *b) {
  if (extBusRead(ADDR_EXPANSION, b, EXP_STATUS_LEN) != BUS_OK || b[0] != SYNC_EXPANSION) return false;
  g_ext.flags   = b[1];
  g_ext.program = b[2];
  g_ext.queued  = b[3];
  memcpy(g_ext.fw, b + 11, 3);
  return true;
}

static void pushVersions();

static void becomePresent(const char *how) {
  g_ext.present = true;
  g_master.expansionPresent = true;
  g_fails = 0;
  g_lastSeq = 0;                                   // a restarted expansion counts from 1 again
  g_cycle = 0;
  dbg(DBG_DISPLAY, "expansion %s, fw %u.%u.%u", how, g_ext.fw[0], g_ext.fw[1], g_ext.fw[2]);
  sendControl(0);
  if (g_haveBl) extBusWrite(ADDR_EXPANSION, g_bl, BACKLIGHT_LEN);
  pushVersions();
}

static void becomeAbsent() {
  g_ext.present = false;
  g_master.expansionPresent = false;
  g_ext.program = 0xFF;
  g_lastProbeMs = millis();
  dbgErr(DBG_DISPLAY, "expansion stopped answering (%u bad reads): re-probing every %lu s",
         g_fails, (unsigned long)(EXT_REPROBE_MS / 1000));
}

static int16_t  g_heldKey = -1;                   // a V27 hold, let go after EXT_KEY_HOLD_MS
static uint32_t g_heldKeyMs;

static bool kspFlying() { return kspAllowed() && g_vessel.inFlight; }

// The expansion's command verbs (0.19.0). False: not sent (logged).
static bool applyVerb(uint8_t op, float v) {
  if (!kspFlying()) { dbg(DBG_AP, "expansion: op %02X not sent (not in flight)", op); return false; }
  long n = lrintf(v);
  switch (op) {
    case EXT_OP_WARP_TO: {
      static const uint8_t INSTANT[] = { 0, TIMEWARP_TO_APOAPSIS, TIMEWARP_TO_PERIAPSIS, TIMEWARP_TO_NEXT_MANEUVER,
                                         TIMEWARP_TO_NEXT_SOI, TIMEWARP_TO_NEXT_MORNING };
      if (n >= 1 && n <= 5) return kspTimewarpTo(INSTANT[n], 0.0f);
      if (n < 0) return kspTimewarpTo(TIMEWARP_TO_NOW, (float)-n);
      return false;
    }
    case EXT_OP_CAMERA: {
      if (n != 0 && (n < FLIGHT_CAMERA_AUTO || n > FLIGHT_CAMERA_LOCKED)) return false;
      byte m = n == 0 ? (byte)CAMERA_NEXT_MODE : (byte)n;
      return kspSend(CAMERA_CONTROL_MODE, m);
    }
    case EXT_OP_ACTION_GROUP:
      if (n >= 1 && n <= 255) return kspCag(CAG_TOGGLE, (uint8_t)n);
      if (n <= -1 && n >= -EXT_CTRL_GROUP_MAX) return kspCag(CAG_TOGGLE, cagNumber((uint8_t)-n));
      return false;
    case EXT_OP_KEY: {
      if (n < 0 || n > 0xFFF) return false;
      int16_t vk = (int16_t)(n & 0xFF);
      uint8_t mod = (uint8_t)((n >> 8) & 0x07);
      bool hold = n & 0x800;
      if (!mod && (vk == 0x58 || vk == 0x5A) && thrAutoOwned()) {   // THR CUT, THR FULL
        dbg(DBG_AP, "expansion: key %02X refused, an autopilot holds the throttle", vk);
        return false;
      }
      if (!hold) return keyTap(vk, mod);
      if (g_heldKey >= 0) keyHold(g_heldKey, false);
      if (!keyHold(vk, true)) return false;
      g_heldKey = vk; g_heldKeyMs = millis();
      return true;
    }
  }
  return false;
}

static void serviceHeldKey() {
  if (g_heldKey >= 0 && millis() - g_heldKeyMs >= EXT_KEY_HOLD_MS) { keyHold(g_heldKey, false); g_heldKey = -1; }
}

static void versionOf(const char *s, uint8_t *out) {   // "X.Y.Z" into 3 bytes; 0xFF each if unknown
  memset(out, 0xFF, 3);
  if (!s || *s < '0' || *s > '9') return;
  char *e;
  for (uint8_t i = 0; i < 3; i++) {
    long x = strtol(s, &e, 10);
    if (e == s || x < 0 || x > 254) { memset(out, 0xFF, 3); return; }
    out[i] = (uint8_t)x;
    if (*e != '.') break;
    s = e + 1;
  }
}

uint8_t extBuildVersions(uint8_t *f) {
  memset(f, 0xFF, VERSIONS_LEN);
  f[0] = SYNC_VERSIONS;
  f[1] = KCM_MASTER_VERSION_MAJOR; f[2] = KCM_MASTER_VERSION_MINOR; f[3] = KCM_MASTER_VERSION_PATCH;
  versionOf(siFirmware(), f + 16);                   // the Information, Annunciator and Resource
  return VERSIONS_LEN;                               // Displays' versions are not read: 0xFF
}

static void pushVersions() {
  uint8_t f[VERSIONS_LEN];
  extBusWrite(ADDR_EXPANSION, f, extBuildVersions(f));
}

// The engage rules of the consoles (infodisp_link.cpp idlAllowed) for the options that fly.
static bool optionAllowed(uint8_t op, bool throttle) {
  if (!g_panel.apArm) { dbg(DBG_AP, "expansion: op %02X refused: A/P INHIB", op); kspPrint("A/P INHIB: autopilot not engaged"); return false; }
  if (throttle && !interlockThrottleLive()) { dbg(DBG_AP, "expansion: op %02X refused: ENGINE SAFE", op); kspPrint("ENGINE SAFE: autopilot not engaged"); return false; }
  holdRelease("an expansion autopilot engaged");
  return true;
}

// The master options (0.20.0). True when op is one of them.
static bool applyOption(uint8_t op, float v) {
  bool ok = true;
  if (op >= EXT_OP_DAP_FIRST && op <= EXT_OP_DAP_LAST) {
    uint8_t k = op - EXT_OP_DAP_FIRST;
    ok = dapSet(k / DAP_FIELDS, k % DAP_FIELDS, v);
  } else switch (op) {
    case EXT_OP_FINISH:      if (optionAllowed(op, true)) ok = bpFinish(); else ok = false; break;
    case EXT_OP_DAP_SELECT:  ok = dapSelect(v != 0.0f ? 1 : 0); break;
    case EXT_OP_POINT:       ok = (v == 0.0f) ? ptEngage(false) : (optionAllowed(op, false) && ptEngage(true)); break;
    case EXT_OP_POINT_PITCH: ok = ptSetPitch(v); break;
    case EXT_OP_POINT_HDG:   ok = ptSetHeading(v); break;
    case EXT_OP_POINT_ROLL:  ok = ptSetRoll(v); break;
    case EXT_OP_POINT_NOW:   ptNow(); break;
    default: return false;
  }
  dbg(DBG_AP, "expansion: option %02X %s%s", op, fstr(v, 2), ok ? "" : " refused");
  return true;
}

static void applyCommand(uint8_t op, float v) {
  g_ext.commands++;
  if (applyOption(op, v)) return;
  if (seqCommand(op, v)) return;                   // the sequencer's list (0.26.0)
  switch (op) {
    case EXT_OP_WARP_TO: case EXT_OP_CAMERA: case EXT_OP_ACTION_GROUP: case EXT_OP_KEY:
      if (applyVerb(op, v)) dbg(DBG_AP, "expansion: op %02X %ld sent to KSP", op, lrintf(v));
      return;
    case EXT_OP_AP_OFF:
      dbg(DBG_AP, "expansion: HOLD_AP_OFF ignored (no A/P OFF on the expansion)");
      return;
    case EXT_OP_MARK:
      idlMark();
      dbg(DBG_AP, "expansion: MARK, to the ROVER MAP");
      return;
  }
  idlApply(op, v);
}

// One status read, and the command in it. False on a bad read.
static bool poll() {
  uint8_t b[EXP_STATUS_LEN];
  if (!readStatus(b)) {
    g_ext.badReads++;
    if (++g_fails >= EXT_FAILS_ABSENT) becomeAbsent();
    return false;
  }
  g_fails = 0;
  uint8_t seq = b[4];
  if (seq != 0 && seq != g_lastSeq) {
    uint8_t xs = 0;
    for (uint8_t i = 4; i < 10; i++) xs ^= b[i];
    if (xs != b[10]) {
      g_ext.badXsum++;
      dbg(DBG_I2C, "EXT command %u: bad checksum, dropped", seq);
      return true;
    }
    float v;
    memcpy(&v, b + 6, 4);
    applyCommand(b[5], v);
    g_lastSeq = seq;
    sendControl(seq);                              // the ACK, at once
  }
  return true;
}

// The full frame for the program on screen (I2C spec §15.5), 0 = none.
static uint8_t frameFor(uint8_t program, uint8_t engaged) {
  uint8_t own = 0;
  switch (program) {
    case 11: case 12: own = IDL_SYNC_ASCENT; break;   // P12 SPACEPLANE (0.25.0)
    case 30: case 35: own = IDL_SYNC_ORBITAL;  break;   // P35 RENDEZVOUS drives the same executor (0.18.0)
    case 63: own = IDL_SYNC_LANDING;  break;
    case 81: case 82: own = IDL_SYNC_AIRCRAFT; break;   // P82 TAKEOFF & LANDING (0.24.0)
    case 91: own = IDL_SYNC_ROVER;    break;
    default: return engaged;
  }
  if (engaged && engaged != own && g_cycle % EXT_ALT_EVERY == EXT_ALT_EVERY - 1) return engaged;
  return own;
}

// The panel-state frame (I2C spec §15.5): what the checklists need from the panel.
uint8_t extBuildPanelState(uint8_t *f) {
  memset(f, 0, PANEL_STATE_LEN);
  f[0] = SYNC_PANEL_STATE;
  bool swKnown = true;
  for (uint8_t i = 0; i < 16; i++) {
    SwitchId id = (SwitchId)(SW_MSTR + i);
    if (!switchKnown(id)) swKnown = false;
    if (switchOn(id)) f[1 + i / 8] |= (uint8_t)(1u << (i % 8));
  }
  uint8_t k = 0;
  if (swKnown)               k |= 0x01;
  if (cagKnown())            k |= 0x02;
  if (g_vessel.actionsValid) k |= 0x04;
  if (g_vessel.sasValid)     k |= 0x08;
  if (carrierGpwsKnown())    k |= 0x10;
  if (modulePresent(MOD_PREWARP)) k |= 0x20;
  if (g_panel.switchErr)     k |= 0x40;
  if (g_panel.trim)          k |= 0x80;
  f[3] = k;
  uint8_t grp = (g_panel.ctrlGrp >= 1 && g_panel.ctrlGrp <= 6) ? g_panel.ctrlGrp : 1;
  f[4] = (uint8_t)((g_panel.ctrlMode & 0x03) | (grp << 4));
  uint32_t cags = 0;
  for (uint8_t n = 13; n <= 39; n++) if (cagActive(cagNumber(n))) cags |= 1ul << (n - 13);
  memcpy(f + 5, &cags, 4);                         // little-endian, as every multi-byte field
  f[9]  = g_vessel.sasValid ? g_vessel.sasMode : 255;
  f[10] = g_vessel.twIndex;
  f[11] = carrierGpwsCfg();
  int16_t thr = carrierGpwsThreshold();  memcpy(f + 12, &thr, 2);
  uint16_t pw = timePreWarpMinutes();    memcpy(f + 14, &pw, 2);
  f[16] = g_vessel.actions;
  f[17] = carrierInfoDispScreen(CAR_INFODISP_1);
  f[18] = carrierInfoDispScreen(CAR_INFODISP_2);
  uint8_t d = 0;
  if (carrierInfoDispAuto(CAR_INFODISP_1)) d |= 0x01;
  if (carrierInfoDispAuto(CAR_INFODISP_2)) d |= 0x02;
  if (carrierAnswering(CAR_INFODISP_1))    d |= 0x04;
  if (carrierAnswering(CAR_INFODISP_2))    d |= 0x08;
  uint8_t preset = carrierResPreset();
  if (preset != 0xFF)                      d |= 0x10;
  f[19] = d;
  f[20] = preset == 0xFF ? 0 : preset;
  return PANEL_STATE_LEN;
}

// The options frame (I2C spec §15.5, 0.20.0): DAP sets, POINTING, FINISH.
uint8_t extBuildOptions(uint8_t *f) {
  memset(f, 0, OPTIONS_LEN);
  PointStatus p = ptGetStatus();
  BurnStatus b = bpGetStatus();
  f[0] = SYNC_OPTIONS;
  f[1] = (uint8_t)((dapInUse() ? 0x01 : 0) | (p.engaged ? 0x02 : 0) | (p.rollFree ? 0x04 : 0) |
                   (b.finishOffered ? 0x08 : 0) | (b.finishArmed ? 0x10 : 0));
  f[2] = p.reason; f[3] = p.reasonAge;
  float v[3 + 1 + 2 * DAP_FIELDS] = { p.pitch, p.heading, p.roll, p.error };
  for (uint8_t k = 0; k < 2; k++)
    for (uint8_t i = 0; i < DAP_FIELDS; i++) v[4 + k * DAP_FIELDS + i] = dapGet(k, i);
  memcpy(f + 4, v, sizeof v);                      // little-endian floats, bytes 4–51
  return OPTIONS_LEN;
}

static void pushOptions() {
  uint8_t f[OPTIONS_LEN];
  extBusWrite(ADDR_EXPANSION, f, extBuildOptions(f));
}

static void pushPanelState() {
  uint8_t f[PANEL_STATE_LEN];
  extBusWrite(ADDR_EXPANSION, f, extBuildPanelState(f));
}

static void pushFrames() {
  if (g_ext.flags & EXT_FLAG_DEMO) return;          // it drives its own status in demo
  uint8_t buf[IDL_FRAME_MAX];
  uint8_t n = idlBuildFrame(IDL_SYNC_SUMMARY, buf);
  extBusWrite(ADDR_EXPANSION, buf, n);
  uint8_t sync = frameFor(g_ext.program, idlEngagedSync());
  if (sync && (n = idlBuildFrame(sync, buf)) != 0) extBusWrite(ADDR_EXPANSION, buf, n);
  if (g_ext.program == 82) { n = idlBuildP82(buf); extBusWrite(ADDR_EXPANSION, buf, n); }   // 0xA2 (0.24.0)
  if (g_ext.program == 12) { n = spBuildFrame(buf); extBusWrite(ADDR_EXPANSION, buf, n); }   // 0xA1 page 12, the spaceplane (0.25.0)
  if (g_ext.program == 3 || seqWantsFrame()) { n = seqBuildFrame(buf); extBusWrite(ADDR_EXPANSION, buf, n); }   // 0xA0 (0.26.0)
  if (g_ext.program == 11 && lwOn()) { n = lwBuildFrame(buf); extBusWrite(ADDR_EXPANSION, buf, n); }   // 0xA1, the window (0.23.0)
}

void extSendBacklight(const uint8_t *frame, uint8_t n) {
  if (n > BACKLIGHT_LEN) n = BACKLIGHT_LEN;
  memcpy(g_bl, frame, n);
  g_haveBl = true;
  if (g_ext.present) extBusWrite(ADDR_EXPANSION, frame, n);
}

void extService() {
  uint32_t now = millis();
  serviceHeldKey();
  if (!g_ext.present) {
    if (now - g_lastProbeMs < EXT_REPROBE_MS) return;
    g_lastProbeMs = now;
    extBusRecover();                               // a stuck EXT is freed before the probe
    uint8_t b[EXP_STATUS_LEN];
    if (readStatus(b)) becomePresent("answered");
    return;
  }
  if (now - g_lastCycleMs >= EXT_CYCLE_MS) {
    g_lastCycleMs = g_lastIntReadMs = now;
    if (!poll()) return;
    sendControl(0);
    pushPanelState();
    pushOptions();
    pushFrames();
    if (g_cycle % EXT_VERSIONS_EVERY == EXT_VERSIONS_EVERY - 1) pushVersions();
    g_cycle++;
    return;
  }
  if (digitalRead(PIN_EXT_INT_1) == LOW && now - g_lastIntReadMs >= EXT_INT_READ_MS) {
    g_lastIntReadMs = now;
    poll();
  }
}

bool extBoot(uint32_t waitMs) {
  uint32_t t0 = millis();
  uint8_t b[EXP_STATUS_LEN];
  for (;;) {
    sendControl(0);                                // PROCEED: releases it from its boot hold
    if (readStatus(b)) { becomePresent("found at boot"); g_lastCycleMs = millis(); return true; }
    if (millis() - t0 >= waitMs) break;
    delay(20);
  }
  g_ext.badReads = 0;                              // an absent expansion at boot is not an error
  g_lastProbeMs = millis();
  return false;
}

static void cmdExt(const char *) {
  const ExtStatus &e = g_ext;
  const BusStats &b = extBusStats();
  if (!e.present) conPrintf("expansion: absent (re-probe every %lu s)", (unsigned long)(EXT_REPROBE_MS / 1000));
  else conPrintf("expansion: fw %u.%u.%u, program P%02u, flags %02X%s%s, queued %u",
                 e.fw[0], e.fw[1], e.fw[2], e.program, e.flags,
                 (e.flags & EXT_FLAG_DEMO) ? " (demo)" : "", (e.flags & EXT_FLAG_RELEASED) ? "" : " (in boot hold)", e.queued);
  conPrintf("  commands %lu, bad checksum %lu, bad reads %lu", (unsigned long)e.commands,
            (unsigned long)e.badXsum, (unsigned long)e.badReads);
  conPrintf("  EXT %lu kHz: %lu writes, %lu reads, %lu no answer, %lu NACK, %lu short, %lu other, %lu recoveries",
            (unsigned long)(EXT_I2C_CLOCK_HZ / 1000), (unsigned long)b.writes, (unsigned long)b.reads,
            (unsigned long)b.nackAddr, (unsigned long)b.nackData, (unsigned long)b.shortReads,
            (unsigned long)b.other, (unsigned long)b.recoveries);
}

void extInit() {
  memset(&g_ext, 0, sizeof g_ext);
  g_ext.program = 0xFF;
  g_master.expansionPresent = false;
  g_lastSeq = g_fails = g_cycle = 0;
  g_haveBl = false;
  g_lastCycleMs = g_lastIntReadMs = g_lastProbeMs = millis();
  extBusInit();
  consoleRegister("ext", "the expansion: status, commands, EXT bus counts", cmdExt);
}

#else   // KCM_EXPANSION 0: a controller without the expansion. Nothing of the link is built.

static ExtStatus g_ext;
const ExtStatus &extStatus() { return g_ext; }
bool extBoot(uint32_t) { return false; }
void extService() {}
void extSendBacklight(const uint8_t *, uint8_t) {}

static void cmdExt(const char *) { conPrintf("expansion: not built (KCM_EXPANSION 0 in config.h)"); }

void extInit() {
  memset(&g_ext, 0, sizeof g_ext);
  g_ext.program = 0xFF;
  g_master.expansionPresent = false;
  consoleRegister("ext", "the expansion: not built in this firmware", cmdExt);
}

#endif  // KCM_EXPANSION
