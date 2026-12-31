# Kerbal Controller Mk1 — Expansion Page Graphics (Design)

**Document:** design for expansion spec item E-44  
**Version:** 0.5 (built: expansion 0.9.0; chute safety on the Annunciator's rule, warning only)  
**Date:** 2026-12-27  
**Status:** Built in expansion 0.9.0 (`panels.cpp`). The mockups below were drawn over the 0.8.0 renders before the build; the host renders (`tools/host_build.py --test --shots`) show the pages as built  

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
- **Choosing:** the touch menu's NOW COLUMN setting becomes **RIGHT SIDE**, cycling **INSTRUMENTS / NOW COLUMN / RANGE ONLY** (the last two are the 0.8.0 layouts), so any of them can be kept. INFO still covers the right side when it is open. P00, P01 and P02 have no panel.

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
| **P22 ENTRY** | ENTRY | Altitude against speed, in two scales (§6): ENTRY, with the corridor zones and the flown path in yellow, and TERMINAL, with the parachute speeds (§6.2) | Simpit, `body_params.h`, settings |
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
| ![P22](assets/Expansion_Gfx_P22.png) P22 ENTRY, after the deorbit burn | ![P24](assets/Expansion_Gfx_P24.png) P24 DELTA-V |
| ![P22 mid](assets/Expansion_Gfx_P22_mid.png) P22 ENTRY, inside the atmosphere | ![P22 terminal](assets/Expansion_Gfx_P22_term.png) P22 ENTRY, TERMINAL scale |
| ![P11](assets/Expansion_Gfx_P11.png) P11 ASCENT | ![P30](assets/Expansion_Gfx_P30.png) P30 ORBITAL |
| ![P91](assets/Expansion_Gfx_P91.png) P91 ROVER | |
| ![P40](assets/Expansion_Gfx_P40.png) P40 TRANSFER | ![P41](assets/Expansion_Gfx_P41.png) P41 TARGET |

## 5. Shared Drawing Parts

Built once in a new `instruments.cpp` and used by every page: the digital window, the vertical tape, the compass card, the orbit (a conic from Ap, Pe and the body's radius, `body_params.h`), the bar meter and the framed plot with its axes (shared with P02's `plotFrame`). The orbit is drawn edge-on in the orbit's own plane, periapsis to the right, the vessel at its true anomaly; a hyperbolic orbit is drawn as its arc out to the panel's edge.

## 6. The Entry Page

### 6.1 The corridor and the flown path

P22 plots **altitude against speed**. Two things are drawn on it:

- **The flown path, a yellow line,** from samples the page keeps once a second while P22 or the recorder is running (the recorder's track is used when it holds the flight). The vessel is the yellow triangle at its head. A deorbit burn shows as a step to the left at constant altitude, the entry as the line falling and then swinging left as the air slows the vessel.
- **The corridor,** from the rule the Information Display's RE-ENTRY screen already uses (`_reCorridor()` and `_rePeRegime()` in `Screen_LNDG_Reentry.ino`), so the two displays always agree on where a periapsis falls. Both read `Software/Common/body_params.h`. The corridor judges the **periapsis**, not the present altitude, so above the atmosphere the periapsis is drawn as a white diamond below the vessel, joined to it by a dashed line, and it is the diamond that sits in a zone. TGT Pe is a dashed cyan line.

The Information Display shows the rule as a tape for the present speed; P22 evaluates it across every speed, so the boundaries become curves (owner, 2026-12-27: keep the plot, use the existing math):

| Zone | Periapsis | Colour |
|---|---|---|
| NO RE-ENTRY | at or above the atmosphere's top (`lowSpace`) | grey |
| AEROBRAKE | from `safeTop(v)` to the top | cyan |
| SAFE | from `dangerLine(v)` to `safeTop(v)` | green |
| DANGER | below `dangerLine(v)` | red |

`dangerLine(v) = flyHigh × vFac(v)` and `safeTop(v) = min(reentryAlt × vFac(v), 0.92 × top)`, held at or above `dangerLine`, where `vFac(v)` is the speed over the low circular speed (escape speed / √2), held between 1 and 1.7. Below orbital speed both lines are flat; above it they rise, so a faster arrival needs a higher periapsis. At Kerbin: flat at 18 and 45 km up to 2426 m/s, rising to 31 and 64 km by 4125 m/s. The function moves into a shared header so the expansion includes the same code.

**Inside the atmosphere** the periapsis has no meaning left for the corridor, so the zones are dimmed to thin outlines and the diamond is dropped; only the path remains bright.

### 6.2 The TERMINAL scale and parachute safety

Below **1000 m/s and 25 km** (as the Shuttle's entry displays step to smaller scales), the plot changes to 0–1000 m/s and 0–25 km and the corridor gives way to the parachute speeds, as vertical bands:

| Band | Speed | Colour |
|---|---|---|
| MAIN SAFE | below the main chute speed | green |
| DROGUE ONLY | between the main and drogue speeds | amber |
| NO CHUTES | above the drogue speed | red |

Under the plot, the speed in the band's colour with `MAIN OK / WAIT` and `DROGUE OK / WAIT`.

**Where the limits come from: the Annunciator's rule** (owner, 2026-12-27: "use that commonly"). Simpit does not send KSP's own safe / risky / unsafe parachute indicator, so the Annunciator's CHUTE ENV lamp already judges it by dynamic pressure, q = ½ ρ v², against `KCM_CHUTE_MAIN_MAX_Q` (38.3 kPa) and `KCM_CHUTE_DROGUE_MAX_Q` (153 kPa) in `KCMk1_SystemConfig.h`. That rule is now one function in KerbalDisplayCommon 3.14.0, `kdcChuteEnvelope(inAtmo, ρ, v)` (OFF, RED, YELLOW, GREEN), used by the Annunciator, the expansion's page and its caution alike; there are no separate speed settings. Because the safe speed depends on the air's density, the bands are drawn for the density now (`kdcChuteSafeSpeed(maxQ, ρ)` = √(2 maxQ / ρ)), and dots trace where each band's edge stood at the densities already flown through. E-39's auto-chute, when it is built, uses the same function.

**A caution.** Beside the existing `CHECK CHUTE` caution (Expansion_Checklists.md), a new one, **`CHUTE FAST`**: amber on the status strip when the CHUTE switch is at ARM, the vessel is descending inside the atmosphere, and the envelope is not GREEN (q above the mains' limit); it clears when it is. It **warns only** (owner, 2026-12-27): it does not block the chute buttons, and the master does not hold back MAIN CHUTE. With more than one caution raised, the strip shows each in turn, a second each.

## 7. The Planned Autopilot Modes

The modes chosen for later (spec §4.6, E-31 to E-40) each draw on the same page, so each adds to its page's panel when it is built:

| Mode | Page | Adds |
|---|---|---|
| E-37 Launch window | P11 | While holding on the pad: a ground track of the target's plane sweeping toward the pad, the launch azimuth on a compass card, and a countdown window |
| E-45 Spaceplane ascent | P12 (built: expansion 0.18.0) | Altitude against speed with the RUN Q line, RUN ALT, SW SPEED and the track; the phase, loop and q; the acceleration against FADE; the skin temperature against 80 % and 90 % (`Expansion_Autopilot_Modes.md` §7.11) |
| E-40 Event sequencer | P03 (built: expansion 0.19.0) | No graphic: the list and the rule take the page (`Expansion_Autopilot_Modes.md` §12.9) |
| E-35 TOGA / TAKEOFF | P82 (built: expansion 0.17.0) | Built as one P82 panel with LAND: TOGA's phase and IAS against a VR mark |
| E-34 LAND (aircraft) | P82 (built: expansion 0.17.0) | The runway from above with the vessel on it, the slope from the side with the slope error, LAND's phase and the failing stability check (`Expansion_Autopilot_Modes.md` §8.9) |
| E-36 TGT (landing) | P63 | A top-down plot of the target's offset with the vessel at the centre, range rings and the drift vector |
| E-39 Auto-chute, auto-gear | P63 | Marks on the radar-altitude tape for chute and gear heights, and a safe-speed mark on a speed window |
| E-31 MATCH PLANE, E-38 TRANSFER | P35 | The target's orbit over the vessel's, the relative node, and the phase angle (as P40 and P42) |
| E-32 KILL REL | P35 | The R against R-DOT plot from P41 |
| E-33 CIRC | P30 | Nothing new: the planned orbit already shows it |
| E-40 Event sequencer | its own page | A list page; a timeline strip of the rules that have fired could come later |

## 8. Owner's Answers (2026-12-27)

1. **Default right side:** instruments on by default; COLUMNS is the setting.
2. **P22's corridor:** reuse the Information Display's (§6).
3. **P00 INDEX:** stays a menu.
4. **Order of building:** no preference; the shared parts (§5) come first, then the autopilot pages and the programs.
5. **P22's look:** the original altitude-against-speed corridor plot, not a tape, with the Information Display's math; the flown path as a yellow line.
6. **Chute safety:** warning only (`CHUTE FAST`); the master does not block MAIN CHUTE. The limits are the Annunciator's q rule, shared (§6.2), not new speed settings.
