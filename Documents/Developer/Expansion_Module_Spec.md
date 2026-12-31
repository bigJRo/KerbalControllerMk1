# Kerbal Controller Mk1 — Expansion Module Specification

**Organization:** Jeb's Controller Works  
**Author:** J. Rostoker  
**Version:** 0.63 (Draft)  
**Date:** 2026-12-30  
**Document type:** Developer — Hardware Design Specification

---

## 1. Purpose and Scope

This document specifies the KCMk1 Expansion Module: a separate enclosure with a 32-key keyboard and one 7" touch display in landscape. It becomes the controller's autopilot interface and also runs programs of its own. It connects to the main controller through the RJ45 link (shielded Cat6) and the USB-C panel mount that are already fitted, but reserved, on the main enclosure (Hardware Reference §10).

Version 0.4 brings the May 2026 draft in line with the controller as built. The master firmware (`Software/KCMk1_Master`) now runs every autopilot, and the 7" display driver (KC-01-1911) is a proven board. §2.1 lists the decisions this revision rests on.

Version 0.5 records the concept chosen from the mockup review. The expansion has a single landscape screen over the keypad, and the flight graphics for the autopilots go on the Information Displays instead of a second expansion screen (§8.4), so no view is drawn twice.

Version 0.6 puts the whole expansion on one microcontroller. A purpose-built Expansion Main Board carries one Teensy 4.1 that draws the display, reads the keypad through a keypad scanner chip, runs the programs and answers the master on the EXT bus. The separate expansion Teensy, its carrier board, the routing board and the USB hub are gone.

Version 0.51 describes the Shuttle-inspired interface (E-47) as built in expansion firmware 0.12.0: the 4 × 8 keyboard and its OPS, SPEC and ITEM keying replace the Apollo DSKY keypad of PROG, VERB and NOUN (§2.1 D11–D14, §7.1, §7.6, §8.2). The design and its reasons are in `Expansion_Interface_Design.md`.

Signal protection on the external interface is defined in Hardware Reference §8.4 and §10, and is unchanged.

---

## 2. Functional Overview

The expansion module provides:

- **A keyboard**: 32 keys in 4 rows of 8 (Kailh Choc V1, SK6812MINI-EA per-key RGB backlight) and one rotary encoder at the top right, over the gap left of RESUME (E-49), keyed in the Shuttle's way: OPS, SPEC and ITEM, finished with PRO or EXEC (§7).
- **One 7" 1024×600 capacitive touch display, in landscape**: the same panel as the main controller's four displays, driven from the Expansion Main Board (§8).
- **The autopilot interface.** The keypad and the display operate the master's autopilots: ascent, aircraft and rover hold, orbital (burn) and landing (§4.3). Once the expansion passes its bench checks, the autopilot consoles move off Information Display 2 (§4.4).
- **Its own programs**: planning, calculators and data pages that do not fly the vessel (§4.5).

Everything runs on **one Teensy 4.1** on the Expansion Main Board (D10). It draws the display, reads the keyboard through a TCA8418 keypad scanner and the encoder directly, drives the key backlights, runs the keying and the pages, and is a target on the master's EXT bus. It has one Kerbal Simpit link for everything the pages and programs show.

### 2.1 Decisions in this revision

| # | Decision | Replaces |
|---|---|---|
| D1 | **Role: both.** The expansion drives the master's autopilots (the master keeps all autopilot logic) and runs its own non-flying programs | The expansion ran the autopilot programs and orbital math and sent commands to the master |
| D2 | **The master polls the expansion on the EXT bus.** The main controller is I2C master on `Wire1` (SDA_EXT / SCL_EXT); the expansion is a target. The expansion pulls EXT_INT_1 to ask for a poll. This is the same pattern as every other board in the system | The expansion was I2C master on SDA_EXT and the main controller a target |
| D3 | **The display circuit is the 7" TFT Display Driver's** (KC-01-1911 V2.1: Teensy 4.1 + LT7683, ER-TFT070A2-6-5633 1024×600 panel, capacitive touch), copied onto the Expansion Main Board with the same Teensy pin map, so the display firmware library (`KerbalDisplayCommon`, `KCMk1_SystemConfig`) works unchanged | New RP2040 + SSD1963 5" boards (KC-01-EX30 / EX31, v0.3); a KC-01-1911 board in a slot (v0.4, v0.5) |
| D4 | **The expansion has its own Kerbal Simpit link** for the flight data its pages and programs show. About 210–240 bytes per update (≈ 2–2.5 kB/s at the 125 ms refresh rate) is not forwarded over EXT | One link for the expansion Teensy and one for the display driver (v0.4, v0.5) |
| D5 | **The autopilot interface moves entirely to the expansion.** The Information Display 2 consoles stay until the expansion's autopilot pages pass their bench checks, and are then removed from Information Display 2 and the manual | Not covered |
| D6 | **Autopilots are operated with keys plus console pages.** The display shows the selected autopilot's page (modes, setpoints, status), like today's consoles. The keys do the work; touch is secondary | Verb / noun entry |
| D7 | **One landscape screen over the keypad.** A single 7" display (1024 × 600) stands above the keypad. The panel is 244 × 245 mm as modelled (§5.3; the concept said about 205 × 240) | Layout A: two 7" displays in portrait, about 260 × 305 mm (v0.4 draft) |
| D8 | **No A/P OFF on the expansion.** Autopilots are switched off from the main controller: the A/P switch, or the RHC stick button. The expansion engages, sets and disengages individual modes only | The consoles' A/P OFF button |
| D9 | **Autopilot flight graphics go on the Information Displays.** The expansion screen shows the page you work with: the program, its modes, setpoints and registers. What the autopilot is doing to the flight (targets, predicted paths, bugs) is drawn on the existing Information Display screens (§8.4) | A graphical left display on the expansion (v0.4 draft) |
| D10 | **One microcontroller and one main board.** The Expansion Main Board (KC-01-2701 / 2702) carries the Teensy 4.1, the display circuit, a TCA8418 keypad scanner, the encoder and LED connections, the RJ45 link with its signal protection, and the power supplies. The keyboard PCB has only switches, diodes and LEDs | An expansion Teensy on a carrier board (EX23), a separate display driver, a routing board (EX10) and a USB hub (v0.5) |
| D11 | **Keys work a page by OPS, SPEC and ITEM** (E-47; owner, 2026-12-29). `OPS nn PRO` opens a program; `SPEC nn PRO` opens a page over it, and RESUME goes back; `ITEM n +value EXEC` sets row n, and `ITEM n EXEC` (or EXEC alone on the highlighted row) engages, arms, flips or acts. PRO answers requests and has no meaning on a row (§7.6) | Highlight and PRO: the encoder or NOUN picked a row, digits and ENTR set it, PRO acted (2026-12-23, expansion 0.1.0–0.11.0); before that, Apollo verb / noun codes |
| D12 | **The encoder stays** (E-20), over the gap left of RESUME (E-49): turn moves the highlight or steps an open entry; push opens an entry holding the row's value, or sends it, as EXEC | A 26th key in its place; push as ENTR (to 0.11.0) |
| D13 | **Program numbers as before** (E-19), now OPS numbers: OPS 0 index, 1 CHECKLIST, 2 RECORDER, 11 ASCENT, 30 ORBITAL, 31 POINTING (E-48), 35 RENDEZVOUS, 63 LANDING, 81 AIRCRAFT, 91 ROVER. The data programs (20–24, 40–42) and the pages that replaced the verbs are SPECs (§7.6.1) | P00–P91 chosen with PROG; before that, a plain sequence P01–P05 |
| D14 | **A decimal key.** Values are typed as written, with the point where it falls; a row has a most number of decimals (§7.6.3) | Fixed decimals per row, digits filling from the right (2026-12-23, to 0.11.0) |
| D15 | **Faults on a message line** (E-47): every disconnect or refusal reason, REFUSED, a link lost or back, a checklist caution or a card error is a message, kept 15 deep on FAULT SUMM (SPEC 99), acknowledged with ACK and cleared with MSG RESET | The banner's last reason, RSET, and `V05 N09` (0.11.0) |
| D16 | **One interface** (owner, 2026-12-29): the Shuttle-inspired one, with no Apollo alternative, no dual legends and no interface switch | — |

---

## 3. External Connections

The expansion unit has two connectors on its enclosure panel, matching the main enclosure (Hardware Reference §10).

The link to the main console is an RJ45 over shielded Cat6 carrying 12 V and all five signals (Hardware Reference §10.2; `Preorder_Review.md` 13). The main side is built (Ctrl Module Extension KC-01-1712 Rev B, CN2); the expansion side is the Expansion Main Board's CN1 from Rev A (2026-12-21).

### 3.1 RJ45 Link

**CN1** on the Expansion Main Board is the same jack as the main side's CN2: Ckmtw R-RJ45R08P-C000 (LCSC C386757), 8P8C, right angle, shielded, no magnetics, 1.5 A per contact. The cable is shielded Cat6, straight through, so both ends use the same pin numbers and no harness is wired by hand.

| Pin | Pair | Signal | Direction | At the expansion end (KC-01-2702 Rev B) |
|:-:|:-:|---|---|---|
| 1 | 1/2 | SDA_EXT | Bidirectional | I2C data. The master is bus master (D2). LTC4311 and pull-ups on the Ctrl Module only; at this end an ESD clamp (D2) only. Teensy pin 25 (Wire2) |
| 2 | 1/2 | GND | — | SDA return and power return |
| 3 | 3/6 | SCL_EXT | Master → Expansion | I2C clock, driven by the master. As pin 1 (D2). Teensy pin 24 |
| 4 | 4/5 | V_12 | Main → Expansion | 12 V through F1 on the Extension; here D1 (SS34) and F1 (1.5 A hold) to the converters |
| 5 | 4/5 | GND | — | Power return, twisted with the 12 V |
| 6 | 3/6 | RST | Main → Expansion | Active-low. 47 Ω series at the Ctrl Module; here 10 kΩ pull-up (R17), then 100 Ω (R18) and 100 nF (C12) to the Teensy's RST; ESD clamp D3 |
| 7 | 7/8 | EXT_INT_1 | Expansion → Main | Active-low, "poll me" (§9.2). Here 47 Ω series (R19) from Teensy pin 0; 47 Ω series and 4.7 kΩ pull-up at the Ctrl Module (master pin 33); ESD clamp D3 |
| 8 | 7/8 | EXT_INT_2 | Main → Expansion | Spare (§9.2). 47 Ω source (R29) at the Ctrl Module; here 4.7 kΩ pull-up (R16) to Teensy pin 11, so a later use needs firmware only; ESD clamp D3. Master pin 32 |
| Shell | — | GND | — | Shell pins 13, 14 straight to GND, as at the main end. Neither enclosure has a chassis ground to keep apart from, and the ground already runs in pins 2 and 5 |

**ESD.** Two TI TPD4E05U06DQAR (LCSC C138714) clamp the five signals to ground right behind the jack, wired as on the Extension: D2 on SDA_EXT and SCL_EXT, D3 on RST, EXT_INT_1 and EXT_INT_2. The jack's LED pins are not connected.

**Panel (owner, 2026-12-21).** As on the main enclosure: a PENGLIN PL173 RJ45 coupler in the expansion enclosure's panel (Ø28 mm flange outside, a Ø22.7 mm hole with two flats 21.2 mm apart, as the main back panel; file the flats if its thread is larger than M22), and a short shielded Cat6 patch cord inside from the coupler to CN1 (Cable Matters 160012, 1 ft, as KC-01-1000 item 44, unless the enclosure needs another length). CN1 can then sit anywhere on the board edge. **Superseded (owner, 2026-12-25):** the Adafruit 4215 RJ-45 round panel mount extension cable (30 cm) in place of the PL173, in the Back's hole C (Ø25, flats 24); its own lead plugs into CN1, so there is no patch cord.

**RST** is the master's display reset line (master pin 2): asserting it reboots the four main displays and the expansion together. At the expansion it reaches the Teensy's RST input (pin 1), as on the 7" display drivers.

### 3.2 USB-C Panel Mount Connector

The link carries USB 2.0 High Speed from the main controller's Hub 2 Port 4 (USBC2, Hardware Reference §7.7) to the Expansion Main Board. The two enclosures' USB-C sockets are joined by a standard USB-C cable, 1 m maximum.

**Main enclosure:** the rear USB-C is an **Adafruit 4218**, a USB-C round panel-mount extension (KC-01-1000 item 13): the socket is on the rear panel, and its own lead ends inside in a USB-C plug that goes straight into the Ctrl Module's USBC2. There is no feedthrough and no separate internal cable. The 4218's wire list does not show the socket's second USB 2.0 pair, so the link is tested with the external cable's plug both ways round (E-26).

**Expansion enclosure (owner, 2026-12-24; E-27):** the same **Adafruit 4218** as the main enclosure, in the back shell (§5.3; hole 21.5 to 27 mm, panel up to 16 mm, about Ø29.5 mm over the nut). Its lead ends in a USB-C plug, which goes into a **USB-C socket to Micro-USB plug adapter** (KUXIYAN, model number 757818460778, Amazon ASIN B07VBV1PY5, chosen by the owner; KC-01-2000 item 20) plugged into the Teensy. The two ends of the link are therefore alike, and the 4218's missing second pair (above) applies at both: the external cable is tested both ways round at each end (E-26). The adapter must pass USB 2.0 data, not charge only; that is part of the same bench check.

VBUS carries no power: the Ctrl Module's USBC2 leaves it unconnected, and the expansion is powered by V_12 on the RJ45 link (§3.1). There is no signal conditioner: the link starts at a hub port on the Ctrl Module, and the ≈ 2 m from there to the Teensy is well inside USB 2.0's 5 m (§6, Hardware Reference §8.4).

---

## 4. Internal Architecture

### 4.1 Block Diagram

![Figure 4-1: Expansion Module block diagram. Enclosure connectors, the Expansion Main Board with its Teensy 4.1, the 7-inch panel, keyboard and encoder, with the power, I2C, USB, signal and display-bus paths](assets/Expansion_Block_Diagram.png)

*Figure 4-1: Expansion Module block diagram. Power is red, I2C purple, USB blue, discrete signals green and the display bus dark grey. Drawn by `assets/gen_expansion_diagrams.py`; the SVG is alongside.*

**Teensy 4.1 pins.** The display pins are those of the KC-01-1911 V2.1 (`KCMk1_SystemConfig.h`), so the display library needs no change. The expansion uses the pins the 1911 leaves free, and the audio pins it no longer needs (the DFPlayer is not fitted).

| Teensy pin | Use | On the 1911 |
|---|---|---|
| 14–23, 26, 27, 38–41; 31–37; 9 | LT7683 8080 16-bit bus and control; backlight | Same |
| 3, 4, 5, 6 | Touch reset, software I2C (SCL_LOCAL, SDA_LOCAL), touch INT. The TCA8418 shares this bus | Same, touch only |
| 24, 25 (Wire2) | EXT bus, target at 0x15 | Module bus |
| 0, 1 | INT_BUS → EXT_INT_1 through 47 Ω (R19); RST from the master through the 100 Ω + 100 nF filter (R18, C12) | Same |
| 2 | Keypad INT from the TCA8418 | Not connected |
| 7 | TCA8418 RESET (KEY_RST) | DFPlayer serial RX |
| 10 | Encoder push (BTN_EN, active high) | Not connected |
| 29, 30 | Encoder A, B (Rev B; Rev A had them the other way round) | Tone amplifier |
| 28 | LED data, through the SN74AHCT1G125 | Not connected |
| 11 | EXT_INT_2 input (spare) | DFPlayer BUSY |
| 8, 12, 13 | Spare | DFPlayer serial TX; not connected |
| microSD | Assets | Same |

### 4.2 I2C Buses

| Bus | Master | Targets | Carries |
|-----|--------|---------|---------|
| EXT (SDA_EXT / SCL_EXT) | Main controller Teensy 4.1 (`Wire1`, pins 17 / 16) | Expansion Teensy 4.1 (`Wire2`, pins 24 / 25), 0x15 | Autopilot commands up; autopilot status and summary down (§9) |
| Local (software I2C, pins 4 / 5) | Expansion Teensy 4.1 | FT5316 touch (0x38), TCA8418 keypad scanner (0x34) | Touch points and key events |

The local bus stays on the Expansion Main Board and the panel cable; it never leaves the expansion.

### 4.3 Autopilot Integration

The master keeps every autopilot: its control laws, the arbiter, the interlocks (A/P INHIB, ENGINE SAFE, the A/P disconnect) and the disconnect reasons. The expansion is a remote console:

- **Commands up.** A key action becomes the same command the Information Display 2 consoles send today: engage or disengage a mode, set a setpoint, A/P OFF, ARM / DISARM. It reaches the master as a short command frame on EXT. The master applies the same rules as for the consoles: refusals are printed on the KSP screen, and a refused command is never echoed.
- **State down.** The master sends the expansion the status frames it sends Information Display 2 today: ascent 0xA5, aircraft 0xA6, rover 0xA7, orbital 0xA8, landing 0xA9 and the 9-byte summary 0xAA (I2C spec §15.5). The expansion Teensy draws the page from them.
- **Interlocks and HOLD are unchanged.** The panel switches and the HOLD button work as they do now, with or without the expansion.
- **Flight graphics on the Information Displays (D9).** The master keeps sending the status frames to Information Display 2, which draws the autopilot graphics of §8.4 from them. While an aircraft mode is engaged the master also sends Information Display 1 the aircraft frame, for the AIRCRAFT screen's targets (master 0.15.0, E-23).
- **No A/P OFF on the expansion (D8).** Switching every autopilot off stays on the main controller: the A/P switch to INHIB, or the RHC stick button. The expansion disengages one mode at a time (PRO on an engaged mode).

### 4.4 Migration from Information Display 2

