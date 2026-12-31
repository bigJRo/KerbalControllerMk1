# Kerbal Controller Mk1 — Display Heritage Review (Design for Review)

**Document:** design review of the four 7" displays against Apollo, Space Shuttle and Orion cockpit displays  
**Version:** 0.1  
**Date:** 2026-12-31  
**Status:** For the owner's review; nothing here is built  

---

## 1. Scope

The owner asked (2026-12-31) whether the Annunciator, Information Display 1, Information Display 2 and the Resource Display should borrow further graphical elements from the Apollo, Space Shuttle or Orion cockpits, as the Expansion Module's pages already do (`Expansion_Page_Graphics.md`: the Shuttle's digital windows, moving tapes, compass card and trajectory plots; `Expansion_Interface_Design.md`: the Apollo DSKY's PROG / VERB / NOUN and the Shuttle's OPS / SPEC / ITEM, FAULT SUMM and SYS SUMM).

The review worked from the firmware's own host renders (`Software/Displays/tools/render_screen.py`), taken on 2026-12-31 from main: Annunciator 3.12.0 (MainOrbit, MainReentry, MainLampTest, SOI), Information Display unit 1 (SPACECRAFT, AIRCRAFT, ROVER, VEHICLE INFO) and unit 2 (PRE-LAUNCH, ASCENT, CIRCULARIZATION, ORBIT, MANEUVER, TARGET, DOCKING, NAVIGATION, POWERED DESCENT, RE-ENTRY, DE-ORBIT, ROVER MAP and the five autopilot consoles), and the Resource Display (bars, TTE, Detail, EVA, Select).

Each proposal says where the idea comes from, what it adds, the data it needs, and a rough effort. **Small** means one screen and data the panel already has. **Medium** means a new drawing part, or a little new data. **Large** means a new layout, or work in the master as well. The proposals are numbered for the owner's answers.

## 2. What the Displays Already Share with the Real Cockpits

These are already in the spirit of the real cockpits, so the proposals build on them rather than replace them:

- **Annunciator:** a MASTER ALARM light with a tone, and a matrix of red warning and amber caution legends. This is the Apollo command module's arrangement (a MASTER ALARM switch-light, a tone in the headsets, and a caution and warning panel), and the Shuttle's 40-light C&W matrix.
- **Information Display:** an attitude indicator with pitch ladder, roll scale and heading tape on SPACECRAFT and AIRCRAFT; vertical altitude, speed and g scales on RE-ENTRY and POWERED DESCENT; a horizontal-drift plot on POWERED DESCENT (the Apollo lunar module's cross-pointer, in a plot); altitude against downrange with the ideal turn on ASCENT (the Shuttle's ascent trajectory display, in spirit); a compass card on NAVIGATION and ROVER.
- **Resource Display:** vertical bar meters with reserve bugs, time to empty and a trend plot.

The palette is the same everywhere: green live, amber caution, red limit. Grey labels sit on black.

## 3. Proposals

### 3.1 Annunciator

| # | Proposal | Heritage | What it adds | Data | Effort |
|---|---|---|---|---|---|
| **AN-1** | **C&W memory.** A tile that lit and then cleared keeps a thin outline in its colour (red or amber) until the pilot resets it with the existing master-alarm reset. A second reset, or a touch on the tile, clears the outline | Shuttle C&W system: its memory recalls parameters that went out of limits and came back | Catches the transient alarm: a moment of HIGH G or HIGH TEMP during a busy phase is still visible afterwards | The Annunciator's own C&W word | Small |
| **AN-2** | **Fault message line.** One line on the vessel row: the newest warning or caution with its time, e.g. `HIGH TEMP   00:12:40`. It holds until reset, as AN-1 does | Shuttle DPS fault message line (bottom of every CRT page: the message and its time) | The order of events after a cascade of alarms, which the tiles alone cannot show | C&W word; mission time (§3.5) | Medium |
| **AN-3** | **Mission elapsed time.** `MET 000:02:12:40` on the TIMEWARP row (the warp factor stays at the right) | Apollo mission timer on the main display console; the Shuttle's MET | A clock for the whole flight, and the time base for AN-2 | Mission time (§3.5) | Small, once §3.5 is decided |
| **AN-4** | **Talkback flags for in-between states.** The status chips (A/P ENAB, TRIM, AUTOPILOT …) show a barber-pole stripe while a state is in transition (an autopilot PENDING, an engage refused) instead of only lit or dark | Apollo talkbacks: grey or barber pole | A third visual state, so "asked for but not yet true" is not mistaken for "on" | What the master already pushes (PENDING) | Small |
| **AN-5** | **Auto-page on a warning.** A new red warning brings up the page that explains it on one of the other displays, once per event: PROP LOW and LOW ΔV → the Resource Display's DETAIL for the resource that is low; HIGH TEMP → RE-ENTRY on Information Display 2; IMPACT IMM → POWERED DESCENT; Pe LOW → ORBIT. A screen the pilot chose returns after the reset | Orion: an alarm brings up the relevant system format automatically | Puts the numbers behind an alarm in front of the pilot without a button press | The Annunciator's C&W bits (already read by the master); the master's existing screen commands to the displays | Large (master and three panels); needs the owner's rule against the manual latch |

