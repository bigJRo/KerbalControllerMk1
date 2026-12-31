# Orion (Artemis I / II) crew interface: research catalog

Companion to `Display_Heritage_Review.md` (2026-12-31): a research catalogue of the real cockpit's documented display and indicator elements, with sources and a confidence tag on every fact.

**Sources and access.** `www.nasa.gov` became reachable partway through, and these pages were read in full:
- the Orion Crew Systems reference;
- "How to Fly Orion";
- the "Orion Cockpit Designed with Crew in Mind" article;
- NASA-STD-3001 Vol 2 Appendix F (Display Standard), including its colour-table images;
- the JSC Crew Interfaces page;
- the RPL IRAD poster;
- the transcripts of Houston We Have a Podcast Ep. 44 "Spacecraft Displays" (Jeff Fox, RPL chief engineer, 2018) and "Artemis II: The Orion Spacecraft".

`ntrs.nasa.gov` never answered: every connection was reset, even after it was allowed. NTRS-only facts therefore come from search-engine extracts of those PDFs and are marked *(NTRS extract)*. The two most useful NTRS papers to read in full later are Morin, "Overview of Integrated Spacecraft Display System" (NTRS 20190032646), and Baird et al., "Orion Entry Display Feeder and Interactions with the Entry Monitor System" (NTRS 20100005367 / AIAA 2010-8062).

**Confidence tags used in the tables**
- **[FLIGHT]**: confirmed for the flight vehicle (NASA reference pages, Honeywell, Artemis II reporting).
- **[RPL]**: described by the JSC Rapid Prototyping Lab, which builds the Orion crew display prototypes the flight software is built from. These are the real Orion designs, but whether they match the Artemis II software exactly is not confirmed.
- **[DEV]**: Orion development-era engineering papers (2008–2019).
- **[STUDY]**: early CEV/Constellation human-factors studies that are not the flight design.
- **[STD]**: a NASA-STD-3001 Appendix F requirement. It is the agency display standard; the RPL says it is carrying the common Orion display and control design into Gateway. It is not proof of what Orion's own formats look like.
- **[UNCONF]**: not confirmed.

---

## 1. Cockpit hardware and layout

