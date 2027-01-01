# Kerbal Controller Mk1 — Display Heritage Review (Design for Review)

**Document:** design review of the four 7" displays against the real Apollo, Space Shuttle and Orion cockpits  
**Version:** 0.4 (display rules decided; mission clock from the companion plugin)  
**Date:** 2027-01-01  
**Status:** For the owner's review; nothing here is built  

---

## 1. Scope and Method

The owner asked (2026-12-31) whether the Annunciator, Information Display 1, Information Display 2 and the Resource Display should borrow further graphical elements from the real Apollo, Space Shuttle and Orion cockpits. The Expansion Module's pages already do this: `Expansion_Page_Graphics.md` takes the Shuttle's digital windows, moving tapes, compass card and trajectory plots, and `Expansion_Interface_Design.md` takes the Apollo DSKY's PROG / VERB / NOUN and the Shuttle's OPS / SPEC / ITEM, FAULT SUMM and SYS SUMM.

**What the displays show today.** The review worked from the firmware's own host renders (`Software/Displays/tools/render_screen.py`), taken on 2026-12-31 from main:

- **Annunciator 3.12.0:** MainOrbit, MainReentry, MainLampTest and SOI.
- **Information Display unit 1:** SPACECRAFT, AIRCRAFT, ROVER and VEHICLE INFO.
- **Information Display unit 2:** PRE-LAUNCH, ASCENT, CIRCULARIZATION, ORBIT, MANEUVER, TARGET, DOCKING, NAVIGATION, POWERED DESCENT, RE-ENTRY, DE-ORBIT, ROVER MAP and the five autopilot consoles.
- **Resource Display:** bars, TTE, Detail, EVA and Select.

**What the real cockpits had.** One research catalogue per craft, built from primary documents downloaded and read for this review. Every fact carries its source and a confidence tag:

| Catalogue | Main sources | Result |
|---|---|---|
| `Display_Heritage_Apollo.md` (CM Block II and LM) | CSM and LM Apollo Operations Handbooks; TN D-8301; the Grumman LM Pilot's Handbook; MIT R-539 | 31 elements and 8 lighting rules. 30 facts confirmed, 14 corrected, 14 unconfirmed |
| `Display_Heritage_Shuttle.md` | Orbiter Displays Reference Guide OI-27; the GNC Displays and Controls FSSR; the Flight Procedures Handbooks for Entry, Ascent/Aborts and Approach/Landing; the Caution and Warning workbook; the Crew Software Interface workbook; SCOM OI-28/29; the MDU colour study NASA/CR-2003-212258 | About 60 elements. 35 confirmed, 19 corrected, 6 unconfirmed |
| `Display_Heritage_Orion.md` | NASA's Orion crew-systems pages; interviews with the JSC Rapid Prototyping Lab; NASA-STD-3001 Vol 2 Appendix F (the agency display standard) | About 45 elements, tagged flight-confirmed, prototype lab, standard, early study or unconfirmed. Orion's own format standard (MPCV 72242) is not public, and ntrs.nasa.gov could not be reached, so NTRS-only items rest on search extracts |

Each proposal below names the real element it comes from. **Small** means one screen and data the panel already has. **Medium** means a new drawing part or a little new data. **Large** means a new layout, or work in the master too. Proposals are numbered for the owner's answers.

## 2. What the Displays Already Share with the Real Cockpits

- **Annunciator.** The MASTER ALARM light with a tone over a matrix of red warning and amber caution legends follows both earlier vehicles:
  - The Apollo CM had a MASTER ALARM, a headset tone, and a caution and warning panel of 48 lamp positions, 33 of them used.
  - The Shuttle had a 5 × 8 matrix on panel F7: 38 named legends (18 red, 20 yellow) and 2 spares.
- **Information Display.**
  - The attitude indicator has a pitch ladder, roll scale and heading tape.
  - Vertical altitude, speed and g scales are on RE-ENTRY and POWERED DESCENT.
  - A horizontal-drift plot on POWERED DESCENT does the job of the LM's cross-pointer.
  - ASCENT plots altitude against downrange, in the spirit of the Shuttle's ASCENT TRAJ.
  - Compass cards are on NAVIGATION and ROVER.
