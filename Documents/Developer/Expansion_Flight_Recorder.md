# Kerbal Controller Mk1 — Expansion Flight Recorder (Design)

**Document:** design for expansion spec item E-43  
**Version:** 0.4 (as built in expansion firmware 0.8.0)  
**Date:** 2026-12-27  
**Status:** Built (expansion 0.8.0); the bench checks to come (README bench check 10)  

---

## 1. Scope and Decisions

The Expansion Module records each flight: its peaks, its events and a sampled track of the telemetry, on the microSD card it already carries for the display's assets (spec §8.1). Nothing here flies the vessel, so it runs on the expansion (spec §4.5). The owner's decisions (2026-12-26):

| # | Decision |
|---|---|
| R1 | **Summary, events and track**: peaks and phase figures, an event log, and the telemetry sampled once a second, five times a second in the busy phases (§5) |
| R2 | **Views:** SUMMARY, EVENTS, GRAPHS and PROFILES on the page (§2). No list of past flights on the page: the page shows the flight in progress, or the last one |
| R3 | **Launch to recovery** (§3): automatic, no start or stop key |
| R4 | **Console dump** (§7): flights come off the expansion as CSV over the USB console. No hardware change |

**It needs no change to the master.** The expansion has its own Simpit link and already receives every autopilot status frame, so it sees autopilot engages and disconnects with their reasons. It adds seven Simpit channels (§8).

---

## 2. Page P02 RECORDER

P02 is an expansion program, listed after P01 CHECKLIST. The title is the vessel's name; under it `REC  T+01:12:40` (red REC) while recording, or `LAST FLIGHT  ENDED (RECOVERED)` in grey. **PAGE** steps through the four views. Values are computed rows like the other programs (RK_DATA): PRO does nothing, digits are OPR ERR.

**SUMMARY.** One row per figure, scrolling:

| Row | Shows |
|---|---|
| DURATION | Mission time (estimated, §4) and real time |
| MAX ALT | Highest altitude, and the body |
| MAX SPEED | Highest surface speed in the atmosphere; highest orbital speed |
| MAX MACH | Highest Mach |
| MAX G | Highest g, and when |
| MAX Q | Highest dynamic pressure (kPa), with the altitude and speed it came at |
| MAX HEAT | Highest part temperature, as a % of its limit |
| INSERTION | Ap and Pe when the vessel first reached orbit |
| dV USED | Total Δv used, and per phase (ASCENT, ORBIT, TRANSFER, DESCENT) |
| STAGES | Stagings counted (§6) |
| BODIES | SOIs visited, in order |
| TOUCHDOWN | The last touchdown: vertical speed, horizontal speed, peak g |
| PHASE TIMES | Time in each phase |

**EVENTS.** The event log as a scrolling list, newest at the bottom, one per row: `T+02:41  STAGE 3`, `T+03:55  MAX Q 28.4 kPa`, `T+06:10  ASCENT A/P OFF  MECO`, `T+06:12  ORBIT  Ap 82 km  Pe 74 km`. The encoder scrolls; the list follows the newest event until scrolled back.

**GRAPHS.** One quantity against mission time for the whole flight, auto-scaled, with the events as ticks along the time axis. ENC push switches between the whole flight and the last 10 minutes. The encoder chooses the graph (owner, 2026-12-26: vertical speed and heat added; then Mach, pitch and fuel):

| Graph | Lines |
|---|---|
| ALTITUDE | Altitude above sea level; radar altitude below 5 km, dashed |
| SPEED | Surface speed and orbital speed |
| VERT SPEED | Vertical speed, with a zero line |
| Ap / Pe | Apoapsis and periapsis, with the atmosphere's top |
| MACH | Mach, with a line at 1 |
| PITCH | Pitch above the horizon; while the ascent autopilot is engaged, its commanded pitch (`cmdPitch`, the sixth float of the ascent status frame 0xA5, `Ascent_Autopilot_Interface.md`) in cyan beside it |
| g | g load |
| Q | Dynamic pressure, kPa |
| HEAT | The hottest part as a % of its limit, with a line at 100 |
| FUEL | Liquid fuel, oxidiser, solid fuel, monopropellant and electric charge, each as % of the vessel's capacity; a resource the vessel lacks is not drawn |
| Δv | Stage and total Δv |

**PROFILES.** One quantity against another, for one phase of the flight, each kept for the last time that phase happened (owner, 2026-12-26). The encoder chooses the profile; a profile not yet flown says `NOT FLOWN`.