| Element | Where / what it looked like | What it told the crew / why it mattered | Tag | Source |
|---|---|---|---|---|
| **Three Display Units (DU1, DU2, DU3)** | Set into the switch panel directly in front of the commander and pilot, at about arm's length. The commander is at eye level with **DU1 (left)**, the pilot faces **DU3 (right)**, and **DU2 (centre) is shared** and reachable by both. Mission-specialist seats are on the right side of the cabin. | "Convey all display and control information to the crew". NASA calls them "one of the most crucial systems on Orion". | FLIGHT | https://www.nasa.gov/reference/crew-systems/ |
| **Honeywell space-rated DU** | A **14.1-inch** diagonal programmable colour LCD with **bezel keys**, derived from Honeywell's DU-1310 business-jet display (Design News). Fox describes each screen as roughly an 8.5×11-inch sheet, with 4–6 inches between screens. Resolution is not published. | The "primary crew interface with the avionics system". | FLIGHT | https://aerospace.honeywell.com/us/en/products-and-services/products/emerging-technologies/space/space-electronics/space-rated-display-unit ; HWHAP 44 |
| **Each DU split top/bottom** | "The screen is split in half horizontally. You got a top half and a bottom half" (Fox). The nominal DU1 configuration is **Flight PFD on top, Systems Summary on bottom** *(NTRS extract, Morin)*. A procedure can be opened over one half and moved to DU2 so it doesn't cover something being monitored. | Up to six formats visible on three DUs, managed by the crew. | RPL | https://www.nasa.gov/podcasts/houston-we-have-a-podcast/spacecraft-displays/ ; NTRS 20190032646 |
| **Menu at top of screen** | Format selection works through a menu at the top of each display: pick a system and the display opens. App. F requires the navigation menu bar at the top or bottom, plus a unique, always-visible title per display. | Navigation. Fox: "we can't embed things so deeply in a menu that in a critical situation you got to find it". Hence shortcuts. | RPL / STD | HWHAP 44; https://www.nasa.gov/reference/appendix-f-vol-2/ |
| **Edge (bezel) keys + "twizzle" knob** | "Several collections of edge keys or bezel keys" around each screen, "like an F-18". There is also a twizzle knob on each DU frame (a Grayhill rotary encoder). The keys work as **hot keys to particular displays**; a verification script, for example, presses a named edge key to go to the MPS display. | Direct access without menus. Works in gloves under g. | FLIGHT | NASA Crew Systems; HWHAP 44; https://grayhill.com/blog/progress-of-grayhill-value-rotary-encoders-in-orion-spacecraft/ |
| **Cursor Control Device (CCD)** | One per pilot, **on the left side of each seat, used left-handed**. "Like a mouse, but it doesn't move": a fixed grip. A **castle switch** moves the field of focus (menu bar ↔ top half ↔ bottom half). A **thumb rocker** tabs between hot zones. An **enter** button selects. It was designed and tested in a glove box at reduced pressure to simulate a suited, pressurised glove. | Used when the crew can't reach the bezel keys: lying on their backs, suited, under launch or entry g. | FLIGHT (location, purpose); RPL (switch details) | NASA Crew Systems; https://www.nasa.gov/missions/artemis/orion/how-to-fly-nasas-orion-spacecraft/ ; HWHAP 44 |
| **Node-hopping ("caged") cursor** | The cursor jumps between selectable zones instead of floating freely. A free cursor was judged too inaccurate under vibration and acceleration. Human-factors work studied how visual grouping shapes where users expect the cursor to go next. | Fewer navigation errors under load. | RPL (behaviour, from Fox); STUDY (rules) | HWHAP 44; https://lib.dr.iastate.edu/imse_pubs/6 |
| **Green hot zones + command popups** | Inside a display, "a lot of little zones … are hot. **They're a green colour by nature**, so you know you can interact with them". Pressing enter on one opens a **popup** listing the actions for that item: on/off, manual/auto, enable/inhibit. App. F matches: **dark green = commandable element background**, **bright green = navigation and cursor outlines**, and commanding through a "Command Popup". | Software replaces hundreds of Shuttle switches. | RPL / STD | HWHAP 44; App. F Table F.5-2 |
| **Hand controllers** | A **rotational hand controller (RHC)** in the right hand at each pilot seat (twist for yaw, plus pitch and roll). A **translational hand controller (THC)** beside the displays (push in = forward, pull = back, up/down/left/right). | Manual flying. On Artemis II, Glover flew the ~70-min proximity-operations demo against the ICPS (the spent SLS upper stage, used as a stand-in target), down to about 30 ft. Koch and Hansen flew a later demo. | FLIGHT | NASA "How to Fly Orion"; https://www.astronomy.com/space-exploration/artemis-orion-spacecraft-passes-docking-demo-with-flying-colors/ |
| **Seven switch interface panels** | Switches, toggles and dials next to the DUs, including a **backup set to fly Orion if a display or hand controller fails**. Fox: "60, 70 switches on a forward panel … the majority of those 67 switches … used off-nominally … or post-splashdown". Other counts in print: "56" (Design News 2015) and "maybe 30" (Stan Love). The Shuttle had about 1,200 switches and breakers. | Hardware remains only for failures, safing and backup. | FLIGHT | NASA Crew Systems; HWHAP 44; https://www.space.com/artemis-orion-spacecraft-digital-age-cockpit |
| **Formats count** | "Over 60 GUI formats and interactive electronic procedures" (NASA). The RPL "prototyped all 63 Orion Crew Software Displays". Formats are built in ENSCO's IData tool, which lets elements be freely positioned and resized. | — | FLIGHT / RPL | NASA Crew Systems; https://www.nasa.gov/wp-content/uploads/2025/10/rpl-innovation-irad-poster-rpl-l-morin-120423.pdf ; https://www.ensco.com/node/5906 |
| **Camera interface (new for Artemis II)** | A docking camera mounted by the crew on the overhead hatch window gives a **nose-on view** of the target. A **Compact Flight Computer (CFC)** feeds "the camera imagery and the overlays, which are **essentially grids on the crew display**". NTRS lists "DU interfaces added for crew interaction with vehicle cameras" as new for Artemis II. | Proximity operations. With no rangefinder, Glover judged range from **subtended angle**: how big the stage looked in the window or on camera. The ICPS target showed up as a **bullseye**. | FLIGHT | https://www.nasa.gov/podcasts/houston-we-have-a-podcast/artemis-ii-the-orion-spacecraft/ ; NTRS 20230017638 *(extract)* |
| **Cabin lighting** | Artemis II photos show the cockpit at night under dim green light. Lights can be dimmed or switched off for sleep, and the crew can adjust alarm volume. | Habitability. | FLIGHT | https://www.lockheedmartin.com/en-us/news/features/2022/engineering-crew-systems-for-a-deep-space-spaceship.html |
| **Early layout trades (not flown)** | 2007 trade options: "Small Glass" with six DU-1080s, two owned and two shared per pilot, where **edge-key labels eat screen area**; "Big Glass" with four 11×8.5-inch DU-1310s. Orion flew three DUs. | History. | STUDY | https://www.nasaspaceflight.com/2007/02/nasa-studies-private-jet-control-panels-for-orion/ |

