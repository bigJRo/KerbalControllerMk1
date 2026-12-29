/***************************************************************************************
   config.h — KCMk1 Master: pins, addresses and timings, all in one place.

   Hardware truth: Documents/Developer/Hardware_Inventory.md (from the KC-01-1701 V2.1
   Ctrl Module and KC-01-1711 V2.0 Extension schematics). Design:
   Documents/Developer/Master_Firmware_Design.md.

   Licensed under the GNU General Public License v3.0 (GPL-3.0).
   Written for Jeb's Controller Works.
****************************************************************************************/
#pragma once
#include <Arduino.h>

// The master version, MAJOR.MINOR.PATCH: the one place it is set. The string is built
// from the numbers, so the banner, the console and the Sys Info STATUS frame
// (bytes 25–27, I2C spec §15.4) cannot disagree.
#define KCM_MASTER_VERSION_MAJOR 0
#define KCM_MASTER_VERSION_MINOR 20
#define KCM_MASTER_VERSION_PATCH 0
#define KCM_VERSION_STR_(x) #x
#define KCM_VERSION_STR(x)  KCM_VERSION_STR_(x)
#define KCM_MASTER_VERSION KCM_VERSION_STR(KCM_MASTER_VERSION_MAJOR) "." \
                           KCM_VERSION_STR(KCM_MASTER_VERSION_MINOR) "." \
                           KCM_VERSION_STR(KCM_MASTER_VERSION_PATCH)

/***************************************************************************************
   Pins — Teensy 4.1 on the Ctrl Module (Inventory §2–§3, design Appendix A)
****************************************************************************************/
// Module interrupt lines, in line order. A-side lines reach the Ctrl Module directly
// (INT_1–8: A2 Panel Hub slots P1–P8; INT_9–11: Info Display 1 slots P2–P4; INT_12:
// Info Display 1 itself). B-side lines come through the Extension (B_INT_1–8: B2
// Panel Hub; B_INT_9–11: Resource Display slots; B_INT_12: Resource Display).
static const uint8_t INT_LINE_COUNT = 24;
static const uint8_t PIN_INT_LINE[INT_LINE_COUNT] = {
  9, 10, 25, 26, 27, 28, 29, 30,          // INT_1  … INT_8
  4, 5, 6, 7,                             // INT_9  … INT_12
  23, 22, 21, 20, 15, 14, 41, 40,         // B_INT_1 … B_INT_8
  39, 38, 37, 36                          // B_INT_9 … B_INT_12
};
static const char *const INT_LINE_NAME[INT_LINE_COUNT] = {
  "INT_1", "INT_2", "INT_3", "INT_4", "INT_5", "INT_6", "INT_7", "INT_8",
  "INT_9", "INT_10", "INT_11", "INT_12",
  "B_INT_1", "B_INT_2", "B_INT_3", "B_INT_4", "B_INT_5", "B_INT_6", "B_INT_7", "B_INT_8",
  "B_INT_9", "B_INT_10", "B_INT_11", "B_INT_12"
};

// Safe-switch lines: active-HIGH. The hub's switch closes +5V into a 10k / 20k divider
// (about 3.3 V at the master when closed, 0 V when open); the divider is on the hub, so
// an unplugged panel cable would leave the pin floating. They take the Teensy's 100k
// pull-down, like the INT lines (master v0.11.0; Preorder_Review 7.3.3): open or
// unplugged reads LOW, so ABORT / STAGE cannot float. Closed, 20k || 100k gives about
// 3.1 V, still well above the Teensy's input-high level.
static const uint8_t PIN_SAFE_ABORT  = 31;   // INT_SAFE    (A2 Panel Hub)  — ABORT
static const uint8_t PIN_SAFE_A1     = 8;    // INT_SAFE2   (A1)            — unused
static const uint8_t PIN_SAFE_STAGE  = 35;   // B_INT_SAFE  (B2 Panel Hub)  — STAGE
static const uint8_t PIN_SAFE_B1     = 34;   // B_INT_SAFE2 (B1)            — unused

static const uint8_t PIN_RST         = 2;    // global reset to the 7" displays: open drain (see RST_PULSE_MS)
static const uint8_t PIN_SDA_BUS     = 18;   // Wire  (BUS)
static const uint8_t PIN_SCL_BUS     = 19;
static const uint8_t PIN_SDA_EXT     = 17;   // Wire1 (EXT, the expansion; I2C spec §15.5)
static const uint8_t PIN_SCL_EXT     = 16;
static const uint8_t PIN_EXT_INT_1   = 33;   // expansion → master, active low: a command is queued
static const uint8_t PIN_EXT_INT_2   = 32;   // master → expansion: spare, left high (input with pull-up)

