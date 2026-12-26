# Kerbal Controller Mk1 — Expansion Flight Recorder (Design)

**Document:** design for expansion spec item E-43  
**Version:** 0.2 (Draft; the owner's answers of 2026-12-26 folded in)
**Date:** 2026-12-26  
**Status:** Design only; nothing built  

---

## 1. Scope and Decisions

The Expansion Module records each flight: its peaks, its events and a sampled track of the telemetry, on the microSD card it already carries for the display's assets (spec §8.1). Nothing here flies the vessel, so it runs on the expansion (spec §4.5). The owner's decisions (2026-12-26):

| # | Decision |
|---|---|
| R1 | **Summary, events and track**: peaks and phase figures, an event log, and the telemetry sampled once a second, five times a second in the busy phases (§5) |
| R2 | **Views:** SUMMARY, EVENTS and GRAPHS on the page (§2). No list of past flights on the page: the page shows the flight in progress, or the last one |
| R3 | **Launch to recovery** (§3): automatic, no start or stop key |
| R4 | **Console dump** (§7): flights come off the expansion as CSV over the USB console. No hardware change |

**It needs no change to the master.** The expansion has its own Simpit link and already receives every autopilot status frame, so it sees autopilot engages and disconnects with their reasons. It adds two Simpit channels (§8).

---

## 2. Page P02 RECORDER

P02 is an expansion program, listed after P01 CHECKLIST. The title is the vessel's name; under it `REC  T+01:12:40` (red REC) while recording, or `LAST FLIGHT  ENDED (RECOVERED)` in grey. **PAGE** steps through the three views. Values are computed rows like the other programs (RK_DATA): PRO does nothing, digits are OPR ERR.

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

**GRAPHS.** One quantity against mission time for the whole flight, auto-scaled, with the events as ticks along the time axis. The encoder chooses the quantity: ALTITUDE, SPEED, VERT SPEED, Ap / Pe, g, Q, HEAT, Δv (owner, 2026-12-26: vertical speed and heat added). ENC push switches between the whole flight and the last 10 minutes. The graph is drawn from a decimated copy held in RAM (§5), not read back from the card.

---

## 3. A Flight's Span (R3)

- **Starts** when the vessel leaves the pad or runway (situation pre-launch or landed → flying or sub-orbital, with a non-zero vertical speed), or when a vessel already in flight is first seen in a flight scene.
- **Continues** across warp, across a switch to another vessel and back within 60 s, and across an EVA from it and back.
- **Ends** on leaving the flight scene (the end reason is RECOVERED if the vessel was landed or splashed, else SCENE EXIT), on a vessel change that is not undone within 60 s (VESSEL CHANGE), or on Simpit losing the vessel while not landed (LOST, as when it is destroyed). Simpit gives no "recovered" or "destroyed" event; the reason is the best the expansion can tell.
- **One flight at a time:** a switch to another vessel already in flight ends the first after 60 s and starts one for the second.

---

## 4. Time

Simpit sends no game time. The recorder keeps real time (`millis`), the warp index from FLIGHT_STATUS, and a **mission time** estimated by adding up real time × the warp rate: on rails 1, 5, 10, 50, 100, 1,000, 10,000, 100,000; physics warp 1, 2, 3, 4 while in the atmosphere or below 10 km radar altitude. Times across long warps are therefore approximate; times within a burn, a launch or a landing are as good as real time. Each track row carries both times and the warp index, so a later tool can do better.

The Teensy's real-time clock gives the date and time of day in the flight's header if it has been set (it is set from the PC by the Teensy loader, and kept only with a coin cell); otherwise the header says unknown.

---

## 5. The Track

**Rate:** five rows a second throughout (owner, 2026-12-26), so there are no busy-phase rules. On rails warp, five rows each real second, which can be many game minutes apart.

**Columns (CSV):** `t_mission, t_real, warp, situation, soi, alt, radar, v_srf, v_orb, v_vert, ias, mach, g, q, heat_pct, ap, pe, inc, ecc, stage_dv, total_dv, heading, pitch, roll, ap_flags`; `ap_flags` the summary frame's flag bytes (ascent, aircraft, rover, orbital, landing) as hex.

About 200 bytes a row: some 3.6 MB per hour. A 1 GB card holds over 250 hours.

**In RAM for GRAPHS:** each quantity keeps 512 min/max pairs over the flight; when full, neighbours are merged and the time per pair doubles. Some 33 KB for eight quantities, the same for the last-10-minutes window.

---

## 6. Events and Peaks

| Event | Detected from |
|---|---|
| LAUNCH | The start of a flight (§3) |
| STAGE n | The stage's Δv or burn time jumps up while the total Δv does not rise (Simpit sends no stage number). A heuristic, to be checked on the bench; an empty decoupler stage may not show |
| MAX Q | Q falls below 80 % of its peak after passing 5 kPa: logged once, with the peak's value, altitude and speed |
| ATMO EXIT / ENTRY | Altitude crossing the atmosphere's top |
| SITUATION | Flying, sub-orbital, orbiting, escaping, landed, splashed: each change |
| ORBIT | The first ORBITING: Ap and Pe |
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

**Room** (owner, 2026-12-26: delete the oldest): when the card has less than 64 MB free, the oldest flights are deleted, one at a time, before a new one starts. No card, or a full card with nothing left to delete: the page shows `NO CARD` and only the RAM copy (the graphs and the summary of the flight in progress) is kept.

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
| KCMk1_Expansion (0.8.0, after the checklists' 0.7.0) | `recorder.*`: flight span, mission time, peaks, events, the track, the RAM graph copy, the card's files and the ring buffer; P02 in `dsky.cpp` (three views, PAGE); the graphs in `screen.cpp`; the console commands; Simpit channels ATMO_CONDITIONS (air density for Q) and TEMP_LIMIT (heat %) in `simpit_link.cpp` |
| Master, I2C spec | No change |
| Host tools | An SD stand-in (files in a temporary folder) for the selftest; `tools/recorder_dump.py` |
| Selftest | A scripted launch, orbit and landing through the Simpit stand-in: start and end and their reasons, a vessel switch and back within 60 s, the peaks, MAX Q, a staging, touchdown figures, A/P engage and disconnect events, the track's rate changes, mission time under warp, the files and index, the ring buffer under a slow card, oldest-flight deletion, no card |
| Expansion spec | §4.7 points here; E-43 to Design |

---

## 9. The Owner's Answers (2026-12-26)

1. **Track rate:** five rows a second throughout (§5).
2. **Graphs:** vertical speed and heat added, eight quantities (§2).
3. **Card full:** the oldest flights are deleted to keep 64 MB free (§7).

No questions are left open in this design.
