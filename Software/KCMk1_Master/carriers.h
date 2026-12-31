/***************************************************************************************
   carriers.h — the four 7" display carriers (design §13; I2C spec §15.3).

   Every CARRIER_PUSH_MS, and at once when a field changes, each display gets its
   command with requestType PROCEED (harmless to repeat; it releases a display that
   boots after the master or reboots by itself):
     Annunciator 0x10   rev-3 9-byte command
                        [ctrl, ctrlMode, ctrlGrp, modeFlags lo, hi, cap 0, gpwsCfg,
                         gpwsThr hi, lo]
     Resource 0x11      [ctrl & ~audio, 0]
     Info Display 0x12 / 0x13   [ctrl (bit 2 = trim hold), ackSeq 0]
   ctrl = requestType << 4 | idle 0x08 | audio-or-trim 0x04 | demo 0x02 | debug 0x01.

   Backlight: [0xB8, flight %, standby %, 0] to all four at once on a change and every
   CARRIER_BACKLIGHT_MS; the `backlight` console command sets the levels (GitHub #47).

   Every CARRIER_STATUS_MS each display's status packet is read (sync byte checked); bit
   0 of its flags byte is that display's own Simpit link, shown on the Sys Info Display.
   The Resource Display's is 5 bytes from 3.18.0 (byte 4 the preset its set equals), 4 before.
****************************************************************************************/
#pragma once
#include <Arduino.h>

enum CarrierId : uint8_t { CAR_ANNUNCIATOR = 0, CAR_INFODISP_1, CAR_INFODISP_2, CAR_RESDISP, CAR_COUNT };

// Annunciator MF_* bit positions (KCMk1_Annunciator.h). Bit 3 is A/P ENAB (was THRTL ENA).
enum : uint8_t {
  MF_DEMO = 0, MF_WARP, MF_AUDIO, MF_AP_ARM, MF_TRIM, MF_AUTOPILOT, MF_DEBUG, MF_SWITCH_ERR,
  MF_SIMPIT_LOST, MF_THRTL_PREC, MF_INPUT_PREC, MF_ENG_ARM
};

void     carriersInit();
bool     carrierRequestStatus(CarrierId c);   // its command with requestType STATUS (asserts its INT)
bool     carrierReadStatus(CarrierId c);      // read its status packet now
void     carriersBoot();                   // boot step 7: release each, wait for its status
void     carrierService();
uint16_t carrierModeFlags();               // the Annunciator mode flags as sent
void     carrierSetGpws(uint8_t cfg, int16_t thresholdM);   // from the GPWS panel (stage 6)
void     carrierDisplayReset();            // requestType DISPLAY_RESET to all four, once
void     carrierSetBacklight(uint8_t flightPct, uint8_t standbyPct);   // BACKLIGHT frame (I2C spec §15.3)
uint8_t  carrierBacklightFlight();
uint8_t  carrierInfoDisp1Screen();          // its status byte 2, read every CARRIER_STATUS_MS (0xFF unknown)
bool     carrierAnswering(CarrierId c);     // its last status read succeeded
const uint8_t *carrierLastStatus(CarrierId c);   // its last good status packet (sync, flags, …)
uint8_t  carrierBacklightStandby();
uint8_t  carrierInfoDispControl(uint8_t requestType);   // an Info Display's control byte (consoles' ACK)
const char *carrierName(CarrierId c);
// For the expansion's panel-state frame (ext_link.cpp, I2C spec §15.5, expansion checklists):
bool     carrierGpwsKnown();                // the GPWS panel has reported its mode and threshold
uint8_t  carrierGpwsCfg();                  // its mode byte (bits 0–1 mode, 2 prox, 3 radar)
int16_t  carrierGpwsThreshold();            // metres
uint8_t  carrierInfoDispScreen(CarrierId c);   // that Info Display's status byte 2 (0xFF unknown)
bool     carrierInfoDispAuto(CarrierId c);  // status byte 1 bit 3: on its automatic choice (InfoDisp 1.29.0)
static const uint8_t RES_PRESET_MAX = 6;    // 0 none, 1 SPC, 2 XPD, 3 SRF, 4 ACFT, 5 LSP, 6 ADV
uint8_t  carrierResPreset();                // the Resource Display's status byte 4 (3.18.0); 0xFF unknown
