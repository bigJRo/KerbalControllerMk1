/***************************************************************************************
   infodisp_link.h — the Info Display 2 autopilot consoles (infodisp_link.cpp).
****************************************************************************************/
#pragma once
#include <Arduino.h>

void    idlInit();
void    idlService();          // poll the console, apply its command, push the status frames
uint8_t idlScreen();           // the Info Display 2 screen on view (0xFF until read)

// Shared with the expansion console (ext_link.cpp, I2C spec §15.5).
static const uint8_t IDL_SYNC_ASCENT   = 0xA5;
static const uint8_t IDL_SYNC_AIRCRAFT = 0xA6;
static const uint8_t IDL_SYNC_ROVER    = 0xA7;
static const uint8_t IDL_SYNC_ORBITAL  = 0xA8;
static const uint8_t IDL_SYNC_LANDING  = 0xA9;
static const uint8_t IDL_SYNC_P82      = 0xA2, IDL_LEN_P82 = 44;   // 0.24.0: TOGA and LAND, to the expansion on OPS 82
static const uint8_t IDL_SYNC_SUMMARY  = 0xAA;   // every cycle, both displays and the expansion (#83)
static const uint8_t IDL_FRAME_MAX     = 64;     // the longest frame (landing, 64 bytes to the expansion from 0.22.0; the expansion's receive buffer is 64)

void    idlApply(uint8_t op, float v);             // a console command, under the engage rules
uint8_t idlBuildP82(uint8_t *buf);                 // the 0xA2 frame (0.24.0)
uint8_t idlBuildFrame(uint8_t sync, uint8_t *buf); // a status frame into buf (IDL_FRAME_MAX); its length, 0 = unknown sync
uint8_t idlEngagedSync();                          // the frame of the autopilot that is flying, 0 = none
void    idlMark();                                 // a MARK from the expansion: counted in the displays' summary (E-22)