| Profile | X | Y | Recorded |
|---|---|---|---|
| ASCENT | Downrange distance (§5a) | Altitude | From leaving the ground until ORBITING, or until the vertical speed has been negative for 10 s (a sub-orbital hop). A new liftoff starts a new one. Events marked on the curve (STAGE, MAX Q, ATMO EXIT) |
| ALT / SPEED | Surface speed | Altitude | The whole flight while in an atmosphere, or below 20 km on an airless body. Climbing in white, descending in amber, so an ascent and its return are told apart; a plane's climb, cruise and approach show as one loop |
| LANDING | Radar altitude, 0–5 km (rescaled to the approach) | Vertical speed | From descending through 5 km radar altitude until touchdown; a wave-off and a new approach start a new one. A reference curve shows the speed from which a stop at 1 g of the body's surface gravity just reaches zero at the ground (v² = 2 g h): below it a harder burn is needed. The touchdown's speed is marked |
| RE-ENTRY | Altitude | Heat % (left scale) and g (right scale) | From entering an atmosphere faster than 1,000 m/s until slower than 250 m/s, or touchdown. Altitude runs from the atmosphere's top on the left down to the ground |
| TOUCHDOWN | Time, −20 s to +2 s | Vertical speed, horizontal speed, g | The last touchdown: the 20 s before it, kept in a running window, and the 2 s after. Its three figures (vertical and horizontal speed, peak g) as on SUMMARY |

The graphs and profiles are drawn from copies held in RAM (§5), not read back from the card.

---

## 3. A Flight's Span (R3)

- **Starts** when the vessel leaves the pad or runway (situation pre-launch or landed → flying or sub-orbital, with a non-zero vertical speed), or when a vessel already in flight is first seen in a flight scene.
- **Continues** across warp, across a switch to another vessel and back within 60 s, and across an EVA from it and back.
- **Ends** on leaving the flight scene (the end reason is RECOVERED if the vessel was landed or splashed, else SCENE EXIT), on a vessel change that is not undone within 60 s (VESSEL CHANGE), or on the Simpit link dropping while the flight is on (LOST). Simpit gives no "recovered" or "destroyed" event; the reason is the best the expansion can tell.
- **EVA:** a vessel of another name with FLIGHT_STATUS's EVA flag is the crew member: `EVA  name` is logged and the rows pause until the vessel is back (`EVA END`); it does not count as a switch.
- **One flight at a time:** a switch to another vessel already in flight ends the first after 60 s and starts one for the second.

---

## 4. Time

Simpit sends no game time. The recorder keeps real time (`millis`), the warp index from FLIGHT_STATUS, and a **mission time** estimated by adding up real time × the warp rate: on rails 1, 5, 10, 50, 100, 1,000, 10,000, 100,000; physics warp 1, 2, 3, 4 while FLIGHT_STATUS's physics-warp flag is set. Times across long warps are therefore approximate; times within a burn, a launch or a landing are as good as real time. Each track row carries both times and the warp index, so a later tool can do better.

The Teensy's real-time clock gives the date and time of day in the flight's header if it has been set (it is set from the PC by the Teensy loader, and kept only with a coin cell); otherwise the header says unknown.

---

## 5. The Track

**Rate:** five rows a second throughout (owner, 2026-12-26), so there are no busy-phase rules. On rails warp, five rows each real second, which can be many game minutes apart.

**Columns (CSV):** `t_mission, t_real, warp, situation, soi, alt, radar, v_srf, v_orb, v_vert, ias, mach, g, q, heat_pct, ap, pe, inc, ecc, stage_dv, total_dv, heading, pitch, roll, cmd_pitch, downrange, lf_pct, ox_pct, sf_pct, mono_pct, ec_pct, ap_flags`; `cmd_pitch` empty while the ascent autopilot is not engaged; a resource the vessel lacks empty; `ap_flags` the summary frame's flag bytes (ascent, aircraft, rover, orbital, landing) as hex.

About 240 bytes a row: some 4.3 MB per hour. A 1 GB card holds over 200 hours.

**In RAM for GRAPHS:** each line keeps 512 min/max pairs over the flight; when full, neighbours are merged and the time per pair doubles. Twenty lines (altitude and radar, surface, orbital and vertical speed, Ap and Pe, Mach, pitch and commanded pitch, g, q, heat, the five resources, stage and total Δv) at 4 KB: about 84 KB with the times. The last 10 minutes are a separate ring of 300 pairs of ten rows each (about 49 KB), shown with ENC push.

**In RAM for PROFILES:** each keeps up to 512 points (X, Y, and for RE-ENTRY a second Y, and a flag byte for climbing or an event); when full, every other point is dropped and points are taken half as often, so a long phase still fits. About 42 KB for the five (TOUCHDOWN is filled from a 100-row ring of the last 20 s, then 10 rows after).

Some 200 KB in all with the 200 events and the 16 KB write buffer, in the Teensy's second RAM bank (`DMAMEM`), which the expansion barely uses.

### 5a. Downrange

Simpit sends no latitude or longitude. Downrange is worked out from the surface velocity: its horizontal part (√(v_srf² − v_vert²)) along the surface velocity's heading, added up each 200 ms row into an east and a north distance from the liftoff point; downrange is the distance from there. It is good over an ascent of a few minutes, with no warp; over a long flight it drifts, which is why there is no ground-track map. It resets at each liftoff.