### 3.2 Information Display

| # | Proposal | Heritage | What it adds | Data | Effort |
|---|---|---|---|---|---|
| **ID-1** | **Error needles on the SPACECRAFT attitude indicator.** A pitch needle and a yaw needle on the ball's edges point to the active reference: the maneuver node when one is planned, else the target, else retrograde below 30 km. A caption names the reference (`NODE`, `TGT`, `RETR`). Centred needles mean the nose is on it | Apollo FDAI and Shuttle ADI: attitude-error needles ("fly the needles") | Pointing for a burn without changing screen; today that needs MANEUVER's BRG / ELV | BRG and ELV the panel already has for MANEUVER and TARGET | Medium |
| **ID-2** | **Tapes with digital windows on AIRCRAFT.** IAS tape left of the attitude indicator, altitude tape right, each with its value in a window and the autopilot target as a cyan bug, instead of the right-hand value rows | Shuttle MEDS: the AMI and AVVI tapes beside the ADI | The same instrument language as the Expansion Module's P81 and P82 | All present | Large (layout) |
| **ID-3** | **Course and glideslope deviation on NAVIGATION.** With the aircraft autopilot in NAV or GS: a course-deviation bar across the compass card and a glideslope pointer at its right edge | Shuttle HSI: course deviation and glide slope | Lining up a runway approach by eye, and checking what NAV and GS are flying | The master's aircraft frame (NAV target, GS angle) | Medium |
| **ID-4** | **PRESS TO ORBIT on ASCENT.** The moment the remaining ΔV covers the circularization burn at the current apoapsis (with a margin), mark the point on the flown path and show `PRESS TO ORBIT` under the plot. Before that, `NO ORBIT` in amber | Shuttle ascent abort-mode boundaries ("negative return", "press to ATO", "press to MECO") | Tells the pilot when the ascent is committed: from here on, an engine-out still leaves enough to make orbit | ΔV.TOT and the orbit (circularization ΔV is already worked out for CIRCULARIZATION) | Small |
| **ID-5** | **Entry g trace on RE-ENTRY.** A second mode on the ENTR button: deceleration (g) against speed, traced as the capsule slows, with an upper line at the crew's g limit and a lower line for skip-out. Entry interface (first measurable drag) lights an `ENTRY` cue | Apollo Entry Monitor System: g against velocity scribed on a scroll, with its 0.05 G light | Shows the entry's severity and margin as it happens. The Expansion Module's P22 already plots altitude against speed, so this complements it rather than repeating it | G and V.SRF; ATMO state | Medium |
| **ID-6** | **Bingo fuel on POWERED DESCENT.** `HOVER 1:12`: the time the stage could hover at local gravity (ΔV.STG ÷ g). Amber at 60 s, red at 30 s, with `BINGO` beside it | Apollo lunar module: the low-level light and the "60 seconds" and "30 seconds" calls (land or abort) | The land-or-abort decision, as a number, on the screen used for landing | ΔV.STG; the body's surface gravity (`body_params.h`) | Small |
| **ID-7** | **Standoff cross on DOCKING.** In the scope: a cross drawn ahead of the target port, offset by the angle between the two ports' axes; the port's dot shows translation as today. Cross centred on the dot means aligned and on axis | Apollo docking target: a standoff cross over a background ring, seen through the COAS sight | Separates the two errors a docking has: pointing (rotate) and offset (translate). Today NOS.OFF gives the angle as a number only | NOS.OFF, BRG and ELV, already on the screen | Medium |
| **ID-8** | **Range against range rate on TARGET.** A small plot of closure rate against range (log scale) with a braking corridor shaded green, replacing the CLOSURE bar | Shuttle rendezvous: R against R-dot plots and braking gates | Whether the approach is too fast for the range, at a glance; the same picture as the Expansion Module's P41 for builds without the expansion | DIST and V.CLOSE | Medium |
| **ID-9** | **Mission time in the title bar.** `MET 000:02:12` in the title bar's left corner when no autopilot annunciator is showing | Shuttle DPS pages: time on every page | A clock on both displays without a screen of its own | Mission time (§3.5) | Small, once §3.5 is decided |
| **ID-10** | **OFF flags for stale data.** If a channel stops while the link is up, the instrument it feeds shows a red `OFF` flag (the attitude ball, a tape) instead of a frozen value | Apollo and Shuttle instrument OFF flags | A frozen attitude ball looks valid; a flag does not | Message timestamps per channel. First check what the screens do today (§5) | Medium |

### 3.3 Resource Display

| # | Proposal | Heritage | What it adds | Data | Effort |
|---|---|---|---|---|---|
| **RD-1** | **Consumables ladder in TTE.** In TTE mode, a horizontal bar per resource from now to its time to empty, on one logarithmic time axis (1 min to 100 days), sorted with the soonest at the top; a tick for the next event that matters (T+IGN, T+Ap) when there is one | Apollo 13's consumables tracking (time remaining against the time needed); Shuttle consumables planning | Which resource runs out first, and whether it does so before the next event. Today the times sit under separate bars | The TTE the panel already works out; T+IGN and T+Ap from the master | Medium |
| **RD-2** | **Status characters.** Beside a value: `↓` below its caution, `↑` above a limit (Ablator, heat), `M` when the resource stopped reporting | Shuttle DPS status characters (↑, ↓, M) | A missing reading no longer looks like a real 0 | The panel's own slots | Small |

