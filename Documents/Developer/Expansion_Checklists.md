# Kerbal Controller Mk1 — Expansion Checklists (Design)

**Document:** design for expansion spec item E-42  
**Version:** 0.1 (Draft, for the owner's review)  
**Date:** 2026-12-26  
**Status:** Design only; nothing built  

---

## 1. Scope and Decisions

A checklist page on the Expansion Module steps through a list for a phase of flight. Items tick themselves off from what the controller senses, or are ticked by hand. The owner's decisions (2026-12-26, Expansion_Module_Spec.md §4.7):

| # | Decision |
|---|---|
| C1 | **Fixed lists** in the expansion firmware (§4). PRO marks an item not applicable (N/A), remembered per vessel. No list editing |
| C2 | **Shown only when asked:** the pilot opens P01 and picks a list. Nothing suggests a list from the flight phase |
| C3 | **No link to the event sequencer** (E-40): finishing a list arms nothing |
| C4 | **Cautions on the expansion only** (§6): the status strip and one key light turn amber. Nothing on the Annunciator, nothing refused |

A checklist informs; it never blocks or changes a command. Nothing here flies the vessel, so it runs on the expansion (spec §4.5). The master's only part is the panel-state frame (§7).

**A correction to the study notes:** the ABORT and STAGE covers cannot be sensed. Each arming switch is wired in series with its button (`panel_safe.h`), so the master sees a press while armed, never the cover's position. "STAGE armed" is a manual item.

---

## 2. Page P01 CHECKLIST

P01 is an expansion program (P00 lists it first). It has two views.

**The index (P01 on opening).** One row per list, as P00: the list's name in the NAME column; in the STATE column `DONE` (green) when every item is done or N/A, else `n OPEN` (white); the RANGE column a short description. PRO or ENTR on a row opens that list.

**A list.** The title is the list's name, the line under it `4 OF 9 DONE`. One row per item (the page scrolls past 11 rows, as P00 does since expansion 0.6.0):

| Column | Shows |
|---|---|
| N | N01 … |
| NAME | The item's text (§3), up to 14 characters |
| STATE | `DONE` (green fill), `OPEN` (white outline), `N/A` (grey), `MANUAL` for an open manual item |
| VALUE | What is sensed, so the pilot sees why an item is open: `LEVER 12 %`, `SAFE`, `UP`, `Pe 84 km`. Blank for a manual item |
| RANGE | What is wanted: `0 %`, `ARM`, `DOWN`, `Pe < 70 km` |

The last row of every list is **RESET LIST** (an action row).

**Keys** (on top of §7.6.3's common keys: NOUN, the encoder and taps move the highlight):

| Key | On a list |
|---|---|
| PRO | Manual item: tick or untick. Sensed item, open: mark N/A. N/A item: clear N/A. RESET LIST: clear the manual ticks and every N/A for this list and vessel |
| PAGE | Back to the index (PAGE has no use on the other pages, §7.6.3) |
| ENTR | As PRO on RESET LIST, else nothing |
| digits, +/−, HOLD, MARK | Nothing (OPR ERR for digits, as on a computed row) |

PRO lights white on every row of a list.

**State that lasts:** manual ticks are held in RAM until RESET LIST, a vessel change or leaving the flight scene. N/A marks are kept in EEPROM per vessel (§5). Sensed items are worked out afresh every 250 ms (with the NOW refresh), so a done item opens again if it stops being true (gear raised after being lowered).

---

## 3. Item Catalogue

Sources: **P** the panel-state frame from the master (§7); **S** the expansion's own Simpit link; **F** the autopilot status frames the expansion already receives; **M** manual. Thresholds are constants in `config.h`.

| Id | Text | Src | Done when |
|---|---|:-:|---|
| THR0 | THROTTLE 0 | P | The lever is at or below 1 % |
| ENGARM | ENGINE ARM | P | The ENGINE switch is on ARM |
| ENGSAFE | ENGINE SAFE | P | The ENGINE switch is on SAFE |
| APENAB | A/P ENAB | P | The A/P switch is on ENAB |
| SAS | SAS ON | P | The vessel's SAS is on (ACTIONSTATUS as the master reads it) |
| SASRETRO | SAS RETROGRADE | P | SAS is on in retrograde mode |
| RCS | RCS ON | P | The vessel's RCS is on |
| CHUTEARM | CHUTE ARM | P | The CHUTE switch is on ARM |
| CHUTESAFE | CHUTE SAFE | P | The CHUTE switch is on SAFE |
| GEARDN | GEAR DOWN | P | The vessel's gear is down |
| GEARUP | GEAR UP | P | The vessel's gear is up |
| BRKSET | BRAKES SET | P | The vessel's brakes are on |
| BRKOFF | BRAKES OFF | P | The vessel's brakes are off |
| LIGHTS | LIGHTS ON | P | The vessel's lights are on |
| MODEPLN, MODESPC, MODERVR | MODE PLN / SPC / RVR | P | The mode selector is there |
| PREC | PREC ON | P | The PREC switch is on |
| ASCARM | ASCENT ARMED | F | The summary's ascent byte shows armed |
| LNDGAP | LANDING A/P | F | The landing autopilot is armed or engaged, or SAS RETROGRADE |
| APPRAP | NAV/GS OR LAND | F | The aircraft NAV and GS modes are engaged (LAND once E-34 exists) |
| TGTSET | TARGET SET | S | Simpit's flight status has a target |
| TGTNEAR | TARGET < 200 m | S | The target is within 200 m (Information Display 2's docking range) |
| DVORBIT | dV FOR ORBIT | S | Total Δv ≥ an estimate of the ascent: 1.15 × the circular speed at the atmosphere's top + 10 km, + 1,000 m/s with an atmosphere (Kerbin ≈ 3,620, Mun ≈ 640 m/s) |
| DVLAND | dV TO LAND | S | Total Δv ≥ 1.2 × the present orbital speed (airless bodies; N/A with an atmosphere) |
| PEABOVE | Pe ABOVE ATMO | S | Pe is above the atmosphere's top (or above 0 with none) |
| PEIN | Pe IN ATMO | S | Pe is below the atmosphere's top |
| GEARSPD | SPEED < 160 m/s | S | IAS under 160 m/s, Information Display 1's gear limit |
| LANDED | LANDED | S | The situation is landed or splashed |
| *Manual* | CREW ABOARD, SCIENCE DONE, STAGE ARMED, RCS AS WANTED, FLAPS SET, HEAT SHIELD, STAGES DROPPED, ANTENNAS OUT, ANTENNAS IN, PANELS OUT, PANELS IN, FAIRINGS GONE, CHUTES STAGED, PORT TARGETED | M | Ticked with PRO |

A sensed item whose source is not there (no panel frame, Simpit down) reads `---` in VALUE and counts as open.

---

## 4. The Nine Lists

| List | Items, in order |
|---|---|
| PRE-LAUNCH | THR0, ENGARM, SAS, RCS AS WANTED, CHUTESAFE, STAGE ARMED, APENAB, ASCARM, TGTSET, DVORBIT, CREW ABOARD, SCIENCE DONE |
| TAKEOFF | MODEPLN, BRKSET, THR0, SAS, GEARDN, ENGARM, FLAPS SET, LIGHTS |
| ORBIT | PEABOVE, THR0, ANTENNAS OUT, PANELS OUT, FAIRINGS GONE |
| ENTRY | PEIN, SASRETRO, HEAT SHIELD, STAGES DROPPED, ANTENNAS IN, PANELS IN, CHUTEARM, CHUTES STAGED |
| POWERED LANDING | GEARDN, LIGHTS, ENGARM, LNDGAP, DVLAND, TGTSET |
| PLANE LANDING | GEARDN, BRKOFF, LIGHTS, GEARSPD, APPRAP |
| DOCKING | TGTSET, TGTNEAR, MODESPC, RCS, PREC, SAS, PORT TARGETED |
| ROVER | MODERVR, BRKOFF, LIGHTS, SAS |
| SECURE | THR0, ENGSAFE, BRKSET, LANDED |

Items that depend on a choice (TGTSET on PRE-LAUNCH, only for a launch window; APENAB and ASCARM, only when the ascent autopilot flies) are there to be marked N/A by a pilot who does not use them.

---

## 5. N/A Memory

N/A marks are kept per vessel in the expansion's EEPROM, after the settings record (at `CHECK_EEPROM_ADDR`, 256):

- **A record per vessel:** a 32-bit hash of the vessel name (FNV-1a), a last-used counter, and one 16-bit N/A mask per list (9 × 2 bytes): 24 bytes.
- **Eight records** (192 bytes), the least recently used replaced; a header with magic, layout version and XOR as the settings record has.
- **Written** `SETTINGS_SAVE_MS` (2 s) after the last change, as the settings are, so a run of PRO presses is one write.

A renamed vessel starts with no N/A marks. Teensy 4.1 emulates 4,284 bytes of EEPROM, so this leaves room for the event sequencer's lists (E-40).

---

## 6. Cautions (C4)

A few items matter enough to watch whatever page is up, whether or not a list is open:

| Caution | Raised while | Item |
|---|---|---|
| `CHECK CHUTE` | In the atmosphere (altitude below its top), descending, sub-orbital, below 20 km, with CHUTE on SAFE; not for a vessel typed Plane or Rover | CHUTEARM |
| `CHECK GEAR` | Radar altitude below 500 m, V/S below −1 m/s, not landed, with the gear up | GEARDN |

- **On the strip:** the status strip's right end shows the caution in amber (both, alternating each second, if both are up). It clears when the condition does.
- **A key light:** the **PROG** key lights amber, steady (PROG 01 is the way to the checklists). It yields to the PROG key's own white flash while PROG is open.
- **RSET** turns the key light off until that caution clears and comes back; the strip keeps showing it.
- **N/A silences:** an item marked N/A on any list for this vessel silences its caution (a lander with no gear).
- **Not raised** in demo, outside a flight scene, or without the panel frame.

Further cautions are added only by a later decision.

---

## 7. The Panel-State Frame (master → expansion)

The expansion has no view of the main panel. The master adds one frame to its 100 ms EXT cycle (I2C spec §15.5), after CONTROL:

| Byte | Field |
|:-:|---|
| 0 | Sync **0xA3** (unused elsewhere) |
| 1 | Switches 1–8 (`SwitchId` order: MSTR, DISP, SCE, UPTLM, LTG, AP, ENGINE, THRTL), bit = on |
| 2 | Switches 9–16 (CHUTE, GEAR, BRAKE, EXTLT, SAS, RCS, PREC, AUDIO) |
| 3 | Known: bit 0 switches read, bit 1 lever read, bit 2 ACTIONSTATUS valid, bit 3 SAS mode valid; bit 4 SWITCH ERR lit |
| 4 | Mode selector (`CTRL_MODE_RVR` 0, PLN 1, SPC 2) in bits 0–1; control group 1–6 in bits 4–6 |
| 5 | Lever position, 0–100 % |
| 6 | The vessel's ACTIONSTATUS bits as the master holds them (gear 2, lights 4, RCS 8, SAS 16, brakes 32) |
| 7 | The SAS mode (Simpit `AutopilotMode`; 255 off) |

8 bytes, about 0.2 ms more per cycle at 400 kHz. Sent in demo too, so the checklist can be tried on the bench. The expansion keeps the last frame and treats it as missing after 1 s without one.

Taking the vessel's action groups and SAS mode from the master keeps the expansion's Simpit link as it is: it adds no ACTIONSTATUS or SAS_MODE_INFO channel.

---

## 8. Changes and Versions

| Where | Change |
|---|---|
| KCMk1_Master (0.16.0) | `ext_link.cpp` builds and sends 0xA3; selftest stage 9 checks its bytes against the switches, lever, actions and SAS mode |
| I2C spec (v2.28) | §15.5: the 0xA3 frame |
| KCMk1_Expansion (0.7.0) | `checklist.*`: the catalogue, lists, ticks, N/A memory, cautions; P01 in `dsky.cpp` (index and list views, PAGE back); the strip's caution and the PROG light in `screen.cpp` and `dsky.cpp`; `ext_target.cpp` latches 0xA3 |
| Selftest | Each sensed item against its source; N/A and its EEPROM record (eight vessels, the oldest replaced, a corrupt record); RESET LIST; the index's counts; both cautions raised, silenced by RSET and by N/A, cleared; no frame means `---` and no caution |
| Expansion spec | §4.7 points here; E-42 to Firmware |

---

## 9. Questions Left for the Owner

1. The two cautions and their conditions (§6): are 20 km for chutes and 500 m for gear right, and is PROG the key?
2. The Δv estimates (DVORBIT, DVLAND): rough figures that may read open on a craft that will make it; keep them, or make them manual?
3. Any list or item to add or drop (§4).
