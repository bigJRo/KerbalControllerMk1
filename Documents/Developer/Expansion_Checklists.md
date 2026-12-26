# Kerbal Controller Mk1 — Expansion Checklists (Design)

**Document:** design for expansion spec item E-42  
**Version:** 0.2 (Draft, for the owner's review)  
**Date:** 2026-12-26  
**Status:** Design only; nothing built  

---

## 1. Scope and Decisions

A checklist page on the Expansion Module shows the **Craft Configuration Checklists of the Technical Information Manual (KSC-MAN-0117, chapter 9)** and ticks off each item the controller can sense. The manual is the reference: the expansion carries its 35 lists as written, item for item, and adds nothing of its own (owner, 2026-12-26).

The owner's decisions (2026-12-26, Expansion_Module_Spec.md §4.7):

| # | Decision |
|---|---|
| C1 | **Fixed lists**, the manual's chapter 9 (§3). PRO marks an item not applicable (N/A), remembered per vessel. No list editing on the expansion: a list changes when the manual does (§8) |
| C2 | **Shown only when asked:** the pilot opens P01 and picks a list. Nothing suggests a list from the flight phase |
| C3 | **No link to the event sequencer** (E-40) |
| C4 | **Cautions on the expansion only** (§6) |
| C5 | **The manual is the reference point** for the lists and their items |

A checklist informs; it never blocks or changes a command. It runs on the expansion; the master's part is the panel-state frame (§7).

*Changes from 0.1:* the nine lists of the expansion's own are replaced by the manual's 35; the telemetry items of 0.1 (Pe against the atmosphere, Δv estimates, target range) are dropped, as the manual's lists are configurations of the panel; the panel-state frame grows to carry everything the manual's items name; the gear caution's height follows the manual (200 m).

---

## 2. Page P01 CHECKLIST

**The index.** One row per list, in the manual's order (it scrolls: 35 rows):

| Column | Shows |
|---|---|
| N | N01 … N35 |
| NAME | The list's short name (§3) |
| STATE | `DONE` (green) when every checked item is done or N/A; else `n OPEN` |
| RANGE | The manual's section and the phase it follows: `9.4  after ORBIT INSERTION` |

PRO or ENTR opens the list. NOUN nn picks a row as on any page.

**A list.** The title is the list's short name, the line under it `9.4  12 OF 16 DONE`. One row per item, in the manual's order, with its own column layout (wider than the autopilot pages'):

| Column | Shows | Example |
|---|---|---|
| N | N01 … | N03 |
| LOC | The manual's location code | B2 VEH |
| CONTROL | The control, as the manual names it (up to 18 characters) | SOLAR ARRAY |
| WANTED | The position the manual gives | ON |
| NOW | What the controller senses | OFF |
| STATE | `DONE` (green fill), `OPEN` (white outline), `AS REQ` (grey, a bracketed position), `CHECK` (an item the controller cannot sense, open), `TICKED` (one ticked by hand), `N/A` (grey) | OPEN |

Items carried from the previous phase (the manual's √) are shown like the rest; a small grey `PREV` beside the LOC tells them from the items the phase changes (☐).

**Keys** (the common keys of spec §7.6.3 move the highlight):

| Key | On a list |
|---|---|
| PRO | An item the controller cannot sense: tick or untick. A sensed item that is open: mark N/A. An N/A item: clear N/A |
| PAGE | Back to the index |
| ENTR | On the last row, RESET LIST: clears the hand ticks and every N/A of this list for this vessel |
| digits, +/−, HOLD, MARK | Nothing (OPR ERR for digits) |

**What lasts:** hand ticks in RAM until RESET LIST, a vessel change or leaving the flight scene; N/A marks in EEPROM per vessel (§5); sensed items worked out afresh every 250 ms, so a done item opens again if it is undone.

---

## 3. The Lists

The manual's chapter 9, 35 lists, 577 rows. Short names are the expansion's (14 characters for the NAME column); everything else is the manual's.

| § | Manual title | Short name | Follows | Rows |
|---|---|---|---|:-:|
| 9.1 | Baseline | BASELINE | — | 46 |
| 9.2 | Liftoff | LIFTOFF | Baseline | 8 |
| 9.3 | Orbit Insertion | ORBIT INSERT | Liftoff | 10 |
| 9.4 | Orbit | ORBIT | Orbit Insertion | 16 |
| 9.5 | Rendezvous & Docking | RNDZ & DOCK | Orbit | 19 |
| 9.6 | Undocking | UNDOCK | Rendezvous & Docking | 18 |
| 9.7 | Maneuver Burn | MNVR BURN | Orbit | 16 |
| 9.8 | Descent Burn | DESCENT BURN | Orbit | 20 |
| 9.9 | Powered Descent & Landing | PWR DESCENT | Descent Burn | 19 |
| 9.10 | Airless Body Landing | AIRLESS LAND | — | 19 |
| 9.11 | Landed | LANDED | Powered Descent & Landing | 24 |
| 9.12 | EVA | EVA | — | 19 |
| 9.13 | Rover Driving | ROVER DRIVE | Baseline | 19 |
| 9.14 | Rover Stationary | ROVER STOP | Rover Driving | 21 |
| 9.15 | Re-Entry | RE-ENTRY | Orbit | 18 |
| 9.16 | Unpowered Atmosphere Descent | UNPWR DESCENT | Re-Entry | 14 |
| 9.17 | Aircraft Pre-Flight Startup | ACFT STARTUP | Baseline | 14 |
| 9.18 | Aircraft Take Off | ACFT TAKEOFF | Aircraft Pre-Flight Startup | 16 |
| 9.19 | Aircraft Flight | ACFT FLIGHT | Aircraft Take Off | 14 |
| 9.20 | Aircraft Landing | ACFT LANDING | Aircraft Flight | 15 |
| 9.21 | Shuttle Launch | SHTL LAUNCH | Baseline | 9 |
| 9.22 | Shuttle Orbital Insertion | SHTL INSERT | Shuttle Launch | 12 |
| 9.23 | Shuttle Orbital | SHTL ORBIT | Shuttle Orbital Insertion | 15 |
| 9.24 | Shuttle De-Orbit Burn | SHTL DEORBIT | Shuttle Orbital | 14 |
| 9.25 | Shuttle Re-Entry | SHTL RE-ENTRY | Shuttle De-Orbit Burn | 12 |
| 9.26 | Shuttle Glide & Landing | SHTL LANDING | Shuttle Re-Entry | 15 |
| 9.27 | SSTO Pre-Flight Startup | SSTO STARTUP | Baseline | 14 |
| 9.28 | SSTO Take Off | SSTO TAKEOFF | SSTO Pre-Flight Startup | 16 |
| 9.29 | SSTO Flight | SSTO FLIGHT | SSTO Take Off | 15 |
| 9.30 | SSTO Hypersonic Transition | SSTO HYPERSONIC | SSTO Flight | 14 |
| 9.31 | SSTO Orbital Insertion | SSTO INSERT | SSTO Hypersonic Transition | 12 |
| 9.32 | SSTO Orbit | SSTO ORBIT | SSTO Orbital Insertion | 14 |
| 9.33 | SSTO De-Orbit Burn | SSTO DEORBIT | SSTO Orbit | 15 |
| 9.34 | SSTO Re-Entry | SSTO RE-ENTRY | SSTO De-Orbit Burn | 15 |
| 9.35 | SSTO Landing | SSTO LANDING | SSTO Re-Entry | 20 |

Each row is the manual's `location code, control – position, ☐ or √`. A position in brackets (`[ENAB]`, `[ON]`, `[5 MIN]`) is *as required*: shown, never counted as open (`AS REQ`, or `DONE` if it matches). A position of `—` or `[As required]` is not checked. A conditional position is checked as written: `GEAR – UP (DOWN below 200 m)` wants UP above 200 m radar altitude and DOWN below. A position with alternatives is met by either: `CTRL GRP – 1 or 5`.

Of the 577 rows, about 375 are sensed (§4), about 110 cannot be (§4, ticked by hand), and about 90 are as required or not checked.

---

## 4. Sensing Each Control

Every control the manual's lists name, and where the expansion learns its position. **P** the panel-state frame from the master (§7); **S** the expansion's own Simpit link; **H** by hand.

| Location | Control | Positions in the lists | Source |
|---|---|---|:-:|
| A2 SW | SCE, UPTLM, A/P, ENGINE, THRTL | NORM, INHIB / ENAB, SAFE / ARM, STD | P: the switches |
| B2 SW | SAS, RCS, GEAR, BRAKE, CHUTE, EXT LT, AUDIO, THC/RHC | ENAB / OFF, UP / DOWN, REL / LOCK, SAFE / ARM, LIVE / MUTE, NORM / PREC | P: the switches (THC/RHC is the PREC switch). The switch, as the manual says; SWITCH ERR already shows when the vessel disagrees |
| A2 FUNC | LES, AIR INTAKE, FLAPS, AIR BRAKE, SCIENCE COLLECT / GROUP 1 / GROUP 2, ENGINE ALT / GROUP 1 / GROUP 2 | ON / OFF | P: their custom action groups (CAG 25–39) as KSP reports them, at the current control group, as the buttons' lights |
| B2 VEH | ANTENNA, FUEL CELL, SOLAR ARRAY, CARGO DOOR, RADIATOR, LADDER | ON / OFF | P: CAG 13–18 |
| B2 VEH | HEAT SHIELD | READY / DEPLOYED / RELEASED | P: CAG 19 (deploy) and 20 (release), read as the button's state machine reads them |
| B2 VEH | MAIN, DROGUE | READY / DEPLOYED | P: CAG 21 / 23 (deploy) and 22 / 24 (cut) |
| B2 AUX | Control point | PRI / ALT | P: CAG 35 / 36 |
| B2 AUX | UN DOCK | Press to undock | H: an action, not a position |
| B2 AUX | EVA LIGHTS, HELM, JET PACK | ON | H: KSP reports none of them (`panel_aux.cpp`) |
| B2 STAB | SAS mode | Stability Assist, Prograde, Retrograde, Target, Maneuver | P: the SAS mode |
| B2 MODE | Control mode | SPC, PLN, RVR | P: the mode selector |
| B1 ENC | CTRL GRP | 1 to 6, or alternatives | P: the control group |
| B2 TIME | Time warp | 1× | P: the warp index |
| B2 PWT | Pre-Warp Time | 5 MIN, as required | P: the Pre-Warp lead |
| B2 RHC | RHC trim | Clear | P: the master trim flag |
| A2 GPWS | GPWS mode, threshold | OFF, Callouts only, Full; 50 / 100 / 200 m | P: the GPWS panel's mode and threshold as the master reads them |
| A2 ABORT, B2 STAGE | Arming switches | SAFE / ARMED | H: each arming switch is wired in series with its button (`panel_safe.h`), so the master sees a press while armed, never the switch |
| A1 ID1, B1 ID2 | Information Displays | AUTO (screen) | H: the master does not know whether a display is on its automatic choice |
| B1 RD | Resource Display preset | SPC, SRF, ACFT | H: the preset is kept on the Resource Display |

An item whose source is not there (no panel frame, CAGs not yet reported) reads `---` in NOW and counts as open.

---

## 5. N/A Memory

As 0.1, with one mask per list: per vessel (an FNV-1a hash of its name), a last-used counter and 35 N/A masks of up to 64 bits (the Baseline has 46 rows): 4 + 4 + 35 × 8 = 288 bytes a record, eight records (2,304 bytes) after the settings record, the least recently used replaced; magic, layout version and XOR; written 2 s after the last change. Teensy 4.1 emulates 4,284 bytes of EEPROM, so the event sequencer's lists (E-40) will need the microSD card or a smaller record (only the lists a vessel has used: the decision is left to E-40's design).

---

## 6. Cautions (C4)

Watched whatever page is up, whether or not a list is open:

| Caution | Raised while | From the manual |
|---|---|---|
| `CHECK CHUTE` | In the atmosphere (altitude below its top), descending, sub-orbital, below 20 km, with CHUTE on SAFE; not for a vessel typed Plane or Rover | RE-ENTRY and UNPWR DESCENT want CHUTE – ARM |
| `CHECK GEAR` | Below 200 m radar altitude, V/S below −1 m/s, not landed, with GEAR on UP | SHTL LANDING: `GEAR – UP (DOWN below 200 m)`; the landing lists want DOWN |

The status strip shows the caution in amber (both alternate if both are up); the **PROG** key lights amber, steady, yielding to its own flash while PROG is open; **RSET** puts the key light out until that caution clears and comes back; an N/A on the matching item (CHUTE, GEAR) in any list for this vessel silences it. Not raised in demo, outside a flight scene, or without the panel frame.

---

## 7. The Panel-State Frame (master → expansion)

Sent every 100 ms on EXT after CONTROL (I2C spec §15.5), in demo too:

| Byte | Field |
|:-:|---|
| 0 | Sync **0xA3** (unused elsewhere) |
| 1 | Switches 1–8 (`SwitchId` order: MSTR, DISP, SCE, UPTLM, LTG, AP, ENGINE, THRTL), bit = on |
| 2 | Switches 9–16 (CHUTE, GEAR, BRAKE, EXTLT, SAS, RCS, PREC, AUDIO) |
| 3 | Known: bit 0 switches read, bit 1 CAGs reported, bit 2 ACTIONSTATUS valid, bit 3 SAS mode valid, bit 4 GPWS read, bit 5 Pre-Warp read; bit 6 SWITCH ERR lit; bit 7 trim set |
| 4 | Mode selector (`CTRL_MODE_RVR` 0, PLN 1, SPC 2) in bits 0–1; control group 1–6 in bits 4–6 |
| 5–8 | CAG 13–39 at the current control group (`cagNumber`), bit 0 of byte 5 = CAG 13 … bit 26 = CAG 39 |
| 9 | The SAS mode (Simpit `AutopilotMode`; 255 off) |
| 10 | The time-warp index |
| 11 | GPWS mode byte, as the GPWS panel sends it |
| 12–13 | GPWS threshold, m |
| 14–15 | Pre-Warp lead, minutes |
| 16 | The vessel's ACTIONSTATUS bits (gear 2, lights 4, RCS 8, SAS 16, brakes 32), for the cautions' gear check on a vessel without the switch moved |

17 bytes, about 0.4 ms per 100 ms cycle at 400 kHz. The expansion keeps the last frame and treats it as missing after 1 s without one. Taking the CAGs, SAS mode and actions from the master keeps the expansion's Simpit link as it is.

---

## 8. The Manual as the Source

The lists are not typed into the firmware by hand. A host script, `tools/gen_checklists.py`, reads chapter 9 of `Documents/User/Technical_Information_Manual.docx` (python-docx) and writes `checklists_data.h`: the lists, their short names (a table in the script), and each row's location, control, position, ☐ or √, and which source and test it maps to (§4). A row whose control the script does not recognise fails the generation, so a new control in the manual is noticed.

`host_build.py` regenerates the header and fails if it differs from the committed one: a change to the manual's chapter 9 then needs the header regenerated in the same commit, which keeps the expansion and the manual in step.

---

## 9. Changes and Versions

| Where | Change |
|---|---|
| KCMk1_Master (0.16.0) | `ext_link.cpp` builds and sends 0xA3 (the GPWS and Pre-Warp values kept where `panel_gpws.cpp` and `panel_time.cpp` read them); selftest stage 9 checks each field |
| I2C spec (v2.28) | §15.5: the 0xA3 frame |
| KCMk1_Expansion (0.7.0) | `checklist.*` and the generated `checklists_data.h`; P01 in `dsky.cpp` (index and list views, PAGE back); its row layout and the cautions in `screen.cpp`; the PROG light; `ext_target.cpp` latches 0xA3; `tools/gen_checklists.py` and the regeneration check |
| Selftest | Every control's test against a panel frame; brackets, `—`, alternatives and the 200 m condition; hand ticks; N/A and its EEPROM records (eight vessels, the oldest replaced, a corrupt record); RESET LIST; the index counts; both cautions raised, silenced by RSET and by N/A, cleared; no frame means `---` and no caution; the header matches the manual |
| Expansion spec | §4.7 and E-42 point here |

---

## 10. Questions Left for the Owner

1. The two cautions (§6): CHUTE below 20 km in the atmosphere, GEAR below 200 m as the manual; PROG as the key.
2. The Information Display items (70 rows, by hand): would you rather they were not shown at all, since the displays choose for themselves?
3. N/A memory: per vessel as decided, or per list for all vessels (much smaller, and the manual's lists already name the craft type)?
