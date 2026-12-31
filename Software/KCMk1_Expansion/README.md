# KCMk1_Expansion

Firmware for the Expansion Module's Teensy 4.1 (Expansion Main Board KC-01-2702 Rev D, keyboard KC-01-2711 Rev D: 32 keys in 4 × 8 in three blocks and the encoder over the gap left of RESUME): the controller's autopilot console.

| | |
|---|---|
| **Version** | 0.19.1 (`KCM_EXP_VERSION_MAJOR` / `_MINOR` / `_PATCH`, `config.h`). 0.19.1: the checklists' NOW column reads RST for MSTR, `gen_checklists.py` knows the switch as DISPL, and AUX CTRL B7 is HELMET, regenerated from the manual (`Preorder_Review.md` 18.2, 18.7) |
| **Spec** | `Documents/Developer/Expansion_Module_Spec.md` 0.51 (the keys §7.1, the keying and pages §7.6, pins §4.1); the design and its reasons in `Documents/Developer/Expansion_Interface_Design.md` 0.10 |
| **Protocol** | `I2C_Protocol_Specification.md` §15.5: EXT bus, target 0x15 on `Wire2` (pins 24 / 25); the master side is KCMk1_Master 0.15.0 `ext_link.cpp` (0.16.0 for the checklists), built with `KCM_EXPANSION` 1, the default: a master built with 0 never answers, and the expansion stays on WAITING FOR THE MASTER |
| **Board** | Teensy 4.1, USB Type "Dual Serial" (Serial the console, SerialUSB1 the Simpit link), 600 MHz |
| **Libraries** | WS2812Serial (Teensyduino), KerbalSimpit; from `Software/Displays/libraries`: KerbalDisplayCommon, KCM_Display, KCMk1_SystemConfig, with their TeensyRA8876-8080, TeensyRA8876-GFX-Common and ILI9341_fonts (`Software/Displays/PORTING_7inch_TFT.md`) |

## Milestone 1 (0.1.0): what it does

Milestones 1 to 11 are kept as written; 0.12.0 (Milestone 12) replaced their keys and keying: PROG nn ENTR is now OPS nn PRO, NOUN nn is ITEM nn, a value is ITEM n +v EXEC, a row's PRO is EXEC, RSET is MSG RESET, KEY REL is RESUME, CLR is CLEAR, and the verbs are SPEC pages.

| Part | Files | Does |
|---|---|---|
| EXT target | `ext_target.*` | The 14-byte status read (sync 0xA4, flags, program, queue, the head command, firmware); the 16-slot command queue (15 usable), each command exposed until the master ACKs its sequence number; EXT_INT_1 (pin 0) low while the queue is not empty; CONTROL, BACKLIGHT and the status frames latched in the ISR and applied on the main thread; the boot hold until the first PROCEED; MASTER SILENT after 1.5 s without CONTROL; a low pulse on RST (pin 1) restarts the target |
| Status frames | `ap_frames.*` | Decodes 0xA5–0xA9 and the 0xAA summary, the layouts of the master's `idlBuild*()`; a wrong length is dropped |
| Keypad, encoder | `keypad.*`, `keys.*`, `local_i2c.*` | TCA8418 at 0x34 on the bit-banged local bus (pins 4 / 5): rows 0–3, columns 0–6, its event FIFO read while INT (pin 2) is low; the matrix map of Figure 7-1; the PEC11R on pin interrupts, one event per detent (`ENC_REVERSE` flips it); the push debounced |
| Key lights | `key_leds.*` | 25 SK6812MINI-EA through WS2812Serial on Serial7 (pin 28); the master's backlight level, then the 0.9 A cap (E-02), estimated from each frame's channel values |
| Autopilot pages | `dsky.*` | §7.6: P00, P11, P30, P35 (0.10.0), P63, P81, P91 with every row of §7.6.4; PROG and NOUN with two digits; entries with fixed decimals, sign, range check (flashing OPR ERR), CLR, KEY REL; the encoder (highlight, or steps in an entry, HDG wraps; push as ENTR or opens an entry holding the current value); PRO per row kind, pending until the frame shows it, REFUSED after 3 s; P30 arming moves to N09 EXEC, no value changes while BURNING; MARK on P91 (0x60); the key lights of §7.6.5 |
| Console | `console.*` | `status`, `screen` (the page as text), `key NAME …` (press keys by name, for the bench before the keyboard is wired) |

## Milestone 2 (0.2.0): the 7" pages

`screen.*` draws the panel (spec §8.2) on KerbalDisplayCommon, like the other 7" panels, with the pins of the KC-01-1911 V2.1:

