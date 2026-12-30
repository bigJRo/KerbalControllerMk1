# Kerbal Controller Mk1 — Expansion Checklists (Design)

**Document:** design for expansion spec item E-42  
**Version:** 0.5  
**Date:** 2026-12-26  
**Status:** Built: expansion 0.7.0, master 0.16.0, InfoDisp 1.29.0, ResourceDisp 3.18.0 (owner, 2026-12-26)  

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

*Changes in 0.3 (the owner's answers, 2026-12-26):* the Information Displays report whether they are on their automatic choice, and the Resource Display which preset it shows, through the master, so those rows are sensed too (§4, §7a); N/A marks are kept on the microSD card (§5); the cautions stay as designed (§6).

*Changes in 0.5 (2026-12-30):* the panel names as engraved: AUX CTRL B7 is HELMET and Switch Group 1's second switch DISPL (owner, 2026-12-28; `Preorder_Review.md` 18.1, 18.7); expansion 0.19.1 regenerated from the manual.

*Changes in 0.4 (built, 2026-12-26):* the lists are generated from the manual by `KCMk1_Expansion/tools/gen_checklists.py` into `checklists_data.h`, and the build fails when the two differ. The manual's dashes become ASCII for the panel's fonts. 9.10 AIRLESS LAND follows DESCENT BURN and 9.12 EVA follows LANDED, as the manual says (0.3's table showed no previous phase for either). What was built is in the expansion README, Milestone 7.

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
| 9.10 | Airless Body Landing | AIRLESS LAND | Descent Burn | 19 |
| 9.11 | Landed | LANDED | Powered Descent & Landing | 24 |
| 9.12 | EVA | EVA | Landed | 19 |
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

Of the 577 rows, about 460 are sensed (§4); about 25 cannot be (the ABORT and STAGE arming switches, the EVA keys and UN DOCK, ticked by hand); about 90 are as required or not checked.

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
| B2 AUX | EVA LIGHTS, HELMET, JET PACK | ON | H: KSP reports none of them (`panel_aux.cpp`) |
| B2 STAB | SAS mode | Stability Assist, Prograde, Retrograde, Target, Maneuver | P: the SAS mode |
| B2 MODE | Control mode | SPC, PLN, RVR | P: the mode selector |
| B1 ENC | CTRL GRP | 1 to 6, or alternatives | P: the control group |
| B2 TIME | Time warp | 1× | P: the warp index |
| B2 PWT | Pre-Warp Time | 5 MIN, as required | P: the Pre-Warp lead |
| B2 RHC | RHC trim | Clear | P: the master trim flag |
| A2 GPWS | GPWS mode, threshold | OFF, Callouts only, Full; 50 / 100 / 200 m | P: the GPWS panel's mode and threshold as the master reads them |
| A2 ABORT, B2 STAGE | Arming switches | SAFE / ARMED | H: each arming switch is wired in series with its button (`panel_safe.h`), so the master sees a press while armed, never the switch |
| A1 ID1, B1 ID2 | Information Displays | AUTO, or AUTO (screen[, then screen]) | P: each display's screen (status byte 2, as today) and a new AUTO flag (status byte 1 bit 3: no screen latched by hand), forwarded by the master (§7a). `AUTO` alone wants the flag; `AUTO (X)` wants the flag and screen X; `AUTO (X, then Y)` or `X / Y` accepts either. Screen names map to the display's `ScreenType`: SPACECRAFT 2, AIRCRAFT 8, ROVER 9, VEHICLE INFO 7, PRE-LAUNCH, ASCENT and CIRCULARIZATION 0 (modes of the LAUNCH screen, not told apart), ORBIT 1, MANEUVER 3, TARGET 4, DOCKING 5, POWERED DESCENT 6, DE-ORBIT and RE-ENTRY 11 (one screen), NAVIGATION 13, ROVER MAP 18 (Information Display 2 only; Information Display 1's 18 is its input test screen and never matches) |
| B1 RD | Resource Display preset | SPC, SRF, ACFT | P: a new fifth byte of the Resource Display's status packet, the preset its slot set equals (§7a), forwarded by the master |

An item whose source is not there (no panel frame, CAGs not yet reported) reads `---` in NOW and counts as open.

---

## 5. N/A Memory

Per vessel, on the expansion's microSD card (owner, 2026-12-26), so any number of vessels fit and the EEPROM stays for the settings and the event sequencer:

- **A file per vessel:** `/CHECK/<hash>.NA`, the hash an FNV-1a of the vessel name (names are not safe file names), holding the name for a check against collisions and one N/A mask per list (35 × 8 bytes, up to 64 rows: the Baseline has 46).
- **Read** on entering a flight scene and on a vessel change; **written** 2 s after the last change, from `loop()` in one small write, as the flight recorder writes (Expansion_Flight_Recorder.md §7).
- **No card:** N/A marks work for the session and are not kept; the index shows `NO CARD` in grey.
- RESET LIST clears that list's mask and rewrites the file; a file left with no marks is deleted.

---

## 6. Cautions (C4)

Watched whatever page is up, whether or not a list is open:

| Caution | Raised while | From the manual |
|---|---|---|
| `CHECK CHUTE` | In the atmosphere (altitude below its top), descending, sub-orbital, below 20 km, with CHUTE on SAFE; not for a vessel typed Plane or Rover | RE-ENTRY and UNPWR DESCENT want CHUTE – ARM |
| `CHECK GEAR` | Below 200 m radar altitude, V/S below −1 m/s, not landed, with GEAR on UP | SHTL LANDING: `GEAR – UP (DOWN below 200 m)`; the landing lists want DOWN |

Kept as designed (owner, 2026-12-26). The status strip shows the caution in amber (both alternate if both are up); the **PROG** key lights amber, steady, yielding to its own flash while PROG is open; **RSET** puts the key light out until that caution clears and comes back; an N/A on the matching item (CHUTE, GEAR) in any list for this vessel silences it. Not raised in demo, outside a flight scene, or without the panel frame.

---

## 7. The Panel-State Frame (master → expansion)

Sent every 100 ms on EXT after CONTROL (I2C spec §15.5), in demo too:

| Byte | Field |
|:-:|---|
| 0 | Sync **0xA3** (unused elsewhere) |
| 1 | Switches 1–8 (`SwitchId` order: MSTR, DISPL, SCE, UPTLM, LTG, AP, ENGINE, THRTL), bit = on |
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
| 17 | Information Display 1's screen (status byte 2), 0xFF unknown |
| 18 | Information Display 2's screen, 0xFF unknown |
| 19 | Bit 0 Information Display 1 AUTO, bit 1 Information Display 2 AUTO, bit 2 / 3 each display answering, bit 4 the Resource Display answering with the preset byte |
| 20 | The Resource Display's preset (§7a) |

21 bytes, about 0.5 ms per 100 ms cycle at 400 kHz. The expansion keeps the last frame and treats it as missing after 1 s without one. Taking the CAGs, SAS mode and actions from the master keeps the expansion's Simpit link as it is.

---

### 7a. What the displays add (owner, 2026-12-26)

**Information Displays 1 and 2 (InfoDisp 1.29.0).** Status byte 1, bit 3 (reserved until now): **AUTO**, set while no screen is latched by hand (`contextSwitchAllowed()`), the screen the display's own ladder chose. Byte 2 is the screen, as today. The master keeps both displays' bytes (it keeps only Information Display 1's today, for the input test) and forwards them in 0xA3. A display from before 1.29.0 reads as never AUTO, so its rows stay open: the bit is the only change, so the packet stays 10 bytes.

**Resource Display (ResourceDisp 3.18.0).** The status packet grows from 4 to 5 bytes; byte 4 is the **preset** the slot set equals: 0 none (a custom set or a vessel's own layout), 1 SPC, 2 XPD, 3 SRF, 4 ACFT, 5 LSP, 6 ADV, the order of the Select screen's keys. Equal means the same resource types; the reserve bugs and the order do not count, and absent resources that a preset carries do (presence only hides a meter, the slot stays). The master reads 5 bytes and accepts 4 from an older display, which reads as no preset known (0xA3 byte 19 bit 4 clear), so the RD rows stay open.

**Master (0.16.0).** Reads and keeps the new fields; forwards them in 0xA3; the input test screen is unchanged.

## 8. The Manual as the Source

The lists are not typed into the firmware by hand. A host script, `tools/gen_checklists.py`, reads chapter 9 of `Documents/User/Technical_Information_Manual.docx` (python-docx) and writes `checklists_data.h`: the lists, their short names (a table in the script), and each row's location, control, position, ☐ or √, and which source and test it maps to (§4). A row whose control the script does not recognise fails the generation, so a new control in the manual is noticed.

`host_build.py` regenerates the header and fails if it differs from the committed one: a change to the manual's chapter 9 then needs the header regenerated in the same commit, which keeps the expansion and the manual in step.

---

## 9. Changes and Versions

| Where | Change |
|---|---|
| KCMk1_Master (0.16.0) | `ext_link.cpp` builds and sends 0xA3 (the GPWS and Pre-Warp values kept where `panel_gpws.cpp` and `panel_time.cpp` read them); `carriers.cpp` keeps both Information Displays' screen and AUTO bit and reads the Resource Display's 5-byte status; selftest stage 9 checks each field |
| KCMk1_InfoDisp (1.29.0) | Status byte 1 bit 3 AUTO; a host check that it follows the manual latch |
| KCMk1_ResourceDisp (3.18.0) | Status byte 4, the matching preset; host checks for each preset, a custom set, a vessel's layout, EVA (0) |
| I2C spec (v2.28) | §15.2: the InfoDisp AUTO bit and the Resource Display's 5-byte status; §15.5: the 0xA3 frame |
| KCMk1_Expansion (0.7.0) | `checklist.*` and the generated `checklists_data.h`; P01 in `dsky.cpp` (index and list views, PAGE back); its row layout and the cautions in `screen.cpp`; the PROG light; `ext_target.cpp` latches 0xA3; `tools/gen_checklists.py` and the regeneration check |
| Selftest | Every control's test against a panel frame, the display screens and AUTO and the preset included; brackets, `—`, alternatives and the 200 m condition; hand ticks; N/A and its files on the SD stand-in (two vessels, a hash collision, no card, a file emptied by RESET LIST); RESET LIST; the index counts; both cautions raised, silenced by RSET and by N/A, cleared; no frame means `---` and no caution; the header matches the manual |
| Expansion spec | §4.7 and E-42 point here |

---

## 10. The Owner's Answers (2026-12-26)

1. **Cautions:** kept as designed: CHECK CHUTE below 20 km in the atmosphere, CHECK GEAR below 200 m, PROG lit amber.
2. **Information Display and Resource Display items:** sensed, through new status fields the master forwards (§7a), rather than ticked by hand or hidden.
3. **N/A memory:** per vessel, on the microSD card (§5).

No questions are left open in this design.
