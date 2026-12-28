/***************************************************************************************
   panels.h — the page graphics (0.9.0, spec E-44, Expansion_Page_Graphics.md): one
   instrument panel per page at the right of the body, x 648–1016, y 154–546, in the
   place of the NOW and RANGE columns (the autopilot pages) or in the programs' empty
   right half. Tapes with a pointer window, a compass card, orbit, entry, transfer and
   rendezvous plots, bar meters; drawn in the panel's own palette.

   The autopilot pages P11, P30, P63, P81, P91 and the programs P20–P24, P40–P42 have
   one; P00, P01 and P02 do not. Shown when the touch menu's RIGHT SIDE is INSTRUMENTS
   and INFO is closed (INFO keeps its place over the right side).

   Each part of a panel is redrawn only when its signature changes, as the rest of the
   screen (screen.cpp), and the live parts at most every PANEL_REFRESH_MS.
****************************************************************************************/
#pragma once
#include <Arduino.h>
#include "dsky.h"

static const int16_t PANEL_X0 = 648, PANEL_X1 = 1016, PANEL_Y0 = 154, PANEL_Y1 = 546;

bool     panelHas(uint8_t program);          // a page with a panel
bool     panelShown(const DskyView &v);      // on now: the setting, the page, INFO closed, not the menu
void     panelService();                     // every loop(): the trails the plots draw (1 Hz)
void     panelDraw(const DskyView &v, bool full);   // screen.cpp, after the rows
void     panelInvalidate();
void     panelClipTop(int16_t y);            // 0.11.0: draw nothing above y (the verbs' registers' band); 0 none
// For the selftest
uint8_t  panelEntryScale();                  // P22: 0 ENTRY, 1 TERMINAL (as last drawn)
uint16_t panelTrailCount();                  // samples in the flight trail
uint8_t  panelChuteState();                  // KDC_CHUTE_* now (the shared rule)
