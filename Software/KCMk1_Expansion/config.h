/***************************************************************************************
   config.h — KCMk1 Expansion: pins, addresses and timings, all in one place.

   Hardware: Documents/Developer/Expansion_Module_Spec.md §4.1 (Teensy 4.1 pins on the
   Expansion Main Board KC-01-2702 Rev D), §7 (keyboard KC-01-2712 Rev C, 4 × 8). Protocol:
   I2C_Protocol_Specification.md §15.5.

   Licensed under the GNU General Public License v3.0 (GPL-3.0).
   Written for Jeb's Controller Works.
****************************************************************************************/
#pragma once
#include <Arduino.h>

#define KCM_EXP_VERSION_MAJOR 0
#define KCM_EXP_VERSION_MINOR 19
#define KCM_EXP_VERSION_PATCH 1
#define KCM_EXP_VSTR_(x) #x
#define KCM_EXP_VSTR(x)  KCM_EXP_VSTR_(x)
#define KCM_EXP_VERSION KCM_EXP_VSTR(KCM_EXP_VERSION_MAJOR) "." KCM_EXP_VSTR(KCM_EXP_VERSION_MINOR) "." \
                        KCM_EXP_VSTR(KCM_EXP_VERSION_PATCH)

// Bench build: no boot hold (the master's PROCEED is not awaited). 0 for the enclosure.
#ifndef STANDALONE_TEST
#define STANDALONE_TEST 0
#endif

/***************************************************************************************
   Pins (spec §4.1). The display's pins are the KC-01-1911's (KCMk1_SystemConfig).
****************************************************************************************/
static const uint8_t PIN_EXT_INT_1   = 0;    // INT_BUS → EXT_INT_1 (R19 47 Ω), active low: a command is queued
static const uint8_t PIN_RST         = 1;    // RST from the master (R18 / C12), low pulse = restart the target
static const uint8_t PIN_KEY_INT     = 2;    // TCA8418 INT, active low
static const uint8_t PIN_TOUCH_RST   = 3;    // FT5316 /RST, active low
static const uint8_t PIN_LOCAL_SCL   = 4;    // local bus (software I2C): FT5316 touch, TCA8418
static const uint8_t PIN_LOCAL_SDA   = 5;
static const uint8_t PIN_KEY_RST     = 7;    // TCA8418 RESET, active low
static const uint8_t PIN_ENC_PUSH    = 10;   // BTN_EN, active high (R12 pull-down on the keyboard)
static const uint8_t PIN_EXT_INT_2   = 11;   // from the master: spare
static const uint8_t PIN_LED_DATA    = 28;   // Serial7 TX → SN74AHCT1G125 → LED_DIN
static const uint8_t PIN_ENC_A       = 29;   // Rev B
static const uint8_t PIN_ENC_B       = 30;

/***************************************************************************************
   EXT (Wire2, target) and the local bus
****************************************************************************************/
static const uint8_t ADDR_EXPANSION  = 0x15;
static const uint8_t ADDR_TCA8418    = 0x34;
static const uint8_t SYNC_EXPANSION  = 0xA4;
static const uint8_t EXP_STATUS_LEN  = 14;
static const uint8_t SYNC_BACKLIGHT  = 0xB8;
static const uint8_t BACKLIGHT_LEN   = 4;
static const uint8_t REQ_PROCEED     = 0x2;   // requestType, control byte bits 7:4

// Status frames from the master (I2C spec §15.5; the Information Display 2 frames)
static const uint8_t SYNC_ASCENT     = 0xA5, LEN_ASCENT   = 40;
static const uint8_t SYNC_AIRCRAFT   = 0xA6, LEN_AIRCRAFT = 48;
static const uint8_t SYNC_ROVER      = 0xA7, LEN_ROVER    = 36;
static const uint8_t SYNC_ORBITAL    = 0xA8, LEN_ORBITAL  = 60, LEN_ORBITAL_OLD = 52;   // 60 from 0.10.0 (master 0.18.0)
static const uint8_t SYNC_LANDING    = 0xA9, LEN_LANDING  = 64, LEN_LANDING_52 = 52, LEN_LANDING_OLD = 44;   // 52 from 0.14.0 (master 0.21.0, E-39), 64 from 0.15.0 (master 0.22.0, E-36)
static const uint8_t SYNC_SUMMARY    = 0xAA, LEN_SUMMARY  = 9;
static const uint8_t SYNC_VERSIONS   = 0xB5, LEN_VERSIONS = 19;   // 0.11.0: the units' firmware versions (master 0.19.0; V91)
static const uint8_t SYNC_OPTIONS    = 0xB6, LEN_OPTIONS  = 52;   // 0.13.0: DAP, POINTING, FINISH (master 0.20.0; E-48)
static const uint8_t SYNC_WINDOW     = 0xA1, LEN_WINDOW   = 46;   // 0.16.0: the launch window (master 0.23.0; E-37)
static const uint8_t SYNC_P82        = 0xA2, LEN_P82      = 44;   // 0.17.0: TOGA and LAND (master 0.24.0; E-35, E-34)
static const uint8_t SYNC_SEQ        = 0xA0, LEN_SEQ      = 10;   // 0.19.0: the sequencer (master 0.26.0; E-40)
static const uint8_t EXT_PUSH_MAX    = 64;    // the target's receive buffer