/***************************************************************************************
   I2C addresses and display sync bytes. The display values mirror
   Software/Displays/libraries/KCMk1_SystemConfig (the selftest checks they agree).
****************************************************************************************/
static const uint8_t ADDR_ANNUNCIATOR = 0x10;
static const uint8_t ADDR_RESDISP     = 0x11;
static const uint8_t ADDR_INFODISP_1  = 0x12;
static const uint8_t ADDR_INFODISP_2  = 0x13;
static const uint8_t ADDR_SYSINFO     = 0x14;
static const uint8_t ADDR_EXPANSION   = 0x15;   // on EXT (Wire1), the only device there
static const uint8_t ADDR_INA228      = 0x40;
static const uint8_t ADDR_EMC2101     = 0x4C;

static const uint8_t SYNC_ANNUNCIATOR = 0xAC;
static const uint8_t SYNC_RESDISP     = 0xAD;
static const uint8_t SYNC_INFODISP    = 0xAE;
static const uint8_t SYNC_SYSINFO     = 0xAF;
static const uint8_t SYNC_EXPANSION   = 0xA4;   // its 14-byte status read (I2C spec §15.5)
static const uint8_t EXP_STATUS_LEN   = 14;
static const uint8_t SYNC_PANEL_STATE = 0xA3;   // panel-state frame to the expansion (I2C spec §15.5, checklists)
static const uint8_t PANEL_STATE_LEN  = 21;
static const uint8_t SYNC_VERSIONS    = 0xB5;   // the units' firmware versions to the expansion (V91; 0.19.0)
static const uint8_t VERSIONS_LEN     = 19;
static const uint8_t SYNC_OPTIONS     = 0xB6;   // DAP sets, POINTING and FINISH to the expansion (0.20.0)
static const uint8_t OPTIONS_LEN      = 52;     // [A2, master, InfoDisp 1, InfoDisp 2, Annunciator, ResourceDisp, Sys Info: 3 bytes each, 0xFF unknown]
static const uint8_t SYNC_BACKLIGHT   = 0xB8;   // BACKLIGHT frame to each 7" display (I2C spec §15.3)
static const uint8_t BACKLIGHT_LEN    = 4;      // [0xB8, flight %, standby %, 0]

// Input test screen (Info Display 1, I2C spec §15.3): while its status byte 2 reports
// INPUT_TEST_SCREEN the master pushes the two frames below to it.
static const uint8_t  INPUT_TEST_SCREEN     = 18;
static const uint8_t  SYNC_INPUT_TEST       = 0xAB;
static const uint8_t  INPUT_TEST_INPUTS_LEN = 40;    // page 0: every input
static const uint8_t  INPUT_TEST_MODULES_LEN = 24;   // page 1: INT lines, display-module values, lifecycles
static const uint8_t  INPUT_TEST_DISPLAYS_LEN = 24;  // page 2: the four 7" displays' status
static const uint32_t INPUT_TEST_INPUTS_MS  = 100;
static const uint32_t INPUT_TEST_MODULES_MS = 500;
static const uint32_t INPUT_TEST_RECENT_MS  = 300;   // a press event stays lit this long

// Backlight levels sent to the 7" displays: the flight level, and the standby level
// they use on their standby screens. The displays clamp to their own floor (5 %) and
// ramp between levels. The `backlight` console command changes them until a restart.
static const uint8_t BL_FLIGHT_PCT    = 70;
static const uint8_t BL_STANDBY_PCT   = 20;

// The BUS clock. Fast Mode (400 kHz) by default. If the bench finds poor rise times on
// the far slots (about 5 m of ribbon on SDA_BUS, Hardware Reference §15 item 13), set
// KCM_I2C_100KHZ to 1 here, or build with -DKCM_I2C_100KHZ=1, to drop the bus to
// Standard Mode (100 kHz). Nothing else depends on the clock: every transaction is
// bounded the same way, and the longest one (the 52-byte orbital frame) takes about
// 5 ms at 100 kHz. The CONFIG boot line reports the speed in use.
#ifndef KCM_I2C_100KHZ
#define KCM_I2C_100KHZ 0
#endif
static const uint32_t I2C_CLOCK_HZ    = KCM_I2C_100KHZ ? 100000 : 400000;

