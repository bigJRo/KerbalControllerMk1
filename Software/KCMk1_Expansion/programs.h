/***************************************************************************************
   programs.h — the expansion's own programs (spec §4.5, E-15; the list chosen by the
   owner on 2026-12-24). They compute and display; none flies the vessel or sends a
   command to the master. Data from the expansion's Simpit link (simpit_link.h) and a
   table of the stock bodies (μ, radius, orbit).

   They work as the autopilot pages (owner, 2026-12-24): numbered rows, digits and
   ENTR set an input, PRO flips a toggle; VERB stays reserved. Inputs are kept here,
   never sent. HOLD freezes a program's values (HOLD again resumes); MARK on P20 keeps
   a snapshot of the orbit to compare against.

     P20 ORBIT DATA   Ap, Pe, the times to each, period, inclination, eccentricity, SMA,
                      speed, the Δv to circularise at Ap and at Pe; MARK and CHANGE
     P21 MANEUVER     the node's time, Δv and burn time, when to start, the stage's and
                      the vessel's Δv against it, the node's heading and pitch
     P40 TRANSFER     Hohmann: to a circular altitude (both burns), or to a moon of this
                      body or another planet (the first burn or ejection, the time, the
                      ideal phase angle). Coplanar, circular; no live phase angle, as
                      Simpit gives no body positions
     P41 TARGET       distance, closure, relative speed, bearing, elevation, the time to
                      arrive at the current closure, the Δv to stop

   Added in 0.6.0 (owner, 2026-12-26):
     P22 ENTRY        TGT Pe (input), Pe, the atmosphere's top, ENTRY / NO ENTRY / IN
                      ATMOSPHERE, the time to the atmosphere, the speed and flight path
                      angle there, the Δv at Ap to put Pe at TGT Pe
     P23 SURFACE      radar and sea-level altitude, vertical, ground and surface speed,
                      the time to impact at the present descent rate and in free fall,
                      the free-fall impact speed, surface gravity, the ground track
     P24 DELTA-V      the stage's and vessel's Δv and burn times, against circularising
                      at Ap, the node, and escape
     P42 PLANE CHANGE REF (PRO: EQUATOR or TARGET, the target's plane derived from
                      Simpit's target data), TGT INC (input, EQUATOR), the change, the next equatorial node (AN or DN),
                      the time to it, the speed there, the Δv and the burn direction, the
                      Δv at the other node
****************************************************************************************/
#pragma once
#include <Arduino.h>
#include "dsky.h"

static const uint8_t OP_LOCAL = 0xFF;       // a row's PRO or SET handled here, not sent

bool        progIs(uint8_t program);       // 20, 21, 22, 23, 24, 40, 41, 42
void        progService();                 // recompute (every PROG_REFRESH_MS, unless held)
RowState    progRowState(uint8_t program, uint8_t row);
void        progSet(uint8_t program, uint8_t row, float v);   // ENTR on an input
void        progPro(uint8_t program, uint8_t row);            // PRO on a toggle
void        progMark(uint8_t program);
void        progHold(uint8_t program);     // toggles
bool        progHeld(uint8_t program);
bool        progHasData(uint8_t program);  // something to show (in flight, the data there)
// the cells: VALUE, and on P20 MARK and CHANGE ("" where none)
void        progValueText(uint8_t program, uint8_t row, char *buf, size_t n);
void        progMarkText(uint8_t row, char *buf, size_t n);
void        progChangeText(uint8_t row, char *buf, size_t n);
bool        progMarked();
const char *progBodyName();                // P40's destination ("" for none)
float       progSurfaceGravity(const char *body);   // m/s² at the surface (0 an unknown body; the recorder's LANDING curve)
float       progAtmosphere(const char *body);   // its atmosphere's top, m (0 none, −1 an unknown body; the checklist cautions)
// For the page graphics (0.9.0, panels.cpp): the numbers behind the rows
bool        progBodyMu(const char *body, double &mu, double &radius, double &atmo);   // false an unknown body
bool        progMarkApPe(float &ap, float &pe);   // P20's MARK, when taken with Ap and Pe
float       progTgtPe();                          // P22's TGT Pe, m
struct ProgTransferGfx { bool ok, planet; double r1, r2, centreR; float phase; char centre[12], dest[12]; };
const ProgTransferGfx &progTransferGfx();         // P40: the orbits (m from the centre), the phase angle (NAN none)
struct ProgPlaneGfx { bool ok; float change; float nuNode[2]; const char *name[2]; uint8_t next; float tNext; int8_t dir; };
const ProgPlaneGfx &progPlaneGfx();               // P42: the nodes' true anomalies (rad), the next one, the burn (+1 NORMAL)
// The rendezvous rows' own numbers (0.10.0: P30 CIRC, P35; Expansion_Autopilot_Modes.md
// §2, §3, §5, §11), from the expansion's Simpit data, for what the rows show before a
// burn is armed. The master makes its own plan when one is.
struct ProgRdv {
  bool    circOk;               // an orbit to circularise
  uint8_t circRule;             // CIRC AT's starting value: 1 Ap, 2 Pe (§2.2)
  bool    apOk, peOk;           // each can be chosen (no Ap on a hyperbola; Pe above the safe height)
  float   circAlt[3];           // [1] Ap's, [2] Pe's altitude, m
  float   safeAlt;              // the atmosphere's top, or the highest terrain, m
  bool    planeOk;              // a target in this SOI, its plane worked out (§3.2)
  float   relInc;               // deg
  uint8_t nearNode;             // MATCH AT's starting value: 1 AN, 2 DN, the sooner
  float   nodeT[3], nodeDv[3];  // [1] AN, [2] DN: time to (s), the burn (m/s)
  float   nodeNu[3];            // their true anomalies (rad), for the panel
  bool    killOk;               // a target with its relative motion
  float   tCa, dCa;             // the straight-line closest approach (§5.2): s, m
  bool    killFar, killOpening; // past 1/8 of an orbit; already opening
  float   r1, tgtSma;           // the vessel's radius now and the target's semi-major axis, m (the P35 transfer view)
  float   phase;                // the target's angle ahead of the vessel in its plane, deg, 0–360
};
const ProgRdv &progRdv();
float       progSafeAlt(const char *body);   // §2.2's safe height (−1 an unknown body)

#if defined(KCM_HOST)
struct BodyInfo { const char *name; const char *parent; double mu, radius, sma, atmo; };
const BodyInfo *progBody(const char *name);   // the table, for the selftest's cross-check
#endif