1. **Until the expansion passes its bench checks,** the consoles on Information Display 2 stay as they are. The master serves both: it takes commands from either and sends state to both.
2. **Afterwards,** the consoles (ASC, ACAP, RVAP, ORAP, LDAP), the A/P sidebar key and the autopilot rules of the mission screen are removed from Information Display 2. Key 6 becomes MAP, the new ROVER MAP screen (§8.4). This is built as a compile-time switch (owner, 2026-12-26; InfoDisp 1.28.0): `INFO_DISP_EXPANSION_CONSOLE` in `KCMk1_InfoDisp.h`, 0 by default, keeps the consoles; built as 1, key 6 is MAP, the TGT key's ring loses MAP, and no key reaches a console. The mode annunciator and the screens' autopilot marks stay in both builds. Information Display 2 is rebuilt with 1 once the expansion passes its bench checks. The master keeps sending Information Display 2 the autopilot status frames, which now feed the graphics of §8.4 instead of the consoles. The Technical Information Manual (chapter 4) is updated to match.
3. **Without the expansion,** the controller then has no autopilot console; HOLD still works, and the Information Displays still show what an engaged autopilot is doing.

**Build switches** (owner, 2026-12-27: every firmware can be built with or without the expansion). Each firmware whose behaviour changes with the expansion has one switch, set in its header or with `-D`:

| Firmware | Switch | Default | With the expansion (1) | Without (0) |
|---|---|---|---|---|
| Master | `KCM_EXPANSION` (`config.h`) | 1 | The EXT link: the expansion found at boot or later, EXPANSION NONE when absent, so this build also serves a controller without one | Nothing of the link built; Wire1 idle; boot line EXPANSION NOT BUILT (master 0.17.0) |
| Information Display 2 | `INFO_DISP_EXPANSION_CONSOLE` (`KCMk1_InfoDisp.h`) | 0 | Key 6 is MAP; the five consoles are not reached (1.28.0) | The five consoles on key 6 (A/P) |
| Resource Display | `RESOURCE_DISP_EXPANSION` (`KCMk1_ResourceDisp.h`) | 1 | Status byte 4, the preset, for the checklists | The 4-byte status of 3.17.0 (3.19.0) |

The defaults build a controller that works with or without the expansion; Information Display 2 keeps its consoles until the expansion passes its bench checks (E-16). The Information Displays' AUTO bit and the ROVER MAP marks have no switch: without the expansion they cost nothing and nothing reads them. The Annunciator, the Systems Information Display and the panel modules do nothing for the expansion, so they have none.

### 4.5 Expansion Programs

Programs that compute or display but do not fly the vessel run on the expansion Teensy, from its own Simpit data. From expansion 0.12.0 they are **SPEC pages** with the numbers they had as programs (SPEC 20 is the former P20, and so on): they open over whatever OPS page is up, and RESUME returns to it (§7.6.1). Any future program that needs to fly the vessel is added to the master as an autopilot, and the expansion gets a console page for it.

**The first set (owner, 2026-12-24; E-15).** They work as the autopilot pages (§7.6): numbered rows, `ITEM n +value EXEC` to set an input, `ITEM n EXEC` to flip a toggle. Inputs are kept on the expansion and never sent. HOLD freezes a program's values until HOLD again.

| Page | Shows |
|---|---|
| SPEC 20 ORBIT DATA | Ap, Pe, the time to each, period, inclination, eccentricity, SMA, speed, the Δv to circularise at Ap and at Pe. MARK keeps a snapshot, shown beside the live values with the change |
| SPEC 21 MANEUVER | The node's time, Δv and burn time, when to start the burn, the stage's and vessel's Δv against it, the node's heading and pitch |
| SPEC 40 TRANSFER | A Hohmann transfer from the current orbit to an altitude (both burns and the time), or to a moon of the current body or another planet (the first burn or the ejection, the time, and the ideal phase angle). Orbits are taken as circular and coplanar; there is no live phase angle, as Simpit gives no body positions |
| SPEC 41 TARGET | Distance, closure rate, relative speed, bearing, elevation, the time to arrive at the current closure, the Δv to stop |

Built in expansion firmware 0.5.0 (`programs.cpp`).

**The second set (owner, 2026-12-26; E-15).** The same key model. The index (OPS 0) lists every OPS program and SPEC, 23 rows, and scrolls to keep the highlighted row on its eleven-row page.

