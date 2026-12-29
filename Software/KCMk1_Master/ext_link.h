/***************************************************************************************
   ext_link.h — the Expansion Module (0x15) on EXT, Wire1 (ext_link.cpp; I2C spec §15.5).
****************************************************************************************/
#pragma once
#include <Arduino.h>
#include "config.h"

struct ExtStatus {
  bool     present;         // answering; false until the boot probe or a re-probe finds it
  uint8_t  flags;           // its status byte 1: Simpit link, flight scene, demo, released
  uint8_t  program;         // the program on screen (0xFF booting or unknown)
  uint8_t  queued;          // commands waiting at the expansion
  uint8_t  fw[3];           // its firmware version
  uint32_t commands;        // commands applied (refusals by the engage rules included)
  uint32_t badXsum;         // command frames dropped for a bad checksum
  uint32_t badReads;        // wrong sync, short or NACK: counted apart from the main bus
};

static const uint8_t EXT_FLAG_SIMPIT   = 0x01;
static const uint8_t EXT_FLAG_FLIGHT   = 0x02;
static const uint8_t EXT_FLAG_DEMO     = 0x04;
static const uint8_t EXT_FLAG_RELEASED = 0x08;

void  extInit();                                   // Wire1 up, the `ext` console command
bool  extBoot(uint32_t waitMs);                    // boot: PROCEED, wait for its status; false = none
void  extService();                                // reads, commands, the 100 ms frames
void  extSendBacklight(const uint8_t *frame, uint8_t n);   // carriers.cpp's BACKLIGHT frame (no-op while absent)
const ExtStatus &extStatus();
#if KCM_EXPANSION
uint8_t extBuildVersions(uint8_t *f);           // the 0xB5 frame into f (VERSIONS_LEN); its length (0.19.0)
uint8_t extBuildPanelState(uint8_t *f);         // the 0xA3 frame into f (PANEL_STATE_LEN); its length
uint8_t extBuildOptions(uint8_t *f);            // the 0xB6 frame into f (OPTIONS_LEN); its length (0.20.0)
#endif
