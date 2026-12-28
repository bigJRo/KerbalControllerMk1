/***************************************************************************************
   simpit_link.h — the expansion's own KerbalSimpit link to KSP (Expansion_Module_Spec.md
   §6: one Simpit link, the sixth port in Settings.cfg). SerialUSB1; Teensy USB type
   Dual Serial, as the master and the 7" displays (Serial stays the console).

   The expansion only listens: it sends nothing to KSP. The autopilots stay on the
   master; this link feeds the pages' NOW column, the vessel line of the status strip,
   the status flags the master reads (bit 0 Simpit link, bit 1 flight scene), and
   the expansion programs (programs.h).

   As the master's simpit_link: never blocks the loop for long. A handshake is tried
   every SIMPIT_RETRY_MS while down (the library waits about 1 s for KSP), and only while
   the PC has the port open (DTR), so an expansion with nothing listening does not stall
   its keys every two seconds. KSP gives no disconnect: in a flight scene with nothing
   inbound for SIMPIT_REHANDSHAKE_MS the link is treated as down and handshaken again.

   The flight scene comes from SCENE_CHANGE, or is inferred from FLIGHT_STATUS (which
   Simpit sends only in flight), so an expansion powered up mid-flight finds it: SCENE_
   CHANGE is an event, not a state (the InfoDisp's lesson, SimpitHandler.ino).
****************************************************************************************/
#pragma once
#include <Arduino.h>

struct KspData {
  bool     connected, flightScene;
  char     vesselName[32], soi[16];
  uint8_t  situation, vesselType;
  bool     hasTarget;
  uint8_t  flightFlags, warp, stage;               // FLIGHT_STATUS: its flags (EVA, physics warp), the warp index, the current stage (0.8.0)
  uint32_t statusRx, nameRx;                      // FLIGHT_STATUS and VESSEL_NAME received, counted: a scene's own, not the last one's (0.8.0)
  // 0.11.0, for the verbs' nouns N92 and N93 (FLIGHT_STATUS) and V26 / V38 (CAGSTATUS)
  uint8_t  crewCount, crewCapacity, commNet, controlLevel;   // commNet %, control level 0 none … 3 full
  bool     recoverable;
  bool     cagValid;                               // CAGSTATUS has spoken in this scene
  uint8_t  cag[32];                                // bit n = custom action group n active (KSP's own report)
  // telemetry; each group valid once its channel has spoken in this scene
  bool     altValid, velValid, airValid, apsValid, orbValid, rotValid, nodeValid, tgtValid, dvValid, burnValid;
  float    altitude, radarAlt;                     // m (sea level, surface)
  float    orbitalVel, surfaceVel, verticalVel;    // m/s
  float    ias, mach, gForce;
  float    apoapsis, periapsis;                    // m
  int32_t  timeToAp, timeToPe;                     // s
  float    inclination, eccentricity, period, sma;
  // the orbit's orientation and position (0.6.0, for P42). As KSP's Orbit, which Simpit
  // copies (KerbalSimpitRevamped, Providers/Telemetry.cs): LAN and the argument of
  // periapsis in degrees, the true and mean anomalies in radians
  float    lan, argPe, trueAnomaly, meanAnomaly;
  float    heading, pitch, roll;                   // deg
  float    srfVelHeading, srfVelPitch;
  float    obtVelHeading, obtVelPitch;             // deg, the orbital velocity in the local frame (0.6.0, P42 REF TARGET)
  float    nodeTime, nodeDv, nodeDuration;         // s, m/s, s
  float    nodeHeading, nodePitch;                 // deg
  float    tgtDistance, tgtHeading, tgtPitch, tgtClosure;   // m, deg, deg, m/s (negative = closing)
  float    tgtSpeed;                               // m/s, the relative speed's magnitude
  float    tgtVelHeading, tgtVelPitch;             // deg, its direction: the vessel's velocity less the target's (KSP ship_tgtVelocity)
  float    stageDv, totalDv;
  float    stageBurn, totalBurn;                   // s, BURNTIME (0.6.0, for P24)
  // 0.8.0, for the flight recorder (Expansion_Flight_Recorder.md §8)
  bool     atmoValid, heatValid;
  float    airDensity;                             // kg/m³, 0 outside an atmosphere (ATMO_CONDITIONS)
  bool     inAtmo;
  uint8_t  heatPct;                                // the hottest part, or skin, as % of its limit (TEMP_LIMIT)
  enum { RES_LF = 0, RES_OX, RES_SF, RES_MONO, RES_EC, RES_COUNT };
  float    resTotal[RES_COUNT], resAvail[RES_COUNT];   // the whole vessel's capacity and content
  uint8_t  resValid;                               // bit per resource: its channel has spoken
  uint32_t lastRxMs, rxCount, rxBad, attempts;
};

void           simpitInit();
void           simpitService();             // every loop()
const KspData &ksp();
uint8_t        simpitStatusFlags();         // for the status read: bit 0 link, bit 1 flight scene
