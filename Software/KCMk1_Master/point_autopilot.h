/***************************************************************************************
   point_autopilot.h — POINTING: hold a pitch, heading and roll (master 0.20.0;
   Expansion_Master_Options_Design.md §4, the expansion's OPS 31).

   The vessel is held at the target attitude on the navball (the surface frame, the only
   one Simpit gives), with SAS off and the master's own attitude loop, the one KILL REL
   uses. The command moves from the present attitude to the target along the shortest
   way at the DAP's RATE; the loop follows it with the DAP's AUTH. ROLL may be FREE (not
   held). It takes the attitude like any autopilot (the one that had it drops with OTHER
   AP); it uses no throttle. A/P INHIB refuses it, the A/P disconnect and A/P OFF drop it.
****************************************************************************************/
#pragma once
#include <Arduino.h>

static const float PT_ROLL_FREE = 1.0e9f;          // ROLL setting: not held

struct PointStatus {
  bool    engaged, rollFree;
  uint8_t reason, reasonAge;                       // HP_REASON_*, s (255: none / old)
  float   pitch, heading, roll;                    // the targets, deg (roll 0 when free)
  float   error;                                   // deg: the larger of the nose's and roll's error (0 off)
};

void        ptInit();
void        ptUpdate();
bool        ptEngage(bool on);                     // false: refused, reason in the status
bool        ptSetPitch(float deg);                 // −90..90
bool        ptSetHeading(float deg);               // 0..360 (wrapped)
bool        ptSetRoll(float deg);                  // −180..180, or ≥ 1e8 FREE
void        ptNow();                               // the targets take the present attitude
void        ptDisconnect(uint8_t reason);
void        ptArbiterDrop();                       // another autopilot took the attitude
bool        ptEngaged();
PointStatus ptGetStatus();
void        ptIngestAttitude(float heading, float pitch, float roll);
void        ptVesselChanged();
bool        ptConsoleLine(const char *line);