---

## 6. Events and Peaks

| Event | Detected from |
|---|---|
| LAUNCH | The start of a flight (§3) |
| STAGE n | FLIGHT_STATUS's current stage going down (built 0.8.0; the Δv heuristic of 0.3 was not needed) |
| EVA / EVA END | A crew member out and back (§3) |
| MAX Q | Q falls below 80 % of its peak after passing 5 kPa: logged once, with the peak's value, altitude and speed |
| ATMO EXIT / ENTRY | Altitude crossing the atmosphere's top |
| SITUATION | Flying, sub-orbital, orbiting, escaping, landed, splashed: each change |
| ORBIT | The first ORBITING: Ap and Pe |
| LIFTOFF | Leaving LANDED, SPLASHED or PRELAUNCH after the first time (LAUNCH is the first): starts a new ASCENT profile |
| SOI | Each SOI change, with the new body |
| A/P | Each autopilot mode engaging or disengaging, from the status frames; a disconnect with its reason (STICK, A/P INHIB, ENG SAFE, …) |
| BURN | P30's burn phases: ignition, cut-off with the Δv remaining |
| TOUCHDOWN | Landed or splashed: the vertical and horizontal speed in the last half second before, and the peak g within a second |
| MARK | The expansion's MARK key on P91 (the rover marks of E-22) |
| END | The end of the flight, with its reason |

Peaks (§2 SUMMARY) are kept live and written with the summary.

---

## 7. Storage and the Console (R4)

**Files on the card:** `/FLIGHTS/INDEX.CSV` (one line per flight: number, vessel, date, mission and real duration, end reason), and a folder per flight, `/FLIGHTS/0042/`, with `SUMMARY.TXT` (key = value), `EVENTS.CSV` and `TRACK.CSV`.

**Writing without stalling the keys:** rows and events go into a RAM ring buffer (16 KB) and are written from `loop()` in pieces of at most 512 bytes, one piece per loop; the files are flushed every 5 s and on each event. The summary is rewritten every 30 s and at the end, so a power cut loses at most a few seconds of track and half a minute of peaks. The card is shared with the display's assets; the single-threaded loop keeps their reads and the recorder's writes apart.

**Room** (owner, 2026-12-26: delete the oldest): when the card has less than 64 MB free, the oldest flights are deleted, one at a time, before a new one starts. No card shows `NO CARD`; a card with nothing left to delete and still too full shows `CARD FULL`; a card that fails a write shows `CARD FAILED`. In each case only the RAM copy (the graphs and the summary of the flight in progress) is kept.

**Console commands** (the USB console, Serial):

| Command | Does |
|---|---|
| `flights` | Lists the index |
| `flight N summary` / `events` / `track` | Prints that file between `--- BEGIN` and `--- END` lines, to be saved on the PC |
| `flight N delete` | Deletes a flight |

A small host script in `tools/` (part of the build) saves a dump to files.

---

## 8. Changes and Versions

| Where | Change |
|---|---|
| KCMk1_Expansion (0.8.0, after the checklists' 0.7.0) | `recorder.*`: flight span, mission time, peaks, events, the track, the RAM graph copy, the card's files and the ring buffer; P02 in `dsky.cpp` (four views, PAGE); the graphs and profiles in `screen.cpp`; the console commands; Simpit channels ATMO_CONDITIONS (air density for Q), TEMP_LIMIT (heat %), and LF, OX, SF, MONO and ELECTRIC (whole vessel, for FUEL) in `simpit_link.cpp`, 23 channels in all |
| Master, I2C spec | No change |
| Host tools | An SD stand-in (files in a temporary folder) for the selftest; `tools/recorder_dump.py` |
| Selftest | A scripted launch, orbit and landing through the Simpit stand-in: start and end and their reasons, each graph's lines and each profile's span (ASCENT ending in orbit and in a hop, a second liftoff, a wave-off on LANDING, RE-ENTRY's speeds), downrange against a straight-line ascent worked in the test, FUEL without a resource, a vessel switch and back within 60 s, the peaks, MAX Q, a staging, touchdown figures, A/P engage and disconnect events, the track's rate changes, mission time under warp, the files and index, the ring buffer under a slow card, oldest-flight deletion, no card |
| Expansion spec | §4.7 points here; E-43 to Design, then Built (0.23) |

---

## 9. The Owner's Answers (2026-12-26)

1. **Track rate:** five rows a second throughout (§5).
2. **Graphs:** vertical speed and heat added, eight quantities (§2). Then (0.3) Mach, pitch with the ascent autopilot's commanded pitch, and fuel; and the PROFILES view: ASCENT, ALT / SPEED, LANDING, RE-ENTRY and TOUCHDOWN. Ground track and orbit sketch left out: Simpit gives no position or orbit picture good enough for them.
3. **Card full:** the oldest flights are deleted to keep 64 MB free (§7).

No questions are left open in this design.
