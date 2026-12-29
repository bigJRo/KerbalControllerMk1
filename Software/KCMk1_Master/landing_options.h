/********************************************************************************************************************************
  Landing Options — Kerbal Controller Mk1 (Master Teensy 4.1)

  AUTO CHUTE and AUTO GEAR (expansion spec E-39; Documents/Developer/Expansion_Autopilot_Modes.md §4): two options on the
  landing page, each armed on its own, that do once what the crew would do at the right moment. They never fly the vessel, so
  they own neither the attitude nor the throttle and run beside any autopilot, or none.

    AUTO CHUTE  the drogue once the chute envelope (flight_rules.h) is YELLOW or GREEN, the main once it is GREEN and the radar
                altitude is below MAIN AT; each through the Vehicle Control's own state machine (only from READY, only with
                CHUTE at ARM). It waits at CHUTE SAFE. Disarms when the main has gone.
    AUTO GEAR   the gear once, descending faster than 1 m/s below GEAR AT; SWITCH ERR looks away from GEAR until the switch is
                set DOWN or the gear goes up another way.

  Both disarm on firing, on touching down, on a vessel change, on leaving flight, on A/P INHIB and on HOLD_AP_OFF.

  Licensed under the GNU General Public License v3.0 (GPL-3.0).
  Written for Jeb's Controller Works.
********************************************************************************************************************************/
#ifndef LANDING_OPTIONS_H
#define LANDING_OPTIONS_H

#include <Arduino.h>

// Landing frame 0xA9 byte 7 (Expansion_Autopilot_Modes.md §4.7)
enum : uint8_t {
  LO_CHUTE_ARMED = 0x01, LO_DROGUE_FIRED = 0x02, LO_MAIN_FIRED = 0x04,
  LO_GEAR_ARMED = 0x08, LO_GEAR_FIRED = 0x10, LO_CHUTE_SAFE = 0x20,
};

static const float LO_MAIN_AT_MIN = 100.0f, LO_MAIN_AT_MAX = 5000.0f, LO_MAIN_AT_DEFAULT = 1000.0f;
static const float LO_GEAR_AT_MIN = 20.0f,  LO_GEAR_AT_MAX = 2000.0f, LO_GEAR_AT_DEFAULT = 200.0f;
static const float LO_GEAR_SINK   = 1.0f;     // m/s: descending faster than this

void    loInit();
bool    loArmChute(bool on);                  // false: refused (A/P INHIB)
bool    loArmGear(bool on);
bool    loSetMainAt(float m);                 // false: out of range
bool    loSetGearAt(float m);
void    loDisarmAll();                        // A/P INHIB, HOLD_AP_OFF, leaving flight
bool    loAnyArmed();
uint8_t loFlags();                            // LO_* bits
float   loMainAt();
float   loGearAt();
void    loUpdate();                           // every cycle in flight
bool    loConsoleLine(const char *line);      // "CHUTE 0|1", "GEAR 0|1", "MAIN 800", "GEARAT 150", "STATUS"

void    loIngestFlightStatus(uint8_t situation);
void    loIngestAltitude(float surface);
void    loIngestVelocity(float surface, float vertical);
void    loIngestAtmo(float airDensity, bool inAtmosphere);
void    loVesselChanged();

#endif  // LANDING_OPTIONS_H