## 2. Colour and symbol conventions

**NASA-STD-3001 App. F, Table F.5-1, required colours** (read from the table image) [STD]
| Meaning | Colour |
|---|---|
| Highest alert level, emergency, warning, failed | **Red** |
| Second-highest level, caution, off-nominal, trip, manual override, attention required | **Yellow** |
| Advisory | **Blue** |
| Unavailable, unselectable | **Gray** |
| Missing or stale data | **Cyan** |

**Table F.5-2, recommended colours** [STD]
| Meaning | Colour |
|---|---|
| Electronic procedures and system-directed | **Magenta** |
| Commandable element background | **Dark green** |
| Navigation and cursor outlines | **Bright green** |

The Orion evidence agrees with these tables:
- Green hot zones (Fox).
- Warnings red and cautions yellow in the message list (Fox).
- The eProc telemetry to check highlighted in **magenta**, and completed eProc steps and resolved Fault Log titles shown in **grey** *(Morin, NTRS extract)*.

Orion's own colour table is in the *Orion Display Format Standard*, **MPCV 72242** (earlier CxP 72242), which is not public. *(NTRS extract, CLD HSI workshop)*

**Other App. F symbol rules** [STD] (https://www.nasa.gov/reference/appendix-f-vol-2/)
- **A yellow or red ▲/▼ arrow after a telemetry value** when it is outside the upper or lower threshold that triggers a Caution or Warning. This is Shuttle heritage: the CEV alarm paper calls it the "class 0" alarm.
- **Data overflow**: every character of the field is replaced by **yellow asterisks**, keeping the sign and decimal point for numbers.
- **Irreversible or hazardous commands** get a **black-and-yellow diagonal "hazard tape" border**.
- **Reverse video** is reserved for events that need immediate crew attention.
- **Flash coding** is reserved for immediate-action events:
  - **low rate 0.8 Hz, 70 % on**, for lower-priority items and text;
  - **high rate 3 Hz, 50 % on**, for higher-priority non-text items;
  - flashing is **synchronised across all cockpit DUs**;
  - the crew must be able to stop flashing that lasts more than 10 s;
  - flashing text alternates with a dimmer but still legible state.
- **Common dedicated area** on every display: time, system messages, alerts, and comm status (LOS/AOS).
- **Time** is always shown in the standard format. MET/PET is available. Every time is labelled, written as `MET ddd/hh:mm:ss` (e.g. `MET 57/14:08:33`). Absolute-reference timers count negative up to zero, then positive.
- **Fonts and contrast**: fixed-width font for numeric and tabular data, proportional font for eProc text, contrast at least 6:1 (10:1 preferred), and vertical labels rotated counter-clockwise.
- Each graph has a unique title above it and labelled axes with units. Out-of-range values are highlighted with colour plus a text cue or limit line.

## 3. Caution & warning, Fault Log and electronic procedures

| Element | Detail | Tag | Source |
|---|---|---|---|
| **eProcs linked to C&W** | eProcs "allow direct interaction with the display formats … highlighting various telemetry on a display format or queuing up commands". They "have built-in links to the caution and warning system … the ability for the crew to bring up the urgent actions". The RPL calls eProcs "crew flight procedures fully integrated with the display software suite". About half a pound of paper procedures remains as backup. | FLIGHT | NASA Crew Systems; RPL poster; HWHAP 44 |
| **Center bar** | A new alert's text appears on the **center bar** between the top and bottom halves of the DU, for example "EPS Battery 1 · Overtemp". A **warning alarm** (aural) covers crew who are away from the displays. | RPL *(NTRS extract, Morin)* | NTRS 20190032646 |
| **Message list sorted by criticality** | Fox: on the Shuttle, messages simply came up in time order. On Orion "we can sort those by criticality … a warning might be red and a caution might be yellow … I put all the red ones on top", and within the reds, root-cause-first ordering is the goal. Example: a bus failure produces five or more red equipment messages, and the bus message should rise to the top. | RPL | HWHAP 44 |
| **Fault Log + "Open Proc"** | Select a message in the Fault Log, press the **"Open Proc" edge key**, and the matching eProc opens automatically. Once the procedure is finished, the **warning title greys out** in the log. A fault-summary display also links to procedures. | RPL *(NTRS extract)* | NTRS 20190032646; NTRS 20170007938 |
| **Guided-mode eProc (the "heart of the cockpit")** | The procedure **calls up each system display it needs** (e.g. the Freon pump display), **puts the cursor in the relevant zone** (e.g. cabin pressure), and asks a **yes/no question** ("is it above 13 PSI?"). It then **indexes down one line by itself**. The value to check is highlighted in **magenta**, and completed steps turn **grey**. A study found about **10:1 fewer manual actions** than manual mode. Manual mode, using the CCD or bezel keys directly, is always kept available. | RPL (Fox); magenta/grey *(NTRS extract)* | HWHAP 44; NTRS 20190032646 |
| **Automatic return** | When the eProc finishes, the crew is automatically navigated back to the displays they were monitoring before the warning. | RPL *(NTRS extract)* | NTRS 20190032646 |
| **Alerts display requirements** | Shows counts of **Active Emergency / Warning / Caution**, a count of **Unacknowledged/New** events, and a **queue of unacknowledged events**. Each event shows priority (E/W/C/A), name, ID, timestamp, system, active state, annunciation state (inhibit/suppress), acknowledge state and root cause. Events are sortable by priority, time, system and root cause. Per event the crew can **Acknowledge, Suppress, Inhibit or Enable**. One action **silences all audible annunciations**. E and W alerts are red, C yellow, A blue. | STD | App. F |
| **Alert tones** | Artemis vehicles: **Emergency** uses a siren (fire) or klaxon (pressure loss, toxic atmosphere). **Warning**: alternating low/high tone. **Caution**: continuous tone. **Advisory**: two self-terminating beeps. Orion designers deliberately chose an alarm "that could ramp up the crew to action as quickly as possible" rather than startle them. | FLIGHT (design intent); tone list *(NTRS extract, CLD HSI alerts workshop)* | https://www.nasa.gov/missions/artemis/orion/orion-cockpit-designed-with-crew-in-mind-for-artemis-missions-to-deep-space/ ; NTRS 20240003565 |
| **Artemis II in-flight alerts** | **"CABIN LEAK SUSPECTED"** came up around the TLI burn. The crew weighed suiting up against continuing; the ground confirmed the cabin was stable and it was a false sensor alarm. Other alerts: a smoke-detector alarm on the second-to-last day, and a blinking toilet fault light on FD1. Hansen likened such alarms to a home smoke alarm: probably nothing, but you must check. | FLIGHT (press accounts of crew remarks) | https://space.com/space-exploration/artemis/cabin-leak-suspected-artemis-ii-astronaut-reveals-how-a-warning-nearly-derailed-moon-mission |
| **Radiation warning** | HERA sensors drive a **caution** at the first dose threshold and a **shelter warning with audible alarm** at a higher one. The crew has up to 1 h to build the shelter. | FLIGHT | NASA Crew Systems; https://science.nasa.gov/missions/artemis/artemis-2/to-protect-artemis-ii-astronauts-nasa-experts-keep-eyes-on-sun/ |
| **Not found** | No physical MASTER ALARM pushbutton or abort handle is documented in public sources. Whether a system format pages in on the alert alone, without opening the eProc, is not confirmed. | UNCONF | — |

## 4. Entry and abort displays

All rows below are **[DEV] *(NTRS / AIAA 2010-8062 extracts)*** unless noted. Sources: https://ntrs.nasa.gov/citations/20100005367 (entry display feeder) and https://ntrs.nasa.gov/api/citations/20110013203/downloads/20110013203.pdf (entry handling qualities).

| Element | What it looked like | What it told the crew |
|---|---|---|
| **Entry PFD layout** | Three main areas, centred on an **ADI ball** that gives a 3-D picture of attitude. | Attitude for manual entry. |
| **Velocity tape** | Earth-relative velocity (ft/s) on a tape **left of the ADI**. The current value sits in a highlighted box **at the bottom of the tape**. | Energy state. |
| **Acceleration dial** | A round g dial with a **yellow limit at 10 g and a red limit at 12 g**. **Digital altitude, altitude rate and current g** are shown inside the dial. | g-load margin. |
| **Bank / lift-vector indicator** | A **fixed green airplane** symbol and a **magenta airplane** symbol. The extracts disagree on which one shows current bank and which shows the commanded bank direction. A **dial arrow shows lift-vector direction**. | Whether lift is pointed up (lofting) or down (diving). |
| **Time-to-bank-reversal** | Digital seconds (e.g. 14 s → 9 s). It reads 0 when the vehicle is outside the lateral corridor. In sims, pilots asked for a warning before a reversal. | Anticipating a reversal. |
| **Bank-error needles** | Commanded-versus-actual bank, used to track guidance. | Manual tracking of guidance. |
| **Capability footprint** | Shown on the PFD: the area still reachable, with **landing points marked for ±30°, ±60° and ±90° bank**. Indicators beside it let the crew trade latitude against maximum g. | "How far can I divert?" |
| **Abort modes** | GN&C lists the achievable modes: **Mode 1** (Launch Abort System), **Mode 2** (untargeted splashdown), **Mode 4** (abort to orbit). The list feeds the Abort Decision Logic, and at least one mode must always be available. The crew-facing abort format is **not published** (UNCONF). | Abort decisions during ascent. |

## 5. Gaps
- The Orion-specific colour and symbol table (MPCV 72242).
- What the System Summary, propulsion, ECLSS, comm and timeline formats look like.
- The camera overlay design, beyond "grids".
- The ascent and abort formats.
- DU pixel resolution.
- Any post-flight human-factors report on the Artemis II displays.
- The full Morin and entry-feeder figures, which need `ntrs.nasa.gov` to work.

---

## Ideas for our displays (KSP / Simpit data only)

1. **Common area / center bar on all four screens** (Orion center bar; App. F common area). A fixed strip in the same spot on every screen:
   - the newest highest-priority alert text, coloured red, yellow or blue by class;
   - the estimated `MET d/hh:mm:ss`, labelled as estimated;
   - a COMM chip.

   *Data:* annunciator states, comm state, the MET estimate.
2. **Alerts / Fault Log page (Annunciator)**, from App. F's Alerts display and Orion's Fault Log.
   - A list sorted with red first, showing each alert's time of onset.
   - Counts at the top: `W 2  C 3  NEW 1`.
   - Entries **turn grey** when they clear, rather than vanishing.
   - Tap to acknowledge, and one SILENCE action.

   *Data:* alert on/off transitions.
3. **"Open Proc" jump with automatic return**, a lightweight guided mode modelled on the Orion eProc.
   - Tapping an alert sends the relevant screen to the right page: PROP LOW or RCS LOW → Resource Display with that resource focused; HIGH TEMP → RE-ENTRY; LOW ΔV → MANEUVER.
   - When the alert clears, the screen returns to whatever page was up before.

   *Data:* a map from alert ID to screen and page.
4. **Magenta = "the system wants you to look here"** (Table F.5-2; Orion eProc highlighting). While an alert is active, draw a magenta box around the exact readout that triggered it, such as the stage ΔV row, the skin-temp row or a fuel bar's value window. Use magenta for nothing else. *Data:* each alert's source field.
5. **Yellow/red ▲▼ limit arrows after values** (App. F). Wherever a number crosses a caution or warning threshold, put a coloured up or down arrow right after it, on Resource Display bars, Info Display 1 value rows and Info Display 2 tapes. This gives a colour-plus-shape cue, so the meaning survives for colour-blind users. *Data:* existing thresholds.
6. **Cyan = stale data** (Table F.5-1). If no Simpit packet for a field has arrived within N ms (link drop, scene change), redraw that value in cyan instead of freezing it in white. Show grey for data that doesn't apply, such as vessel-type-specific fields. *Data:* the age of each packet channel.
7. **Hazard-tape border on irreversible commands** (App. F). Give a black-and-yellow diagonal-striped frame to touch buttons that can't be undone: STAGE, ABORT, DECOUPLE, CHUTE ARM, and the autopilot-console EXECUTE. Pair it with a confirm popup ("Command Popup"). *Data:* none (UI).
8. **Standard flash rates, synchronised** (App. F).
   - New warnings flash at **3 Hz, 50 % duty**, from a shared clock so all four screens flash in phase.
   - New cautions and text flash at **0.8 Hz, 70 % on**, alternating between bright and dim rather than off.
   - Flashing stops on acknowledgement, or goes steady after 10 s.

   *Data:* alert state plus a common tick.
9. **Orion-style entry cluster (RE-ENTRY page)**, from the Orion entry PFD.
   - A round **g dial** with a yellow and a red limit tick (Orion used 10 g and 12 g; choose values that suit KSP). **Altitude, vertical speed and g sit as digits in the dial centre.**
   - A **surface-velocity tape on the left with its readout box at the bottom**.
   - A **lift-vector dial**: a fixed green reference airplane, a magenta current-roll airplane, and a "lift up / lift down" arrow.

   *Data:* g, altitude, vertical speed, surface speed, roll.
10. **Synthetic docking "camera" with grid overlay (DOCKING scope, Info Display 2)**, from the Artemis II camera and CFC grids and Glover's subtended-angle ranging.
    - A fixed grid or reticle.
    - The target drawn as a **bullseye whose apparent size grows as the range closes**, scaled from target distance.
    - Range and range-rate digits.
    - Hold-point marks at about 300 ft and 30 ft, echoing the Artemis II demo.

    *Data:* target distance, relative velocity, target bearing.

Also worth considering: an Orion-style **top/bottom split** on Info Display 1, with flight data on top and a 1-line-per-system summary below, like DU1's "Flt PFD / Sys Sum". The idea list is capped at 10, so it is left here as a note.