- **Resource Display.** Vertical bar meters with reserve bugs, time to empty and a trend plot.

The palette is green live, amber caution and red limit, with grey labels on black.

## 3. Display Rules from the Real Cockpits

Several findings are not one screen's feature but rules the real cockpits applied everywhere. Adopting them as one standard across the four displays and the Expansion Module would give the most consistency for the least drawing. The NASA display standard (NASA-STD-3001 App. F) states most of them explicitly; the Shuttle and Apollo show them in use.

**Owner's decisions (2027-01-01):** R-1 to R-6 are **not adopted**, R-7 is **adopted** as revised below, and R-8 was decided on 2026-12-31. The reasons are in §9.

| # | Rule | From | What it means here | Effort |
|---|---|---|---|---|
| **R-1** (not adopted) | **Three alert classes, each with its own colour and sound.** Warning: red, MASTER ALARM and the alarm tone. Caution: amber, a caution tone, no MASTER ALARM. **Advisory: blue, a soft tone or none, never MASTER ALARM** | Shuttle C&W classes: class 2 is C&W with the tone and MASTER ALARM; class 3 is the alert with the **blue SM ALERT light** and its own tone. NASA-STD-3001 App. F: red warning, yellow caution, blue advisory. Apollo LM: LUNAR CONTACT lamps were blue | Good-news and for-information states (CONTACT on touchdown, O2 PRESENT, ORBIT STABLE) move out of the green and amber set into blue, so green keeps meaning "live / engaged" | Small (Annunciator colours and tones) |
| **R-2** (not adopted) | **Limit marks after a value.** `↑` above a limit and `↓` below one, in the value's alert colour; `H` / `L` off the sensor's range; `M` missing | Shuttle DPS status characters (one character right of the value, double overbright). NASA-STD-3001: yellow or red ▲▼ after an out-of-limit value | Shape as well as colour, so the meaning survives a colour-blind reader and a washed-out screen. On every value row and bar label with a threshold | Small per screen |
| **R-3** (not adopted) | **Stale data looks stale.** A value whose Simpit channel has stopped while the link is up dims to **grey** with an `M` after it (owner, 2026-12-31: cyan keeps its one meaning, target). Flight values blank; resource values keep the last reading | NASA-STD-3001 App. F: cyan for missing or stale data. Shuttle: `M` blanks the value on GNC pages and keeps the last value on SM pages. Apollo LM: a red power-fail lamp beside each tape meter **blinks when its input signal is lost** | A frozen attitude ball or fuel figure no longer looks valid | Medium (per-channel age) |
| **R-4** (not adopted) | **Flash rates, synchronised.** New warning 3 Hz at 50 %; new caution 0.8 Hz between bright and dim. The flashing stops at acknowledgement, and all panels flash in phase from one clock | NASA-STD-3001 App. F | The four panels pulse together instead of beating against each other | Small, plus a shared tick from the master |
| **R-5** (not adopted) | **Brightness hierarchy.** MASTER ALARM brightest; a lit tile at about a third of that; status chips dimmer still. With several tiles lit, each dims a little | Apollo LM lamp luminance: MASTER ALARM 150 ft-L; caution and warning lamps 30–60 ft-L with one lit, 12 ft-L with five lit; component cautions 8–18 ft-L | A screen with many faults stays readable, and MASTER ALARM stays the first thing seen | Small |
| **R-6** (not adopted) | **Hazard stripes on commands that cannot be undone.** A black-and-yellow diagonal border on touch buttons such as the autopilot consoles' EXEC and GRAVITY TURN arm | Apollo LM: yellow and black 45° stripes on emergency controls. NASA-STD-3001: hazard-tape border on irreversible commands | Marks the one tap that commits | Small |
| **R-7** (adopted) | **Mission time in one format, marked when estimated.** `T+h:mm:ss`, the flight recorder's format, with days as the game counts them (`T+2d 04:33:10`; a day is 6 h on the Kerbin calendar, 24 h on the Earth one, from plugin message 1a). A `~` before it while the time is the master's estimate, i.e. only without the companion plugin (`~T+1:02:03`) | NASA-STD-3001 App. F labels every time. Apollo mission timers lit a tuning-fork symbol when running on their backup oscillator | One clock reads the same on every screen, and an estimate says so | Small |
| **R-8** | **One colour vocabulary.** Agree the meaning of cyan and magenta once, across all five screens (below) | Shuttle MEDS: magenta for targets and the airplane symbol. NASA-STD-3001: magenta for procedure- and system-directed items. Expansion Module today: cyan target, magenta planned course | The same colour means the same thing everywhere | Small per screen, owner decides the rule |

