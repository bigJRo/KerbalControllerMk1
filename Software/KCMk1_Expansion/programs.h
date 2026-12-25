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
****************************************************************************************/
#pragma once
#include <Arduino.h>
#include "dsky.h"

static const uint8_t OP_LOCAL = 0xFF;       // a row's PRO or SET handled here, not sent

bool        progIs(uint8_t program);       // 20, 21, 40, 41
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
#if defined(KCM_HOST)
struct BodyInfo { const char *name; const char *parent; double mu, radius, sma; };
const BodyInfo *progBody(const char *name);   // the table, for the selftest's cross-check
#endif