### 3.4 Across the Displays

| # | Proposal | What it adds | Effort |
|---|---|---|---|
| **CM-1** | **One colour vocabulary with the Expansion Module.** Its rule is green live, cyan target, amber typed or caution, red limit, magenta planned course, violet the target vessel, yellow the vessel. The Information Display mostly agrees but uses cyan for Ap and sky blue for the aircraft heading bug; review each screen's legend once and align where it costs little | The same colour means the same thing on all five screens | Small per screen |

### 3.5 Mission Time

AN-2, AN-3 and ID-9 need a mission clock. Simpit sends no game time, so the Expansion Module's recorder estimates one by adding up real time × the warp rate (`Expansion_Flight_Recorder.md` §4). The decision is who keeps it:

- **The master keeps it and sends it to the displays.** One clock, so every panel agrees, and the master already sees the warp state. This adds a field to an existing push.
- **Each panel keeps its own.** No new I2C traffic, but the panels can drift apart after long warps.

The master is recommended. The expansion can then show the same clock.

## 4. Considered and Not Proposed

- **A DSKY or DPS text page on the Information Displays.** The Expansion Module owns that language (PROG / VERB / NOUN, OPS / SPEC / ITEM). The Information Displays stay graphic.
- **A full 3D FDAI ball** (an attitude sphere with yaw meridians, as Apollo's 8-ball). Shading a 400 px sphere five times a second is heavy for the RA8876 at the frame rates the screens keep. ID-1 brings the part of it that matters, the error needles.
- **Orion's cursor control device and display edge keys.** Orion uses them so the crew can work the displays under g loads without reaching the screens. The touchscreens, the sidebar and the panel buttons already do that job here.
- **Shuttle page names and symbols as such** (ADI, AMI, AVVI, HSI as labels). As with the Expansion Module, the ideas are taken and the panels keep their own names.

## 5. Checks Before Building

1. **ID-10:** what each screen shows today when one channel stops while the link stays up (the standby splash covers a lost link). Use the render harness with a channel held stale.
2. **ID-3:** that the master's aircraft frame already carries the NAV course and the GS angle to the Information Display. ACFTAP shows both, so it is likely.
3. **AN-5:** the rule against the manual latch (`contextSwitchAllowed()`): an auto-page that overrides a screen the pilot chose must give it back after the reset.

## 6. Recommended First Batch

Small and self-contained, each on one panel: **ID-6** (Bingo), **ID-4** (PRESS TO ORBIT), **AN-1** (C&W memory), **RD-2** (status characters). Then the decision in §3.5, which unlocks AN-2, AN-3 and ID-9. Then **ID-1** (error needles) and **ID-7** (standoff cross), the two with the most piloting value. Mockups over the host renders can be drawn for any proposal before it is built, as was done for the Expansion Module's pages.

## 7. Owner's Answers

None yet.

## 8. References

- NASA, [Crew Systems](https://www.nasa.gov/reference/crew-systems/) (Orion's three display units, automatic system pages on an alarm, the cursor control device).
- NASA, [How to Fly NASA's Orion Spacecraft](https://www.nasa.gov/missions/artemis/orion/how-to-fly-nasas-orion-spacecraft/).
- Apollo Operations Handbook, Block II, Vol. 1, [caution and warning](https://www.ibiblio.org/apollo/ApolloProjectOnline/Documents/SMA2A-03-BLOCK%20II%20Volume%201%2019691015/aoh-v1-2-10-c+w.pdf) and [miscellaneous systems (timers)](https://www.ibiblio.org/apollo/ApolloProjectOnline/Documents/SMA2A-03-BLOCK%20II%20Volume%201%2019691015/aoh-v1-2-11-misc.pdf).
- NASA ALSJ, [CSM displays and controls](https://www.nasa.gov/wp-content/uploads/static/history/alsj/CSM10_Displays_&_Controls_pp83-86.pdf); [LM displays and controls (TN D-6722)](https://www.nasa.gov/wp-content/uploads/static/history/alsj/tnD6722LMDisplayControl.pdf).
- [Orbiter Displays Reference Guide, OI-27](https://ibiblio.org/apollo/Shuttle/Orbiter%20Displays%20Reference%20Guide%20OI-27.pdf) (MEDS ADI, AMI, AVVI, HSI; ENTRY TRAJ); [Flight Procedures Handbook, Entry (JSC-11542)](https://ibiblio.org/apollo/Shuttle/JSC-11542,%20Rev.D%20-%20Flight%20Procedures%20Handbook%20-%20Entry.pdf).
- `Expansion_Page_Graphics.md`, `Expansion_Interface_Design.md`, `Expansion_Flight_Recorder.md` §4.