static const uint8_t CMD_QUEUE_SLOTS = 16;    // 15 usable: one slot tells full from empty

/***************************************************************************************
   Timings
****************************************************************************************/
static const uint32_t MASTER_SILENT_MS = 1500;   // no CONTROL this long: MASTER SILENT
static const uint32_t ECHO_TIMEOUT_MS  = 3000;   // a PRO or a value not echoed: REFUSED
static const uint32_t FLASH_HALF_MS    = 250;    // flashing boxes and key lights: 2 Hz
static const uint32_t RST_MIN_LOW_MS   = 2;      // a low this long on RST is the master's pulse
static const uint32_t ENC_PUSH_DEBOUNCE_MS = 10;
static const uint32_t LED_FRAME_MS     = 20;     // key lights refreshed at 50 Hz

/***************************************************************************************
   Key lights (spec §7.3, E-02): SK6812MINI-EA, about 44 mA per LED at full white
   (≈ 1.4 A for 32). The firmware cap holds the chain at or below 0.9 A at 5 V.
****************************************************************************************/
static const uint8_t  KEY_COUNT        = 32;     // 0.12.0: the 4 × 8 keyboard (E-47)
static const float    LED_MA_FULL_WHITE = 44.0f;
static const float    LED_CAP_MA       = 900.0f;
static const uint8_t  LED_DEFAULT_PCT  = 70;     // until the master's BACKLIGHT frame arrives

/***************************************************************************************
   The 7" panel (spec §8): drawn at most every SCREEN_FRAME_MS; only the parts whose
   content changed are redrawn. The backlight follows the master's BACKLIGHT frame
   (KCM_Display.h kcmBacklight*), standby level on the boot screen.
****************************************************************************************/
static const uint32_t SCREEN_FRAME_MS  = 50;
static const uint8_t  PANEL_STANDBY_DEFAULT_PCT = 20;

/***************************************************************************************
   Kerbal Simpit (spec §6, simpit_link.h): a handshake every SIMPIT_RETRY_MS while down
   and the PC has the port open; in flight, SIMPIT_REHANDSHAKE_MS without a message
   means the link is down. The master's values (KCMk1_Master config.h, simpit_link.h).
****************************************************************************************/
static const uint32_t SIMPIT_RETRY_MS       = 2000;
static const uint32_t SIMPIT_REHANDSHAKE_MS = 10000;

/***************************************************************************************
   Touch and the menu (spec §8.3; touch.h, menu.h, settings.h)
****************************************************************************************/
static const uint32_t TOUCH_POLL_MS        = 20;
static const uint32_t TOUCH_GAP_MS         = 150;    // the least time between two taps
static const uint32_t LAMP_TEST_MS         = 3000;   // every key and lamp lit, then each key in turn
static const uint32_t LAMP_STEP_MS         = 120;
static const uint32_t TOUCH_FEEDBACK_MS    = 200;    // a tapped button shows pressed
static const int16_t  MENU_ROW_Y0          = 180;    // the pages' rows, for a tap (screen.cpp ROW_Y0, ROW_H)
static const int16_t  MENU_ROW_H           = 33;
static const int16_t  SOFT_Y               = 552;    // 0.12.0: the banner's softkeys A, B, C (screen.cpp BAN_Y)
static const int16_t  SOFT_X0              = 8, SOFT_W = 112, SOFT_GAP = 8;
static const uint32_t SETTINGS_SAVE_MS     = 2000;   // after the last change
static const int      SETTINGS_EEPROM_ADDR = 0;
static const uint32_t PROG_REFRESH_MS      = 250;    // the expansion programs' values (programs.h)