| Page | Shows |
|---|---|
| SPEC 22 ENTRY | TGT Pe (an input), Pe, the atmosphere's top, ENTRY / NO ENTRY / IN ATMOSPHERE, the time to the atmosphere, the speed and flight path angle there, and the Δv at Ap that puts Pe at TGT Pe |
| SPEC 23 SURFACE | Radar and sea-level altitude, vertical, ground and surface speed, the time to impact at the present descent rate, the time and speed of a free fall with no thrust or drag, surface gravity, the ground track |
| SPEC 24 DELTA-V | The stage's and vessel's Δv and burn times, against circularising at Ap, the node, and escape from here; what is left after each (negative is a shortfall) |
| SPEC 42 PLANE CHANGE | REF, flipped with EXEC: EQUATOR (to TGT INC, an input) or TARGET (into the target's plane). The change, the next node (equatorial, or relative to the target), the time to it, the speed there, the Δv and the burn direction (NORMAL or ANTI-NORMAL), and the Δv at the other node. Elliptic orbits. Simpit sends no target orbit, so the target's plane is derived from its direction, distance and relative velocity with the vessel's own orbital velocity, which holds while both orbit the same body |

Built in expansion firmware 0.6.0. The data adds Simpit's burn time channel and the orbit's LAN, argument of periapsis and anomalies; the body table adds each atmosphere's top.

### 4.6 Planned Autopilot Modes and the Event Sequencer

Chosen by the owner on 2026-12-26 (E-31 to E-40), with E-45 added on 2026-12-27; designed one at a time, smallest first, in `Expansion_Autopilot_Modes.md` (owner, 2026-12-27). Each flies the vessel, so each is built on the master as an autopilot mode (§4.5) and gets rows on its expansion page (the Page column gives its OPS program); the Information Display 2 consoles do not gain them. Outline designs only: the control laws, frames and rows are written when each is designed. Where a mode extends a console the existing exclusivity holds (one attitude owner and one throttle owner, Mission_Autopilot.md §7.6).

| # | Mode | Page | Does | Data and controls | Notes |
|---|---|:-:|---|---|---|
| E-31 | **MATCH PLANE** | OPS 35 | An INC burn into the target's plane, at the nearer relative node | The target's plane from its direction, distance and relative velocity with the vessel's orbital velocity, as SPEC 42 REF TARGET (§4.5); SAS normal / anti-normal, throttle, warp-to | The burn executor's INC path with a different input. Both craft about the same body |
| E-32 | **KILL REL** | OPS 35 | Point anti-target and burn until the relative speed is under a threshold, then hand to APPR if armed | Target speed and direction (Simpit target); SAS anti-target, throttle | Fires at closest approach when armed ahead: the time to it from the relative position and velocity, taken as straight-line |
| E-33 | **CIRC** | OPS 30 | Circularise at the next apsis | Ap, Pe, their times; as the Ap and Pe burns | One PRO, in place of setting Ap or Pe to the other apsis |
| E-34 | **LAND** (aircraft) | OPS 82 | After NAV and GS: flare at a radar height to a sink rate, throttle to idle at touchdown, wheel brakes and wings level to a stop | Radar altitude, V/S, IAS, situation; pitch, roll, throttle, brakes | Settings: flare height, touchdown sink rate. Disconnects to the pilot on a go-around (throttle forward) |
| E-35 | **TOGA / TAKEOFF** (aircraft) | OPS 82 | Full throttle, wings level on the runway heading, rotate at Vr to a pitch, climb at a V/S; gear up above a radar height | IAS, radar altitude, heading; pitch, roll, throttle, gear | Settings: Vr, rotate pitch, climb V/S, gear-up height. Hands over to ALT / HDG / IAS once the climb is set |
| E-36 | **TGT** (landing) | OPS 63 | DESC / HOVR with a lateral loop: tilts to translate toward the target flag or vessel and settle over it | Target distance and bearing; attitude loop, throttle | The only way to say where to land without coordinates. Tilt limit and approach speed as settings |
| E-37 | **Launch window** (ascent) | OPS 11 | Holds on the pad until the target's plane passes overhead, then launches with the azimuth that matches it | The target's plane as E-31, from the pad; the ascent autopilot | Shows the time to the window; ARM waits for it |
| E-38 | **Rendezvous TRANSFER** | OPS 35 | Works out the target's orbit, waits for the phase angle and runs a Hohmann transfer to intercept; then E-32 and APPR | The target's orbit from its state vector (as E-31); the burn executor | The largest. Assumes near-circular, near-coplanar orbits (MATCH PLANE first) |
| E-39 | **Auto-chute, auto-gear** (landing options) | OPS 63 | Deploy chutes once below their safe speed (or at a radar height); lower the gear at a radar height | Airspeed, radar altitude, the atmosphere; chute and gear actions | Options beside WARP and STAGE; each armed on its own |
| E-45 | **SPACEPLANE ASCENT** (owner, 2026-12-27) | OPS 12 | From the runway to orbit: TOGA's takeoff, a climb, a speed run on the jets, the engine change, a zoom climb on rockets, then the ascent autopilot's coast and circularization | Pitch, heading, throttle, gear; custom action groups for the engine change and the intakes; acceleration, q, heating | A profile of the ascent autopilot built from TOGA (E-35). Outline in `Expansion_Autopilot_Modes.md` §7 |
| E-40 | **Event sequencer** | OPS 3 | Trigger → action rules, below | Simpit telemetry; actions the master already performs | Runs on the master, so it works whatever page is up |

**The event sequencer (E-40).** A list of rules, each *when* a condition *then* an action, fired once when the condition first holds while the rule is armed. It replaces a set of small special modes: drop the fairings at 55 km, deploy antennas once in orbit, arm chutes on entry, stage a drop tank at 5 %.

- **Triggers:** altitude, radar altitude, surface or orbital speed, vertical speed, Ap, Pe, the time to Ap, Pe or the node, a resource's level (stage or total), the situation changing (landed, splashed, flying, sub-orbital, orbiting, escaping), entering or leaving the atmosphere, an SOI change, the mission clock. Each a comparison (above, below, crosses) with a value.
- **Actions:** a custom action group (1–10), stage, a standard action group (gear, lights, brakes, RCS, SAS, abort excepted), a SAS mode, throttle to a value, stop warp, arm or engage an autopilot mode.
- **Safety:** ABORT is never a sequencer action. A rule fires once and disarms; the list is disarmed on a vessel change; A/P INHIB disarms it. Staging and throttle actions obey ENGINE SAFE.
- **Editing:** on the expansion page (OPS 3) as rows, each rule's trigger, comparison, value and action set with the keys; kept in the expansion's EEPROM as named lists (per craft, chosen by the vessel name) and sent to the master when armed. The frame and the storage are part of the design.

### 4.7 Under Study

Explored at the owner's request (2026-12-26): E-42 checklists and E-43 the flight recorder, both now designed, and the checklists built (P01 CHECKLIST, expansion 0.7.0; OPS 1 from 0.12.0, and the recorder OPS 2). VTOL (E-41) was dropped the same day.

**Checklists (E-42), study notes.** A checklist page on the expansion (proposed P01 CHECKLIST) steps through a list for a phase of flight. Each item is one of:

- **Sensed:** ticked by itself from what the controller knows, and unticked again if it stops being true (gear raised after being lowered). Shown green when done, white when open.
- **Manual:** something no sensor sees (heat shield facing, crew aboard, science done), ticked with PRO and kept until the list is reset.
- **Not applicable:** PRO on an open sensed item marks it N/A for this list (a rocket with no gear); remembered for the vessel.

Nothing is refused because a list is open: a checklist informs, it never blocks a command.

*What can be sensed.* From the master: the panel switches (A/P, ENGINE, THRTL, CHUTE, GEAR, BRAKE, EXT LT, SAS, RCS, PREC, AUDIO), the mode selector (SPC / PLN / RVR), the control group, the throttle lever's position, SWITCH ERR, and the vessel's action groups, custom groups and SAS mode as the master reads them. From the expansion's own Simpit link: situation, altitudes, speeds, apsides against the atmosphere's top, target set and distance, Δv, resources, and the autopilots' armed states from the status frames. The panel state reaches the expansion in a new EXT frame from the master (proposed: a few bytes, sync 0xA3, unused so far, every 100 ms with CONTROL), since the expansion has no other view of the panel.

*Candidate lists.* (S sensed, M manual.)

| List | Items |
|---|---|
| PRE-LAUNCH | Throttle lever at 0 (S); ENGINE ARM (S); SAS on, switch and vessel (S); RCS as wanted (M); CHUTE SAFE (S); STAGE armed (M; the covers cannot be sensed, as each arming switch is in series with its button); A/P ENAB and ascent armed, if flying the ascent (S); target set, for a launch window (S); Δv enough for orbit (S, from P24); crew and science (M) |
| TAKEOFF (plane) | Mode PLN (S); brakes set (S); throttle idle (S); SAS on (S); gear down (S); ENGINE ARM (S); flaps / control surfaces (M); lights (S); TOGA armed, if used (S) |
| ORBIT (after insertion) | Pe above the atmosphere (S); throttle 0 (S); antennas and panels deployed (M, or a custom group, S); fairings gone (M) |
| DE-ORBIT / ENTRY | Pe inside the atmosphere (S); SAS retrograde (S); heat shield facing (M); spent stages dropped (M); antennas and panels stowed (M, or a custom group, S); CHUTE ARM (S); chutes staged / armed in KSP (M) |
| POWERED LANDING | Gear down (S); lights (S); ENGINE ARM (S); SAS retrograde or the landing autopilot armed (S); Δv for the landing (S); target set, for landing TGT (S) |
| PLANE LANDING | Gear down (S); brakes off (S); lights (S); speed under the gear limit (S); NAV / GS or LAND armed, if used (S) |
| DOCKING | Target set (S); within range (S); mode SPC (S); RCS on (S); PREC on (S); SAS on (S); port selected as target (M) |
| ROVER | Mode RVR (S); brakes released (S); lights (S); SAS on (S) |
| SECURE (after landing) | Throttle 0 (S); ENGINE SAFE (S); brakes set (S); landed or splashed (S) |

*Owner's decisions (2026-12-26).*

- **Fixed lists** in the expansion firmware, the nine above, with PRO marking an item N/A, remembered per vessel. No list editing.
- **Shown only when asked:** the pilot opens P01 and picks the list. No suggestion from the flight phase.
- **No link to the event sequencer:** finishing a list arms nothing.
- **Cautions on the expansion only:** a few items that matter for the phase in progress are watched whatever page is up, and while one is open the status strip shows it in amber (for example `CHECK CHUTE` on entering the atmosphere with CHUTE on SAFE, `CHECK GEAR` below 500 m radar altitude descending with the gear up) and a key light turns amber. Nothing on the Annunciator, nothing refused. Which items are watched, and which key, are set in the design.

**Design:** `Expansion_Checklists.md` (0.3, 2026-12-26, for the owner's review; the owner's answers of the same day folded in: the Information Displays report AUTO and the Resource Display its preset, through the master, so their rows are sensed; N/A marks on the microSD; the cautions as designed). The lists are the Technical Information Manual's chapter 9, the Craft Configuration Checklists, 35 lists as written (owner, 2026-12-26: the manual is the reference point), generated from the manual into the firmware; the candidate lists above are superseded. Also the P01 page, how each control is sensed, N/A memory, the two cautions (`CHECK CHUTE`, `CHECK GEAR` at 200 m as the manual, on the PROG key) and the 17-byte panel-state frame 0xA3.

**Flight recorder (E-43).** Owner's decisions (2026-12-26): summary, events and a sampled track on the expansion's microSD; views SUMMARY, EVENTS, GRAPHS and PROFILES on a page P02 RECORDER, with no list of past flights there; a flight runs from launch to recovery, automatically; flights come off as CSV over the USB console. No master change. **Built** in expansion firmware 0.8.0 (P02 RECORDER, 2026-12-27). **Design:** `Expansion_Flight_Recorder.md` (0.4 as built; 0.3, 2026-12-26: the owner's answers in: 5 Hz track throughout, VERT SPEED and HEAT graphs, oldest flights deleted to keep 64 MB free; then MACH, PITCH and FUEL graphs and a PROFILES view: ASCENT, ALT / SPEED, LANDING, RE-ENTRY, TOUCHDOWN).

---

## 5. Board Topology

### 5.1 Boards

| Board | Designator | Description |
|-------|------------|-------------|
| Expansion Main Board | KC-01-2701 (schematic) / 2702 (board) | **Rev D, board V2.0 (2026-12-29 export, released 2026-12-29); not built.** Teensy 4.1 on headers (H1, H2); the display circuit of the KC-01-1911 V2.1 (40-pin panel header H3 for the LT7683 bus, backlight and touch; 10 kΩ pull-up R20 on /RESET; 10 kΩ local I2C pull-ups R22, R23); TCA8418 keypad scanner U4 with 1 µF + 100 nF decoupling and 10 kΩ pull-ups on INT, RESET and the six unused keypad pins; SN74AHCT1G125 LED data level shifter U5 on 5V_LED with a 470 Ω series resistor (R21); 34-pin keyboard connector CN2, which also carries the encoder and its 3.3 V supply (§7.4). RJ45 link jack CN1 with ESD clamps D2, D3 (§3.1); 47 Ω series on EXT_INT_1 (R19); 4.7 kΩ pull-up on EXT_INT_2 (R16); RST through a 10 kΩ pull-up (R17), then 100 Ω (R18) in series with 100 nF (C12) to ground at the Teensy; no LTC4311 and no I2C pull-ups on EXT (the Ctrl Module has them). Power: SS34 (D1) + polyfuse (F1) input protection, MPM3610 U2 (5 V for the panel and Teensy), MPM3610 U3 (5V_LED for the key LEDs and the level shifter), AP2112K U1 (3.3 V); each MPM3610 has EN pulled up from its input through 100 kΩ (R3, R6), 10 µF input (C5, C7) and 22 µF output (C4, C6), as the main controller's boards |
| Keyboard Matrix PCB | KC-01-2711 (schematic) / 2712 (board) | **Rev C, board V1.0 (2026-12-29 export, released 2026-12-29); not built.** 32 switches in 4 rows of 8 with their diodes and LEDs, the bulk capacitor, and the encoder with its pull-ups and filters (§7.4, §7.5); 2 layers |
| 7" panel | ER-TFT070A2-6-5633 | The main displays' panel and capacitive touch, on the main board's panel header |

**Rev A (2026-12-21).** The board was revised from the Rev - draft of 2026-11-23 in three ways, and is otherwise unchanged net for net (checked against both IPC netlists): (1) the 10-way terminal block CN1 for the GX16-10 is replaced by the RJ45 jack CN1 with ESD clamps D2, D3 (E-29); (2) both converters take the pre-order review fix that the main controller's boards and the 7" display driver already have (`Preorder_Review.md` 1.1, 1.2, 1.2a, 7.4.14; E-28): EN pulled up from IN through 100 kΩ 0402 (UNI-ROYAL 0402WGF1003TCE, C25741) close to pin 17 in place of the EN–IN link (the EN pin's internal clamp needs at least 55 kΩ at 12 V), 10 µF input (Samsung CL21B106KAYQNNE, C3039694) and 22 µF output (Samsung CL21A226MAQNNNE, C45783); (3) the EXT_INT_1 resistor R19 is a 47 Ω 0402 (UNI-ROYAL 0402WGF470JTCE, C25118) in place of the 0603 (C23182). Parts were renumbered. 5V and 5V_LED are separate nets in both netlists, and the resistor values match this section (E-24).

**Rev B (2026-12-24).** The encoder moves from its own board on header H4 to the keyboard PCB (§7.5), so the encoder board is not used and H4 is gone. CN2 is re-pinned to bring the encoder over the ribbon: ENC_A, BTN_EN, 3V3 and ENC_B on pins 1–4, and the keypad lines, 5V_LED and grounds moved to suit (§7.4); 3V3 comes from U1, so the encoder's pull-ups never put more than 3.3 V on a Teensy pin. ENC_A and ENC_B change places on the Teensy (pins 29 and 30, §4.1). Everything else is unchanged net for net (checked against the Rev A IPC netlist); the outline is unchanged.

**Rev D (2026-12-28 and 2026-12-29 exports; E-47).** For the 32-key keyboard: the TCA8418's COL7 goes to CN2 as COLUMN_7 and its pull-up R11 is removed (twelve 10 kΩ resistors left); CN2 is re-pinned to match the Rev C keyboard (§7.4). Checked against the Rev C netlist: nothing else changed; the outline is unchanged. The re-export of 2026-12-29 swaps CN2 pins 5 and 6 (pin 5 open, pin 6 GND) to match the keyboard, and touches up the routing; every net is one copper island. Rev C (2026-12-25) was a rename only.

**Retired:** the Expansion Routing Board (KC-01-EX10) and the Expansion Teensy Carrier (KC-01-EX23), merged into the main board in v0.6; KC-01-EX30 and EX31 (v0.3 display boards); KC-01-EX22 (v0.3 encoder board), replaced by the existing Encoder Carrier in v0.8, which in turn gave way to the encoder on the keyboard PCB in v0.16. No KC-01-1911 is used in the expansion.

### 5.2 Power

All power comes from V_12 on the RJ45 link (pin 4), which is the main controller's 12 V supply through the Extension's 1.5 A fuse.

| Consumer | 12 V typical | 12 V peak | Notes |
|----------|-------------|-----------|-------|
| Display panel and Teensy (MPM3610 A) | 0.31 A | 0.36 A | As the 7" display driver without audio: Power Budget 1.4 (660 / 760 mA at 5 V: panel, Teensy and 3.3 V logic) |
| Key backlight, TCA8418, level shifter (MPM3610 B and AP2112K) | ≈ 0.09 A | ≈ 0.65 A | ≈ 190 mA typical and ≈ 1.4 A peak at 5 V; the peak is all 32 keys at full white, which the firmware cap below does not allow (with the cap: ≈ 0.42 A) |
| **Total** | **≈ 0.40 A (4.8 W)** | **≈ 1.01 A (12.1 W)**; ≈ 0.78 A (9.4 W) with the cap | |

The 12 V supply (10 A) has about 2.9 A peak headroom with panels A and B, and about 1.6 A with the planned Panel C growth (Power Budget 1.4 §3, interim figures). The expansion fits within either.

The key LEDs have their own MPM3610, so their peak does not share a converter with the display. With 32 keys (Rev C keyboard) full white on all of them would draw about 1.4 A at 5 V, above that converter's 1.2 A rating, so **the firmware cap (owner, 2026-12-24; E-02) is now required, not only a margin**: the LED driver scales every colour so that the estimated draw of the whole chain stays at or below 0.9 A at 5 V (about 63 % of full white on all 32 keys; it was about 80 % on 25). The chain length the firmware uses for that estimate goes to 32 with E-47. The menu's brightness setting works within that cap.

### 5.3 Enclosure

As modelled (owner's Fusion assembly, `Expansion Complete.step`, 2026-12-24; checked for interference, `Preorder_Review.md` 16.3). The front panel and keyboard rows are from the revised model `KerbSKY Complete.step` (2026-12-28 22:27 PST, and 2026-12-29 08:39 PST with main board Rev D; `Expansion_Interface_Design.md` §2.4, no interferences):

| Item | Value |
|------|-------|
| Front panel | 244 × 245 mm, face tilted back 15° on two printed stands (each 16 × 140 mm, four heat-set inserts) |
| Depth | 110 mm from the panel face to the back of the shell (128 mm to the knob's face); front shell 62 mm, back shell 48 mm |
| Height on the stands | 274.3 mm from the desk to the stands' tops; footprint 244.0 wide × 205.7 deep (KC-01-2000, 2026-12-25; was given as about 282 from a loose bounding box) |
| Shell fixing | Eight screws (McMaster 91772A161) through the front shell into eight heat-set inserts (93365A132) in the back shell, round the edge of a 3 × 3 grid: the centre boss is gone from the 2026-12-29 model (were nine) |
| Display | Opening through the plate 158.3 × 90 mm, 2 mm round the active area (154.22 × 85.92); a raised frame 2 mm high, 166.3 × 98 inside and 174.3 × 106 outside (4 mm wide all round); the glass 3.2 mm below the face |
| Keypad | 32 key holes 18.5 × 17.5 mm in 4 rows of 8 on the 21 mm grid in three blocks 5 mm apart (columns 1–3, 4–7 and 8; a 26 mm pitch across each gap) (owner, 2026-12-30; E-49: the cover KC-01-2011 Rev C to come) (about 0.5 mm round each MBK cap); the cap tops stand 2.48 mm in front of the panel face; 3 mm plate |
| Encoder | Ø7.5 mm hole over the gap left of RESUME (E-49; it was above RESUME to Rev C); the body in a 16 × 16 × 1.5 mm pocket in the back of the plate (1.5 mm of plate left); no nut, the keyboard PCB's standoffs locate it (E-30); knob 6.3 mm off the panel face |
| Keyboard PCB | 180 × 112 mm on six 30 mm standoffs (94868A181; were 28 mm, 94868A745) from the internal frame's centre plate and lower tabs, M3 × 10 screws (92000A120) at both ends (the M3 × 6, 92000A116, are gone) |
| Expansion Main Board | 180 × 104 mm, behind the display on four 19 mm standoffs (94868A011), screws 92000A127 and 92871A303 |
| Rear connectors | Adafruit 4215 RJ45 round panel mount (was the PENGLIN PL173 coupler; owner, 2026-12-25) and Adafruit 4218 USB-C (hole 21.5 to 27 mm), one above the other 36 mm apart, in the back shell behind the keypad; about 40 mm free in front of their inner ends for the patch cord and the 4218's lead. The 4218's plug and the Micro-USB adapter add about 20 to 25 mm at the Teensy, inside the 35 mm free there |
| Internal clearances | Both 34-pin ribbon plugs clear; Teensy Micro-USB plug clear for 35 mm |

The model's stand screw 91772A158:5 duplicates :1 (same position); there are four per stand.

**Printed parts and drawings (owner, 2026-12-24):** the shells and stands are printed by a service in HP MJF PA12 (nylon 12). Mechanical drawings are numbered KC-01-20xx, beside the electronics' 27xx: KC-01-2011 Cover (grey, colour vapor smoothed), KC-01-2012 Base and KC-01-2013 Back (dyed black, standard finish), KC-01-2020 Stand (two per unit, identical; natural grey, standard finish; owner, 2026-12-25). Mechanical titles carry the name KerbSKY (for example "KerbSKY Cover"). The heat-set inserts (93365A132: eight in the Back from its Rev D, nine before; four in each stand) are on the part drawings so the service can fit them. The final assembly will be KC-01-2000. Released at Rev A on 2026-12-25 (`Documents/Drawings/source/KC-01-2010`, `KC-01-2020`); the Back is at Rev C (hole D Ø24.0 with flats 22.0 apart, for the Adafruit 4218; owner, 2026-12-26; Rev B had flats 21.5 on Ø22.0). The RJ45 panel mount is the Adafruit 4215, whose own lead plugs into CN1; no patch cord (owner, 2026-12-25). The final assembly drawing, KC-01-2000 KerbSKY Final Assembly (the unit on its stands, parts list, six assembly steps), is released at Rev A on 2026-12-25 and Rev B on 2026-12-26, for the Back's Rev C (`Documents/Drawings/source/KC-01-2000`). The electronics drawings are titled KerbSKY too: 7" TFT KerbSKY Unit (KC-01-2701 to 2704 Rev C) and KerbSKY Keyboard (KC-01-2710 to 2714 Rev B). For the 32-key keyboard (E-47) the electronics are re-issued as 7" TFT KerbSKY Unit Rev D and KerbSKY Keyboard Rev C (2026-12-29); KC-01-2710 Rev C's views come from the owner's `KerbSKY Complete.step`, as there is no Fusion drawing of the new card. The shells for the 32-key panel, from the same model (2026-12-29 08:39), are KC-01-2011 Cover Rev B (32 key holes, the encoder hole and its pocket, the larger display window, no centre boss; Rev C from the model of 2026-12-30 14:27, the key holes in three blocks and the encoder hole moved, E-49), KC-01-2012 Base Rev B (the centre bar a 6 mm plate, the keyboard tabs moved) and KC-01-2013 Back Rev D (no centre insert); the final assembly KC-01-2000 is at Rev C, drawn from that model (2026-12-29), and at Rev D from the model of 2026-12-30 14:27 (E-49).

---

## 6. USB and Simpit

| Parameter | Value |
|-----------|-------|
| Upstream | USB-C panel mount |
| Conditioner | None (below) |
| Device | The expansion Teensy 4.1, by the panel mount's internal lead straight to its Micro-USB |
| Path length | ≈ 2 m from the Ctrl Module's Hub 2 Port 4: the 4218's own lead, the external cable (1 m maximum) and the expansion's internal lead |
| Internal leads | Main enclosure: the 4218's own lead, plugged into USBC2. Expansion: shielded USB cable, D+ / D− twisted, shield grounded at the panel mount, kept short |

**No signal conditioner.** A USB hub port starts a fresh cable budget, and USB 2.0 allows 5 m from a hub port to a device, so the ≈ 2 m run needs no booster. The connector junctions and the internal leads are the real risk, so the internal leads are proper USB cable. The link is bench-checked at High Speed with the real cables (E-26); if it is marginal, the Teensy can be forced to Full Speed (12 Mbit/s) in firmware, which is ample for the Simpit link.
| Hub | None: there is one USB device, so open item E-09 (bypass the hub) is closed |

**VBUS:** unpowered. The Ctrl Module's USBC2 leaves it unconnected, so the 4218 and the external cable carry none; the expansion's lead should leave it unconnected too. The Teensy is powered through VIN, as in the main controller.

**Kerbal Simpit:** the expansion has one Simpit link, so `Settings.cfg` grows from five ports to six. The Technical Information Manual describes it in its section 7.4 and in chapter 10, Expansion Module Operation (accepted by the owner, 2026-12-27).

The link is built (expansion firmware 0.3.0, `simpit_link.cpp`, 2026-12-24). It only listens: nothing goes to KSP from the expansion. It sets the status flags the master reads (bit 0 link, bit 1 flight scene), puts the vessel and its SOI on the status strip, and gives each autopilot row a **NOW** value beside its target (§8.2), such as the altitude beside ALT's target. The handshake is tried only while the PC has the port open, so a closed KSP does not stall the keys. The expansion programs (§4.5) take their data the same way.

---

## 7. Keyboard Subsystem

### 7.1 Physical Layout

**From the Rev C keyboard (E-47; owner, 2026-12-29)** the keyboard is 32 keys in 4 rows of 8 with the encoder at the top right (over the gap left of RESUME from the Rev D keyboard, E-49), for the Shuttle-inspired interface of `Expansion_Interface_Design.md`. All keys are **Kailh Choc V1 White** switches (clicky, CPG135001D03), soldered, with **MBK keycaps** with custom legends (FKcaps, part number 90000001) on a **21 mm** grid (E-17).

![Figure 7-1: Keypad layout. 32 keys in 4 rows of 8 in three blocks, with the encoder over the gap left of RESUME](assets/Expansion_Interface_Panel.png)

*Figure 7-1: The panel with the 4 × 8 keyboard, seen from the front (`Expansion_Interface_Design.md` §2). Key A is matrix row 0, column 0 and LED1; the matrix and the LED chain both run left to right, top to bottom.*

| Row | Col 0 | Col 1 | Col 2 | Col 3 | Col 4 | Col 5 | Col 6 | Col 7 |
|---|---|---|---|---|---|---|---|---|
| 0 | A | B | C | ITEM | 1 | 2 | 3 | RESUME |
| 1 | FAULT SUMM | ACK | MSG RESET | EXEC | 4 | 5 | 6 | CLEAR |
| 2 | SYS SUMM | INFO | PAGE | OPS | 7 | 8 | 9 | . |
| 3 | MENU | MARK | HOLD | SPEC | − | 0 | + | PRO |

**Key count:** 32 switches (SW1–SW32, SWn at row (n − 1) div 8, column (n − 1) mod 8) and 1 rotary encoder (SW33), which is outside the matrix.

![Figure 7-2: Keyboard layout. The 32 keys with their matrix row and column, switch and LED numbers, the keycap colours and the encoder SW33](assets/Expansion_Keypad_Layout.png)

*Figure 7-2: The keyboard to scale on the 21 mm grid with the 5 mm gaps between its three blocks (E-49), with each key's matrix position, switch (SWn) and LED (LEDn). All 32 keycaps are one colour (owner, 2026-12-30). Drawn by `assets/gen_expansion_diagrams.py`.*

**Key functions** (expansion firmware 0.12.0; `Expansion_Interface_Design.md` §2.2). How they combine is §7.6. They replace the Rev A / B keyboard of 2026-12-24 (25 keys: PROG, VERB, NOUN and the digits in the Apollo DSKY arrangement under a function row, a 4 × 7 matrix) and its keying (expansion 0.1.0 to 0.11.0).

| Key | Function |
|-----|----------|
| A, B, C | The touch softkey above each on the banner: a view of the current page, or a shortcut (§8.2). Never a command to the vessel |
| FAULT SUMM | Open SPEC 99, the fault summary |
| SYS SUMM | Open SPEC 98, the systems summary |
| ACK | Acknowledge the fault message: its flashing stops; a second ACK shows the next unacknowledged one |
| MSG RESET | Clear the fault message line, the FAULT lamp and REFUSED. The message stays on FAULT SUMM |
| INFO | The highlighted row's range, step, units and command, and the full text of the newest message |
| PAGE | Cycle the page's views (the same views as A, B and C, in order) |
| MENU | The touch menu (§8.3) |
| MARK | Capture the current state: an orbit snapshot on SPEC 20, or a rover waypoint on OPS 91, which goes to the master as command 0x60 (I2C spec §15.5) and on to Information Display 2's ROVER MAP (E-22) |
| HOLD | Freeze an expansion page's values. Not the panel HOLD button |
| ITEM | Start a row entry: `ITEM n …` (§7.6.3) |
| EXEC | Finish an ITEM entry. Alone, do the highlighted row's action; on OPS 30 and 35 with the EXEC row highlighted, commit the armed burn |
| OPS | Start a change of program: `OPS nn PRO` |
| SPEC | Start a special page: `SPEC nn PRO` |
| 0–9, ., +, − | Digits, the decimal point and the signs. + and − also end an ITEM number and start its value |
| RESUME | Go back: abandon the keying in progress; or answer no to a request; or close a SPEC and return to the OPS page |
| CLEAR | Delete the last keystroke on the scratch pad; on an empty scratch pad, clear ERR |
| PRO | Finish `OPS nn` or `SPEC nn`; answer yes to a request |
| ENC | Turn: move the highlight, or step the value of an open entry. Push: open `ITEM n +value` holding the highlighted row's value, or send the open entry, as EXEC (D12) |

### 7.2 Matrix Wiring

The 32 switches are wired as a 4-row × 8-column matrix with one diode per key (1N4148W, SOD-123). A **TCA8418** keypad scanner on the Expansion Main Board scans it: its ROW0–ROW3 and COL0–COL7 pins connect to ROW_0–ROW_3 and COLUMN_0–COLUMN_7 through the 34-pin keyboard connector. The TCA8418 debounces in hardware and queues up to 10 key-press and key-release events; it pulls the keypad INT line (Teensy pin 2) low until the Teensy has read them over the local I2C bus. The diodes let any number of keys be held at once without ghost presses.

**Diode direction.** The TCA8418 holds its rows high with internal pull-ups and drives one column low at a time, so a pressed key passes current from the row, through its diode and switch, into the column. Each diode therefore has its **anode on the row line** and its cathode towards the switch, whose other side is on the column line. This is confirmed by the TCA8418 data sheet (SCPS215G, §8.4.2.1 and §9.1.1), and the Rev C keyboard schematic has all 32 diodes this way round. The six unused keypad pins (ROW4–ROW7, COL8, COL9) are pulled up to 3.3 V through 10 kΩ, as the data sheet's pin table requires (COL7's pull-up, R11, went with main board Rev D). The TCA8418 reports each key as row × 10 + column + 1 and scans every 25 ms, so a press can take up to about 50 ms to appear.

| Parameter | Value |
|-----------|-------|
| Row lines | 4 (ROW_0–ROW_3), to TCA8418 ROW0–ROW3 |
| Column lines | 8 (COLUMN_0–COLUMN_7), to TCA8418 COL0–COL7 |
| Keypad scanner | TCA8418RTWR, I2C 0x34, on the local bus; INT to Teensy pin 2, RESET from pin 7 |
| Teensy GPIO for the encoder | 3 (A, B, push: pins 29, 30, 10) |
| Teensy GPIO for the key LEDs | 1 (pin 28, through an SN74AHCT1G125 to 5 V levels) |

### 7.3 Per-Key RGB Backlight

One SK6812MINI-EA (LCSC C5378731) per key sits reverse-mounted on the back of the keyboard PCB and shines through a cutout into the Choc V1 housing. The 32 LEDs are daisy-chained DOUT → DIN from LED1 (key A), left to right and top to bottom, so LEDn lights SWn. LED_DIN comes in from the Expansion Main Board on the keyboard connector (pin 33), from the SN74AHCT1G125 level shifter through 470 Ω (the LEDs run at 5 V and need a 5 V data level); LED_DOUT returns on pin 5 and is not used. A 100 µF capacitor (C33) holds up the 5 V rail against the LEDs' switching current. Each LED has a 100 nF decoupling capacitor (C1–C32, C1525) placed close to VDD. The 5 V reaches the LEDs through a pour on the top layer (§7.4).

### 7.4 Keyboard PCB (KC-01-2711 / 2712)

| Parameter | Value |
|-----------|-------|
| Board dimensions | 180 mm × 112 mm, six M3 mounting holes (M1–M6) |
| Layers | 2 (JLCPCB standard): a 5 V pour on the top layer, a GND pour on the bottom; every net checked as one copper island (`Preorder_Review.md` 19.7) |
| Key grid | 21 mm × 21 mm, in three blocks with 5 mm gaps after columns 3 and 7 (Rev D, E-49): key centres 11.5 to 168.5 mm across the board |
| Switch footprint | Kailh Choc V1, direct solder (hand solder after JLCPCB assembly) |
| LED placement | SK6812MINI-EA reverse mount on the back, cutout per key (32 routed cutouts 3.60 × 3.20 mm) |
| Finish | Black solder mask, white silkscreen (the board can show between the keys) |
| Connector | CN1: 34-pin IDC box header (2 × 17, 2.54 mm), ribbon to the Expansion Main Board's CN2; the two connectors have the same pinout (checked net for net, Rev C against KC-01-2702 Rev D) |
| Matrix | 4 rows × 8 columns, all 32 positions populated |

**CN1 (34-pin keyboard connector, Rev C; re-pinned from Rev A for COLUMN_7):**

| Pins | Signal |
|------|--------|
| 1, 4 | ENC_A, ENC_B |
| 2 | BTN_EN (encoder push, active high) |
| 3 | 3V3 from the main board's U1, for the encoder's pull-ups and push switch |
| 31, 32, 29, 30 | COLUMN_0, COLUMN_1, COLUMN_2, COLUMN_3 |
| 9, 10, 7, 8 | COLUMN_4, COLUMN_5, COLUMN_6, COLUMN_7 |
| 23, 24, 21, 22 | ROW_0, ROW_1, ROW_2, ROW_3 |
| 33 | LED_DIN |
| 5 | LED_DOUT (not used; no connection on the main board) |
| 13–18 | 5 V (5V_LED from MPM3610 B) |
| 6, 11, 12, 19, 20, 25–28, 34 | GND |

**BOM (Rev C):**

| Ref | Component | LCSC # | Qty | Assembly |
|-----|-----------|--------|-----|----------|
| SW1–SW32 | Kailh Choc V1 White, clicky (CPG135001D03) | Self-source | 32 | Hand solder |
| D1–D32 | 1N4148W SOD-123, anode on the row line | C81598 | 32 | SMT (JLCPCB) |
| LED1–LED32 | SK6812MINI-EA | C5378731 | 32 | SMT (JLCPCB) |
| C1–C32 | 100 nF 16 V X7R 0402 | C1525 | 32 | SMT (JLCPCB) |
| C33 | 100 µF 10 V electrolytic (RVT1A101M0505) | C3347 | 1 | SMT (JLCPCB) |
| CN1 | 2 × 17 IDC box header, 2.54 mm | C20920 | 1 | THT (JLCPCB) |
| SW33 | Bourns PEC11R-4220F-S0024 rotary encoder with push | C143797 | 1 | THT (JLCPCB) |
| R1–R5 | 10 kΩ 0402 (A / B pull-ups, A / B series, push pull-down) | C25744 | 5 | SMT (JLCPCB) |
| C34, C35 | 10 nF 50 V X7R 0402 (A / B filters) | C15195 | 2 | SMT (JLCPCB) |

### 7.5 Encoder (SW33 on the keyboard PCB)

The encoder is soldered to the keyboard PCB (SW33, over the gap left of the RESUME key, outside the matrix) with the same circuit as the main controller's Encoder board KC-01-1851, which the expansion no longer uses: A and B pulled up through 10 kΩ (R1, R2) and filtered by 10 kΩ and 10 nF (R3 / C34, R4 / C35); the push switch active high, from 3V3 to BTN_EN with a 10 kΩ pull-down (R5). The pull-ups and the switch run from **3V3, sent from the main board on CN1 pin 3**, not from the keyboard's 5 V, because the signals go straight to Teensy pins that are not 5 V tolerant. The encoder adds about 1 mA to U1. (Rev A / B: SW26 with R8–R12, C27, C28, at column 7 of row 0.)

| Parameter | Value |
|-----------|-------|
| Encoder | PEC11R-4220F-S0024 (Bourns), LCSC C143797 |
| Shaft | 20 mm flatted, 2 mm bushing |
| Detents | 24 per revolution, with push switch |
| Panel | 3 mm cover; a 16 × 16 × 1.5 mm pocket in its back takes the encoder body (§5.3) |
| Mounting | On the keyboard PCB; the bushing passes through the panel. No nut: the keyboard PCB's standoffs locate the encoder (owner, 2026-12-24; E-30). The nut was not rechecked with the pocket (1.5 mm of plate in front of the body) |

### 7.6 Keying and Pages (E-11, E-47)

The keying of the Shuttle-inspired interface (E-47; owner, 2026-12-29), built in expansion firmware 0.12.0; the design and its reasons are `Expansion_Interface_Design.md` §3–§6. It replaces the highlight-and-PRO mapping of 2026-12-23 (E-11, expansion 0.1.0 to 0.11.0). The pages, their rows and every command are unchanged from it: the commands are those the Information Display 2 consoles send (§4.3), so the master needed no change for E-47. Earlier sections, the open items and the revision history keep the old names: P30 there is OPS 30 here, N09 is ITEM 9.

#### 7.6.1 Programs and SPEC pages

**OPS** opens a program, which replaces the page: `OPS nn PRO`, and `OPS PRO` for the index. **SPEC** opens a page over the current OPS page: `SPEC nn PRO`; RESUME closes it and returns to the OPS page with its highlight as it was, and a second `SPEC mm PRO` replaces the first. A SPEC takes the page body; the header, the status strip and the banner stay. An unknown number is ERR and nothing changes. The OPS and SPEC boxes in the header show what is up.

| OPS | Page | Status frame | Notes |
|:-:|---|:-:|---|
| **0** | Index: every OPS program and SPEC (25 rows); EXEC opens the highlighted one | 0xAA | Shown at power-up |
| **1** | CHECKLIST (§4.7, E-42) | — | |
| **2** | RECORDER (§4.7, E-43) | — | |
| **3** | SEQUENCER (§4.6, E-40): rules the master runs | 0xA0 | No Apollo use (0.60) |
| **11** | ASCENT | 0xA5 | Apollo P11: Earth orbit insertion |
| **12** | SPACEPLANE (the ascent from the runway) | 0xA5, 0xA1 page 12 | No Apollo use (0.59) |
| **30** | ORBITAL (NODE, Ap, Pe, INC, CIRC burns) | 0xA8 | Apollo P30: external ΔV |
| **31** | POINTING (E-48): the master's attitude hold | 0xB6 | No Apollo use; the Shuttle's universal pointing |
| **35** | RENDEZVOUS (MATCH, TRANSFER, KILL REL; APPR, HOLD AT) | 0xA8 | Apollo P35: transfer phase midcourse |
| **63** | LANDING (DESC, HOVR, BRAKE, ENTRY) | 0xA9 | Apollo P63: braking phase |
| **81** | AIRCRAFT | 0xA6 | No Apollo use |
| **82** | TAKEOFF & LANDING (TOGA, LAND) | 0xA6, 0xA2 | No Apollo use (0.58) |
| **91** | ROVER | 0xA7 | No Apollo use |

| SPEC | Page | Notes |
|:-:|---|---|
| **20–24** | ORBIT DATA, MANEUVER, ENTRY, SURFACE, DELTA-V | The expansion programs of §4.5 |
| **25** | DAP | The master's two sets of autopilot limits, A and B, and the set in use (E-48, master 0.20.0; 0x68, 0x70–0x77, frame 0xB6) |
| **26** | ACTION GROUPS | A group by KSP's number, or 1–40 within the master's control group, ON or OFF from Simpit's `CAGSTATUS`; EXEC toggles it (opcode 0x65) |
| **27** | KEYS | Nine named KSP keys, or a key code and modifier (0x66). THR CUT and THR FULL are refused while an autopilot holds the throttle; the loads ask first |
| **28** | CAMERA | A camera mode, or the next one (0x64) |
| **40–42** | TRANSFER, TARGET, PLANE CHANGE | The expansion programs of §4.5 |
| **55** | WARP | To the next Ap, Pe, node, SOI change or morning, or a time typed in minutes (0x63) |
| **91** | VERSIONS | Every unit's firmware, from the master's versions frame 0xB5; RESTART the expansion (asks first) |
| **98** | SYS SUMM | Resources, heat, CommNet, control, crew, stage and Δv, with LOW, HOT, WEAK and NO CONTROL (`Expansion_Interface_Design.md` §4.5) |
| **99** | FAULT SUMM | The last 15 fault messages, newest first, with source and mission time, NEW or ACK (D15) |

The commands on SPEC 26, 27, 28 and 55 reach KSP through the master (0.19.0 or later) only in flight with the KSP link up; EXEC sends, and again to repeat. Nothing on a SPEC flies the vessel. **The expansion never changes program by itself,** except by the menu's AUTO PROG setting (off by default): OPS 11 to OPS 30 when the ascent ends with an orbital burn armed, OPS 63 to SPEC 23 on touchdown. Engaged modes of other programs stay visible in the status strip across the top of every page (from the summary frame 0xAA and the flying autopilot's frame, I2C spec §15.5), so leaving OPS 81 does not hide an engaged ALT.

#### 7.6.2 Rows

Every page is a numbered list of rows, 1 upwards; the ITEM box shows the highlighted row. A row is one of four kinds, and its action is what `ITEM n EXEC`, or EXEC alone on the highlighted row, does:

| Kind | Example | Action (EXEC) | A value |
|---|---|---|---|
| **Mode** | OPS 81 ALT | Engages the mode, capturing the current value, or disengages it | Optional: the setpoint |
| **Setting** | OPS 91 SLOPE | Nothing (ERR); EXEC is lit only where it acts | Yes |
| **Toggle** | OPS 30 WARP | Flips it (AUTO / OFF, N / S, RETR / VERT) | No |
| **Action** | OPS 81 LVL | Does it | No |

Setting a value never engages a mode, and a value may be set whether or not its mode is engaged: an engaged mode retargets, an off mode keeps the value for later. This is the consoles' rule (Hold-Mode Autopilot §4.3).

#### 7.6.3 Keying

Everything typed shows on the **scratch pad**, the bottom line of the banner, as on the Shuttle: `OPS 30 PRO`, `ITEM 2 +120000 EXEC`. It is white while keyed and grey once sent, until the next keystroke; the key that started it (OPS, SPEC or ITEM) flashes until it is finished or abandoned.

| Keys | Does |
|---|---|
| `ITEM n +value EXEC` | Sets row n (its SET command). `−` in place of `+` for a negative value on a signed row: the sign is what ends the row number, so an unsigned value is typed with + |
| `ITEM n EXEC` | Row n's action (§7.6.2) |
| `ITEM n +v1 +v2 … EXEC` | Sets row n to v1, row n + 1 to v2, and so on (the Shuttle's item chaining); `++` skips a row. Every value is checked before any is sent |
| `ITEM n` then a turn | Moves the highlight to row n |
| `EXEC` alone | The highlighted row's action |
| ENC turn | Moves the highlight a row (it stops at the ends); while an entry is open, steps the value by the row's step |
| ENC push | Opens `ITEM n +current value` on the highlighted row; with an entry open, sends it, as EXEC. So a value is changed by push, turn, push without typing |
| `CLEAR` | Deletes the last keystroke; on an empty scratch pad, clears ERR |
| `RESUME` | Abandons the entry; with none, answers no to a request; with none, closes the SPEC. It never disarms or disconnects anything |

**Values** are typed as written, with the point where it falls: `ITEM 10 +1.25 EXEC` sets OPS 81 MACH to 1.25; a whole number needs no point (D14). More decimals than the row's Dec., more digits than the row takes, a point on a whole-number row, or − on an unsigned row is **ERR** at the keystroke: ERR flashes on the scratch pad and the ERR lamp lights, and nothing is sent. A value outside the row's range is ERR when EXEC is pressed, and is not clamped.

**Sent.** A value shows in sky blue until the master echoes it, as on the consoles. A mode engage shows pending (cyan outline) until echoed; no echo within 3 s reverts it, and REFUSED lights and goes on the message line. Values cannot be changed during BURNING (ERR).

**PRO** finishes OPS and SPEC entries and answers **yes** to a request; it has no meaning on a row, so a hand reaching for PRO to finish a page change cannot arm a burn. **Requests** are questions on the fault message line, flashing amber with PRO flashing: `KILL REL FAR?` (OPS 35, opcode 0x47 payload 2), `MATCH FIRST?` (OPS 35, 0x62 payload 2), `CHECKLIST x.y OPEN` (on reaching orbit, a target within 2.3 km, entering the atmosphere from orbit and touchdown, while the phase's list has open items; PRO opens OPS 1 on it, RESUME dismisses it until the phase comes again), `LOAD?` (SPEC 27) and `RESTART?` (SPEC 91). While one waits PRO answers it whatever row is highlighted.

**Other keys** on a page: INFO, PAGE, A, B and C change what is shown; MARK acts on OPS 91 and SPEC 20 only; HOLD only on the expansion's own pages, never on the panel HOLD or an autopilot; MENU opens the touch menu (§8.3).

There is still no A/P OFF on the expansion (D8). A mode is switched off with EXEC on its row; an armed burn is disarmed with EXEC on its row.

#### 7.6.4 Rows of each page

Ranges, signs and decimals are the consoles' (InfoDisp `Screen_*_AP.ino`); Dec. is the most decimals a value may have; the step is the encoder's per detent while an entry is open. EXEC / SET gives the command a row's action sends and the command its value sends. Command codes are the consoles' opcodes (Hold-Mode Autopilot §8.1, Mission Autopilot §8, Ascent Autopilot Interface §4).

**OPS 11 ASCENT**

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | TGT Ap | Setting | 0 – 2 000 000 000 | m | 0 | — | 1 000 | — / 0x01 |
| 2 | INC | Setting | 0 – 180 | ° | 1 | — | 0.5 | — / 0x02 |
| 3 | LAUNCH | Toggle | N / S | — | — | — | — | 0x03 / — |
| 4 | WINDOW | Mode (E-37): EXEC steps OFF → PLANE → PHASE → OFF; reads PLANE, PHASE, NO PASS, NO PHASE, ANY TIME, LATE or OFF; the value the time to the window | — | s | — | — | — | 0x3D then 0x3B / — |
| 5 | WIN AT | Mode: reads the plan's side, AN or DN; EXEC forces the other side (amber), again the nearer | — | — | — | — | — | 0x3B 1, 2 or 3 / — |
| 6 | PHASE | Setting, PHASE only (`----` in PLANE) | −180 – 180 | ° | 0 | yes | 1 | — / 0x3E |
| 7 | LEAD | Setting | −300 – 300 | s | 0 | yes | 5 | — / 0x3C |
| 8 | LOFT | Setting | 0.50 – 2.00 | — | 2 | — | 0.05 | — / 0x04 |
| 9 | ROLL | Mode | −180 – 180 | ° | 0 | yes | 5 | 0x05 on at the set angle / off (1e9); a value sets the angle and turns roll hold on, as the console |
| 10 | MAX-G | Setting | 0 – 20 (0 = off) | g | 1 | — | 0.1 | — / 0x06 |
| 11 | ARM | Action; with WINDOW on, into WAIT; NO PASS and NO PHASE ask first (`NO PASS?  PRO arm`, PRO sends 0x10 2) | — | — | — | — | — | 0x10 arm / 0x11 disarm |

With WINDOW on, INC reads `TGT` and the plan's inclination (from the 0xA1 frame, which the master sends while OPS 11 is on screen with WINDOW on). Rows 4–7 are new in 0.16.0; LOFT, ROLL, MAX-G and ARM moved from 4–7 to 8–11.

**OPS 30 ORBITAL**

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | NODE | Mode (arm) | — (shows the node ΔV) | — | — | — | — | 0x40 / — |
| 2 | Ap | Mode (arm) | 0 – 2 000 000 000 | m | 0 | — | 1 000 | 0x41 / 0x48 |
| 3 | Pe | Mode (arm) | 0 – 2 000 000 000 | m | 0 | — | 1 000 | 0x42 / 0x49 |
| 4 | INC | Mode (arm) | 0 – 180 | ° | 1 | — | 0.1 | 0x43 / 0x4A |
| 5 | CIRC | Mode (arm) | — (shows the apsis height) | — | — | — | — | 0x45 / — (E-33) |
| 6 | CIRC AT | Toggle | Ap / Pe; starts at the next apsis (Ap when sub-orbital, Pe when hyperbolic) | — | — | — | — | Kept on the expansion, sent with CIRC |
| 7 | WARP | Toggle | AUTO / OFF | — | — | — | — | 0x4D / — |
| 8 | STAGE | Toggle | AUTO / OFF | — | — | — | — | 0x4E / — |
| 9 | EXEC | Action | — | — | — | — | — | 0x4F; reads WARP when a warp is ready, and EXEC again warps |

**OPS 35 RENDEZVOUS** (E-31, E-32, E-38; master 0.18.0)

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | MATCH | Mode (arm) | — (shows the relative inclination) | — | — | — | — | 0x46 / — |
| 2 | MATCH AT | Toggle | AN / DN; starts at the sooner node | — | — | — | — | Kept on the expansion, sent with MATCH |
| 3 | TRANSFER | Mode (arm) | — (armed: the time to the burn and the planned closest approach) | — | — | — | — | 0x62 / — |
| 4 | KILL REL | Mode (arm) | — (the straight-line closest approach and its time) | — | — | — | — | 0x47 / — |
| 5 | APPR | Mode | −20 – 5 (negative closes) | m/s | 1 | yes | 0.1 | 0x44 / 0x4B |
| 6 | HOLD AT | Setting | 5 – 5 000 | m | 0 | — | 5 | — / 0x4C |
| 7 | WARP | Toggle | AUTO / OFF | — | — | — | — | 0x4D / — |
| 8 | STAGE | Toggle | AUTO / OFF | — | — | — | — | 0x4E / — |
| 9 | EXEC | Action | — | — | — | — | — | 0x4F, as OPS 30 |

OPS 30 and 35 drive the one burn executor: arming on one clears the other's, WARP and STAGE are one setting on both, and each page's title says when a burn is armed on the other. Arming is the first step and EXEC the second, as on the console (Mission Autopilot §4.2): `ITEM 2 EXEC` (or EXEC on a burn row) arms that burn and fills the plan, and the highlight moves to row 9, EXEC. The **EXEC key flashes** while the armed burn waits for its commit and the hint reads `EXEC: enable the burn`; EXEC then commits it. EXEC on an armed burn row disarms it. TRANSFER's DONE arms KILL REL on the master, and the highlight goes to EXEC.

**OPS 63 LANDING**

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | DESC | Mode | −50 – 20 | m/s | 1 | yes | 0.5 | 0x50 / 0x58 |
| 2 | HOVR | Mode | 2 – 5 000 (radar) | m | 0 | — | 5 | 0x51 / 0x59 |
| 3 | BRAKE | Mode (arm) | — (shows the ignition altitude) | — | — | — | — | 0x52 / — |
| 4 | ENTRY | Mode | −30 – 40 (angle of attack) | ° | 0 | yes | 1 | 0x53 / 0x5C |
| 5 | ATT REF | Toggle | RETR / VERT | — | — | — | — | 0x5E / — |
| 6 | TWR | Setting | 0 – 20 (0 = measured) | — | 2 | — | 0.05 | — / 0x5A |
| 7 | MARGIN | Setting | 0 – 5 000 | m | 0 | — | 10 | — / 0x5B |
| 8 | ROLL | Setting | −180 – 180 (ENTRY roll) | ° | 0 | yes | 5 | — / 0x5D |
| 9 | AUTO CHUTE | Mode (E-39) | 100 – 5 000 (MAIN AT, radar); reads ARMED, CHUTE SAFE, DROGUE OUT, DONE or OFF | m | 0 | — | 50 | 0x54 / 0x56 |
| 10 | AUTO GEAR | Mode (E-39) | 20 – 2 000 (GEAR AT, radar); reads ARMED, DONE or OFF | m | 0 | — | 10 | 0x55 / 0x57 |
| 11 | TGT | Mode (E-36): EXEC steps OFF → ON → BESIDE → OFF; FAR asks first | 1 – 50 (APPR SPD); reads ON, BESIDE, WAIT, OVER, FAR or OFF | m/s | 0 | — | 1 | 0x5F / 0x61 |

**OPS 12 SPACEPLANE** (0.59, E-45; `Expansion_Autopilot_Modes.md` §7)

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | TGT Ap | Setting (P11's) | 0 – 2 000 000 000 | m | 0 | — | 1 000 | — / 0x01 |
| 2 | INC | Setting (P11's) | 0 – 180 | ° | 1 | — | 0.5 | — / 0x02 |
| 3 | CLIMB | Setting | 5 – 30 | ° | 0 | — | 1 | — / 0x07 |
| 4 | RUN ALT | Setting | 3 000 – 25 000 | m | 0 | — | 500 | — / 0x08 |
| 5 | RUN Q | Setting | 10 – 80 | kPa | 0 | — | 1 | — / 0x09 |
| 6 | FADE | Setting | 0.5 – 5.0 | m/s² | 1 | — | 0.1 | — / 0x0A |
| 7 | SW SPEED | Setting | 800 – 2 200 | m/s | 0 | — | 50 | — / 0x0B |
| 8 | ZOOM | Setting | 10 – 45 | ° | 0 | — | 1 | — / 0x0C |
| 9 | ENGINE AG | Setting (0 reads OFF) | 0 – 10 | — | 0 | — | 1 | — / 0x0D |
| 10 | INTAKE AG | Setting (0 reads OFF) | 0 – 10 | — | 0 | — | 1 | — / 0x0E |
| 11 | ARM | Mode: arms on the runway, disarms; reads the phase, or ON OPS 11 while the rocket profile flies | — | — | — | — | — | 0x0F / — |

The takeoff uses P82's VR, ROTATE and GEAR UP. P11's ARM reads ON OPS 12 while the spaceplane flies; arming either profile disarms the other on the master. HEAT, NO THRUST, AIRBORNE and RTO (the ascent frame's byte 3) are fault messages on OPS 12.

**OPS 3 SEQUENCER** (0.60, E-40; `Expansion_Autopilot_Modes.md` §12)

Two views. **The list:** ITEM 1–10 the rules (the name column the trigger, `ALT RISES 55 km`; the state READY, OFF, ARMED, WAIT, FIRED, or BLOCKED in amber; the value column the action, `CAG 3`; the range column the delay or `then next`), EXEC switching a rule off and on, or on the first empty row making a new rule; ITEM 11 ARM (EXEC sends the list with 0x78–0x7C and arms it, or disarms; reads LOADING, ARMED, DONE, SEQ ERROR, A/P INHIB or OFF, and `fired / count`). PAGE, or softkey A EDIT, opens the highlighted rule. **The rule** (PAGE or softkey A LIST returns):

| ITEM | Name | Kind | Range | Units | EXEC / SET |
|:-:|---|---|---|---|---|
| 1 | WHEN | Choice: the 21 sources | — | — | steps / — |
| 2 | IS | Choice: those that fit WHEN | — | — | steps / — |
| 3 | VALUE | Setting, or a choice for SITUATION | the source's | m, m/s, s, %, kPa, — | steps / local |
| 4 | THEN | Choice: the 11 actions | — | — | steps / — |
| 5 | WITH | Setting or choice: the action's argument | the action's | — | steps / local |
| 6 | AFTER | Setting | 0 – 60 | s | — / local |
| 7 | THEN NEXT | Choice: NO, YES (refused on rule 1) | — | — | steps / — |
| 8 | DELETE | Request `DELETE RULE n?  PRO` | — | — | request / — |

Nothing changes while the list is armed or loading (ERR). The lists are kept per vessel on the SD card (`/SEQ/`). A firing reads `SEQ n: action` in green on the request line for 3 s on any page.

**OPS 81 AIRCRAFT**

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | ATT | Mode | −45 – 45 | ° | 1 | yes | 0.5 | 0x20 / 0x28 |
| 2 | AOA | Mode | −10 – 25 | ° | 1 | yes | 0.5 | 0x21 / 0x29 |
| 3 | V/S | Mode | −100 – 100 | m/s | 0 | yes | 1 | 0x22 / 0x2A |
| 4 | ALT | Mode | 0 – 70 000 | m | 0 | — | 100 | 0x23 / 0x2B |
| 5 | GS | Mode | 1 – 10 | ° | 1 | — | 0.1 | 0x15 / 0x16 |
| 6 | ROLL | Mode | −60 – 60 | ° | 1 | yes | 1 | 0x24 / 0x2C |
| 7 | HDG | Mode | 0 – 359 | ° | 0 | — | 1 | 0x25 / 0x2D |
| 8 | NAV | Mode | — (shows the target bearing) | — | — | — | — | 0x14 / — |
| 9 | IAS | Mode | 20 – 1 500 | m/s | 0 | — | 5 | 0x26 / 0x2E |
| 10 | MACH | Mode | 0.10 – 6.00 | — | 2 | — | 0.01 | 0x27 / 0x2F |
| 11 | LVL | Action | — | — | — | — | — | 0x13 |

HDG wraps on the encoder (359 → 0). Modes in a group stay exclusive on the master (ATT, AOA, V/S, ALT, GS; ROLL, HDG, NAV; IAS, MACH).

**OPS 82 TAKEOFF & LANDING** (0.58, E-35, E-34; `Expansion_Autopilot_Modes.md` §6, §8)

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | TOGA | Mode: the takeoff on the ground, the go-around in the air; reads OFF, ROLL, ROTATE, CLIMB | — | — | — | — | — | 0x17 / — |
| 2 | VR | Setting | 20 – 300 | m/s | 0 | — | 5 | — / 0x18 |
| 3 | ROTATE | Setting | 3 – 25 | ° | 0 | — | 1 | — / 0x19 |
| 4 | CLIMB | Setting | 2 – 60 | m/s | 0 | — | 1 | — / 0x1A |
| 5 | GEAR UP | Setting | 10 – 500 | m | 0 | — | 5 | — / 0x1B |
| 6 | LAND | Mode: the approach to a stop on the target's runway; reads OFF, APPROACH, FLARE, ROLLOUT, DONE, or UNSTABLE in amber | — | — | — | — | — | 0x1C / — |
| 7 | FLARE | Setting | 5 – 50 | m | 0 | — | 1 | — / 0x1D |
| 8 | SINK | Setting | 0.3 – 3.0 | m/s | 1 | — | 0.1 | — / 0x1E |
| 9 | RWY HDG | Setting (set at LAND's engage) | 0 – 350 | ° | 0 | — | 10 | — / 0x1F |

RWY HDG wraps on the encoder. TOGA and LAND fly through P81's modes and hand back to them (TOGA to ALT, HDG and IAS at P81's setpoints); engaging a P81 mode ends them. The settings' echo and LAND's runway numbers come on the 0xA2 frame while OPS 82 is shown.

**OPS 91 ROVER**

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | CRUISE | Mode | −10 – 60 | m/s | 1 | yes | 0.5 | 0x30 / 0x33 |
| 2 | HDG | Mode | 0 – 359 | ° | 0 | — | 1 | 0x31 / 0x34 |
| 3 | TGT | Mode | — (shows the target bearing) | — | — | — | — | 0x32 / — |
| 4 | FOLLOW | Mode | 5 – 500 (range) | m | 0 | — | 5 | 0x38 / 0x39 |
| 5 | SPEED | Setting | 1 – 60 (cruise cap) | m/s | 1 | — | 0.5 | — / 0x35 |
| 6 | SLOPE | Setting | 5 – 45 | ° | 0 | — | 1 | — / 0x36 |
| 7 | ROLL | Setting | 5 – 60 | ° | 0 | — | 1 | — / 0x37 |
| 8 | STOP | Setting | 2 – 200 | m | 0 | — | 1 | — / 0x3A |

**OPS 31 POINTING** (E-48; master 0.20.0; `Expansion_Master_Options_Design.md` §4)

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | HOLD | Mode | — (shows the error from the target, the larger of the nose's and the roll's) | ° | 1 | — | — | 0x6A / — |
| 2 | PITCH | Setting | −90 – 90 | ° | 1 | yes | 1 | — / 0x6B |
| 3 | HDG | Setting | 0 – 359 (wraps) | ° | 0 | — | 1 | — / 0x6C |
| 4 | ROLL | Setting | −180 – 180, or FREE | ° | 0 | yes | 5 | EXEC frees roll, or holds 0 again (0x6D 1e9 / 0) / 0x6D |
| 5 | NOW | Action | — (the targets take the present attitude) | — | — | — | — | 0x6E / — |
| 6 | DAP | Toggle | A / B | — | — | — | — | 0x68 / — |

Softkeys: A NOW, B PANEL, C DAP (SPEC 25). The panel draws the sky from above, the zenith at the centre and the nadir at the rim, north up: the nose and the target by heading and pitch, the error, the roll target and the roll, and the DAP's RATE.

**SPEC 25 DAP** (E-48; master 0.20.0; `Expansion_Master_Options_Design.md` §3)

| ITEM | Name | Kind | Range | Units | Dec. | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|---|---|
| 1 | IN USE | Toggle | A / B (also softkey C, A <> B) | — | — | — | 0x68 (0 A, 1 B) / — |
| 2 | AUTH A | Setting | 10 – 100 | % | 0 | 5 | — / 0x70 |
| 3 | RATE A | Setting | 0.5 – 20 | °/s | 1 | 0.5 | — / 0x71 |
| 4 | MAX-G A | Setting | 0 – 20 (0 off) | g | 1 | 0.1 | — / 0x72 |
| 5 | BANK A | Setting | 5 – 60 | ° | 0 | 1 | — / 0x73 |
| 6–9 | AUTH, RATE, MAX-G, BANK B | Setting | as 2–5 | | | | — / 0x74–0x77 |

The set in use shows in green; the title reads IN USE A or B, and the status strip `DAP B` while B is in use. OPS 11's MAX-G is the set in use's.

**ENG FAIL** (E-48): while the master offers FINISH (a burn stopped on FUEL or ENG, 0xB6 byte 1 bit 3), the request `ENG FAIL  PRO stage + finish` stands on the message line on any page. PRO sends 0x67 FINISH; RESUME declines; either answer holds until the offer goes. `FINISH ARMED` is a message when the master's re-plan left the burn armed for later (bit 4).

#### 7.6.5 Key lights

The per-key RGB (§7.3) shows which keys do something now, within the brightness cap (E-02), which covers all 32 LEDs (`Expansion_Interface_Design.md` §6).

| Key | Lit |
|---|---|
| EXEC | White when it would act on the highlighted row; flashing white while an armed burn waits for its commit; amber while an ITEM entry is open; green while the row's mode is engaged |
| PRO | Flashing amber while a request waits; flashing white while an OPS or SPEC entry is open; otherwise off |
| ITEM, OPS, SPEC | Flashing while their entry is being keyed; dim otherwise |
| 0–9, ., +, − | White while the highlighted row takes a value, or while anything is being keyed; . only on rows with decimals; − only on signed rows (and after an ITEM number, to start a value) |
| CLEAR | White while anything is being keyed or ERR stands |
| RESUME | White while anything is being keyed, a SPEC is up or a request waits |
| FAULT SUMM | Amber, flashing, while the message line holds a NEW message; steady amber while it holds an acknowledged one; dim otherwise |
| ACK | Amber while a message is NEW; dim otherwise |
| MSG RESET | Amber while the message line holds a message, REFUSED stands or a checklist caution is lit; dim otherwise |
| A, B, C | White when their softkey is labelled; off when blank |
| SYS SUMM | Dim; amber while a SYS SUMM row is LOW, WEAK or HOT |
| MARK | White on OPS 91 and SPEC 20 only |
| HOLD | Green while an expansion page is held; dim on the pages it acts on |
| PAGE | Dim on OPS 2, and on OPS 1 with a list open |
| INFO, MENU | White while open; dim otherwise |

The touch menu's LAMP TEST lights every key white for 3 s, then each in turn, in the LED chain's order.

---

## 8. Display Subsystem

### 8.1 Hardware

The panel is the main controller's standard 7" display: an ER-TFT070A2-6-5633 1024×600 panel with its LT7683 controller and FT5316 capacitive touch. It is driven from the Expansion Main Board by the circuit of the KC-01-1911 V2.1 (D3): the Teensy 4.1's 8080 16-bit bus, the backlight control and the touch controller on the local bus, with the same pins, and a microSD card on the Teensy for assets. The expansion firmware is built on `KerbalDisplayCommon`, like the other displays.

The display runs in landscape (D7), the panel's native orientation, as on the main controller. No rotation or touch remapping is needed, so open item E-18 is closed.

### 8.2 Pages

The one screen shows the page you work with. Every page has the same frame (`Expansion_Interface_Design.md` §4): the status strip of every engaged autopilot mode across the top; a header with six lamps on the left (UPLINK ACTY, COMP ACTY, RESUME, FAULT, ERR, REFUSED), the title, and the OPS, SPEC and ITEM boxes on the right (lit green when they hold a value, flashing while keyed); the page body; and the banner at the bottom, with the three softkeys over keys A, B and C on the left and, on the right, the fault message line above the scratch pad (§7.6.3).

| Page | Body |
|------|------|
| **OPS 0, the index** | Every OPS program and SPEC |
| **Autopilot pages** | The selected autopilot's modes, setpoints and status, like today's consoles, numbered in an ITEM column (1, 2, …) so that `ITEM n` reaches each, with the instrument panel on the right (E-44). A disconnect reason is a fault message (D15) |
| **SPEC pages** | Over the OPS page: the expansion programs' data rows (a split page where a program has a graphic of its own), the pages that send KSP commands, VERSIONS, SYS SUMM and FAULT SUMM (§7.6.1) |
| **OPS 1, OPS 2** | The checklists and the flight recorder (§4.7) |

**Lamps.** UPLINK ACTY: a command queued for the master or awaiting its echo; COMP ACTY: the master sent KSP a command in the last 200 ms; RESUME: a SPEC is up; FAULT: a message not cleared with MSG RESET, flashing until ACK; ERR: a bad entry; REFUSED: the master did not echo a command.

**Softkeys.** Labelled for the page; a key or a tap does the same, and they only change what is shown: NOW and PANEL on the autopilot pages, and C a SPEC shortcut (OPS 11 → SPEC 24, 30 → 20, 35 → 41, 63 → 23); OPS and SPEC on the index; INDEX and LIST on OPS 1; SUMMARY, EVENTS and GRAPHS on OPS 2; NEWEST on SPEC 99. A blank softkey does nothing.

**Status (2026-12-24, with 0.12.0's changes).** Drawn by `Software/KCMk1_Expansion` 0.2.0 (`screen.cpp`): the status strip, lamps (UPLINK ACTY, KEY REL, OPR ERR, REFUSED; six from 0.11.0, with COMP ACTY and PROG; from 0.12.0 the six above), the boxes (PROG / VERB / NOUN until 0.11.0; OPS / SPEC / ITEM from 0.12.0), the numbered rows with state, value and range, INFO, and the banner, which holds a disconnect reason until RSET (from 0.12.0 the fault message line, cleared by MSG RESET). 0.3.0 adds the NOW column (each row's live value from the expansion's Simpit link, beside its target) and the vessel on the status strip (§6). Host renders: `tools/host_build.py --test --shots <folder>`.

### 8.3 Touch

Touch is secondary: settings (brightness, layout), the MENU key's menus, and the softkeys over keys A, B and C. Flight-critical actions always have a key.

**Built (expansion firmware 0.4.0, 2026-12-24).** Nothing on the touch screen flies the vessel or sends a command to the master.

| | |
|---|---|
| MENU | Opens and closes the menu, which covers the page body. Any other key closes it and then does its own work, so a key never goes unseen behind it |
| Programs | Seven buttons, OPS 0, 11, 30, 35, 63, 81 and 91: open that program, as `OPS nn PRO` |
| Settings | Key lights and panel brightness, as a percentage of the master's levels (the key lights stay under the 0.9 A cap of §5.2); the encoder's direction; the right side: instruments, the NOW column, or the range only (the "layout" setting; instruments from 0.9.0); tap on rows on or off; DEFAULTS. Kept in the Teensy's EEPROM |
| Status | Firmware, the master and KSP links, keypad and touch present, the key light draw; LAMP TEST (every key white for 3 s); CLOSE |
| On a page | A tap on a row moves the highlight there, as `ITEM n` and a turn, never while anything is being keyed. A tap on a softkey does what its key A, B or C does (0.12.0) |

The FT5316 is read through the expansion's own local-bus driver, which also serves the TCA8418, so one driver owns pins 4 and 5; both run on the main thread and never overlap.

### 8.4 Information Display Changes

The autopilot flight graphics are added to the main controller's Information Displays (D9). Each is drawn over or beside the current screen, and appears only while the autopilot concerned is armed or engaged; otherwise the screen looks as it does today. Every graphic keeps the tick marks of the indicator it sits on. The data comes from the autopilot status frames (§4.3) and Simpit. The firmware work is open item E-21.

| Screen | Change | Data |
|--------|--------|------|
| **ASCENT** (Info Display 2) | Redesigned (mockup option B, revised). The ATMO, V.VRT and V.ORB bars give way to a trajectory profile beside a compact altitude scale: altitude against downrange, the path flown, the predicted path to the target, the atmosphere and target lines, and the current Ap. V.VRT and V.ORB become numbers above it. The FPA dial and HDG tape are compacted and carry sky-blue bugs for the commanded pitch and heading. The atmosphere becomes a horizontal bar across the bottom, in today's ATMO colour bands. The STAGE box is removed; a white-on-red STAGE overlay on the profile appears when the current stage's Δv is spent (0.5 m/s or less, today's rule) and clears when you stage. The right column is unchanged | Ascent frame 0xA5; downrange is summed from horizontal speed, and the predicted path is a simple simulation on the display, so it is approximate |
| **POWERED DESCENT** (Info Display 2) | While BRAKE is armed and the radar altitude is above 500 m, the drift grid shows a braking profile: radar altitude against time, the path flown, the fall with no burn, the ignition point and the braking curve. Below 500 m the drift grid returns. The STG.BRN box becomes BRAKE IGN, the countdown to ignition (orange under 30 s) | Landing frame 0xA9 |
| **ORBIT** (Info Display 2) | While the orbital autopilot has a plan for an Ap, Pe or INC burn, the orbit after the burn is drawn dashed in sky blue, with the burn point and the new apsides; changing values read "now → planned"; a PLAN line names the burn and the time to EXEC. For a KSP maneuver node only the node point is marked, because Simpit gives its Δv but not its direction | Orbital frame 0xA8 |
| **NAVIGATION** (Info Display 2) | The aircraft autopilot's selected heading as a sky-blue bug on the compass ring. An AUTOPILOT box below T+INT lists the engaged modes and their targets, only while an aircraft mode is engaged | Aircraft frame 0xA6 |
| **AIRCRAFT** (Info Display 1) | The engaged aircraft modes in the title bar, and each mode's target in sky blue: under ALT.SL and IAS, as a bug on the heading tape, on V.VRT for V/S and on the pitch scale for ATT | Aircraft frame, newly sent to Info Display 1 (E-23) |
| **ROVER MAP** (Info Display 2, new, key 6) | A north-up map around the rover: the trail driven, the heading line, the target (violet) and the marks taken with the expansion's MARK key. Takes key 6, freed by the A/P consoles (§4.4; the `INFO_DISP_EXPANSION_CONSOLE` build) | Positions by dead reckoning (ground speed × ground-track heading), as Simpit sends no latitude or longitude; the target is placed from its distance and bearing. Marks come from the expansion through the master (E-22) |

The ASCENT, DESCENT, ORBIT and NAVIGATION changes can be made before the expansion is built, since Information Display 2 already receives the status frames.

**Status (2026-12-05, Info Display pairing review).** The owner chose to draw each graphic whenever the panel's own telemetry supports it, adding the autopilot's targets while it is armed, rather than only while an autopilot is armed; and to keep Information Display 2 on the flight-phase screen while an autopilot flies, with the console one press away (Mission_Autopilot.md §3.2). Built so far:

- **ASCENT**, Information Display 1.25.0. As above, with the predicted path worked out on the display: the current throttle on the current stage, prograde by hand or the autopilot's pitch program while it is armed, to MECO at the target apoapsis (or STAGE OUT) and the coast to the apex; plus an ideal turn, the autopilot's pitch program flown from the pad. Both leave out drag. Armed, the target apoapsis line and the pitch and heading bugs are added.
- **NAVIGATION**, 1.24.0, as above.
- **ORBIT**, 1.26.0, as above: the orbit after an Ap or Pe burn dashed (yellow if its Pe is in the atmosphere), the view rescaled to fit both, rings on the burn point and the moved apsis; for INC the burn node and the planned plane on the inclination panel; for a KSP node its point, by hand too (Simpit sends node data to both displays); *now → planned* on PeA, ApA and Inc; the PLAN line with the burn, Δv and time to ignition.
- **The braking profile** went to a new **DE-ORBIT** mode of RE-ENTRY for airless bodies (1.23.0), covering the fall from orbit to the braking burn; POWERED DESCENT is unchanged. The landing autopilot's BRAKE now places its ignition point by the same burn simulation (master 0.13.0).
- **Every phase screen** carries an autopilot mode annunciator in its title bar while one flies (1.24.0).

- **ROVER MAP**, 1.27.0: built before the expansion, on the TGT key after NAVIGATION (owner, 2026-12-05) and shown by the mission ladder for a rover on the ground in place of TARGET and VEHICLE INFO. The trail by dead reckoning, the heading line, the trail start, the target from distance and bearing; BRG, HOME, TRAIL and DRIFT beside it (distance and time to the target stay on Information Display 1's ROVER screen); the rover autopilot's modes and held heading while it drives. It moves to key 6 with the expansion, and marks arrive with MARK (E-22).

- **ROVER MAP marks**, 1.28.0 (E-22): the master counts the expansion's MARK commands in a tenth byte of the Information Displays' summary (master 0.15.0); Information Display 2 drops a numbered orange cross at the rover's dead-reckoned position for each, keeping 16.
- **AIRCRAFT**, 1.28.0 (E-23), Information Display 1: the master sends it the aircraft frame while a mode is engaged. The title bar names the engaged modes on every screen; the targets are sky blue: ATT on the pitch tape, HDG on the heading tape, V/S as a bracket on the VSI, ALT under ALT.SL and IAS or MACH under IAS.

Every graphic of §8.4 is now built. The Technical Information Manual's chapter 4 describes them, accepted by the owner on 2026-12-26 (E-21).

---

## 9. I2C Addresses and the EXT Protocol

### 9.1 Addresses

| Address | Device | Bus | Notes |
|---------|--------|-----|-------|
| 0x15 | Expansion Teensy 4.1 | EXT | Defined in I2C spec §15.5. It follows the display carriers (0x10–0x14) so that logs and tools never show two devices at one address |
| 0x34 | TCA8418 keypad scanner | Local | Fixed by the part |
| 0x38 | FT5316 touch controller | Local | Fixed by the part, as on the 7" displays |

The encoder and the key LEDs are wired to the Teensy's pins and have no I2C address.

### 9.2 EXT Protocol

Defined in I2C Protocol Specification §15.5 (E-10, owner's choices of 2026-12-23). In short:

| Direction | Frame | When |
|---|---|---|
| Master reads expansion | 14 bytes, sync 0xA4: flags (Simpit link, flight scene, demo, released), the page on screen (the OPS program, the data SPECs 20–24 and 40–42 by their number, other SPECs as 100 + their number), commands queued, the console command frame, firmware version | Every 100 ms, and at once while EXT_INT_1 is low (at most every 10 ms) |
| Master → expansion | CONTROL `[controlByte, ackSeq]`, as for the carriers; PROCEED releases the boot hold | Every 100 ms, and at once to acknowledge |
| Master → expansion | Summary 0xAA and the full status frame for the program on screen (OPS 11 0xA5, OPS 30 and 35 0xA8, OPS 63 0xA9, OPS 81 and 82 0xA6, OPS 91 0xA7; with OPS 82 also 0xA2; OPS 12 0xA5 and 0xA1 page 12); on other programs the frame of the autopilot that is flying; on an autopilot page while another autopilot flies, its frame every fifth cycle | Every 100 ms |
| Master → expansion | BACKLIGHT 0xB8 | With the 7" carriers |
| Master → expansion | Panel state 0xA3 (the checklists, master 0.16.0) | Every 100 ms, demo included |
| Master → expansion | Versions 0xB5: the firmware versions the master knows, for SPEC 91 (master 0.19.0) | On finding it, then every 2 s |
| Master → expansion | Options 0xB6, 52 bytes: DAP B in use, POINT engaged, ROLL FREE, FINISH offered and armed; POINT's reason, targets and error; sets A and B (master 0.20.0, E-48) | Every 100 ms |

- **Commands** are the consoles' opcodes, through the master's same handler and rules. 0x12 (A/P OFF) is ignored from the expansion (D8). **0x60 MARK** is new: a rover waypoint from OPS 91, which the master acknowledges and counts for Information Display 2's ROVER MAP (master 0.15.0, E-22). **0x63 WARP_TO, 0x64 CAMERA, 0x65 ACTION_GROUP, 0x66 KEY** are the commands to KSP of SPEC 55, 28, 26 and 27 (the verbs V55, V28 / V29, V26 / V38 and V27 until 0.11.0), sent only in flight (master 0.19.0, E-46). **0x67 FINISH, 0x68 DAP_SELECT, 0x6A–0x6E POINT, POINT_PITCH, _HDG, _ROLL, _NOW, 0x70–0x77 the DAP sets' limits** are the master options of OPS 31, SPEC 25 and the ENG FAIL request; the master takes them from the expansion only (master 0.20.0, E-48).
- **EXT_INT_1** (expansion → master) is low while a command is queued. **EXT_INT_2** stays spare.
- **Bus:** 400 kHz, as the main bus, with a build flag for 100 kHz should the bench check fail (E-13).
- **If the expansion stops answering** (three failed reads), the master treats it as absent, stops writing, and probes every 5 s. Its absence at boot is not an error.

---

## 10. Open Items

| # | Item | Type |
|---|------|------|
| E-02 | Closed (owner, 2026-12-24): a firmware cap holds the key LEDs at or below 0.9 A at 5 V (§5.2); no larger converter | — |
| E-05 | Closed by D3: 7" ER-TFT070A2-6-5633 panel on the KC-01-1911 driver | — |
| E-06 | Closed by D10: one Teensy draws the screen, so no content frames pass between boards | — |
| E-07 | Closed: the master is bus master on EXT (D2). The expansion address is proposed as 0x15 (§9.1) | — |
| E-09 | Closed by D10: one USB device, no hub (§6) | — |
| E-10 | Frames defined (I2C spec §15.5, 2026-12-23). Master side done in master 0.14.0 (`ext_link.cpp`, selftest stage 9); the expansion's target side, keypad and the §7.6 page logic in `Software/KCMk1_Expansion` 0.1.0, the 7" pages of §8.2 in 0.2.0, the Simpit link of §6 in 0.3.0, the touch menu of §8.3 in 0.4.0 (2026-12-24). Firmware done: the autopilot console, the programs (E-15) and every mode of §4.6 (E-31 to E-45, E-40 last, expansion 0.19.0). Open only for the bench checks E-13, E-14 and E-26 | Firmware |
| E-11 | Closed: key mapping for the autopilot pages in §7.6 (D11–D14); the keying replaced by E-47, the pages and rows kept | — |
| E-12 | Closed: the enclosure as modelled on 2026-12-24 (§5.3). KC-01-2710 Rev A drawn from the Fusion export; no KC-01-2700 assembly drawing, the parts list and standoffs go on the module's mechanical and assembly drawings | — |
| E-13 | EXT bus speed over the Cat6 link (≈ 1 m cable, the main enclosure's patch cord and the 30 cm lead of the expansion's Adafruit 4215): confirm 400 kHz with the LTC4311, or fall back to 100 kHz | Bench check |
| E-14 | Kerbal Simpit with six ports: KSP-side load, and the `Settings.cfg` layout. The expansion's side is built (0.3.0, §6) | Bench check |
| E-15 | Closed: the program list is built (§4.5). First set (owner, 2026-12-24; firmware 0.5.0): P20 ORBIT DATA, P21 MANEUVER, P40 TRANSFER, P41 TARGET. Second set (owner, 2026-12-26; firmware 0.6.0): P22 ENTRY, P23 SURFACE, P24 DELTA-V, P42 PLANE CHANGE (to an inclination or into a target's plane). A later program is a new item | — |
| E-16 | Retire the Information Display 2 consoles after the expansion's bench checks (§4.4). Firmware done as the build switch `INFO_DISP_EXPANSION_CONSOLE` (owner, 2026-12-26; InfoDisp 1.28.0), off by default; TIM chapter 4 describes both builds (accepted by the owner, 2026-12-26). Still to do: Information Display 2 rebuilt with the switch on after E-13, E-14 and E-26 | Docs / bench check |
| E-17 | MBK keycaps with custom legends (FKcaps), part number 90000001 (32 per keyboard from Rev C, single legends, all one colour (owner, 2026-12-30: the two- and three-colour scheme of Figure 7-2 rev 0.51 is dropped, as the caps cannot be had in several colours). The legends let the north-facing LEDs shine through (owner, 2026-12-24); the fit on the 21 mm grid is confirmed in the model (§5.3) and holds with the block gaps (E-49). **The legend art is done** (2026-12-29): `Documents/Labels/Expansion/Keyboard_0x15`, each legend centred on its LED, 3.55 mm below the cap's top edge (Labels README). Still to do: the order | Hardware |
| E-18 | Closed by D7: the display is in landscape, its native orientation (§8.1) | — |
| E-19 | Closed: the autopilots (D13, §7.6.1) and the first expansion programs, P2x and P4x (§4.5) | — |
| E-20 | Closed: the encoder stays (D12) | — |
| E-21 | Closed: the Information Display firmware for §8.4 (InfoDisp 1.23.0–1.28.0, §8.4 status), and TIM chapter 4 on the AIRCRAFT targets and the ROVER MAP's marks, accepted by the owner on 2026-12-26 | — |
| E-22 | Closed: MARK reaches the ROVER MAP. Command 0x60 to the master (I2C spec §15.5), counted in byte 9 of the Information Displays' summary (master 0.15.0, I2C spec v2.27), drawn as numbered marks (InfoDisp 1.28.0) | — |
| E-23 | Closed: the master sends Information Display 1 the aircraft frame 0xA6 while a mode is engaged (master 0.15.0); the AIRCRAFT screen draws the targets (InfoDisp 1.28.0) | — |
| E-24 | Closed: the layouts are done (KC-01-2702 Rev B, KC-01-2712 Rev A); 5V and 5V_LED are separate nets and the resistor values match §5.1 | — |
| E-25 | Closed: the TCA8418 data sheet confirms pulled-up rows and driven columns; the keyboard diodes have their anodes on the row lines (§7.2) | — |
| E-26 | USB bench check: the expansion link at High Speed over the real path (the 4218 in USBC2, the external cable with its plug both ways round, the expansion's 4218 and its Micro-USB adapter, which must carry data); the Full Speed firmware fallback if it is marginal | Bench check |
| E-27 | Closed (owner, 2026-12-24): Adafruit 4218 panel mount, as on the main enclosure, with a USB-C to Micro-USB adapter (KUXIYAN 757818460778, Amazon B07VBV1PY5) at the Teensy (§3.2) | — |
| E-28 | Closed by KC-01-2702 Rev A: EN 100 kΩ pull-ups R3, R6; 10 µF inputs C5, C7; 22 µF outputs C4, C6 (§5.1) | — |
| E-29 | Closed by KC-01-2702 Rev A: RJ45 jack CN1 to Hardware Reference §10.2, shell to GND, ESD clamps D2, D3, input fuse F1 and diode D1 (§3.1). The panel side moves to E-12 | — |
| E-30 | Closed (owner, 2026-12-24): no nut on the encoder; the keyboard PCB's standoffs locate it, with its bushing in the panel hole (§7.5) | — |
| E-31 | MATCH PLANE (§4.6). Design `Expansion_Autopilot_Modes.md` §3, answers taken (owner, 2026-12-27): on a new **P35 RENDEZVOUS** page with KILL REL, TRANSFER, APPR and HOLD AT (P30 keeps its own orbit's burns, EXEC at N09); the node chosen on MATCH AT, starting at the nearer; P42's target-plane math as a master planner beside INC; cut on the live relative inclination; opcode 0x46, orbital frame mode 6 | Built: master 0.18.0, expansion 0.10.0 (`Expansion_Autopilot_Modes.md` §13) |
| E-32 | KILL REL on P35 (§4.6). Design `Expansion_Autopilot_Modes.md` §5, answers taken (owner, 2026-12-27): ends at DONE; the closest approach by straight-line relative motion, the stop point held off at HOLD AT, ignition half the burn before it; the master's own attitude loop against the relative velocity; engine to 1 m/s then RCS to 0.1 m/s; beyond 1/8 of an orbit flagged FAR and armed only on a second PRO; opcode 0x47, orbital frame mode 7 | Built: master 0.18.0, expansion 0.10.0 (§13 of the design) |
| E-33 | CIRC on P30 (§4.6). Design `Expansion_Autopilot_Modes.md` §2, answers taken (owner, 2026-12-27): the operator chooses the apsis on CIRC AT, which starts at the rule's pick (the next apsis; Ap when sub-orbital, Pe when hyperbolic); no setpoint; cut on the horizontal speed against circular; rows N05 CIRC and N06 CIRC AT (EXEC stays N09, APPR and HOLD AT having moved to P35), opcode 0x45, orbital frame mode 5; Information Display 1.30.0 shows it | Built: master 0.18.0, expansion 0.10.0, InfoDisp 1.30.0 (§13 of the design) |
| E-34 | Aircraft LAND on P82 (§4.6). Design `Expansion_Autopilot_Modes.md` §8, answers taken (owner, 2026-12-27): an automatic go-around if unstable at 50 m; APPROACH on GS and the runway centreline (the flag as threshold, RWY HDG rounded to 10° at engage), gear at 300 m, FLARE to a set sink, ROLLOUT on the centreline and the brakes to a stop; the stability check at 100 m; opcodes 0x1C–0x1F; P82's echo on a new 0xA2 frame, the aircraft frame staying 48 bytes. Built in master 0.24.0, expansion 0.17.0 and InfoDisp 1.34.0 (design §8.9) | Built |
| E-35 | Aircraft TOGA / TAKEOFF (§4.6). Design `Expansion_Autopilot_Modes.md` §6, answers taken (owner, 2026-12-27): ROLL, ROTATE, CLIMB, gear up, HANDOVER to ALT / HDG / IAS; the go-around in the air; a rejected takeoff idles the throttle; on a new P82 TAKEOFF & LANDING page with LAND; opcodes 0x17–0x1B, aircraft frame byte 7. Built with E-34 (design §8.9) | Built |
| E-36 | Landing TGT on P63 (§4.6). Design `Expansion_Autopilot_Modes.md` §10, answers taken (owner, 2026-12-28): DESC or HOVR keeps the vertical, a three-loop lateral law tilts the vertical hold toward the aim (approach speed, a stopping profile, TILT); ON or BESIDE (25 m short of a vessel); the descent held under 50 m until within 10 m; upright in the last 10 m; P63 N11, landing frame 64 bytes, opcodes 0x5F and 0x61. Built in master 0.22.0, expansion 0.15.0 and InfoDisp 1.32.0 (design §10.9) | Built |
| E-37 | Ascent launch window on P11 (§4.6). Design `Expansion_Autopilot_Modes.md` §9, answers taken (owner, 2026-12-28): the target's plane from the pad (as P42), the site's latitude and spin from the pad's own orbit, the two windows each day in closed form, AN / DN chosen as CIRC AT; a selectable PHASE mode waiting also for the target at a set angle ahead (the first window within 5° over 60); NO PASS and NO PHASE armed on a second PRO; P11 only; opcodes 0x3B–0x3E, ascent frame phase 12, the 0xA1 frame for P11. Built in master 0.23.0, expansion 0.16.0 and InfoDisp 1.33.0 (design §9.9) | Built |
| E-38 | Rendezvous TRANSFER on P35 (§4.6). Design `Expansion_Autopilot_Modes.md` §11, answers taken (owner, 2026-12-28): KILL REL armed automatically at DONE; no phasing or mid-course burn; the target's orbit from its state vector, a Hohmann half-orbit timed by the phase angle (Kepler iteration for elliptic orbits), the executor's apsis burn and cut, the closest approach predicted and flown; MATCH FIRST over 0.5° on a second PRO, refused over 5°; orbital frame mode 8 and 60 bytes, opcode 0x62 | Built: master 0.18.0, expansion 0.10.0 (§13 of the design) |
| E-39 | Auto-chute and auto-gear options on P63 (§4.6). Design `Expansion_Autopilot_Modes.md` §4, answers taken (owner, 2026-12-27): AUTO CHUTE deploys the drogue when safe and the main when safe and below MAIN AT, by the shared q rule (moved to `Common/flight_rules.h`), never past CHUTE SAFE, once each; AUTO GEAR lowers the gear below GEAR AT once, with a SWITCH ERR exception; rows N09 and N10, opcodes 0x54–0x57, landing frame 52 bytes. Built in master 0.21.0, expansion 0.14.0 and InfoDisp 1.31.0 (design §4.10) | Built |
| E-40 | The event sequencer (§4.6). Design `Expansion_Autopilot_Modes.md` §12, answers taken (owner, 2026-12-28): one list per craft, ten rules, armed only on PRO; P03 SEQUENCER, ten rules a craft (WHEN, IS, VALUE, THEN, WITH, AFTER, THEN NEXT) kept on the SD card by vessel name; uploaded by opcodes 0x78–0x7C (built; 0x63–0x67 were taken) with a checksum and run on the master (`sequencer.cpp`); resource channels registered only while needed; the mission-clock trigger dropped (no Simpit mission time); frame 0xA0 | **Built** (master 0.26.0, expansion 0.19.0; as built §12.9) |
| E-41 | Closed (owner, 2026-12-26): VTOL dropped, not used often enough | — |
| E-42 | Checklists: fixed lists, shown when asked, no sequencer link, cautions on the expansion only (owner, 2026-12-26; §4.7). Design `Expansion_Checklists.md` 0.4: the manual's chapter 9 lists, the display rows from the displays' own reports. Built: P01 CHECKLIST in expansion 0.7.0, the 0xA3 panel-state frame in master 0.16.0 (I2C spec 2.28 §15.5), the AUTO bit in InfoDisp 1.29.0 and the preset byte in ResourceDisp 3.18.0 (owner, 2026-12-26: "Build the checklists"). Bench check 9 in the expansion README remains | Built |
| E-43 | Flight recorder: decisions taken (owner, 2026-12-26; §4.7), design written (`Expansion_Flight_Recorder.md` 0.3: eleven graphs over time and five profiles), built as P02 RECORDER in expansion firmware 0.8.0 (design 0.4); bench check 10 to come | Built |
| E-44 | Page graphics: Shuttle-style instruments beside the rows of the autopilot pages and the expansion programs (owner, 2026-12-27). Design `Expansion_Page_Graphics.md` 0.5. Built in expansion 0.9.0 (`panels.cpp`): a panel at the right of P11, P20–P24, P30, P40–P42, P63, P81 and P91; RIGHT SIDE setting INSTRUMENTS (default) / NOW COLUMN / RANGE ONLY; P22 plots the flown path against the Information Display's re-entry corridor and, below 1,000 m/s and 25 km, a TERMINAL scale with the chute bands; a `CHUTE FAST` caution, warning only. The corridor and the chute limits are shared with the Information Display and Annunciator (KerbalDisplayCommon 3.14.0) | Built (0.9.0) |
| E-45 | Spaceplane ascent, runway to orbit (§4.6; owner, 2026-12-27). Design `Expansion_Autopilot_Modes.md` §7, answers taken (owner, 2026-12-27): a second profile of the ascent autopilot; TAKEOFF (TOGA), CLIMB, SPEED RUN on dynamic pressure, SWITCH when the jets fade (ENGINE AG, INTAKE AG), ZOOM, then COAST / CIRC; the aircraft loop handed to the rocket loop between 5 and 2 kPa; P12 with eleven rows; opcodes 0x07–0x0F, ascent frame phases 7–11, a P12 frame 0xA1. Built in master 0.25.0, expansion 0.18.0 and InfoDisp 1.35.0 (design §7.11) | Built |
| E-46 | The VERB key (owner, 2026-12-28). Design `Expansion_Verbs.md`, answers taken (0.5). **Built** in expansion 0.11.0 and master 0.19.0 (`Expansion_Verbs.md` 0.6 §10): verbs and data nouns keyed on any page, three registers across the top of the right side, the requests (FAR and MATCH FIRST now `V50 N54` and `V50 N90`, the checklist prompt `V50 N25`), six lamps with COMP ACTY and PROG, the AUTO PROG setting, and the KSP commands V26, V38, V27, V28, V29, V55 through the master (opcodes 0x63–0x66, I2C spec 2.31). Bench check 13 (expansion README) to come. The verbs were replaced by E-47's keying (expansion 0.12.0); the master options V46, V48, V49 and V97 are built as E-48 | Built; replaced by E-47 |
| E-47 | The Shuttle-inspired interface (owner, 2026-12-29): one interface, no Apollo alternative; 32 keys in 4 rows of 8 with the encoder above the top-right key; OPS / SPEC / ITEM keying with EXEC, PRO and RESUME; a fault message line, ACK, MSG RESET, FAULT SUMM and SYS SUMM; touch softkeys over keys A, B and C. Design `Expansion_Interface_Design.md` (0.9): questions 1–6 answered as recommended (owner, 2026-12-29); question 7 (the model): keycaps raised, screen opening widened, encoder pocket added, switches soldered (no hot-swap). All answered. Boards released for it (2026-12-29, re-issued the same day from the owner's re-exports: 2 layers, connector pins 5 and 6 swapped): keyboard KC-01-2710 to 2714 Rev C (32 keys, SW33, 2 layers, 180 × 112) and main board KC-01-2701 to 2704 Rev D (COLUMN_7, CN2 re-pinned; `Preorder_Review.md` 19). **Built** in expansion firmware 0.12.0 (2026-12-29; the master unchanged): D11–D16, §7.1, §7.6 and §8.2–8.3 describe it (spec 0.51). Still to do: the keycap legend art (E-17) and bench check 14 in the expansion README | Built |
| E-49 | **Block gaps on the keyboard** (owner, 2026-12-30). The keycaps are one colour, so the three blocks are set apart by space instead: 5 mm gaps after column 3 and after column 7 (26 mm pitch across each, 21 mm within). The board stays 180 × 112 mm (the cover is 190 mm inside): the key centres go from 11.5 to 168.5 mm (were 16.5 to 163.5), the entry block stays where it is, and the encoder moves 5 mm right with RESUME. Column 8's diodes (D8, D16, D24, D32, now at 171 mm) move to the left of their switches; the switch housings then sit 4 mm from each edge. **Encoder (owner's model, 2026-12-30):** midway over the gap between key 3 and RESUME, at 155.5 mm on the board (8 mm left of Rev C), which keeps it clear of the top-right corner screw. Column 8's diodes stay on the right of their switches, at 176 mm. The board, keys, screws and standoffs of that model are free of interference. **The cover (owner's model of 2026-12-30, 14:27):** the encoder hole is centred on the shaft (within 0.03 mm), and the back pocket (16 × 16 mm as before, now centred on the hole) clears the encoder body by 1.3 mm each side and 0.85 mm toward the screen; no interference. Earlier models of the same day had the hole 1.1 mm low and the pocket edge 0.75 mm short (08:32), then the pocket edge 0.35 mm clear (14:05), widened for print tolerance. The 2026-12-29 model had none. **Keyboard KC-01-2710 to 2714 Rev D released** (owner's export of 2026-12-30; netlist, schematic and BOM as Rev C; `Preorder_Review.md` 19.9). Cover KC-01-2011 Rev C and final assembly KC-01-2000 Rev D redrawn from the 14:27 model. The legend art and the firmware are unchanged | Hardware |
| E-48 | Closed (built): the verbs' master options, V97 engine-fail restart, V46 / V48 two DAP sets, V49 attitude hold. Design `Expansion_Master_Options_Design.md` (accepted 2026-12-29); built in master 0.20.0 and expansion 0.13.0: the ENG FAIL request and FINISH (0x67), the ENG flameout reason, SPEC 25 DAP, OPS 31 POINTING, the 0xB6 frame (§7.6.1, §7.6.4) | — |

---

## 11. Not in Scope

- The main controller's hardware. The RJ45 link, USBC2, EXT bus and EXT_INT lines are already allocated.
- Panel C, the planned button and display growth panel, which is separate from this unit.
- The Kerbal Simpit plugin: extra serial ports need no plugin changes.

In scope later, when the firmware is designed: the master's EXT service (E-10), the Information Display 2 console retirement (E-16) and the Information Display changes (E-21 to E-23), all now written.

---

## 12. Revision History

| Version | Date | Description |
|---------|------|-------------|
| 0.1 | 2026-05-23 | Initial draft: architecture, connectivity, board topology, open items |
| 0.2 | 2026-05-23 | Major revision. Display processors changed from Teensy 4.0 to RP2040; display driver from RA8875 to SSD1963; keyboard from ATtiny816 shift-register modules to a direct Teensy 4.1 GPIO matrix; keypad reduced from 28 to 25 keys plus 1 encoder; external interface from 50-pin IDC to GX16-10 plus USB-C panel mount; expansion Teensy 4.1 made I2C master on SDA_EXT; TUSB212 USB signal conditioner added; LTC4311 on SDA_EXT / SCL_EXT at both ends; series resistors and RST RC filter documented. Board designators assigned (KC-01-EX10 to EX31); keyboard PCB BOM finalized; display roles confirmed (left graphical, right data / program); DSKY layout finalized with the function row. Open items E-01, E-03, E-04 and E-08 closed |
| 0.3 | 2026-05-23 | Signal architecture corrections. A single LTC4311 on SDA_EXT / SCL_EXT, on the Ctrl Module only; the I2C lines are passive at the expansion end. Pull-ups placed: 4.7 kΩ on EXT_INT_1 at the Ctrl Module, 4.7 kΩ on EXT_INT_2 and 10 kΩ on RST at the Expansion Routing Board. The full signal path is documented per signal |
| 0.4 | 2026-11-21 | Brought in line with the controller as built (decisions D1–D6, §2.1). The master keeps all autopilot logic, and the expansion is its autopilot interface and runs its own non-flying programs. The master is I2C master on EXT, the expansion a target at 0x15 (proposed), with EXT_INT_1 as "poll me". The displays are two standard 7" TFT Display Drivers (KC-01-1911); EX30 and EX31 retired. The expansion Teensy and both display drivers each have a Simpit link (eight Simpit ports in all). Autopilot consoles move from Information Display 2 to the expansion after its bench checks; keys plus console pages. Power re-estimated (≈ 0.6 A typical, ≈ 1.0 A peak at 12 V). Open items E-05, E-07 and E-09 closed; E-10 to E-16 added. Then, from the mockup review: layout A with portrait displays (D7), no A/P OFF on the expansion (D8), MBK keycaps from FKcaps; E-17 to E-19 added |
| 0.5 | 2026-11-21 | Single-screen concept from the mockup review. One 7" display in landscape over the keypad, about 205 × 240 mm (D7 revised), on one KC-01-1911. The autopilot flight graphics move to the Information Displays (D9, §8.4): ASCENT redesign with a trajectory profile, horizontal atmosphere bar and STAGE overlay; DESCENT braking profile and BRAKE IGN; ORBIT planned orbit; NAVIGATION heading bug and AUTOPILOT box; AIRCRAFT targets on Info Display 1; a new ROVER MAP screen on Info Display 2's key 6. The master keeps sending Info Display 2 the autopilot frames after the consoles retire. Hub ports: Teensy and display, two spare; seven Simpit ports. Power re-estimated (≈ 0.37 A typical, ≈ 0.75 A peak at 12 V). E-18 closed; E-20 to E-23 added. Figures 4-1 (block diagram) and 7-1 (keypad layout) replace the text diagrams |
| 0.6 | 2026-11-21 | One microcontroller (D10). A new Expansion Main Board (KC-01-EX11 / EX12) carries one Teensy 4.1 with the KC-01-1911 V2.1 display circuit and pin map (D3 revised), a TCA8418 keypad scanner, the encoder and LED connections (with a 74AHCT1G125 level shifter), an optional tone amplifier for a key click, the GX16-10 signal protection, the TUSB212 and the power supplies (a second MPM3610 for the key LEDs). The expansion Teensy, its carrier EX23, the routing board EX10 and the USB hub are retired. One Simpit link (six ports in all); EXT_INT_2 spare, wired to pin 11. §7.2 diode direction corrected (anode on the row). Power re-estimated (≈ 0.30 A typical, ≈ 0.76 A peak at 12 V). Figure 4-1 redrawn. E-06 closed, E-09 closed again; E-24 and E-25 added |
| 0.7 | 2026-11-23 | TUSB212 USB signal conditioner dropped: the link starts at a Ctrl Module hub port, and the ≈ 2 m run to the Teensy is well inside USB 2.0's 5 m. The internal leads are shielded twisted-pair USB cable, the panel mount's lead goes straight to the Teensy, and a bench check with a Full Speed fallback is added (E-26). Figure 4-1 updated |
| 0.8 | 2026-11-23 | Aligned with the completed schematics (main board and keyboard). Pin map: EXT_INT_1 on pin 0 through 47 Ω, TCA8418 RESET on 7, encoder on 30 / 29 / 10, LED data on 28; pins 8, 12, 13 spare. The tone amplifier is dropped. RST filter as built (10 kΩ pull-up, 100 Ω + 100 nF). The encoder is the existing Encoder Carrier KC-01-1851 / 1852 (EX22 retired). The keyboard has one 34-pin connector instead of J1 / J2, and a 100 µF bulk capacitor. Diode direction confirmed against the TCA8418 data sheet; E-25 closed, E-24 updated. Figure 4-1 updated |
| 0.9 | 2026-11-23 | Board numbers assigned: Expansion Main Board KC-01-2701 / 2702, keyboard KC-01-2711 / 2712. The expansion terminal CN1 pinout is recorded (§3.1); its order differs from the main side's CN2, so the harness is wired by signal name. Figure 4-1 updated |
| 0.10 | 2026-11-24 | Keyboard BOM (§7.4) matches the layout export of 2026-11-23: C1 is the 100 µF bulk capacitor, C2–C26 the 100 nF LED decoupling, and CN1 (C20920) is fitted by JLCPCB. The switches are the Choc V1 White (clicky); the text said tactile. The keycaps are part number 90000001, and the keyboard PCB is black with white silkscreen (§7.4) |
| 0.11 | 2026-11-29 | Pre-order review 2. **§3.2, §6:** the main enclosure's rear USB-C is the Adafruit 4218 (socket on the panel, its own lead with a USB-C plug into the Ctrl Module's USBC2), not a feedthrough with a separate cable; VBUS is left unconnected at USBC2; the expansion's own panel mount is open (E-27); E-26 tests the plug both ways round. **§5.1:** the KC-01-2702 Rev - draft still has MPM3610 EN tied to 12 V and 4.7 / 10 µF; it takes the review-1 converter fix (EN 100 kΩ pull-up from IN, 10 µF in, 22 µF out) when revised (E-28). **§5.2:** display power from Power Budget 1.4 (660 / 760 mA at 5 V per driver); total ≈ 0.38 A typical, ≈ 0.87 A peak at 12 V; supply headroom updated |
| 0.12 | 2026-12-06 | **§3:** the link to the main console is now an RJ45 over shielded Cat6 (Hardware Reference 2.24 §10.2); the main side is built (Extension KC-01-1712 Rev B). This document's GX16-10 text and the draft board's CN1 wait for the next expansion revision (E-29) |
| 0.13 | 2026-12-21 | Expansion Main Board Rev A (board V2.0; drawings KC-01-2701 to 2704 Rev A). **§3:** the RJ45 link at this end: jack CN1 (as the Extension's CN2), shell to GND, ESD clamps D2, D3, pin table with this board's parts; the GX16-10 and the terminal block are gone. **§5.1:** board description with the Rev A part numbers; the converter fix is made (EN pull-ups, 10 µF in, 22 µF out); R19 47 Ω on EXT_INT_1. **§5.2, §11:** power and scope text for the RJ45. Figure 4-1 updated. E-24, E-28 and E-29 closed; E-12 adds the RJ45 coupler (owner: a PL173 and patch cord, as the main enclosure); E-13 reworded for the Cat6 link. DRC of the Rev A export: no errors (owner) |
| 0.14 | 2026-12-23 | Key mapping (owner's choices D11–D14). **§7.6:** programs P00, P11, P30, P63, P81, P91; numbered rows of four kinds (mode, setting, toggle, action); what each key does on an autopilot page; every row of the five autopilot pages with its range, units, decimals, sign, encoder step and console command; the key lights; the detailed rules confirmed by the owner. **§7.1:** key table to match. E-11 and E-20 closed; E-19 closed for the autopilots |
| 0.15 | 2026-12-23 | EXT frames (E-10, owner's choices): **§9.2** rewritten as a summary of the new I2C spec §15.5: the 14-byte status read with the program on screen, the full frame for that program only, 400 kHz with a 100 kHz build flag, 0x60 MARK reserved. **§4.3, §7.1, §7.6.1** point to it. E-10 and E-22 narrowed to the firmware still to write |
| 0.16 | 2026-12-24 | The encoder moves to the keyboard PCB (owner's exports of 2026-12-24; drawings KC-01-2701 to 2704 Rev B, KC-01-2711 to 2714 Rev A). **§7.5:** SW26 with the Encoder board's circuit, its pull-ups on 3V3 from the main board; the Encoder board KC-01-1851 / 1852 and header H4 are no longer used. **§7.4:** CN1 re-pinned (encoder on pins 1–4, 3V3 on pin 3), BOM gains SW26, R8–R12, C27, C28; six mounting holes. **§4.1, §7.2:** encoder A and B on pins 29 and 30. **§5.1:** Rev B and Rev A rows. E-30 added and closed (no nut; the standoffs locate the encoder) |
| 0.17 | 2026-12-24 | Owner's decisions. **§5.3 (new):** the enclosure as modelled: 244 × 245 mm panel, 110 mm deep, on two stands at 15°, fixings, display window, key holes, board mounting, rear connectors (E-12 closed; D7 note). **§3.2:** the expansion's USB-C panel mount is the Adafruit 4261 with a USB-C to Micro-USB cable inside (E-27 closed); its one-orientation pass-through joins the E-26 bench check. **§5.2:** firmware cap of 0.9 A on the key LEDs (E-02 closed). **E-17:** legends shine through for the north-facing LEDs |
| 0.18 | 2026-12-24 | **§3.2, §5.3, E-26, E-27:** the owner changed the expansion's USB-C panel mount from the Adafruit 4261 with a cable to the Adafruit 4218 (as the main enclosure) with a USB-C to Micro-USB adapter at the Teensy; the bench check covers the adapter carrying data and both cable orientations at each end |
| 0.19 | 2026-12-26 | **§3.1, §5.3, E-13:** the expansion's RJ45 panel connector is the Adafruit 4215 round panel mount extension cable (30 cm), in place of the PENGLIN PL173; its own lead plugs into CN1, so the expansion enclosure has no patch cord (owner, 2026-12-25). **§3.2, E-27:** the USB-C to Micro-USB adapter's model number, 757818460778 (KUXIYAN, the same adapter as ASIN B07VBV1PY5). **§5.3:** the drawings: KC-01-2011, 2012, 2020 Rev A and KC-01-2013 Rev B (hole D's flats 21.5 apart), and the final assembly KC-01-2000 Rev A, all released 2026-12-25; then KC-01-2013 Rev C (hole D Ø24.0, flats 22.0) and KC-01-2000 Rev B on 2026-12-26 |
| 0.20 | 2026-12-26 | **§4.5, E-15:** the second set of programs, P22 ENTRY, P23 SURFACE, P24 DELTA-V, P42 PLANE CHANGE with an EQUATOR or TARGET reference (owner, 2026-12-26; expansion firmware 0.6.0); E-15 closed. **§4.4, E-16:** the console retirement built as the InfoDisp switch `INFO_DISP_EXPANSION_CONSOLE`, off until the bench checks (owner, 2026-12-26). **§4.3, §8.4, §9.2, E-21 to E-23:** the ROVER MAP's marks (MARK counted in a tenth summary byte) and the AIRCRAFT targets on Information Display 1 (the aircraft frame to it) built in master 0.15.0 and InfoDisp 1.28.0; E-22 and E-23 closed; E-21's firmware done, the manual in review . **§4.6, E-31 to E-40 (new):** planned autopilot modes MATCH PLANE, KILL REL, CIRC, aircraft LAND and TOGA, landing TGT, the launch window, rendezvous TRANSFER, auto-chute and auto-gear, and the event sequencer (owner, 2026-12-26). **§4.7, E-41 to E-43:** VTOL dropped; checklists and the flight recorder, the owner's decisions and their designs (`Expansion_Checklists.md`, `Expansion_Flight_Recorder.md`) |
| 0.21 | 2026-12-26 | **§4.7, E-42:** the checklists built: P01 CHECKLIST (expansion 0.7.0), the 35 lists generated from the manual's chapter 9; the panel-state frame 0xA3 (master 0.16.0, I2C spec 2.28); InfoDisp 1.29.0 reports AUTO and ResourceDisp 3.18.0 its preset. The flight recorder's design 0.2 (5 Hz, eight graphs, oldest flights deleted) |
| 0.22 | 2026-12-26 | **§4.7, E-43:** the flight recorder's design 0.3: MACH, PITCH (with the ascent autopilot's commanded pitch) and FUEL graphs, and a PROFILES view (ASCENT, ALT / SPEED, LANDING, RE-ENTRY, TOUCHDOWN) (owner, 2026-12-26) |
| 0.23 | 2026-12-27 | **§4.7, E-43:** the flight recorder built as P02 RECORDER (expansion firmware 0.8.0; design 0.4: staging from FLIGHT_STATUS's stage, physics warp from its flag, the EVA pause, CARD FULL); E-43 Built |
| 0.24 | 2026-12-27 | **§8.4, E-21:** closed: TIM chapter 4 accepted by the owner (2026-12-26). **E-16:** the manual's step done; Information Display 2's rebuild with the switch on remains, after E-13, E-14 and E-26 |
| 0.25 | 2026-12-27 | **§6 Kerbal Simpit:** the Technical Information Manual's chapter 10, Expansion Module Operation, accepted by the owner: setup, keyboard and display, the programs, the autopilot pages, checklists, the flight recorder, the touch menu, malfunctions and the console; the later chapters renumbered 11–28 |
| 0.26 | 2026-12-27 | **§4.4:** the build switches, one per firmware the expansion changes: the master's `KCM_EXPANSION` (master 0.17.0), Information Display 2's `INFO_DISP_EXPANSION_CONSOLE` (1.28.0) and the Resource Display's `RESOURCE_DISP_EXPANSION` (3.19.0) (owner, 2026-12-27) |
| 0.27 | 2026-12-27 | **E-44 (new):** page graphics, design `Expansion_Page_Graphics.md` 0.4 |
| 0.28 | 2026-12-27 | **E-44 built** (expansion 0.9.0): the page panels, the RIGHT SIDE setting, P22's corridor and TERMINAL scale, `CHUTE FAST` (warning only, the Annunciator's q rule); design 0.5 |
| 0.29 | 2026-12-27 | §4.6: the planned modes are designed in `Expansion_Autopilot_Modes.md`, one at a time; E-33 CIRC first (0.1) |
| 0.30 | 2026-12-27 | E-33 CIRC: the owner's answers (the apsis chosen on CIRC AT, row N05, the Information Display update); E-31 MATCH PLANE designed for review (`Expansion_Autopilot_Modes.md` 0.2) |
| 0.31 | 2026-12-27 | E-31 MATCH PLANE: the owner's answers; the P35 RENDEZVOUS page for MATCH, TRANSFER, KILL REL, APPR and HOLD AT; MATCH AT (`Expansion_Autopilot_Modes.md` 0.3) |
| 0.32 | 2026-12-27 | E-39 AUTO CHUTE and AUTO GEAR designed for review (`Expansion_Autopilot_Modes.md` 0.4) |
| 0.33 | 2026-12-27 | E-39: the owner's answers; E-32 KILL REL designed for review (`Expansion_Autopilot_Modes.md` 0.5) |
| 0.34 | 2026-12-27 | E-32: the owner's answers (FAR flagged and confirmed, not refused); E-35 TOGA / TAKEOFF designed for review (`Expansion_Autopilot_Modes.md` 0.6) |
| 0.35 | 2026-12-27 | E-35: the owner's answers (P82, idle on a rejected takeoff, P81's heading). **E-45 (new):** spaceplane ascent, runway to orbit, outlined (`Expansion_Autopilot_Modes.md` 0.7) |
| 0.36 | 2026-12-27 | E-45: the owner's answers. E-34 LAND designed for review; TOGA's settings echo moved from the aircraft frame to a new P82 frame 0xA2 (`Expansion_Autopilot_Modes.md` 0.8) |
| 0.37 | 2026-12-27 | E-34: the owner's answers (automatic go-around, rounded runway heading, full stop). E-45 designed in full for review (`Expansion_Autopilot_Modes.md` 0.9) |
| 0.38 | 2026-12-27 | E-45: the owner's answers. E-37 LAUNCH WINDOW designed for review (`Expansion_Autopilot_Modes.md` 0.10) |
| 0.39 | 2026-12-28 | E-37: the owner's answers; PLANE / PHASE selectable on the WINDOW row (`Expansion_Autopilot_Modes.md` 0.11) |
| 0.40 | 2026-12-28 | E-37 PHASE taken as written; E-36 TGT designed for review (`Expansion_Autopilot_Modes.md` 0.12) |
| 0.41 | 2026-12-28 | E-36: the owner's answers. E-38 TRANSFER designed for review (`Expansion_Autopilot_Modes.md` 0.13) |
| 0.42 | 2026-12-28 | E-38: the owner's answers. E-40 EVENT SEQUENCER designed for review (`Expansion_Autopilot_Modes.md` 0.14) |
| 0.43 | 2026-12-28 | E-40: the owner's answers. Every planned mode (E-31 to E-40, E-45) designed, `Expansion_Autopilot_Modes.md` 1.0 |
| 0.44 | 2026-12-28 | E-31, E-32, E-33, E-38 built (master 0.18.0, expansion 0.10.0, InfoDisp 1.30.0); P35 RENDEZVOUS in the program table; the build's departures from the design in `Expansion_Autopilot_Modes.md` 1.1 §13 |
| 0.45 | 2026-12-28 | E-46, the VERB key: design for review (`Expansion_Verbs.md` 0.1) |
| 0.46 | 2026-12-28 | **E-46 built** (expansion 0.11.0, master 0.19.0; `Expansion_Verbs.md` 0.6). **§7.6:** VERB no longer reserved; the lamps are six. **§9.2:** the versions frame 0xB5 and opcodes 0x63–0x66 (I2C spec 2.31) |
| 0.47 | 2026-12-29 | E-47, the Shuttle-inspired interface: design for review (`Expansion_Interface_Design.md` 0.1), checked against the owner's `KerbSKY Complete.step` (2026-12-28) |
| 0.48 | 2026-12-29 | The boards for E-47 released: keyboard Rev C and main board Rev D (exports of 2026-12-28). **§5.1–5.3:** board revisions, the 32-key LED power (the backlight cap is now required), the panel as revised. **§7.1–7.5:** the 4 × 8 keyboard, matrix, LED chain, the new CN1 pinout, BOM (SW1–SW32, D1–D32, LED1–LED32, C1–C33, SW33, R1–R5, C34, C35) and encoder; §7.6 marked as the 0.11.0 mapping |
| 0.49 | 2026-12-29 | The owner's re-exports of 2026-12-29, released at the same revisions: the keyboard on 2 layers (§5.1, §7.4); connector pins 5 and 6 swapped at both ends, LED_DOUT now on pin 5 (§7.3, §7.4) |
| 0.50 | 2026-12-29 | **§5.3:** the shells for the 32-key panel from the owner's `KerbSKY Complete.step` of 2026-12-29: Cover Rev B, Base Rev B, Back Rev D, final assembly Rev C; eight shell screws and inserts (the centre boss is gone); the keyboard's 30 mm standoffs are 94868A181 with M3 × 10 screws; the display frame is 174.3 × 106 outside (was given as 102) |
| 0.51 | 2026-12-29 | **E-47 built** (expansion 0.12.0). **§2.1:** D11 OPS, SPEC and ITEM keying; D12 the encoder's push as EXEC; D13 OPS numbers and SPEC pages; D14 a decimal key; D15 the fault message line; D16 one interface. **§4.5–4.6:** the expansion programs are SPEC pages; the planned modes by OPS program. **§7.1:** the key functions of the 4 × 8 keyboard; Figure 7-2, the keyboard layout redrawn for 4 × 8. **§7.6** rewritten for the keying: programs and SPECs, rows, keying, rows of each page (OPS 30 brought up to date with CIRC and CIRC AT, and OPS 35 added), key lights. **§8.2–8.3:** the header, lamps, banner, softkeys and the menu. **§9:** the page byte and SPEC numbers. E-47 closed; E-17 32 keycaps |
| 0.52 | 2026-12-29 | **E-17:** the keycap legend art, in `Documents/Labels/Expansion/Keyboard_0x15`, centred on each key's north-facing LED for the most shine-through |
| 0.53 | 2026-12-29 | E-48 opened: the design of the engine-fail restart, the DAP sets and attitude hold |
| 0.54 | 2026-12-29 | **E-48 built** (master 0.20.0, expansion 0.13.0). **§2.1:** D13 lists OPS 31. **§9:** the 0xB6 frame and opcodes 0x67–0x77. **§7.6.1:** OPS 31 POINTING and SPEC 25 DAP; the index at 25 rows. **§7.6.4:** their rows, and the ENG FAIL request |
| 0.55 | 2026-12-29 | **E-39 built** (master 0.21.0, expansion 0.14.0, InfoDisp 1.31.0). **§7.6.4:** OPS 63's rows 9 AUTO CHUTE and 10 AUTO GEAR |
| 0.56 | 2026-12-29 | **E-36 built** (master 0.22.0, expansion 0.15.0, InfoDisp 1.32.0). **§7.6.4:** OPS 63's row 11 TGT |
| 0.57 | 2026-12-29 | **E-37 built** (master 0.23.0, expansion 0.16.0, InfoDisp 1.33.0). **§7.6.4:** OPS 11's rows 4–7 WINDOW, WIN AT, PHASE, LEAD; LOFT to ARM move to 8–11 |
| 0.63 | 2026-12-30 | **E-49:** keyboard KC-01-2710 to 2714 Rev D released from the owner's export (block gaps; encoder over the gap). §7.4 key grid. Cover KC-01-2011 Rev C and final assembly KC-01-2000 Rev D redrawn from the owner's model of 2026-12-30 14:27; the encoder's place updated in §1, D12, §7 and Figure 7-1 |
| 0.62 | 2026-12-30 | **E-49 (new):** 5 mm gaps between the keyboard's three blocks; the keycaps are one colour. §5.3 keypad row, Figure 7-2 redrawn, E-17. Checked against the owner's models of 2026-12-30: the encoder over the gap left of RESUME; the cover's encoder hole and pocket clear it in the 14:27 model (E-49) |
| 0.61 | 2026-12-30 | **E-10:** the line brought up to date: the firmware is done and only the bench checks are left. Expansion 0.19.1: the checklists read MSTR RST and DISPL, as the panel engraving (`Preorder_Review.md` 18.2) |
| 0.60 | 2026-12-30 | **E-40 built** (master 0.26.0, expansion 0.19.0): every planned mode is now built. **§7.6.4:** OPS 3 SEQUENCER, the list and the rule; the P00 index gains it after RECORDER; opcodes 0x78–0x7C and frame 0xA0 (10 bytes) |
| 0.59 | 2026-12-29 | **E-45 built** (master 0.25.0, expansion 0.18.0, InfoDisp 1.35.0). **§7.6.4:** OPS 12 SPACEPLANE, eleven rows; the P00 index gains it after ASCENT |
| 0.58 | 2026-12-29 | **E-35 and E-34 built** (master 0.24.0, expansion 0.17.0, InfoDisp 1.34.0). **§7.6.4:** OPS 82 TAKEOFF & LANDING, nine rows; the P00 index gains it |