// The Expansion Module (expansion spec §4.4, master 0.17.0). 1, the default: the EXT link
// is built in, and the expansion is found at boot or later, or reported EXPANSION NONE, so
// this build serves a controller with or without one. 0: a controller that will never have
// one. Nothing of the link is built: Wire1 is not started, the EXT_INT lines are left as
// inputs, no panel-state, summary or BACKLIGHT frame goes out, the boot line reads
// EXPANSION NOT BUILT and the `ext` command says so. Build with -DKCM_EXPANSION=0.
#ifndef KCM_EXPANSION
#define KCM_EXPANSION 1
#endif

// The EXT clock, on its own flag: the Cat6 link to the expansion (expansion spec E-13)
// is a different path from the BUS's ribbons. Build with -DKCM_EXT_100KHZ=1 to drop it.
#ifndef KCM_EXT_100KHZ
#define KCM_EXT_100KHZ 0
#endif
static const uint32_t EXT_I2C_CLOCK_HZ = KCM_EXT_100KHZ ? 100000 : 400000;

/***************************************************************************************
   Timings
****************************************************************************************/
// RST (pin 2) to the four 7" displays (and the planned expansion), through R15 (47 ohm).
// Each display reads it with INPUT_PULLUP, so the line idles high on their pull-ups and
// the master never drives it high: it pulls it low for RST_PULSE_MS, then releases it by
// making the pin an input again. Pulsed at start-up (boot step 1) and on MSTR RESET; a
// display restarts its I2C target and redraws on the pulse (Preorder_Review 7.3.2).
static const uint32_t RST_PULSE_MS           = 10;
static const uint32_t SIMPIT_RETRY_MS        = 2000;   // handshake retry while KSP is down
static const uint32_t SIMPIT_LOST_MS         = 5000;   // in flight, no inbound message → SIMPIT LOST
static const uint32_t CARRIER_PUSH_MS        = 100;    // display commands
static const uint32_t CARRIER_STATUS_MS      = 500;    // display status reads (link state)
static const uint32_t CARRIER_BACKLIGHT_MS   = 2000;   // BACKLIGHT frame repeat (a display may have restarted)
static const uint32_t SYSINFO_PROBE_MS       = 3000;   // boot: wait this long for the Sys Info Display
static const uint32_t SYSINFO_STATUS_MS      = 500;    // status frame / heartbeat
static const uint32_t SYSINFO_REPROBE_MS     = 5000;   // re-check an absent Sys Info Display
static const uint32_t CARRIER_BOOT_WAIT_MS   = 500;    // boot: wait for each display's status
static const uint32_t EXT_CYCLE_MS           = 100;    // expansion: status read, CONTROL, summary, one frame
static const uint32_t EXT_INT_READ_MS        = 10;     // expansion: read at once on EXT_INT_1, at most this often
static const uint32_t EXT_REPROBE_MS         = 5000;   // re-check an absent expansion
static const uint8_t  EXT_FAILS_ABSENT       = 3;      // failed reads in a row that make it absent
static const uint32_t BOOT_KSP_HINT_MS       = 60000;  // add the "KSP running?" hint
static const uint32_t BOOT_WAIT_UPDATE_MS    = 1000;   // refresh the WAITING FOR KSP line

static const float    WDT_TIMEOUT_S          = 5.0f;   // design §12.3
static const float    WDT_WARN_BEFORE_S      = 0.5f;   // trigger callback this long before the reset
static const uint8_t  WDT_LOOP_GUARD_COUNT   = 3;      // this many watchdog resets …
static const uint32_t WDT_LOOP_GUARD_S       = 60;     // … within this many seconds → halt
static const uint32_t WDT_STREAK_CLEAR_MS    = 60000;  // a clean run this long clears the streak

// KSP Vessel.Situations bits, as FLIGHT_STATUS carries them
static const uint8_t KSP_SIT_LANDED = 0x01, KSP_SIT_SPLASHED = 0x02, KSP_SIT_PRELAUNCH = 0x04;

// Annunciator control mode (its CtrlMode enum)
static const uint8_t CTRL_MODE_RVR = 0, CTRL_MODE_PLN = 1, CTRL_MODE_SPC = 2;
