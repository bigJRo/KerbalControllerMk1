# Kerbal Controller Mk1 — Expansion Page Graphics (Design)

**Document:** design for expansion spec item E-44  
**Version:** 0.1 (for the owner's review)  
**Date:** 2026-12-27  
**Status:** Design only. The mockups are drawn over the expansion 0.8.0 renders; nothing is built  

---

## 1. Scope

The owner asked (2026-12-27) for graphical elements on the Expansion Module's pages other than the checklists, taking the Space Shuttle's glass-cockpit displays as the model. P02 RECORDER already draws graphs and P01 CHECKLIST stays a list, so this covers the autopilot pages (P11, P30, P63, P81, P91) and the expansion programs (P20 to P24, P40 to P42). P00 INDEX is left as it is: it is a menu.

Every number on a page stays where it is. The graphics add a picture of the same data beside the rows; they take nothing out of the keypad logic (spec §7.6) and never fly the vessel.

## 2. The Shuttle Style

What is taken from the Shuttle displays, and what is not:

| Element | As used here |
|---|---|
| **Digital windows** | A black box with a white frame and the value in it, over a scale or above a dial. The value's colour is the page's: green live, cyan target, amber typed, red out of limits |
| **Moving tapes** | Vertical scales that scroll behind a fixed pointer window, with the value in the window; a cyan bug on the edge marks the target, a red bar a limit. Used for speed, altitude, vertical speed |
| **Compass card (HSI)** | A card that turns so the heading is at the top lubber line; a cyan bug for the heading target, a magenta needle for a course, a violet diamond for a target's bearing |
| **Trajectory plots** | Thin white frames, grey scale ticks, a corridor shaded green, the vessel as a yellow triangle or green dot, its prediction in cyan, and past samples as a fading trail |
| **Bar meters** | Horizontal bars in a frame, labelled on the left, value at the right end |
| **Not taken** | The Shuttle's pages and their layouts, names and symbols as such: the panels are this controller's own, drawn in its existing palette and fonts |

The colours are the ones the expansion already uses: green live and engaged, cyan target, sky blue a body and its atmosphere, orange caution, red limit, yellow the vessel, violet the target, magenta a planned course or angle.

## 3. Layout

One panel per page, **x 648 to 1016, y 154 to 546** (368 × 392 px), with a tab label at its top left (INSTRUMENTS, DESCENT, ORBIT, BURN, …):

- **Autopilot pages:** the panel takes the place of the NOW and RANGE columns. NOW moves into the instruments, as the values in their windows. RANGE is already shown by INFO.
- **Expansion programs:** the right half of these pages is empty today (the values end at x 640), so the panel uses it. On P20 it takes the place of the MARK and CHANGE columns: the MARK becomes a dashed grey orbit, and the change from it stays in INFO.
- **Choosing:** the touch menu's NOW COLUMN setting becomes **RIGHT SIDE: INSTRUMENTS / COLUMNS**, so either layout can be kept. INFO still covers the right side when it is open.

Drawing follows the screen's rule (screen.cpp): each element has a signature and is repainted only when it changes. A tape or dial whose value moves repaints at most 5 times a second, the rate the recorder samples at; the plots add a point once a second.

## 4. The Pages

| Page | Panel | Shows | Data |
|---|---|---|---|
| **P81 AIRCRAFT** | INSTRUMENTS | IAS tape and ALT tape, each with its target bug; compass card with the HDG bug (and the NAV course when NAV is engaged); V/S and PITCH windows | The master's aircraft frame (targets), Simpit (now) |
| **P91 ROVER** | INSTRUMENTS | Compass card with the heading bug and the target's bearing diamond; speed tape with the CRUISE bug; a slope bar against the SLOPE limit | Rover frame, Simpit |
| **P63 LANDING** | DESCENT | Radar-altitude tape; vertical-speed tape with the DESC target bug and a red bar past the safe limit; a plot of V/S against radar altitude with the 1 g stopping curve (as P02's LANDING profile) and the vessel's dot | Landing frame, Simpit |
| **P11 ASCENT** | ASCENT | Altitude against downrange so far, with the target apoapsis as a cyan line and the vessel at the head of its trail; an Ap tape with the TGT Ap bug; a g meter against MAX-G | Ascent frame, Simpit, the recorder's track |
| **P30 ORBITAL** | ORBIT | The orbit around the body (§5), with the armed burn's point and the planned orbit dashed cyan; a time-to-burn bar | Orbital frame, Simpit |
| **P20 ORBIT DATA** | ORBIT | The orbit to scale with Ap, Pe and the vessel; the atmosphere as a ring; the MARK snapshot dashed grey | Simpit |
| **P21 MANEUVER** | BURN | Time-to-start bar; node dV, stage dV and vessel dV as bars on one scale, with STAGING marked where the stage runs out; an attitude ball with the node's direction | Simpit |
| **P22 ENTRY** | ENTRY TRAJ | Altitude against speed: the atmosphere's top, the predicted entry point and angle (yellow), the path down to Pe in cyan, and a corridor (§6) | Simpit |
| **P23 SURFACE** | SURFACE | Radar-altitude and vertical-speed tapes, a time-to-impact bar, and the ground track as a compass needle | Simpit |
| **P24 DELTA-V** | DELTA-V BUDGET | The vessel's dV as one bar, split into this stage and later stages; below, what CIRC, the node and escape each take, and what is left; the stage's burn time against the vessel's | Simpit |
| **P40 TRANSFER** | TRANSFER | The parking orbit, the destination's orbit, the transfer half-ellipse in cyan, burn 1's point, and the ideal phase angle as a magenta arc (not to scale: the parking orbit is drawn larger, and the label says so) | The program's own results |
| **P41 TARGET** | RNDZ | Range (log scale) against range rate, with the last minute as a trail and an orange line for a safe closure rate; a bearing and elevation reticle with the target's diamond; an ARRIVE window | Simpit; a 60-sample trail kept by the page |
| **P42 PLANE CHANGE** | PLANE | An edge-on view of the two planes with the inclination change as an angle; the next node marked, with a time-to-node bar and the burn direction (NORMAL or ANTI-NORMAL) | The program's own results |

### Mockups

Drawn over the expansion 0.8.0 renders, in the firmware's colours. Fonts and fine detail are approximate.

| | |
|---|---|
| ![P81](assets/Expansion_Gfx_P81.png) P81 AIRCRAFT | ![P63](assets/Expansion_Gfx_P63.png) P63 LANDING |
| ![P20](assets/Expansion_Gfx_P20.png) P20 ORBIT DATA | ![P21](assets/Expansion_Gfx_P21.png) P21 MANEUVER |
| ![P22](assets/Expansion_Gfx_P22.png) P22 ENTRY | ![P24](assets/Expansion_Gfx_P24.png) P24 DELTA-V |
| ![P40](assets/Expansion_Gfx_P40.png) P40 TRANSFER | ![P41](assets/Expansion_Gfx_P41.png) P41 TARGET |

## 5. Shared Drawing Parts

Built once in a new `instruments.cpp` and used by every page: the digital window, the vertical tape, the compass card, the orbit (a conic from Ap, Pe and the body's radius, `body_params.h`), the bar meter and the framed plot with its axes (shared with P02's `plotFrame`). The orbit is drawn edge-on in the orbit's own plane, periapsis to the right, the vessel at its true anomaly; a hyperbolic orbit is drawn as its arc out to the panel's edge.

## 6. Questions for the Owner

1. **Default right side:** instruments on by default, with COLUMNS a setting (proposed), or the other way round?
2. **P22's corridor:** the mockup's shaded corridor is illustrative. A real one needs entry limits for each body with an atmosphere. Either set them by hand for Kerbin, Eve, Duna, Laythe and Jool (proposed: from the entry angles that work in play, about −2° to −8° at Kerbin) or leave the corridor out and plot only the predicted entry point and angle.
3. **P00 INDEX:** left as a menu (proposed), or a small status picture of the autopilots?
4. **Order of building:** the autopilot pages first (P81, P63, P91, P11, P30), then the programs; or the programs first, whose right half is empty today?