**R-8, decided (owner, 2026-12-31): the Expansion Module's rule, with one meaning per colour.**

| Colour | Meaning |
|---|---|
| Green | Live, engaged |
| Cyan | Target or set value (bugs, commanded values) — nothing else |
| Magenta | Planned course or angle |
| Violet | Target vessel |
| Yellow | Own vessel symbol |
| Amber | Caution |
| Red | Warning, limit |
| Blue | Advisory, only where the Annunciator already uses it (O2 PRESENT, CONTACT); no new class (R-1 not adopted) |
| Grey | Labels |

The Information Display comes into line: Ap stops being cyan, and the aircraft heading bug becomes cyan. The NASA standard's cyan-for-stale rule was not taken, because it would give cyan two meanings here.

## 4. Proposals by Display

### 4.1 Annunciator

| # | Proposal | Real element | What it adds | Data | Effort |
|---|---|---|---|---|---|
| **AN-1** | **C&W memory.** A tile that lit and then cleared keeps an outline in its colour until reset. A MEMORY chip shows "lit now + lit since the last clear" on all tiles at once | Shuttle C&W: a trip is stored in memory; MEMORY READ on panel C3 lights the F7 matrix with "presently tripped + tripped since last clear", and CLEAR empties it | Catches the transient: a moment of HIGH G or HIGH TEMP in a busy phase is still visible afterwards | Own C&W word | Small |
| **AN-2** | **Fault message line and fault log.** One line on the vessel row with the newest alert and its time, e.g. `HIGH TEMP   000/00:12:40`. A tap opens a log, sorted with red first then by time. Each entry shows its onset time and **turns grey when it clears** instead of vanishing, with counts at the top (`W 2  C 3  NEW 1`) | Shuttle fault message line (line 25 of every DPS page: the source, the text, the time) and FAULT SUMM. Orion: a message list sortable with red warnings first (JSC RPL) | The order of events after a cascade, which the tiles alone cannot show | C&W transitions; mission time (§5) | Medium |
| **AN-3** | **Mission elapsed time** on the TIMEWARP row, in the R-7 format, with the warp factor kept at the right | Apollo CM mission timer on the main display console, and the Shuttle's MET | A clock for the whole flight, and the time base for AN-2 | Mission time (§5) | Small, after §5 |
| **AN-4** | **Talkbacks for in-between states.** The status chips get a third look: grey means the commanded state was achieved, black and white stripes mean in transit or not achieved (an autopilot PENDING, a refused engage), red means a fault | Apollo talkbacks (confirmed): grey for open or done, barber pole for closed or moving | "Asked for but not yet true" is no longer mistaken for "on" | What the master already pushes | Small |
| **AN-5** | **Phase-aware alarms.** During powered descent below 2 km, PROP LOW lights its tile but does not sound or flash MASTER ALARM. A blue CONTACT chip (R-1) lights at touchdown or splashdown and goes out at the next throttle-up | Apollo LM: the DES QTY low-level light came on at 5.6 % propellant (about 116 s of hover), with MASTER ALARM and the tone **deliberately inhibited** during the landing. LUNAR CONTACT lamps were blue | No alarm noise at the moment of most concentration, when the fuel figure is already in view (ID-9). Touchdown is confirmed in its own colour | Situation, altitude, throttle | Small |
| **AN-6** | **Auto-page on a warning.** A new red warning brings up the page that explains it on another display, once per event: PROP LOW and LOW ΔV → the Resource Display's DETAIL for that resource; HIGH TEMP → RE-ENTRY; IMPACT IMM → POWERED DESCENT; Pe LOW → ORBIT. A screen the pilot chose comes back after the reset, and the item that tripped is boxed while it shows | Orion: an alarm brings up the relevant system page automatically (NASA crew systems); electronic procedures put the cursor on the value in question | The numbers behind an alarm, in front of the pilot, without a button press | C&W bits (the master reads them); the master's screen commands | Large; needs the owner's rule against the manual latch |