| Part | Shows |
|---|---|
| Status strip (top) | Every engaged autopilot mode, on every page: ASC ARMED, ORB with its burn and phase, LDG, ACFT with its pitch, lateral and thrust modes, ROVER; NO MASTER while the master is silent |
| Lamps | UPLINK ACTY (a command queued or awaiting its echo), KEY REL (an entry, PROG or NOUN open), OPR ERR, REFUSED |
| Title | The page's name and state (ENGAGED, ARMED, the burn and its phase) |
| PROG, VERB, NOUN | The program and the highlighted row; PROG and NOUN flash amber while their digits are typed. VERB stays blank until the expansion programs |
| Rows | N01… with name, state (ON, OFF, ARMED, SAFE, a toggle's word, PENDING in cyan), value (green when its mode is engaged, amber while typed, red flashing out of range, sky blue sent and not yet echoed) and range with the encoder step |
| INFO | The highlighted row's kind, range, decimals and commands, and the last message, over the range column |
| Banner (bottom) | The standing message (REFUSED; a disconnect reason, such as ROVER: BRAKES, from the frames, until RSET; OPR ERR), and what PRO and ENTR do on the highlighted row |
| Boot screen | During the boot hold: WAITING FOR THE MASTER, then WAITING FOR PROCEED; the backlight at the master's standby level |

Each part is redrawn only when what it shows changes (at most every 50 ms). MENU opened a placeholder until 0.4.0.

A disconnect reason now stands until RSET, as §7.6.3 asks: a reason the master reports (age 5 s or less) is raised once per event, and lights RSET.

## Milestone 3 (0.3.0): the Simpit link

`simpit_link.*` is the expansion's own KerbalSimpit link (spec §6), the sixth port in KSP's `Settings.cfg`. It only listens: nothing is sent to KSP, and the autopilots stay on the master.

| Part | Does |
|---|---|
| Link | A handshake every 2 s while down, and only while a program on the PC has the port open (DTR), so an expansion with KSP closed does not stall its keys for the library's 1 s wait. In flight, 10 s without a message drops the link and handshakes again (the master's rule). Closing the port drops it at once |
| Channels | 16: scene, vessel change, flight status, vessel name, SOI, altitude, velocity, airspeed, apsides and their times, orbit, rotation, maneuver, target, Δv, burn time (0.6.0). A message of the wrong size is counted and dropped. Every channel is requested on entering a flight and after a vessel switch |
| Flight scene | From SCENE_CHANGE, or from FLIGHT_STATUS, which KSP sends only in flight, so an expansion powered up mid-flight finds it (the InfoDisp's lesson). A vessel switch clears the old vessel's data |
| Status flags | Bit 0 Simpit link, bit 1 flight scene, in the status read the master polls (I2C spec §15.5). Bit 2 (demo) stays 0 |
| NOW column | Each row's live value beside its target: P11 Ap, INC, ROLL, MAX-G; P30 time to the node, Ap, Pe, INC; P35 APPR the closure rate (negative closing, projected on the line of sight as the InfoDisp does), HOLD AT the target's distance; P63 DESC the vertical speed, HOVR the radar altitude, ROLL; P81 ATT the pitch, AOA the pitch less the flight path angle (wings level), V/S, ALT, ROLL, HDG, IAS, MACH; P91 CRUISE the ground speed, HDG, FOLLOW the target's distance. `---` until its channel has spoken; blank out of flight. Each cell is redrawn on its own, at most every 250 ms. RANGE now shows the range only; the step is in INFO |
| Status strip | The vessel and its SOI at the right, or NO KSP LINK, or KSP: NOT IN FLIGHT |
| Console | `status` adds the link, its message count, bad messages and the vessel |

## Milestone 4 (0.4.0): touch and the menu

Touch is secondary (spec §8.3): nothing on the touch screen flies the vessel or sends a command to the master.

| Part | Files | Does |
|---|---|---|
| Touch | `touch.*` | The FT5316 (0x38) read through `local_i2c`, the same bit-bang the TCA8418 uses, so one driver owns pins 4 / 5 (KCM_Touch is not used). /RST on pin 3, pulsed at boot; polled every 20 ms; both axes inverted, as KCM_Touch's defaults for this panel. One tap per touch, where the finger lands; at least 150 ms between taps |
| Menu | `menu.*` | MENU opens and closes it; any other key closes it and then does its own work, so no key goes unseen behind it. **Programs:** P00 … P91, as PROG nn ENTR. **Settings:** key lights and panel brightness (10–100 % and 20–100 % of the master's levels; the key lights stay under the 0.9 A cap), the encoder's direction (with the build flag), the RIGHT SIDE (INSTRUMENTS, NOW COLUMN or RANGE ONLY; 0.9.0), tap on rows, DEFAULTS. **Status:** firmware, master, KSP, keypad, touch, the key light draw, whether the settings are saved; LAMP TEST (every key white for 3 s); CLOSE. A tapped button shows pressed for 200 ms |
| Rows | `menu.cpp`, `dsky.cpp` | On a page, a tap on a row moves the highlight there, as NOUN nn; never while PROG, NOUN or an entry is open |
| Settings | `settings.*` | Kept in EEPROM at address 0 (magic, layout, the fields, XOR); written 2 s after the last change; a bad record means the defaults |
| Console | `console.cpp` | `tap X Y` taps at display pixels; `status` adds touch and the settings |

## Milestone 5 (0.5.0): the expansion programs

`programs.*` (spec §4.5, E-15; the list and the key model chosen by the owner on 2026-12-24). They compute and display from the expansion's Simpit data; none flies the vessel or sends anything to the master. They work as the autopilot pages: numbered rows, digits and ENTR set an input, PRO flips a toggle. VERB stays reserved (OPR ERR). **HOLD** freezes a program's values (lit green, the title HELD; HOLD again resumes). P00 lists them after the autopilots.

| Program | Rows |
|---|---|
| **P20 ORBIT DATA** | Ap, Pe, time to each, period, inclination, eccentricity, SMA, orbital speed, the Δv to circularise at Ap and at Pe (vis-viva). **MARK** keeps a snapshot: the MARK and CHANGE columns show it and the difference |
| **P21 MANEUVER** | Time to the node, its Δv, the burn time, when to start (the node less half the burn), the stage's and the vessel's Δv, ENOUGH (THIS STAGE, STAGING or NOT ENOUGH), the node's heading and pitch |
| **P40 TRANSFER** | Hohmann from the current orbit (its SMA, taken as circular). MODE ALT: to TGT ALT, both burns, the total and the time. MODE BODY: PRO on BODY steps through this body's moons, then the other planets; the first burn (to a moon) or the ejection from this orbit (to a planet), the time and the ideal phase angle. Coplanar and circular: there is no live phase angle, as Simpit gives no body positions. The inputs stay on the expansion |
| **P41 TARGET** | Distance, closure rate (negative closing), relative speed, bearing, elevation, the time to arrive at the current closure (OPENING if not closing), the Δv to stop |

Times count in Kerbin days of 6 hours past a day (`302d 0:13:22`). The body table (μ, radius, parent, SMA) is the KSP wiki's; the selftest checks its radii and μ against `Software/Common/body_params.h`.

**Not yet:** PAGE views (none of these has a second view).

## Milestone 6 (0.6.0): four more programs

The rest of spec §4.5's list (E-15, chosen by the owner on 2026-12-26). P00 now lists thirteen programs, more than the eleven rows the page shows: it scrolls to keep the highlighted row in view (NOUN, the encoder and a tap all move it).

| Program | Rows |
|---|---|
| **P22 ENTRY** | TGT Pe (an input, kept here), Pe, the atmosphere's top, ENTRY / NO ENTRY / IN ATMOSPHERE / NO ATMOSPHERE, the time to the atmosphere (Kepler, elliptic or hyperbolic, from the time to Pe), the speed and flight path angle there, the Δv at Ap to put Pe at TGT Pe |
| **P23 SURFACE** | Radar and sea-level altitude, vertical, ground and surface speed, the time to impact at the present descent rate, the time and speed of a free fall from here (no thrust or drag, the worst case), surface gravity, the ground track |
| **P24 DELTA-V** | The stage's and the vessel's Δv and burn times (Simpit BURNTIME), the Δv to circularise at Ap and what is left after it, the node's Δv and what is left after it (negative is a shortfall), the Δv to escape from here |
| **P42 PLANE CHANGE** | REF (PRO): **EQUATOR** or **TARGET** (owner, 2026-12-26). EQUATOR: TGT INC (an input), the change, the next equatorial node (AN or DN, from the argument of periapsis and the anomalies), the time to it, the speed there, the Δv (2 v<sub>h</sub> sin(Δi / 2)) and the burn (NORMAL or ANTI-NORMAL), the Δv at the other node. Elliptic orbits. TARGET: the target's plane, derived from what Simpit sends in the vessel's local frame (the target's direction and distance, the relative velocity, the vessel's orbital velocity and altitude): r × v gives both orbit normals and their cross product the line of nodes; the relative inclination, the next relative AN or DN, its time, Δv and burn. Simpit sends no target orbit, so this holds while both orbit the same body |

The body table gains each atmosphere's top, checked against `lowSpace` in `body_params.h`. The orbit channel now keeps LAN, the argument of periapsis and the anomalies; the rotation channel the orbital velocity's direction; the target channel the relative velocity's direction.

One choice the spec leaves open: a value sent with ENTR that the master does not echo within 3 s reverts and lights REFUSED, as a PRO does (§7.6.3 gives the timeout for PRO only).

## Milestone 7 (0.7.0): the checklists

P01 CHECKLIST (expansion spec E-42; design `Documents/Developer/Expansion_Checklists.md`). The lists are the Technical Information Manual's chapter 9, Craft Configuration Checklists: 35 lists, 577 rows, as written (owner, 2026-12-26: the manual is the reference point). `tools/gen_checklists.py` reads them out of `Documents/User/Technical_Information_Manual.docx` (python-docx) into `checklists_data.h`; a row it does not know stops it, and `host_build.py --all` fails when the header is not what the manual gives, so a change to chapter 9 is regenerated in the same commit. P01 is the last row of P00.

| | |
|---|---|
| **The index** | One row per list in the manual's order (it scrolls): the short name, `DONE` or `n OPEN`, the section and the list it follows. PRO or ENTR opens a list. The title reads `35 LISTS`, with `NO CARD` when there is no microSD card |
| **A list** | Title: the list's name, then `9.4  12 OF 16 DONE`. Rows: N, the manual's location code (with a grey `PREV` for a row carried from the previous phase), the control, the position wanted, what the controller senses now, and a state: `DONE`, `OPEN`, `AS REQ` (a bracketed position), `CHECK` (not sensed, to tick), `TICKED`, `N/A`. The last row is RESET LIST. INFO gives the manual's position in full and where it is sensed |
| **Keys** | PRO ticks or unticks an item that cannot be sensed, marks a sensed item that is open N/A, and clears an N/A; ENTR on RESET LIST clears the list's ticks and N/A; PAGE goes back to the index. Digits are OPR ERR |
| **Sensed** | From the master's panel-state frame 0xA3 (master 0.16.0, I2C spec §15.5), latched by `ext_target.cpp`: the switches, CAG 13–39 (FUNC, VEH and AUX buttons, the heat shield and parachute state machines), SAS mode, the mode selector, the control group, warp, the Pre-Warp lead, trim, the GPWS mode and threshold, both Information Displays' screens and AUTO bits (InfoDisp 1.29.0) and the Resource Display's preset (3.18.0). The shuttle's `GEAR – UP (DOWN below 200 m)` adds the radar altitude. A frame older than 1 s counts as none: sensed rows read `---` and stay open |
| **By hand** | The ABORT and STAGE arming switches (in series with their buttons, so the master never sees them), the EVA keys and UN DOCK |
| **N/A memory** | Per vessel (FNV-1a of its name), one 64-bit mask per list, in `/CHECK/<hash>.NA` on the microSD card, written 2 s after the last change (`cl_store.cpp`); a file left empty is deleted. Without a card N/A lasts for the session. Ticks are RAM only: they clear on RESET LIST, a vessel change or leaving the flight |
| **Cautions** | `CHECK CHUTE`: in the atmosphere, below 20 km, descending, sub-orbital (Pe in the atmosphere), CHUTE on SAFE, not a Plane or Rover. `CHECK GEAR`: below 200 m radar altitude, V/S below −1 m/s, not landed, GEAR UP. Amber at the left of the status strip (both alternate), the PROG key lit amber and RSET flashing; RSET puts the light out until that caution clears and comes back; an N/A on the CHUTE or GEAR row of any list silences it for the vessel. None in demo, out of flight or without the panel frame |

## Milestone 8 (0.8.0): the flight recorder

P02 RECORDER (expansion spec E-43; design `Documents/Developer/Expansion_Flight_Recorder.md`). It records on its own: a flight runs from the launch (or from the first sight of a vessel already flying) to its recovery, and is written to the microSD card while it runs. P02 is the last row of P00.

| | |
|---|---|
| **A flight** | Starts when a vessel seen on the ground leaves it (`LAUNCH`), or when the flight scene opens on a vessel that is already flying (`RECORDING  IN FLIGHT`). Ends on leaving the flight scene (`RECOVERED` if landed or splashed, else `SCENE EXIT`), on the Simpit link lost (`LOST`), or 60 s after switching to another vessel (`VESSEL CHANGE`; switching back sooner carries on). An EVA pauses the rows and logs `EVA  name` and `EVA END` |
| **Time** | Mission time follows warp: the rails rates (×1 to ×100,000) from FLIGHT_STATUS's warp index, the physics rates (×1 to ×4) when its physics-warp flag is set. A row every 200 ms of real time |
| **Events** | LAUNCH, LIFTOFF, each situation, the first ORBIT with Ap and Pe, SOI, ATMO ENTRY and EXIT, STAGE (FLIGHT_STATUS's current stage going down), MAX Q (once an ascent), the autopilots ON and OFF with the reason, BURN START and END (P30's phases), TOUCHDOWN with V/S, horizontal speed and peak g, MARK on P91, EVA, END |
| **SUMMARY** | 13 rows: duration (mission and real), max altitude, speeds, Mach, g, q, heat, insertion, Δv used by phase (ascent, orbit, transfer, descent, surface), stages, bodies, touchdown, phase times (ascent, orbit, transfer, descent, surface) |
| **EVENTS** | The newest at the bottom, followed as they come; the encoder scrolls back (the last 200 in RAM, every one on the card) |
| **GRAPHS** | 11 against mission time: altitude (and radar below 5 km), speed (surface and orbital), V/S, Ap and Pe, Mach, pitch (with the ascent A/P's commanded pitch), g, q, heat, fuel (LF, OX, SF, mono, EC in %), Δv (stage and total). Each holds the whole flight in 512 min/max pairs (merged two to one when full); ENC push shows the last 10 minutes instead. Stage, MAX Q and atmosphere ticks along the time axis |
| **PROFILES** | 5 against something other than time: ASCENT (altitude against downrange), ALT/SPEED, LANDING (V/S against radar altitude below 5 km, with a 1 g stopping curve), RE-ENTRY (heat and g against altitude, from an atmosphere entry above 1,000 m/s until slower than 250 m/s), TOUCHDOWN (V/S, horizontal speed and g, 20 s before to 2 s after). Each keeps the last one |
| **On the card** | `/FLIGHTS/INDEX.CSV` (number, vessel, date, mission and real seconds, end), and per flight `/FLIGHTS/NNNN/SUMMARY.TXT` (key = value, rewritten every 30 s and at the end), `EVENTS.CSV` and `TRACK.CSV` (32 columns at 5 Hz). Written through a 16 KB buffer, at most 512 bytes a loop; a card too slow to keep up loses whole rows, counted on the INFO panel. Before a flight starts the oldest flights are deleted until 64 MB are free (`CARD FULL` when even that is not enough, and the flight is kept in RAM only) |
| **Without a card** | `NO CARD`: the summary, events, graphs and profiles work for the flight in RAM |
| **Console** | `flights` prints the index, `flight N summary|events|track` a file, between `--- BEGIN` and `--- END`; `flight N delete` deletes one (not the flight in progress). `tools/recorder_dump.py` saves them to a folder from the port or from a saved log |
| **Channels** | Seven more Simpit channels (23 in all): ATMO_CONDITIONS, TEMP_LIMIT, LF, OX, SF, MONO and ELECTRIC |

## Milestone 9 (0.9.0): the page graphics

Shuttle-style instruments at the right of the pages (expansion spec E-44; design `Documents/Developer/Expansion_Page_Graphics.md`), in `panels.cpp`. The panel is x 648–1016, y 154–546; the rows stop at its edge. It replaces the NOW and RANGE columns (their values are in the instruments' windows; RANGE is in INFO). INFO still covers the right side when open; P00, P01 and P02 have none.

| Page | Panel |
|---|---|
| P81 AIRCRAFT | IAS and ALT tapes with the targets as cyan bugs, a compass with the HDG bug, V/S and PITCH windows |
| P63 LANDING | Radar and V/S tapes, and a plot of V/S against radar altitude with the 1 g stopping curve |
| P11 ASCENT | Altitude against downrange (the recorder's ascent profile), an Ap tape, the g bar, PITCH and HDG windows |
| P30 ORBITAL | The orbit and the planned one (AP or PE mode), the node, time to the burn and Δv left |
| P91 ROVER | A speed tape, a compass with the heading bug, pitch and roll bars |
| P20 ORBIT DATA | The orbit to scale with Ap, Pe, the atmosphere and the MARK (dashed grey) |
| P21 MANEUVER | Time to the burn, Δv bars (node, stage, vessel) and the node's attitude |
| P22 ENTRY | The Information Display's re-entry corridor (altitude against surface speed, `kdcReCorridor`), Pe, TGT Pe and the flown path in yellow; dimmed once inside. Below 1,000 m/s and 25 km, **TERMINAL**: the chute bands MAIN SAFE, DROGUE ONLY, NO CHUTES for the present air density by the Annunciator's q rule (`kdcChuteEnvelope`) |
| P23 SURFACE | Radar and V/S tapes, a compass with the ground track, time to impact |
| P24 DELTA-V | The vessel's Δv split by stage, what each manoeuvre takes, the burn time |
| P40 TRANSFER | The two orbits (the inner drawn larger), the phase angle and burn 1 |
| P41 TARGET | Log R against R-DOT with the 2-minutes-to-arrive line, the target from the nose |
| P42 PLANE CHANGE | The orbit with AN and DN, the next node and the burn's direction |

| | |
|---|---|
| **RIGHT SIDE** | A menu setting: INSTRUMENTS (default), NOW COLUMN, RANGE ONLY. Settings layout 2 in EEPROM (a 0.8.0 record is read, with INSTRUMENTS) |
| **Drawing** | Each part has a signature and is redrawn only when it changes, at most 5 times a second; the plots sample once a second (a 240-point trail, halved when full) |
| **CHUTE FAST** | A caution beside CHECK CHUTE and CHECK GEAR: CHUTE at ARM, descending in the atmosphere, the chute envelope not GREEN (q above the mains' limit, `KCM_CHUTE_MAIN_MAX_Q`). Warning only. More than one caution: each in turn on the strip |
| **Shared** | KerbalDisplayCommon ≥ 3.14.0: the corridor and the chute limits are the Information Display's and the Annunciator's |

## Milestone 10 (0.10.0): the rendezvous modes

The burn executor's rendezvous modes, with master 0.18.0 (expansion spec E-31, E-32, E-33, E-38; design `Documents/Developer/Expansion_Autopilot_Modes.md` §2, §3, §5, §11). The master flies them; the expansion arms them and shows them.

| | |
|---|---|
| **P30 ORBITAL** | Rows: NODE, Ap, Pe, INC, **CIRC** (N05, opcode 0x45), **CIRC AT** (N06), WARP, STAGE, EXEC. APPR and HOLD AT move to P35. CIRC's value is the circle's altitude, the burn apsis's. CIRC AT starts at the rule's pick in amber (the next apsis; Ap when Pe is under the safe height; Pe on a hyperbola) and follows it until PRO flips it (white); it stays until the burn is disarmed after it ran, the page is left or the vessel changes, and is frozen while armed. Pe on a sub-orbital path and Ap on a hyperbola cannot be chosen: OPR ERR, and the banner says `Pe IN ATMOSPHERE` or `NO Ap`. The safe height is the atmosphere's top, or the highest terrain of an airless body (`MIN_SAFE` beside the body table, checked against `Common/body_params.h`). Arming sends the choice: 1 Ap, 2 Pe |
| **P35 RENDEZVOUS** | A new page (P00 N03; the menu's PROGRAMS, now 2 × 4). Rows: **MATCH** (0x46; the relative inclination), **MATCH AT** (AN or DN; starts at the sooner node, in amber, as CIRC AT; its value the Δv there), **TRANSFER** (0x62; armed: the time to the burn and the planned closest approach; after it, the closest approach as flown), **KILL REL** (0x47; the straight-line closest approach and its time; `KILL NOW` when opening), APPR, HOLD AT, WARP, STAGE, EXEC. Arming moves the highlight to EXEC; TRANSFER's DONE arms KILL REL on the master, and the highlight goes to EXEC |
| **Second PRO** | KILL REL past 1/8 of an orbit (`FAR`) and TRANSFER over 0.5° of relative inclination (`MATCH FIRST`) read in amber, and the first PRO asks on the banner (`FAR: PRO TO CONFIRM`, PRO flashing amber); a second PRO within 5 s arms with payload 2, any other key or the 5 s cancels. TRANSFER over 5° is refused here (OPR ERR, `MATCH FIRST`) |
| **One executor** | P30 and P35 drive the same burn: arming on one clears the other's; WARP and STAGE are one setting on both; each page's title says when a burn is armed on the other (`MATCH DN ARMED ON OPS 35`, `APPR ON OPS 35`). P00 shows a burn on ORBITAL or RENDEZVOUS by its mode. A reason in the orbital frame stands on the page of the burn's mode |
| **The expansion's own numbers** | Before a burn is armed, from its own Simpit data (`progRdv()`, `programs.cpp`): the CIRC rule and altitudes, the target's plane as P42 finds it with both nodes' time and Δv, the straight-line closest approach. The master makes its own plan when armed; the rows then show the frame's |
| **Frames** | The orbital frame `0xA8` is 60 bytes: byte 6 the mode's choice, byte 7 bit 0 KILL REL armed by TRANSFER, floats [11] [12] the closest approach and its time; a 52-byte frame from an older master is still read. Modes 5–8, reasons 25–32 (`TOO CLOSE`, `TGT SOI`, `ALIGNED`, `FAR`, `MATCH FIRST`, `NO ORBIT`, `NO Ap`, `Pe IN ATMOSPHERE`) |
| **Panels** | P30 with CIRC armed: the circle, dashed cyan, at the burn apsis, the burn point marked. P35: the plane (the orbit, the line of nodes, the node MATCH AT shows in orange, the relative inclination, the time and Δv to it); with TRANSFER armed, the two orbits from above with the burn, the half-ellipse in yellow, the arrival, the target now and at arrival, the phase angle now against the one wanted; with KILL REL armed or APPR on, P41's range against closure with the stop point, the ignition time, the closest approach, HOLD AT and the relative speed |

## Milestone 11 (0.11.0): the verbs (replaced by 0.12.0)

The keypad's VERB key (E-46; design `Documents/Developer/Expansion_Verbs.md` 0.5), on top of the pages: the rows and NOUN's row picking are unchanged. The command verbs V26 to V29 and V55 need master 0.19.0 (opcodes 0x63 to 0x66); an older master refuses them (REFUSED).

| | |
|---|---|
| **Keying** | `VERB nn [NOUN nn] ENTR` (`verbs.cpp`). NOUN after the verb's two digits takes a data noun, not a row. CLR clears the verb or noun being keyed, KEY REL abandons, PRO and ± are OPR ERR while typing; an unknown verb or a noun it cannot show is OPR ERR. The VERB and NOUN boxes flash while typed and are white while a verb runs |
| **Registers** | A band of three registers (R1 to R3: label and value) across the top 100 px of the right side, with the verb and noun as its title. The page's instrument is cut at the band's foot, not shrunk (`panelClipTop`, `panels.cpp`). Not on P01 or P02, nor with INFO or the menu open |
| **Nouns** | 09 alarms, 25 checklist, 33 ignition, 34 next event, 36 mission time, 40 burn, 42 orbit and burn, 44 orbit, 45 plane, 47 Δv (stage, vessel, stage burn: Simpit sends no mass), 54 target, 60 descent, 62 surface, 63 impact (P23's), 64 air (q, Mach, the chute margin of `kdcChuteSafeSpeed`), 90 out of plane, 91 thrust (G, A/P throttle, burn acceleration), 92 vessel (crew, flashing when recoverable; capacity; stage), 93 CommNet. N43 is not offered: Simpit sends no position |
| **Display verbs** | V05 N09 the alarm history (twelve, newest first, with MET; the encoder scrolls); V06 Nnn frozen, V16 Nnn live (once a second) until V34 or another monitor; V64 = V16 N93, V82 = V16 N44, V83 = V16 N54, V90 = V16 N90; V91 the firmware versions (the master's frame `0xB5`; `---` for a unit it does not report) |
| **Control verbs** | V32 recycle (asks a dismissed question again later); V33 / PRO yes; V34 no, or ends the running verb, or goes back to the page before; V35 lamp test (5 s all white, then each key in turn); V36 restart (asks first); V37 nn ENTR goes to a program |
| **Command verbs** | V26 any action group 1–255 by its own number; V38 groups 1–40 within the master's control group (R2 shows KSP's number, R3 the control group; ENC1 moves it); both show ON or OFF from Simpit's `CAGSTATUS` and toggle on PRO (opcode 0x65: +n numbered, −n relative). V27 a key to KSP: a named list (PRECISION, THR CUT, THR FULL, TRIM ZERO, CAM VIEW, FLT LOG, SAVE AS, LOAD AS, LOAD) or a typed code and modifier (0x66); THR CUT and THR FULL are refused while an autopilot holds the throttle; the loads ask first. V28 a camera mode, V29 the next one (0x64). V55 warp to Ap, Pe, the node, the SOI change, morning, or a typed time in minutes (0x63) |
| **Requests** | FAR and MATCH FIRST (P35, 0.10.0) are now V50 N54 and V50 N90: PRO and VERB flash amber, the banner says what PRO does and that V34 does not; PRO answers yes, V34 no; the question waits for an answer instead of 5 s. The checklist prompt V50 N25: on reaching orbit, a target within 2.3 km, entering the atmosphere from orbit and touchdown, with the phase's list still open, when no autopilot is armed and not on P01; PRO opens P01 on it, V34 dismisses it for the phase, V32 asks again in 5 minutes |
| **Lamps** | Six annunciators: UPLINK ACTY, COMP ACTY (a command acknowledged), KEY REL (a monitor kept under a request), PROG (an alarm since V05 N09 was last read; RSET puts it out only once read), OPR ERR, REFUSED |
| **AUTO PROG** | A menu setting (off by default; settings layout 3): P11 goes to P30 when the ascent ends with an orbital burn armed, P63 to P23 on touchdown or splashdown |

## Milestone 12 (0.12.0): the Shuttle-inspired keyboard

The 4 × 8 keyboard (KC-01-2711 Rev C) and one interface for it, after the Shuttle's keyboard (design `Documents/Developer/Expansion_Interface_Design.md` 0.9, accepted 2026-12-29). The 0.11.0 verbs are gone; what they did is on SPEC pages.

| Part | Where | What |
|---|---|---|
| **Keys** | `keys.*`, `keypad.cpp` | Rows A B C ITEM 1 2 3 RESUME / FAULT SUMM ACK MSG RESET EXEC 4 5 6 CLEAR / SYS SUMM INFO PAGE OPS 7 8 9 . / MENU MARK HOLD SPEC − 0 + PRO; key = row × 8 + column; the TCA8418 scans columns 0–7 |
| **Keying** | `dsky.cpp` | `OPS nn PRO` changes program (`OPS PRO` the index); `SPEC nn PRO` opens a page over the OPS page, RESUME back; `ITEM n +v EXEC` sets row n, `ITEM n EXEC` does its action, `+v1 +v2` chains rows, `++` skips one, all checked before any is sent. Values are typed as written (`+1.25`); too many digits or decimals, a point on a whole-number row or − on an unsigned one is ERR at the keystroke. CLEAR takes off the last keystroke, or clears ERR on an empty pad; RESUME abandons the entry, then answers no to a request, then closes the SPEC. EXEC alone does the highlighted row's action. The encoder: a turn moves the highlight, or steps the open value; ITEM n and a turn goes to row n; the push opens `ITEM n +current`, or sends it |
| **Scratch pad** | `screen.cpp` | The keystrokes at the bottom, white while keyed, grey once sent; the OPS, SPEC and ITEM boxes in the header; ERR flashes red |
| **Requests** | `specs.cpp` | On the message line, flashing amber, PRO yes and RESUME no: KILL REL FAR?, MATCH FIRST?, CHECKLIST x.y OPEN (on reaching orbit, a target within 2.3 km, entering the atmosphere from orbit and touchdown; RESUME dismisses it until the phase comes again), LOAD?, RESTART? |
| **Faults** | `specs.cpp` | Every disconnect or refusal reason, REFUSED, the master silent and back, the KSP link lost and back, the checklist cautions, a card error: a message on the line (newest, NEW flashes), kept 15 deep on SPEC 99 FAULT SUMM with its source and MET. ACK acknowledges, MSG RESET clears the line and REFUSED |
| **SPEC pages** | `specs.cpp` | 20–24 and 40–42 (the data programs, as before); 26 ACTION GROUPS (by KSP's number, or within the master's control group, ON or OFF from `CAGSTATUS`, 0x65); 27 KEYS (nine named keys, or a code and modifier; THR CUT and FULL refused while an autopilot holds the throttle; the loads ask; 0x66); 28 CAMERA (0x64); 55 WARP (to Ap, Pe, the node, the SOI change, morning, or minutes; 0x63); 91 VERSIONS (the master's `0xB5` frame) and RESTART; 98 SYS SUMM (resources, heat, CommNet, control, crew, stage, Δv; LOW, HOT, WEAK, NO CONTROL); 99 FAULT SUMM. The index (`OPS PRO`) lists the six autopilots, OPS 1 and 2 and the SPECs |
| **Softkeys** | `dsky.cpp`, `menu.cpp` | A, B and C name the boxes at the bottom left (touch them or press the key): NOW and PANEL on the autopilot pages, and C a SPEC shortcut (OPS 11 → 24, 30 → 20, 35 → 41, 63 → 23); OPS and SPEC on the index; INDEX and LIST on OPS 1; SUMMARY, EVENTS and GRAPHS on OPS 2; NEWEST on SPEC 99 |
| **Lamps** | `screen.cpp` | UPLINK ACTY, COMP ACTY, RESUME (a SPEC up), FAULT (a message not acknowledged), ERR, REFUSED. The menu's LAMP TEST: every key white for 3 s, then each in turn |
| **Key lights** | `dsky.cpp` | §6: EXEC white with an action, amber with an entry, green on an engaged mode, flashing while an armed burn waits for its commit; PRO flashing green on a request; RESUME lit with a SPEC or an entry; FAULT SUMM flashing on a NEW message; ACK and MSG RESET amber with a message |

The master needs no change: the commands and frames are 0.11.0's.

## Milestone 13 (0.13.0): the master options

Three of the master's options on the keyboard (spec E-48, `Documents/Developer/Expansion_Master_Options_Design.md`, accepted 2026-12-29), with master 0.20.0.

| Part | Where | What |
|---|---|---|
| **SPEC 25 DAP** | `specs.cpp` | The master's two sets of autopilot limits: ITEM 1 IN USE (EXEC or softkey C `A <> B` flips it, 0x68); ITEM 2–5 A's AUTH (10–100 %), RATE (0.5–20 °/s), MAX-G (0–20 g, 0 off), BANK (5–60°), ITEM 6–9 B's, each `ITEM n +v EXEC` (0x70–0x77) and echoed by the 0xB6 frame; the set in use in green. The title reads IN USE A or B |
| **OPS 31 POINTING** | `dsky.cpp`, `panels.cpp` | The master's attitude hold on the navball: ITEM 1 HOLD (0x6A), 2 PITCH (−90–90), 3 HDG (0–359, wraps), 4 ROLL (−180–180; EXEC on it frees roll, or holds 0 again), 5 NOW (0x6E), 6 DAP (0x68). `ITEM 2 +10 +90 +0 EXEC` keys a whole attitude. Softkeys NOW, PANEL, DAP (SPEC 25). The panel: the sky from above, the zenith at the centre and the nadir at the rim, the nose and the target, the error, the roll target and the roll, the DAP's RATE. The index lists it with the autopilots |
| **ENG FAIL** | `specs.cpp` | While the master offers FINISH (a burn stopped on FUEL or the new ENG), the request `ENG FAIL  PRO stage + finish` stands on the message line on any page: PRO sends 0x67, RESUME declines this offer; either answer holds until the offer goes. `FINISH ARMED` is a message when the re-plan left the burn armed for later. Reason 33 reads ENG |
| **Status strip** | `screen.cpp` | `POINT HOLD 2.1°` while POINTING holds (the 0xB6 frame, or summary byte 4 bit 7); `DAP B` while B is in use |
| **Frame** | `ext_target.cpp`, `ap_frames.*` | The 52-byte options frame 0xB6 in its own slot: flags, POINT's reason, targets and error, both sets |

## Milestone 14 (0.14.0): AUTO CHUTE and AUTO GEAR

The landing options of spec E-39 (`Documents/Developer/Expansion_Autopilot_Modes.md` §4), with master 0.21.0, which does the flying.

| Part | Where | What |
|---|---|---|
| **OPS 63 rows** | `dsky.cpp` | ITEM 9 AUTO CHUTE and ITEM 10 AUTO GEAR, mode rows: EXEC arms or disarms (0x54, 0x55), a value sets MAIN AT (100–5,000 m, step 50; 0x56) or GEAR AT (20–2,000 m, step 10; 0x57). The chip reads ARMED, CHUTE SAFE (amber), DROGUE OUT, DONE or OFF, from the landing frame's byte 7 |
| **Frame** | `ap_frames.*` | The landing frame `0xA9` at 52 bytes (byte 7, floats 9 and 10); a 44-byte frame from an older master is still read, with no options |
| **Panel** | `panels.cpp` | DESCENT: MAIN AT (M) and GEAR AT (G) marked inside the radar tape's left edge, cyan while armed; under the tapes the chute envelope (CHUTE OK, DROGUE ONLY, CHUTE FAST, NO AIR) and what the options are doing |
| **Status strip** | `screen.cpp` | `LDG … CHUTE  GEAR` while they are armed |
| **CHECK GEAR** | `checklist.cpp` | Satisfied by the gear down in KSP (the panel frame's ACTIONSTATUS byte) as well as by the switch, and not raised while AUTO GEAR is armed |

## Milestone 15 (0.15.0): landing TGT

Spec E-36 (`Documents/Developer/Expansion_Autopilot_Modes.md` §10), with master 0.22.0, which flies it.

| Part | Where | What |
|---|---|---|
| **OPS 63 row 11** | `dsky.cpp` | TGT, a mode row whose value is APPR SPD (1–50 m/s; 0x61). EXEC steps OFF → ON → BESIDE → OFF (0x5F, payload 1, 3, 0). The chip reads ON, BESIDE, WAIT (amber), OVER, FAR (amber) or OFF |
| **FAR** | `dsky.cpp`, `specs.*` | With the target more than 5 km away horizontally (the expansion's own line of sight) the row reads FAR, and EXEC asks `TGT FAR?  PRO engage` on the message line; PRO sends 0x5F 5 (ON, confirmed) |
| **Frame** | `ap_frames.*` | The landing frame at 64 bytes: byte 3's bit 0 ENTRY apart from TGT's bits 1–5; floats 11–13 APPR SPD, the distance to the aim, the lean. 52- and 44-byte frames are still read |
| **Panel** | `panels.cpp` | DESCENT: while TGT is on, a plan view (north up) in the 1 g plot's place: the aim with 3 m and 10 m rings, the vessel on the target's bearing at the master's distance, its sideways velocity, BESIDE's target, the distance and bearing, the lean against 20° and the state |
| **Status strip** | `screen.cpp` | `LDG … TGT` or `TGT BESIDE` |

## Milestone 16 (0.16.0): the launch window

Spec E-37 (`Documents/Developer/Expansion_Autopilot_Modes.md` §9), with master 0.23.0, which solves and waits.

| Part | Where | What |
|---|---|---|
| **OPS 11 rows 4–7** | `dsky.cpp` | WINDOW (EXEC steps OFF → PLANE → PHASE → OFF: 0x3D then 0x3B; the value the time to the window), WIN AT (the plan's side; EXEC forces the other, amber, and back), PHASE (−180–180°, `----` in PLANE; 0x3E), LEAD (−300–300 s; 0x3C). LOFT, ROLL, MAX-G and ARM move to rows 8–11. INC reads `TGT` and the target's inclination while WINDOW is on |
| **NO PASS, NO PHASE** | `dsky.cpp`, `specs.*` | ARM asks `NO PASS?  PRO arm` or `NO PHASE?  PRO arm` on the message line; PRO sends 0x10 2 |
| **Frame** | `ext_target.cpp`, `ap_frames.*` | The 46-byte window frame 0xA1 in a slot of its own; the ascent frame's bits 3–7 and phase 12 WAIT |
| **Panel** | `panels.cpp` | ASCENT, with WINDOW on before the launch: a schematic globe (the equator, the target's plane, the launch heading) in the climb plot's place; the countdown, the side and azimuth, INC, PHASE's angle and error; NO PASS with what is left over; LATE in red |
| **Status** | `screen.cpp` | The strip reads `ASC WAIT`; P11's status line `WINDOW`, `WAIT T-mm:ss`, and at COMPLETE `TGT +3.2 AHEAD` (the target's angle at insertion, for the next PHASE) |

## Milestone 19 (0.19.0): the event sequencer

Spec E-40 (`Documents/Developer/Expansion_Autopilot_Modes.md` §12, as built §12.9), with master 0.26.0, which watches the rules and acts.

| Part | Where | What |
|---|---|---|
| **OPS 3 SEQUENCER** | `seq_list.*`, `dsky.cpp` | The list: ten rule rows and ARM. A rule row reads its trigger (`ALT RISES 55 km`), its state (READY, OFF, ARMED, WAIT, FIRED, BLOCKED in amber), its action (`CAG 3`) and its delay or `then next`; EXEC turns it off and on, PAGE or softkey A EDIT opens it; EXEC on the first empty row makes a new one. The rule: WHEN (21 sources), IS (ABOVE, BELOW, RISES THRU, FALLS THRU; BECOMES, LEAVES for SITUATION; ENTERS, LEAVES for ATMO; CHANGES for SOI), VALUE, THEN (11 actions), WITH, AFTER 0–60 s, THEN NEXT (waits for the rule before), DELETE (a request answered by PRO). ARM uploads the list (0x78 CLEAR, 0x79–0x7B three commands a rule, 0x7C ARM with the count and a Fletcher-16 checksum), paced into the queue, and reads LOADING until the master's frame shows the same checksum armed; SEQ ERROR or A/P INHIB otherwise. Nothing changes while armed. The P00 index gains it after RECORDER |
| **Store** | `seq_list.cpp` | The list per vessel on the card, `/SEQ/<hash of the vessel's name>.SEQ` (`KCSQ`, the name, the rules, an XOR), saved 2 s after a change, read when the vessel changes |
| **Frame** | `ext_target.cpp`, `seq_list.cpp` | The 10-byte frame 0xA0 in a slot of its own: armed, done, error, refused; the fired and blocked masks; the last fired; the checksum |
| **Status** | `screen.cpp` | The status line `RULE n`, LOADING or ARMED; a firing reads `SEQ n: action` in green on the request line for 3 s, on any page |

## Milestone 18 (0.18.0): the spaceplane ascent

Spec E-45 (`Documents/Developer/Expansion_Autopilot_Modes.md` §7, as built §7.11), with master 0.25.0, which flies it.

| Part | Where | What |
|---|---|---|
| **OPS 12 SPACEPLANE** | `dsky.cpp` | Eleven rows: TGT Ap and INC (P11's own, 0x01, 0x02), CLIMB 5–30°, RUN ALT 3,000–25,000 m step 500, RUN Q 10–80 kPa, FADE 0.5–5 m/s² step 0.1, SW SPEED 800–2,200 m/s step 50, ZOOM 10–45°, ENGINE AG and INTAKE AG 0–10 (0 reads OFF) (0x07–0x0E), ARM (0x0F 1 or 0; reads the phase while armed, `ON OPS 11` while the rocket profile is). P11's ARM reads `ON OPS 12` while the spaceplane flies. The P00 index gains SPACEPLANE after ASCENT (and its rows read their own autopilots again: TAKEOFF & LANDING from the aircraft frame's byte 7, ROVER and POINTING each on their own row). HEAT, NO THRUST, AIRBORNE and RTO, from the ascent frame's byte 3 as they come on, are fault messages on OPS 12 (37 NO THRUST and 38 HEAT are the expansion's own labels) |
| **Frame** | `ap_frames.*` | The 0xA1 frame with page byte 12 (the window's sync and length, the same slot): phase, byte 3, the two groups, the six settings' echo, the acceleration, the skin fraction and q; the ascent frame's byte 3 |
| **Panel** | `panels.cpp` | Altitude against speed with the RUN Q line (Kerbin's air, a guide), RUN ALT and SW SPEED, and the track; the phase, the loop and q; the acceleration against FADE; the skin temperature against 80 % and 90 % |
| **Status** | `screen.cpp` | The strip reads `SPL` and the phase; OPS 12's status line the phase and the loop (`SPEED RUN  AIR`); the NOW column Ap, INC, pitch by CLIMB and ZOOM, altitude by RUN ALT, speed by SW SPEED |

## Milestone 17 (0.17.0): TOGA and LAND

Spec E-35, E-34 (`Documents/Developer/Expansion_Autopilot_Modes.md` §6, §8, as built §8.9), with master 0.24.0, which flies them.

| Part | Where | What |
|---|---|---|
| **OPS 82 TAKEOFF & LANDING** | `dsky.cpp` | Nine rows: TOGA (0x17; reads OFF, ROLL, ROTATE, CLIMB), VR, ROTATE, CLIMB, GEAR UP (0x18–0x1B), LAND (0x1C; reads OFF, APPROACH, FLARE, ROLLOUT, DONE, or UNSTABLE in amber), FLARE, SINK, RWY HDG (0x1D–0x1F, step 10, wrapping). The P00 index gains it after AIRCRAFT; reasons 34 RTO, 35 NOT LINED UP and 36 UNSTABLE are fault messages raised on OPS 82 |
| **Frame** | `ext_target.cpp`, `ap_frames.*` | The 44-byte frame 0xA2 in a slot of its own (the phases, the failing check, the settings' echo, the runway numbers); the aircraft frame's byte 7 (the phases), lateral mode RWY and throttle mode TOGA |
| **Panel** | `panels.cpp` | The runway from above, threshold left, with the vessel on it and the distance to go and off the centreline; the slope from the side with the slope error; TOGA's and LAND's phases and the failing check; IAS against VR |
| **Status** | `screen.cpp` | The strip leads the aircraft's modes with `TOGA ROLL`, `LAND FLARE` and the like; OPS 82's status line the phase, `UNSTABLE` in amber, `LANDED`; the NOW column IAS by VR, pitch by ROTATE, V/S by CLIMB and SINK, radar by GEAR UP and FLARE, heading by RWY HDG |

## Host tools

```
python3 tools/host_build.py --all
```

- **Compile:** every file with `-Wall -Wextra -Werror` against the stand-ins in `tools/host/` (the master's, with I2C target mode, pin interrupts, WS2812Serial and the local bus). The displays' library is built with it, against the displays' framebuffer stand-in for the LT7683 (`Software/Displays/tools/host_stubs_fb`).
- **Config check:** the EXT address, sync byte and status length, the BACKLIGHT frame, every status frame's sync byte and length, and the panel-state frame's (0.7.0), against KCMk1_Master's `config.h` and `infodisp_link.*`.
- **Checklists:** `tools/gen_checklists.py --check`, `checklists_data.h` against the manual's chapter 9 (skipped with a note when python-docx is not installed).
- **Selftest** (`tools/tests/selftest.cpp`), 578 checks, keyed as 0.12.0 keys them: the boot hold; the status read; OPS and ERR, CLEAR and RESUME; EXEC with its command, checksum, EXT_INT_1, ACK and echo; values typed as written (too many digits, a point on a whole-number row, sign, a third decimal, out of range, CLEAR back a keystroke), chaining and `++`; the encoder (ITEM n and a turn, highlight, steps, HDG wrap, the push opening and sending, the quadrature decoder, push debounce); REFUSED as a fault message, FAULT SUMM flashing, ACK, MSG RESET, MASTER SILENT and LINK BACK, a full queue; P30 arm and EXEC (flashing while the burn waits) and BURNING, a setting's EXEC, a toggle; P91 MARK; the index; SPEC over OPS and RESUME back, SYS SUMM and FAULT SUMM; the key lights (EXEC white, amber and green, MARK), brightness and the cap; dropped frames; the summary; RST; the pages (the highlight, an entry in amber, nothing redrawn when nothing changes, a disconnect reason as a message, cleared from the line by MSG RESET and not raised again, NO MASTER); Simpit (no handshake while the port is closed, retries every 2 s, the channels, nothing sent, the flags, the flight scene from FLIGHT_STATUS, a wrong size dropped, the NOW values and their formats, one cell redrawn for one new value, a vessel switch, leaving flight, the re-handshake after 10 s of silence); touch (an FT5316 stand-in: a tap on a row, a held sliding finger as one tap, the 150 ms gap, no tap through an entry, the menu's program buttons, any key closing the menu, brightness scaling and its delayed EEPROM write, the encoder reversed, NOW hidden, tap rows off, the lamp test under the cap and then key by key, the softkeys by touch and by key, the settings read back, a corrupt record, DEFAULTS); the programs (the body table against the displays', P20's values and circularising Δv, MARK and CHANGE, HOLD, P21's times and ENOUGH, P40 to 250 km, the Mun and Duna against hand-checked figures, the destination list, nothing queued for an input, P41, the index's 27 rows and its scrolling; P22's entry time, speed and angle and its Ap burn, P23's impact times and speed, P24's margins, P42's next node, Δv and burn direction against the equator and against a target whose orbit is built in an inertial frame and converted to what Simpit sends, all against figures worked independently in the test, and the atmospheres against the displays'); the checklists (35 lists and 577 rows, what each follows, `---` without a frame, the baseline set on the panel done but for the two arming switches, a switch flipped open and back, ticks, N/A written 2 s later, cleared, kept per vessel and read back, RESET LIST deleting the empty file, no card, the Information Display's AUTO and hand-picked screen and unit 1's input test, the Resource Display's preset, the 200 m gear row, both cautions with MSG RESET, a Plane, N/A silencing and demo, and a stale frame); the recorder (a flight played through the Simpit stand-in from the pad to recovery: LAUNCH, downrange against the integrated velocity, STAGE, MAX Q against q worked in the test, the ascent A/P and its commanded pitch, a fuel never sent left undrawn, ATMO EXIT, ORBIT, ×1000 warp, a burn, a vessel switch and back, an EVA, re-entry, the landing and touchdown figures, MARK, the files on the card and their columns, the summary's rows, P02's four views and their keys; a flight already in orbit, 60 s on another vessel, the console's index, files and deletes, the oldest deleted for room, CARD FULL, NO CARD, and a slow card losing whole rows only); the page graphics (0.9.0); the rendezvous rows (0.10.0: CIRC AT following the rule, flipped, kept, back to the rule on leaving and after a burn, Pe refused in the atmosphere, frozen while armed, 0x45 with Ap and Pe; MATCH's relative inclination and MATCH AT's nearer node and Δv against a target built in an inertial frame, 0x46 with the DN; P00 and P30 with a burn armed on P35; a reason on P35; TRANSFER's MATCH FIRST? asked on the message line, answered by PRO from any row, waiting through keying and 5 s, RESUME's no after the entry, refused over 5°, armed at once in plane, its time and CA, the CA as flown when KILL REL takes over and the highlight to EXEC; KILL REL's straight-line CA, KILL REL FAR? asked and answered, KILL NOW opening, FAR from the master; a 52-byte frame; the menu's P35; the safe heights against the displays'); the SPEC pages (0.12.0: SYS SUMM from FLIGHT_STATUS, VERSIONS from a `0xB5` frame, RESTART asked, refused and answered, ACTION GROUPS with `CAGSTATUS` and the control group, KEYS' named and typed keys, the throttle refusal and LOAD's question, CAMERA, WARP's events and typed time, FAULT SUMM's order, NEW and ACK and its 15, the checklist request on reaching orbit, dismissed for the phase and asked on the next, PRO opening OPS 1, AUTO PROG on touchdown); the master options (0.13.0: SPEC 25's rows from a `0xB6` frame, a value sent and echoed, a range ERR, chaining, A <> B on softkey C and ITEM 1; OPS 31's rows, a whole attitude chained, HOLD pending and echoed, ROLL FREE, NOW, softkey C to SPEC 25, the index's POINTING, A/P INHIB as a message from P31; ENG on the line, ENG FAIL on any page, PRO sending 0x67, FINISH ARMED, RESUME declining an offer and a new offer asking again, the offer's lapse); the landing options (0.14.0: OPS 63's ten rows, the arms and heights sent and echoed, a height out of range, CHUTE SAFE, DROGUE OUT and DONE, the strip, a 44-byte frame, CHECK GEAR satisfied by the gear down in KSP and silent with AUTO GEAR armed); landing TGT (0.15.0: row 11, OFF → ON → BESIDE → OFF and their payloads, APPR SPD and its range, FAR from the line of sight, its question and PRO's confirmed engage, FAR, WAIT and OVER from the master, the strip, ENTRY's bit apart, a 52-byte frame); the launch window (OPS 11's eleven rows, WINDOW's steps and the commands they send, WIN AT forced and back, PHASE and LEAD, INC reading TGT, NO PHASE's question and ARM 2, the strip's WAIT, the insertion angle); TOGA and LAND (0.17.0: OPS 82's nine rows, the engage and setting commands, the 0xA2 echo, ROLL and the strip, RTO as a message on OPS 82, LAND's UNSTABLE in amber and back to APPROACH, DONE); the spaceplane (0.18.0: OPS 12's eleven rows from the 0xA1 page-12 frame, ENGINE AG OFF, RUN Q and ENGINE AG sent, FADE out of range, ARM's 0x0F 1 and 0, the phase on ARM, P11's ARM reading ON OPS 12 and P12's ON OPS 11, the index's SPACEPLANE, the strip's SPL, HEAT and NO THRUST as messages); the sequencer (0.19.0: a new rule, the choices stepped and kept valid, values out of range, THEN NEXT refused on rule 1, DELETE by PRO, OFF and on, the list saved per vessel and read back, ARM's upload in order with the packing and the checksum, LOADING to ARMED on the frame, no edit while armed, FIRED and BLOCKED, the notice on another page and its 3 s, DISARM, DONE, SEQ ERROR, another vessel's list)). The Simpit stand-in in `tools/host/KerbalSimpit.h` is the master's, with a way for a test to play KSP.

```
python3 tools/host_build.py --test --shots <folder>
```

writes each page the selftest draws as a PNG (boot, the index, OPS 11, 30, 63 with a reason, 81 with an entry, pending, REFUSED and INFO, OPS 91, OPS typed, an ITEM chain, SPEC 27, 55, 91, 98 and 99, the checklist request, MENU, NO MASTER, OPS 81 and 30 with live Simpit values, the menu, SPEC 20, 21, 40 to the Mun and Duna, 41, and the index with the programs; OPS 1's index, BASELINE, NO CARD and CHECK GEAR; OPS 2's summary, events, four graphs, five profiles and CARD FULL).

```
python3 tools/recorder_dump.py --port /dev/ttyACM0 --out flights
```

copies the recorder's files off the card through the console (see the file's header).

## Bench checks

1. **Boot hold:** with the master running, the expansion's `status` shows released, and the master's `ext` shows it present with its firmware.
2. **Keys:** each key's press appears (`screen` after `OPS 8 1 PRO` on the keyboard), all 32 including the eighth column (RESUME, CLEAR, ., PRO), and each key's legend and colour match Figure 7-2 of the spec (`Documents/Developer/assets/Expansion_Keypad_Layout.png`). A wrong key means the matrix map in `keys.cpp` differs from the board.
3. **Encoder:** one detent moves one row; if the direction is wrong, set ENCODER to REVERSED in the menu (or build with `ENC_REVERSE=1`).
4. **Key lights:** the chain order matches the keys (A first, PRO last: the menu's LAMP TEST lights them in turn after 3 s); with every key white at full brightness the 5 V_LED current stays under about 0.9 A.
5. **Echo:** an ALT engaged from OPS 81 (ITEM 4 EXEC) shows ON within a cycle; with A/P INHIB, EXEC shows pending then REFUSED, and REFUSED is on the message line.
6. **Panel:** the boot screen, then the index (OPS 0); a page change (`OPS 30 PRO`, then `SPEC 20 PRO` and RESUME) repaints without flicker; the backlight follows the master's level.
7. **Simpit (E-14):** with the sixth port added to `Settings.cfg`, the strip shows the vessel in flight and the master's `ext` shows flags 0x0B (link, flight, released); NOW follows the vessel on OPS 81 (softkey A, NOW). Closing KSP shows NO KSP LINK within a second or two, and the keys do not stall while it is closed.
8. **Touch:** a tap's position lands where the finger is (if not, the axes differ from KCM_Touch's defaults: `touch.cpp`); the menu's buttons answer; a brightness change survives a power cycle.
9. **Checklists (0.7.0):** with the master 0.16.0, InfoDisp 1.29.0 and ResourceDisp 3.18.0: OPS 1 BASELINE follows the switches within a quarter of a second; SOLAR ARRAY on the Vehicle panel opens its row; picking a screen by hand on an Information Display opens its AUTO row; N/A marks survive a power cycle with a card in, and `/CHECK/` holds one file per vessel with marks.
10. **Recorder (0.8.0):** a launch from the pad shows `REC T+` on OPS 2 within a second; staging, the atmosphere's edge and orbit appear in EVENTS; ×1000 warp moves T+ a thousand times faster; after recovery, `flights` on the console lists the flight as RECOVERED and `tools/recorder_dump.py` saves its three files; the TRACK rows show no gaps (`rows lost` 0 on the INFO panel) for a whole flight.
11. **Page graphics (0.9.0):** OPS 81 engaged in flight: the IAS and ALT tapes move with the vessel and the cyan bugs sit at the targets; RIGHT SIDE in the menu goes to NOW COLUMN and back. A re-entry: SPEC 22 shows the yellow path entering the corridor, then TERMINAL below 1,000 m/s and 25 km; with CHUTE at ARM, `CHUTE FAST` shows while the Annunciator's CHUTE ENV is not green, and clears with it.
12. **Rendezvous (0.10.0):** with master 0.18.0 in orbit with a target in a nearby orbit: OPS 35 MATCH reads the same relative inclination as KSP's map; MATCH AT starts at the node KSP shows nearer; TRANSFER's time and closest approach after arming match KSP's encounter markers within a few per cent; OPS 30's CIRC AT follows the next apsis and turns to Ap with Pe in the atmosphere.
13. **Verbs (0.11.0):** replaced by 14; the verbs are gone from 0.12.0.
14. **Keyboard (0.12.0):** with master 0.19.0: SPEC 98 in orbit reads KSP's crew, CommNet and Δv; SPEC 26 with a group bound to a light toggles it and the chip follows; SPEC 28 changes the camera; SPEC 55 TO Ap warps to the apoapsis; SPEC 91 lists the master's and Sys Info Display's versions; reaching orbit with the ORBIT list open asks CHECKLIST 9.4 OPEN on the message line.
15. **Master options (0.13.0):** with master 0.20.0, the checks in the master's README item 28, keyed here: SPEC 25 ITEM 1 EXEC shows DAP B on the strip; OPS 31 ITEM 2 +30 +90 EXEC then ITEM 1 EXEC turns the vessel and the panel's nose meets the target; ITEM 4 EXEC frees roll; a burn's flameout brings ENG FAIL on any page, and PRO stages and finishes it.
16. **Landing options (0.14.0):** with master 0.21.0, its README item 29 keyed here: OPS 63 ITEM 9 EXEC and ITEM 10 EXEC; the rows follow CHUTE SAFE, DROGUE OUT and DONE; the M and G marks pass the radar pointer as the drogue, the main and the gear go; CHECK GEAR never shows with AUTO GEAR armed.
17. **Landing TGT (0.15.0):** with master 0.22.0, its README item 30 keyed here: OPS 63 ITEM 11 EXEC steps ON, BESIDE and OFF; the plan view shows the lander closing on the cross and the state; with the target 8 km off the row reads FAR and EXEC asks before engaging.
18. **Launch window (0.16.0):** with master 0.23.0, its README item 31 keyed here: OPS 11 ITEM 4 EXEC reads PLANE with a countdown and the globe; ITEM 5 EXEC flips to the other side in amber and back; ITEM 4 EXEC again reads PHASE with PHASE's value; ITEM 11 EXEC goes to WAIT (`ASC WAIT` in the strip), asking first when NO PASS.
19. **TOGA and LAND (0.17.0):** with master 0.24.0, its README item 32 keyed here: OPS 82 ITEM 1 EXEC reads ROLL, ROTATE and CLIMB in turn and the strip leads with `TOGA`; ITEM 6 EXEC with the threshold targeted reads APPROACH, the panel's runway puts the vessel on the extended centreline and the slope dot on the line; UNSTABLE shows in amber when 30 m off at 100 m.
20. **Spaceplane (0.18.0):** with master 0.25.0, its README item 33 keyed here: OPS 12 ITEM 9 +n EXEC sets ENGINE AG to the engines' mode-switch group; ITEM 11 EXEC reads TAKEOFF, CLIMB, SPEED RUN in turn, the strip `SPL` and the phase, the panel's track climbing along the RUN Q line; the ACCEL bar falls under FADE before SWITCH; INTAKE AG OFF fires nothing.
21. **Sequencer (0.19.0):** with master 0.26.0, its README item 34 keyed here: OPS 3, EXEC on row 1 makes ALT ABOVE 0, CAG 1; ITEM 3 +500 EXEC; PAGE; ITEM 11 EXEC reads LOADING then ARMED, the master's `seq` the same rule; climbing past 500 m toggles group 1, the line reads `SEQ 1: CAG 1`, the row FIRED, ARM DONE. Power the expansion off and on: the list is back for that vessel and not for another.