### 4.2 Information Display 1 (vehicle)

| # | Proposal | Real element | What it adds | Data | Effort |
|---|---|---|---|---|---|
| **ID-1** | **Error needles and rate pointers on the SPACECRAFT attitude indicator.** Yellow fly-to needles (pitch on the right edge, yaw at the bottom) point to the active reference: the node when one is planned, else the target, else retrograde below 30 km. A caption names it (`NODE`, `TGT`, `RETR`). A HIGH / MED / LOW chip sets the scales: errors ±15 / 5 / 1°, rates ±10 / 5 / 1 °/s | Apollo FDAI: error needles ±5 or ±15°, rate needles ±1, 5 or 10 °/s (both confirmed). Shuttle ADI: **yellow rate pointers on blue scales** (roll above the ball, pitch right, yaw below) and yellow error needles, selectable HIGH / MED / LOW at 10 / 5 / 1 | Pointing for a burn or a docking without changing screen; today that needs MANEUVER's BRG / ELV | BRG and ELV for the node and target (already on the panel); rates from frame-to-frame attitude | Medium |
| **ID-2** | **Velocity vector and flare cues on AIRCRAFT.** A flight-path marker on the attitude indicator at the flight-path angle and drift, so the pilot sees where the aircraft is going, not where it points. With the aircraft autopilot engaged, a guidance diamond at its commanded attitude. Below 150 m radar altitude, two pairs of flare triangles rise toward the marker | Shuttle HUD (confirmed): a square flight-director marker becomes a circular velocity vector; a guidance diamond that flashes when pinned at the edge; two pairs of flare triangles; preflare from 2,000 ft | Landing an aircraft by the path, which is what the HUD was for | Pitch, heading, V.VRT and V.SRF (flight-path angle), track, radar altitude; the master's aircraft frame | Medium |
| **ID-3** | **Tapes with digital windows on AIRCRAFT.** An IAS tape left of the attitude indicator and an altitude tape right, each with its value in a window and the autopilot target as a cyan bug, in place of the right-hand value rows. Optionally an AOA tape with a green allowable band | Shuttle MEDS: the AMI and AVVI tapes beside the ADI; the AMI's alpha tape carries a green allowable-alpha band and a Max L/D diamond | The same instrument language as the Expansion Module's P81 and P82 | All present | Large (layout) |

### 4.3 Information Display 2 (mission phase)

| # | Proposal | Real element | What it adds | Data | Effort |
|---|---|---|---|---|---|
| **ID-4** | **PRESS TO ORBIT on ASCENT.** When the remaining ΔV covers the circularization burn at the current apoapsis (with a margin), the point is marked on the flown path and `PRESS TO ORBIT` shows under the plot; before that, `NO ORBIT` in amber | Shuttle ascent boundary calls (confirmed), in order: two-engine TAL, **Negative Return**, **Press to ATO**, then single-engine press to MECO | When the ascent is committed: from here an engine-out still leaves enough to make orbit | ΔV.TOT and the orbit (CIRCULARIZATION already works out the burn) | Small |
| **ID-5** | **Predictors and a cut-off scale on ASCENT.** A 20 s predictor circle ahead of the vessel, becoming 30 s and 60 s circles in the upper atmosphere. Pitch ticks on the ideal-turn line at 70 / 60 / 50 / 40°. A speed scale across the top with a `CO` tick at the target orbital speed and a triangle for the current speed | Shuttle ASCENT TRAJ (confirmed): TRAJ 1 has a 20 s predictor and pitch ticks at 70/60/50/40°; TRAJ 2 has 30 s and 60 s predictors, a cutoff mark and a g scale | Where the ascent is heading in the next minute, and how far from cut-off | Altitude, speed, vertical speed, acceleration (derived), pitch | Medium |
| **ID-6** | **Burn block on MANEUVER and CIRCULARIZATION.** One timer counts down to ignition and then up through the burn. ΔV-to-go counts down **through zero into negative** figures, so an overburn shows. `EXEC` flashes for the last 15 s before ignition | Shuttle ORBIT MNVR EXEC (TIG, ΔVTOT, TGO, VGO) and its CRT timer, which counts down to TIG then up. Apollo EMS ΔV counter (confirmed): counts from +14,000.0 down to −1,000.0 ft/s, so an overshoot reads negative | A burn read from one block: when, how long, and whether it overshot | Node ΔV and time, burn duration (already shown) | Small |
| **ID-7** | **Entry g trace on RE-ENTRY.** A second mode on the ENTR button: g against speed, traced right to left as speed falls, with sloping onset and offset guide lines; the trace starts at first measurable drag, lighting an `ENTRY` cue (Apollo's ".05 G"). **Alternative:** a round g dial with yellow and red limit ticks and altitude, vertical speed and g as digits in its centre | Apollo EMS scroll (confirmed): g against inertial velocity, 37,000 to 4,000 ft/s; solid onset and offset lines; a .05 G lamp starts the trace; the rule is that the trace never runs parallel to the nearest guide line. Orion entry display (prototype, from extracts): a g dial with a yellow limit at 10 g and a red one at 12 g, digits inside | The entry's severity and margin, as it happens. The Expansion Module's P22 already plots altitude against speed, so this complements it | G, V.SRF, ATMO state; altitude and vertical speed for the dial | Medium |
| **ID-8** | **Bingo, cross-pointer range and thrust on POWERED DESCENT.** `HOVER 1:12`, the time the stage could hover at local gravity (ΔV.STG ÷ g), with `BINGO` amber at 60 s and red at 30 s. The SURF DRIFT plot auto-ranges from ±20 to ±200 m/s and lights a green `X10` legend when it does. A T/W meter with a mark at 1.0 (hover), beside commanded and actual thrust as a pointer pair | Apollo LM (confirmed): the DES QTY low-level light at 5.6 % (about 116 s of hover) started the "60 seconds", "30 seconds" calls; the cross-pointer read ±20 ft/s or ±200 with a lit green X10; the T/W indicator in lunar g; the THRUST indicator showed commanded and actual side by side | The land-or-abort decision as a number on the landing screen; the drift plot readable at both high and low speeds; whether the engine gives what was asked | ΔV.STG; surface gravity (`body_params.h`); surface velocity; throttle and acceleration | Small (Bingo), Medium (the rest) |
| **ID-9** | **Docking alignment on DOCKING.** A standoff cross drawn ahead of the target port, offset by the angle between the two ports' axes, while the port's dot shows translation as today: cross on dot means aligned and on axis. Around them, a fixed grid and a bullseye whose apparent size grows as the range closes, with hold-point marks at 100 m and 10 m | Apollo docking target with its standoff cross seen through the COAS (not in the verified catalogue; well documented elsewhere). Orion, Artemis II: a docking camera image on the crew display with grid overlays (confirmed) | Separates the two errors of a docking, pointing (rotate) and offset (translate). Today NOS.OFF gives the angle only as a number | NOS.OFF, BRG, ELV, DIST (already on the screen) | Medium |
| **ID-10** | **Range against range rate on TARGET.** Closure rate against range (log scale) with a braking corridor shaded green, replacing the CLOSURE bar | Shuttle REL NAV (RNG, Ṙ) and the R against Ṙ rendezvous plots | Whether the approach is too fast for the range, at a glance; the same picture as the Expansion Module's P41 for builds without it | DIST, V.CLOSE | Medium |
| **ID-11** | **Course and glideslope deviation on NAVIGATION.** With the aircraft autopilot in NAV or GS: a yellow course-deviation bar with white dots across the compass card, and a glideslope pointer at its right edge | Shuttle HSI (confirmed): yellow course pointer and deviation bar, white deviation dots | Lining up a runway by eye, and seeing what NAV and GS are flying | The master's aircraft frame | Medium |
| **ID-12** | **Mission time in the title bar.** `MET 000/02:12` in the left corner when no autopilot annunciator is showing | Shuttle DPS pages carried the time on every page | A clock on both units without a screen of its own | Mission time (§5) | Small, after §5 |

### 4.4 Resource Display

| # | Proposal | Real element | What it adds | Data | Effort |
|---|---|---|---|---|---|
| **RD-1** | **Consumables ladder in TTE.** A horizontal bar per resource from now to its time to empty, on one logarithmic axis (1 min to 100 days), the soonest at the top, with a tick for the next event that matters (T+IGN, T+Ap) | Apollo 13's consumables tracking (time remaining against time needed) | Which resource runs out first, and whether before the next event | TTE (already worked out); T+IGN and T+Ap from the master | Medium |
| **RD-2** | **Normal bands and limits on the bars.** A thin green band beside each bar for its normal range and red ticks at its limits, as well as the reserve bug | Apollo CM fuel-cell meters with green normal-range bands; Shuttle MEDS subsystem meters with a green normal band and red limits (both confirmed) | Whether a level is normal, read from the shape, not from memory | The panel's thresholds | Small |
| **RD-3** | **Fuel / oxidizer balance.** For the current stage: LF and OX as two digital percentages with a centre unbalance needle (INC / DEC halves, a shaded normal band). It shows when the mixture drifts from the engine's ratio, which the PROP RATIO tile only flags | Apollo CM propellant utilization gauging (confirmed): twin quantities and an unbalance needle with INC / DEC halves | The cause behind PROP RATIO, and how far off it is | LF and OX (stage) | Small |
| **RD-4** | *Withdrawn: it applied R-2 and R-3, which were not adopted* | — | — | — | — |

### 4.5 Data from the Companion Plugin

The plugin (`KSP_Companion_Plugin.md`, GitHub #144) gives several proposals exact data where this review assumed an estimate:

| Proposal | Plugin message | What it gives |
|---|---|---|
| AN-2, AN-3, ID-12 | 1a Time | The mission clock and alert times, exact |
| AN-4 | 5 Vessel status | The real state of gear, panels, antennas and radiators for the talkback stripes |
| AN-5 | 5 Vessel status, 2 Propulsion | CONTACT from ground contact; the low-fuel rule with actual throttle |
| ID-1 | 2c Angular rates | The rate pointers, without differencing attitude |
| ID-4, ID-5 | 2 Propulsion, 2b Aerodynamics | Thrust and mass for PRESS TO ORBIT and the predictors; drag for the predictor circles |
| ID-7 | 2b Aerodynamics | Drag behind the entry g trace |
| ID-8 | 2 Propulsion, 3 Position, 3b Impact | T/W and the thrust pair exact; ground height where the vessel will land |
| ID-9 | 4d Docking alignment | The port axis errors and offsets the standoff cross needs |
| ID-10 | 4c Closest approach | Closest approach for the R against Ṙ plot |
| RD-1 | 1a Time, 1b SOI change | Game time for the ladder; the next SOI change as an event tick |

## 5. Mission Time

**Decided (owner, 2026-12-31): the master keeps the clock.** **Source (2027-01-01): the companion KSP plugin**, message 1a, which every display and the Expansion reads directly (`KSP_Companion_Plugin.md` §4.1, §7.2; GitHub #144). Without the plugin, the master's estimate (real time × warp) goes to the displays over I2C, marked `~` (R-7). The research that led there follows.

**Sources considered.**

| Source | Exact? | Survives a controller restart, save reload, revert, vessel switch | Cost |
|---|---|---|---|
| Estimate: real time × warp rate | No; drifts at warp changes | No | None |
| Estimate plus a log of each vessel's last MET (Expansion microSD) | No | Restart only; wrong after a reload or revert | Needs the Expansion fitted |
| **Companion KSP plugin** sending game time on its own Simpit channel | Yes | Yes | A small C# add-on to write, build and install |
| Change Simpit itself (fork or upstream pull request) | Yes | Yes | A fork tracks every Simpit release; upstream is on the Simpit team's schedule |

**Research on the companion plugin (2026-12-31)**, from the Simpit Revamped plugin source (tag v2.3.1 and the `develop` branch) and the Arduino library 2.4.0:

1. **Simpit makes a send event for every channel, used or not.** At start-up it creates `EventData<byte, object>` events named `toSerial0` to `toSerial254`, `onSerialReceived0`–`254` and `onSerialChannelForceSend0`–`254` (`KerbalSimpit.cs`, `initPorts`). KSP keeps named events in a global registry, and Simpit's own providers find theirs by name with `GameEvents.FindEvent<EventData<byte, object>>("toSerial" + id)`. Another add-on can find the same event the same way.
2. **Any channel a device subscribes to is sent.** A device's REGISTER message adds that port's `sendPacket` to `toSerial<id>` for whatever id it names, without checking it against Simpit's list, then fires `onSerialChannelForceSend<id>` so the provider can send at once (`registerCallback`). `sendPacket` sends a `byte[]` payload as is, **up to 32 bytes** (`KSPSerialPort.cs`, `MaxPayloadSize`).
3. **The device side is open too.** `registerChannel(byte)` takes any id, and the inbound handler hands every message type to the sketch's handler (`KerbalSimpit.cpp`).
4. **Free ids.** Simpit uses outbound ids up to 60 (`INTERSECTS_MESSAGE`); 61–254 are unused. A high id (e.g. 200) leaves room for Simpit's own growth.
5. **The game data exists.** `Planetarium.GetUniversalTime()` (UT), `Vessel.missionTime` and `Vessel.launchTime` (MET), and `Orbit.patchEndTransition` with `Orbit.EndUT` (when the vessel leaves the current SOI, which would also give T+SOI).
6. **Build.** KSP 1.12 add-ons are .NET Framework class libraries built against the game's own `Assembly-CSharp.dll` and `UnityEngine*.dll` from the player's install (`KSP_x64_Data/Managed`), which cannot be redistributed. Simpit's `BUILDING.md` builds with Visual Studio and a `KSPDIR` variable; the community's KSPBuildTools package does the same with `dotnet`.

**Proposed shape:** superseded by the plugin design (below).

**Risks.**
- The by-name events are how Simpit is built inside, not a published interface. They are the same in 2.3.1 and `develop`, but a future Simpit could change them; the fallback estimate covers that.
- No other mod was found that sends through Simpit this way, so this would be the first.
- The add-on cannot be built or run in this repository's tools: it needs the game's DLLs and KSP itself. It would be built and tested on the owner's PC.

**Design.** The plugin's full design, with every message the owner chose on 2027-01-01, is `KSP_Companion_Plugin.md` (for review).

**Version note.** The repository lists "Kerbal Simpit Revamped 2.4.0" (Hardware Reference §2). 2.4.0 is the Arduino library; the newest KSP 1 plugin release is **v2.3.1** (29 Sep 2023). This should be checked in the documentation consistency review.

## 6. Considered and Not Proposed

- **A DSKY or DPS text page on the Information Displays.** The Expansion Module owns that language. The Information Displays stay graphic.
- **A full 3D attitude ball** (Apollo's FDAI with its meridians and red gimbal-lock bands). Shading a 400 px sphere five times a second is heavy for the RA8876, and KSP has no gimbal lock to warn of. ID-1 brings the part that matters, the needles.
- **Unscaled trajectory plots.** The real ASCENT TRAJ had no numeric scale. The plots here keep their scales: a KSP pilot has no trained eye for the nominal line.
- **The Shuttle's ACK (night) mode,** which keeps the tiles dark until MASTER ALARM is held. The Annunciator's tiles are its main job.
- **Orion's cursor control devices and display edge keys.** They let the crew work the displays under g without reaching the screens; the touchscreens, sidebars and panel buttons already do that here.
- **Real page names and symbols as such** (ADI, AMI, AVVI, HSI as labels). As with the Expansion Module, the ideas are taken and the panels keep their own names.

## 7. Checks Before Building

1. ~~R-3~~: not needed (R-3 not adopted).
2. **ID-2 and ID-11:** that the master's aircraft frame carries the commanded attitude, the NAV course and the GS angle to the Information Display. ACFTAP shows the targets, so it is likely.
3. **AN-6:** the rule against the manual latch (`contextSwitchAllowed()`): an auto-page that overrides a screen the pilot chose must give it back after the reset.
4. ~~R-1 and R-4~~: not needed (neither adopted).

## 8. Recommended Order

1. **Small, on one panel each:** ID-8's Bingo, ID-4 (PRESS TO ORBIT), ID-6 (burn block), AN-1 (C&W memory), AN-4 (talkbacks), AN-5 (phase-aware alarms), RD-2 (normal bands).
2. **Decided:** the colour vocabulary (R-8), the rules (R-1 to R-7) and the mission clock (§5). AN-2, AN-3 and ID-12 wait on step 1 of the companion plugin for their clock.
3. **The highest piloting value:** ID-1 (needles), ID-9 (docking alignment), ID-2 (velocity vector).

Mockups over the host renders can be drawn for any proposal before it is built, as was done for the Expansion Module's pages.

## 9. Owner's Answers

| Date | Item | Answer |
|---|---|---|
| 2026-12-31 | R-8 colour vocabulary | The Expansion Module's rule, with cyan for target and set values only; stale data is grey with an `M` |
| 2026-12-31 | §5 who keeps the clock | The master |
| 2026-12-31 | §5 time source | Research the companion plugin before deciding |
| 2027-01-01 | §5 time source | The companion plugin (`KSP_Companion_Plugin.md`, #144); the master's estimate without it |
| 2027-01-01 | R-1 | Not adopted: the Annunciator keeps its colours and its sounds as they are |
| 2027-01-01 | R-2 | Not adopted: the direction is plain from the label or the sign; off-scale markers are already dimmed (InfoDisp 1.0.7); cells would need widening |
| 2027-01-01 | R-3 | Not adopted: Simpit sends a channel only when it changes (`GenericProvider.cs`), so a quiet channel is normal; link loss and missing data are already shown. RD-4 withdrawn |
| 2027-01-01 | R-4 | Not adopted: the Annunciator stays steady; the Resource Display keeps its own 2 Hz, 3 s flash |
| 2027-01-01 | R-5 | Not adopted: MASTER ALARM's size and place already make it dominant; the backlight levels cover night use |
| 2027-01-01 | R-6 | Not adopted: ABORT and STAGE already have hardware arming switches; every touch command can be undone |
| 2027-01-01 | R-7 | Adopted: `T+h:mm:ss` with days by the game's calendar, `~` while estimated |

## 10. References

The three catalogues (`Display_Heritage_Apollo.md`, `Display_Heritage_Shuttle.md`, `Display_Heritage_Orion.md`) list every source with its URL. The main ones:

- Apollo Operations Handbook, CSM Block II, Vol. 1, and LM-10 and subsequent, Vol. 1 (www.ibiblio.org/apollo).
- Orbiter Displays Reference Guide, OI-27; STS 83-0020 Displays and Controls; JSC-11542, JSC-10559 and JSC-23266 Flight Procedures Handbooks; TD402B Caution and Warning; Shuttle Crew Operations Manual OI-28/29 (www.ibiblio.org/apollo/Shuttle).
- NASA, [Crew Systems](https://www.nasa.gov/reference/crew-systems/); NASA-STD-3001 Vol. 2, Appendix F (display standard).
- Kerbal Simpit Revamped plugin source, github.com/Simpit-team/KerbalSimpitRevamped (tag v2.3.1, branch `develop`); Arduino library 2.4.0, github.com/Simpit-team/KerbalSimpitRevamped-Arduino.
- KSP API reference, anatid.github.io/XML-Documentation-for-the-KSP-API; KSPBuildTools, github.com/KSPModdingLibs/KSPBuildTools.
- `Expansion_Page_Graphics.md`, `Expansion_Interface_Design.md`, `Expansion_Flight_Recorder.md` §4.
