# Kerbal Controller Mk1 — Expansion Module Verbs (Design)

**Document:** design for expansion spec item E-46 (the VERB key)  
**Version:** 0.6 (as built)  
**Date:** 2026-12-28  
**Status:** Built in expansion firmware 0.11.0 and master 0.19.0 (2026-12-28), except §4.2's master options (V46, V48, V49, V97). Where the build differs from this design, §10 says how and why; the design text above it is kept as reviewed. **Replaced** by the Shuttle-inspired interface (`Expansion_Interface_Design.md`, E-47) in expansion firmware 0.12.0: each verb's work moved to a SPEC page or a key there (its §5); this document is kept as the record of 0.11.0.

Since the keypad was designed (expansion spec D11, 2026-12-24), VERB has been reserved: it lights OPR ERR on every page. The work Apollo's verbs did (display, load, proceed) went to the highlight-and-PRO model. A row is picked with NOUN or the encoder, a value is set with digits and ENTR, and PRO does what the row does. This design gives VERB the jobs that model cannot do. It does not repeat what PRO and the rows already do.

**Sources.** The Apollo lists come from the AGC listings on the Virtual AGC site, www.ibiblio.org/apollo:

- the command module's Comanche 055 (Apollo 11), `listings/Comanche055/ASSEMBLY_AND_OPERATION_INFORMATION.agc`;
- the lunar module's Luminary 099, the same file under `listings/Luminary099/`.

The Shuttle's structure and Orion's controls are from NASA documents (§7). The Shuttle's key names, and Crew Dragon, are from general knowledge and are marked so.

---

## 1. What a Verb Does Here

A verb does one of five things:

1. **Shows a quantity anywhere.** It puts a value from a global noun list (§3) into three registers, R1 to R3, on whatever page is up. Today a value can be seen only on its own page.
2. **Asks the pilot.** A flashing VERB and NOUN pair means the expansion or the master is waiting for an answer. PRO answers yes; V34 answers no. This replaces "press PRO again within 5 s" and gives checklists a way to prompt (§5).
3. **Does a whole-module action.** For example a lamp test, a restart, or the end of a program.
4. **Takes a shortcut across pages.** For example the orbit or rendezvous figures without opening P20 or P35, or a warp to an event.
5. **Gives a second way into something that has no row.** For example a warp to the next SOI.

It never sets an autopilot value that a row already sets (Apollo's V21 to V25 loads), and never engages a mode that a row engages. One way in for each action keeps the rows the reference.

---

## 2. Keying

| Keys | Meaning |
|---|---|
| `VERB nn ENTR` | Do verb nn. The VERB box shows nn while it is keyed (amber) and after it runs (white) |
| `VERB nn NOUN nn ENTR` | Do verb nn on noun nn. After VERB, NOUN takes a **data noun** from §3, not a row number. NOUN alone still highlights a row, as now |
| `CLR` | Clear the verb or noun being keyed |
| `KEY REL` | Give the registers back to a flashing request that a monitor pushed aside (Apollo's KEY REL) |
| Flashing VERB / NOUN | A request: PRO answers yes (Apollo's V33 PROCEED); `V34 ENTR` answers no; `V32 ENTR` recycles, where §4 allows it |

An unknown verb, or a noun the verb does not take, lights OPR ERR, as a bad key does today.

**PRO and a request.** While a request flashes, PRO answers it whatever row is highlighted. PRO has no other meaning until the request goes, so a pilot reaching for PRO on a row cannot arm a burn by mistake.

**The registers.** R1, R2 and R3 are three signed five-digit values with their units. They take a band 100 px high at the top of the right-hand panel; the instruments below shrink to fit (question 1). They stay through page changes until V34 or another display verb replaces them. With no verb running the band is not drawn, and the panel is as now.

---

## 3. Data Nouns

The nouns are global: the same number means the same thing on every page. Apollo's numbers are used where the meaning carries over (marked **A**); the rest are free numbers in the same ranges. Every value comes from the expansion's own Simpit link or the master's frames; none is new data.

| Noun | R1 | R2 | R3 | From |
|:-:|---|---|---|---|
| **09** A | Last three disconnect / refusal reason codes, newest first | | | The banner's history (§4, V05) |
| **25** A | Checklist number with open items | Items left | | Checklists (E-42) |
| **33** A | Time of ignition (MET, h, min, s) | | | Orbital frame `0xA8` |
| **34** | Time of the next event (MET) | | | Warp target (V55) |
| **36** A | Mission elapsed time (h, min, s) | | | Simpit |
| **40** A | Time to ignition / from cutoff | ΔV to go | ΔV burned | `0xA8` |
| **42** A | Ap (km) | Pe (km) | ΔV of the armed burn | Simpit, `0xA8` |
| **43** A | Latitude | Longitude | Altitude | Simpit |
| **44** A | Ap (km) | Pe (km) | Time to the next apsis | Simpit (Apollo R30 shows Ap, Pe and the time of free fall) |
| **45** | Inclination | Time to AN | Time to DN | Simpit |
| **47** A | Vessel mass (t) | Stage ΔV | Vessel ΔV | Simpit |
| **54** A | Range to target | Range rate | Closest approach | Simpit, `0xA8` |
| **60** A | Horizontal speed | Vertical speed | Radar altitude | Simpit |
| **62** A | Surface speed | Vertical speed | Altitude | Simpit |
| **63** | Time to impact | Impact speed | Stopping distance | P23's own values |
| **64** | Dynamic pressure | Mach | Chute-safe speed margin | Simpit, the shared chute-safe math |
| **68** A | Distance to the landing target | Time to go | Bearing | E-36 TGT (built later) |
| **90** A | Relative inclination | Time to the relative node | ΔV to match | P35's own values (Apollo R36, out of plane) |
| **91** | Throttle | TWR | Acceleration (g) | Simpit |
| **92** | Crew aboard | Crew capacity | Current stage; R1 flashes when the vessel can be recovered | Simpit's flight status (owner, 2026-12-28) |
| **93** | CommNet signal (%) | Control level: 0 none, 1 partial unmanned, 2 partial manned, 3 full | | Simpit's flight status, for V64 |

**Not carried over:** the Apollo nouns for IMU and CDU angles, the optics, the radars, machine addresses and the state vectors. KSP has nothing they would show.

---

## 4. The Verbs

### 4.1 Recommended set

| Verb | Apollo | Here | Notes |
|:-:|---|---|---|
| **V05** | Display octal | `V05 N09`: the last three disconnect and refusal reasons as codes, newest first, each with its MET; its label on the banner as each is selected with the encoder | The Shuttle's FAULT SUMM in Apollo form. The banner keeps only the last one today |
| **V06** | Display decimal | Show a noun once, frozen. `V06 N42` | For reading off a value to write down |
| **V16** | Monitor decimal | Show a noun live, once a second; it stays through page changes. `V16 N44` | The main reason for the verbs |
| **V32** | Recycle | On a request, recycle: re-plan the armed burn (the master's REPLAN), or re-ask a checklist prompt later | Only where §5 says so |
| **V33** | Proceed without inputs | The same as PRO on a request | Kept for the Apollo habit; PRO is the normal answer |
| **V34** | Terminate | Answer no to a request; stop a monitor; on a program page with no request, go to P00 | Never disarms or disconnects anything |
| **V35** | Test lights | Lamp test: every key light, every lamp and box, and the status strip, white for 5 s, then each key in turn so a dead LED shows | Bench and pre-flight |
| **V36** | Request fresh start | Restart the expansion's firmware, after a flashing `V36` asks for PRO | Does not touch the master or KSP |
| **V37** | Change program | `V37 nn ENTR` is PROG nn ENTR | Apollo habit only |
| **V55** | Increment AGC time | Warp: `V55 N34` warps to the next event chosen in R1 with the encoder (Ap, Pe, node, SOI, morning, or a time typed in), with the usual lead | The master sends the warp (Simpit's `TIMEWARP_TO`), so the expansion stays out of control. Question 3 |
| **V82** | Orbit parameter display (R30) | `V16 N44` from any page | The shortcut Apollo crews used most |
| **V83** | Rendezvous parameter display (R31) | `V16 N54` from any page | |
| **V90** | Out-of-plane display (R36) | `V16 N90` from any page | Before MATCH or TRANSFER |
| **V91** | Display bank sum | Every unit's firmware version, three at a time: the master, both Information Displays, the Annunciator, the Resource Display, the System Info Display and the expansion; the encoder steps through | What Table 25-1 asks for, without the master's menu |

### 4.2 Options (the owner's choice, 2026-12-28)

| Verb | Apollo | Here | Needs | Decision |
|:-:|---|---|---|---|
| **V46** | Establish G&C control (activate the DAP) | Two sets of autopilot limits, A and B (TWR, MAX-G, roll limit, rates), switched with `V46`; the status strip shows which. The Shuttle's DAP A / DAP B | The master stores two sets; a new opcode | Build |
| **V48** | DAP data load (R03) | Step through the active set's limits in R1 to R3 and load them | With V46 | Build |
| **V49** | Crew-defined maneuver (R62) | Hold an attitude typed in R1 to R3 (pitch, heading, roll) with the master's own attitude loop, the one KILL REL uses | The master; a new hold mode | Build |
| **V50 N25** | Please perform checklist | A request: a checklist for the flight phase now has open items. PRO opens it; V34 dismisses it for this phase (§5) | Expansion only | Build |
| **V64** | S-band antenna routine | CommNet: signal strength and the control state | If Simpit sends them (not checked) | Build: Simpit's flight status carries the CommNet signal strength (per cent) and the control level (none, partial unmanned, partial manned, full) |
| **V96** | Terminate integration, go to P00 | Disconnect every autopilot, after a flashing `V96` asks for PRO: what `HOLD_AP_OFF` does | The A/P switch already does it. Offered only as a keyboard backup | Skip: the A/P switch does it |
| **V97** | Perform engine-fail procedure | After a burn aborts on `FUEL` or a flameout, stage and finish it: a flashing `V97 N40` asks for PRO, then the master stages and re-plans the remaining ΔV | The master; works with AUTO STAGE off | Build |
| **V99** | Please enable engine | Ignition GO: with the GO setting on, the master holds at T−5 s with the engine ready and waits for PRO; V34 aborts the burn | The master; a new setting and phase (question 4) | Skip |

### 4.3 Not used

- **V01 to V05 (octal), V11 to V15, V27 (fixed memory), V71 to V74 (uplink, erasable dump).** No machine memory to show; nothing is uplinked.
- **V40 to V45 (IMU, CDU and surface flag), V51 to V54 and V57 to V60 (marks, landing radar), V65, V67, V75 to V81, V85 to V89, V92 to V95 (optics, AGS, state vector, W matrix, prelaunch).** KSP has no IMU, optics or state vectors to keep.
- **V21 to V25 (load).** The rows load values; a second way would make two references.
- **V30 and V31 (request executive / waitlist).** Test verbs inside the AGC.


### 4.4 KSP commands (the owner's choice, 2026-12-28)

Each goes through the master, like every command to KSP (§9.1, answer 3), on a new opcode (§8). Numbers are verbs Apollo left unused, or used only for machine memory.

| Verb | Here | Keying | Feedback |
|:-:|---|---|---|
| **V26** | **Action group by its own number.** Any custom action group, 1 to 255, as KSP numbers it, whatever the control group. Groups 1 to 12 are the Action Control module's (owner, 2026-12-28) | `V26 ENTR`; type the group in R1 and ENTR; PRO toggles it, and again | R2 ON or OFF from KSP's own report (CAGSTATUS, all 256 groups); R3 blank |
| **V38** | **Action group in the control group.** Group 1 to 40 of the control group now set on the Dual Encoder, numbered as the panel's CAG buttons number theirs: base + (control group − 1) × 40 (owner, 2026-12-28) | `V38 ENTR`; type 1 to 40 in R1 and ENTR; PRO toggles it | R2 the number KSP knows it by, with ON or OFF; R3 the control group. Turning ENC1 while V38 shows moves R2 to the same group in the new control group |
| **V27** | **Key.** Sends one KSP key: a named key from the list below, picked in R1 with the encoder, or any key typed as its code in R1 with a modifier in R2 (1 Shift, 2 Ctrl, 4 Alt) | `V27 ENTR`; pick or type; PRO sends a tap | The key's name in R1. Simpit's keyboard emulator acts on the KSP window, as the panel's own keys do |
| **V28** | **Set camera.** Puts the flight camera in one mode | `V28 ENTR`; the encoder steps R1 through AUTO, FREE, ORBITAL, CHASE, LOCKED; PRO sets it | The mode sent. Simpit does not report the camera's mode, so the expansion shows the last one it set |
| **V29** | **Next camera mode.** What the translation stick's button does | `V29 ENTR` steps once; PRO steps again while V29 shows | None from KSP |

**V27's named keys.** These are the keys the panel does not already send (the panel sends the quicksave, quickload, pause, map, IVA, UI, screenshot, debug and vessel-switch keys). The names and KSP's default bindings are from general knowledge and must be checked against KSP's own settings before the build:

| R1 | KSP | Key |
|---|---|---|
| PRECISION | Fine-control mode | Caps Lock |
| THR CUT | Throttle to zero | X |
| THR FULL | Full throttle | Z |
| TRIM ZERO | Reset trim | Alt+X |
| CAM VIEW | Camera mode | V |
| FLT LOG | Flight results | F3 |
| SAVE AS | Named save | Alt+F5 |
| LOAD AS | Named load | Alt+F9 |
| LOAD | Quickload (held 1 s) | F9 |

**LOAD and LOAD AS lose the flight since the save**, so they are sent only after a flashing `V27` request is answered with PRO (§5). THR CUT and THR FULL are refused (OPR ERR) while an autopilot holds the throttle: the master owns it then (Mission_Autopilot.md §7.6).

**Dropped (owner, 2026-12-28):** SAS modes by verb (the Stability Control module has all ten) and the navball reference (UI Control's CYCLE NAV, and Simpit can only cycle it).

---

## 5. Requests (the flashing verbs)

| Request | When | PRO | V34 | V32 |
|---|---|---|---|---|
| `V50 N54` | KILL REL armed beyond an eighth of an orbit (FAR) | Arms with FAR confirmed (opcode `0x47` payload 2) | Does not arm | — |
| `V50 N90` | TRANSFER armed with the planes more than 0.5° apart (MATCH FIRST) | Arms with MATCH FIRST confirmed (`0x62` payload 2) | Does not arm | — |
| `V50 N25` | §4.2 | Opens the checklist | Dismisses it for the flight phase | Asks again in 5 minutes |
| `V27` LOAD, LOAD AS | After PRO on the key | Sends it | Cancels | — |
| `V36` | After the verb is keyed | Does it | Cancels | — |
| `V97 N40` | §4.2 | Stages and finishes the burn | Aborts it | Re-plans |

The 5-second window goes: a request waits until it is answered, or until the thing it asks about goes (the target is cleared, the burn is disarmed). The FAR and MATCH FIRST warnings shown on the rows today stay.

A request takes the registers while it flashes. R1 to R3 show its noun, which is why FAR asks with N54 and MATCH FIRST with N90. A monitor running at the time steps aside and comes back after the answer. KEY REL brings the monitor back early, and the request keeps flashing in the VERB and NOUN boxes.

---

## 6. The Status Lamps

The header's four lamps (UPLINK ACTY, KEY REL, OPR ERR, REFUSED) gain the Apollo lamps that verbs bring meaning to. Each is drawn as the other four are:

| Lamp | Lit when |
|---|---|
| **PROG** | A program alarm is held, after a disconnect or refusal reason that has not been looked at with `V05 N09`. RSET clears it, as now |
| **KEY REL** | As now, and also while a request waits behind a monitor |
| **COMP ACTY** | The master has sent a command to KSP in the last 200 ms. Apollo's computer-activity light, from the console acknowledge sequence. Question 2 |

---

## 7. Ideas From the Shuttle, Orion and Dragon

### 7.1 The Space Shuttle

**Sourced.** From *Space Shuttle Avionics System* (NASA SP-504, 1989, §4: NTRS 19900015844), *Space Shuttle News Reference* (1981, NTRS 19810022734) and *Wings in Orbit* (NASA, 2011, "Operating Software for Avionics System": NTRS 20110011792):

- **The structure.** The flight software was divided into **operational sequences (OPS)**, each a memory load for a mission phase. Each OPS had one or more **major modes**, split into blocks tied to display pages. Moving from block to block, or from mode to mode, was keyed by the crew or, in some cases, made by the software on an event.
- **The modes.** *Wings in Orbit* lists them as follows:

  | OPS | Phase | Major modes |
  |:-:|---|---|
  | 9 | Pre-count / post-landing | 901 configuration monitor |
  | 1 | Ascent | 101 terminal count, 102 first stage, 103 second stage, 104 OMS-1 insertion, 105 OMS-2, 106 insertion coast |
  | 6 | Return to launch site | 601 |
  | 2 | On orbit | 201 orbit coast, 202 maneuver execution |
  | 8 | On-orbit checkout | 801 |
  | 3 | Entry | 301 pre-deorbit coast, 302 deorbit execution, 303 pre-entry monitor, 304 entry, 305 landing |
  | 2 / 4 (systems management) | Orbit | 201 orbit operations, 202 payload bay doors |
- **Three kinds of display.** Major modes did the primary work of an OPS. **Specialist functions (SPEC)** were secondary or background work, called up only from the keyboard, with their own pages and item entries. **Display functions (DISP)** only showed data and did no processing of their own.
- **The keyboard.** A display electronics unit, a CRT and a keyboard formed each multifunction display station. The 1981 reference gives each keyboard 32 keys with lit legends. SP-504 says keystrokes were shown on a message line at the bottom of the CRT, for the crew to check before execution. The keyboard unit checked a keyed message and sent its checksum to the computers.
- **Caution and warning, and system management.** These ran in the computers on orbit, alongside the dedicated caution-and-warning panel.

**Not found in these documents, from general knowledge.** The keys' names: digits and the hex letters A to F, +, −, decimal point, ITEM, EXEC, PRO, OPS, SPEC, RESUME, CLEAR, GPC/CRT, I/O RESET, SYS SUMM, FAULT SUMM, MSG RESET and ACK. That makes 32, which matches the count in the 1981 reference. The usual entries were:

- `OPS 201 PRO` to change OPS or major mode;
- `SPEC 18 PRO` to call a SPEC;
- `ITEM 27 +5 EXEC` to set an item on a page;
- RESUME to go back from a SPEC or DISP to the major mode's page.

A fault message flashed until ACK, and MSG RESET cleared it. FAULT SUMM showed the recent fault messages with their times. The DAP had A and B sets.

**What this changes in the design:**

- **SPEC and DISP fit the verbs.** The expansion's P20 to P42 are already DISP-like programs: they calculate but never fly. The verbs' registers (V06, V16) are a lighter DISP that does not leave the page.
- **RESUME backs question 5.** A V34 with nothing to end goes back to the page before.
- **The fault history should carry times.** `V05 N09` gains the MET of each reason, as FAULT SUMM had. The PROG lamp's two steps (it lights at once; RSET clears it after the history is read) match ACK and MSG RESET.
- **Events can advance the mode.** The Shuttle moved from MM 102 to 103 on its own, at booster separation. Apollo did the same from P63 to P64. A new option, **auto program advance**: an autopilot page follows its autopilot, so P11 opens P30 when the ascent ends with a burn left, and P63 shows P23 after touchdown. This needs an owner decision (question 6).
- **The keyed line is checked before it runs.** On the Shuttle, the keyed entry was shown on a message line before it was sent. Here the VERB and NOUN boxes show the entry in amber until ENTR, which does the same.
- **ITEM … EXEC and PRO.** The Shuttle used EXEC to set an item and PRO to move to a new mode, as the expansion uses ENTR for a value and PRO for an action. No change.

### 7.2 Orion and Crew Dragon

- **Orion (Artemis).** From NASA's *How to Fly NASA's Orion Spacecraft* (2025): Orion flies autonomously most of the time. The crew have rotational and translational hand controllers, three display screens worked with a **cursor control device** (usable under launch and entry loads, when the screens are out of reach), and a switch interface panel with a backup set of switches to fly the vehicle if a display or hand controller fails. The rest, from general knowledge: a glass cockpit with cursor control and display formats, few hard keys, and automated sequences run by the flight software with the crew monitoring. The event sequencer (E-40) is that idea here. A verb could start or stop the sequencer from any page (V40-series numbers are free once the IMU verbs are gone), but P03's rows already do that.
- **Crew Dragon** (general knowledge, not checked). Touchscreens for nearly everything, with a few critical commands (abort among them) kept as guarded physical controls that take a deliberate second action. Its idea is kept here as the request pattern: a critical action on this panel always needs a deliberate PRO on a flashing verb (`V36`, `V97`).

---

## 8. What Changes

| Unit | Change |
|---|---|
| Expansion | The verb parser, the noun table, the register band, the requests, the PROG and COMP ACTY lamps, V35's lamp test. Everything in §4.1 except V55 is the expansion's alone |
| Master | Four new opcodes: `0x63` WARP_TO (V55: instant, delay), `0x64` CAMERA (V28 mode, V29 next), `0x65` ACTION_GROUP (V26: group 1–255 as numbered; V38: 1–40, which the master offsets by its own control group, so the two cannot disagree; toggle), `0x66` KEY (V27: key code, modifier, tap or 1 s hold). The master checks each as it checks a panel button: refused in demo, while KSP is not in flight, and THR CUT / THR FULL while it holds the throttle. The confirmations move to the request but keep their opcodes. The options of §4.2 each need their own master work |
| Information Displays | Nothing. A verb on the expansion is not shown on the consoles |
| Manual | Chapter 10: a section on verbs and nouns, with tables of both, and the request pattern in place of the second PRO |

---

## 9. Questions for the Owner

### 9.1 The owner's answers (2026-12-28)

1. **Registers:** the top of the right panel.
2. **COMP ACTY:** included.
3. **V55:** through the master.
4. **Options:** V50 N25, V97, V46 / V48, V49 and V64 built; V99 and V96 skipped. The extras (camera, action groups, SAS by verb) to be gone through one by one (§4.4).
5. **V34:** back to the page before.
6. **Auto program advance:** a menu setting, off by default; an entry being keyed holds the change until ENTR or CLR.

7. **The extras (second review):** set camera (V28) and next camera (V29); action groups by number, any of 1 to 255 (V26), and within the control group (V38); a keyboard verb (V27); the vessel and crew noun (N92). SAS by verb and the navball dropped (§4.4).

### 9.2 The questions as asked

1. **The register band.** I recommend 100 px at the top of the right panel, the instruments shrinking below it. The alternative is to put R1 to R3 in the banner line, which would push the banner's message aside while a monitor runs.
2. **The COMP ACTY lamp.** I recommend adding it: the expansion sees every command it sends acknowledged. The alternative is to leave the header at five lamps (the four now and PROG).
3. **V55 warp.** The master sends it, as for every command to KSP. I recommend V55 with the five Simpit instants and a typed time. A warp to a typed time needs a delay from now, which `TIMEWARP_TO_NOW` with a delay gives.
4. **Which of §4.2 to build.** I recommend V50 N25 (checklist prompts) and V97 (the engine-fail restart) first. The rest when you want them.
5. **V34 on a page with nothing to terminate.** I recommend that it goes back to the page before, like the Shuttle's RESUME. The alternative is P00, as Apollo's V34 left a program.
6. **Auto program advance (§7.1).** An autopilot page follows its autopilot to the next program on an event, as the Shuttle's major modes and Apollo's P63 to P64 did: P11 to P30 when the ascent leaves a burn, P63 to P23 at touchdown. I recommend making it a setting in the menu, off by default, so a page never changes under the pilot's hands unless asked.

---

## 10. As Built (expansion 0.11.0, master 0.19.0)

The parser and nouns are in `Software/KCMk1_Expansion/verbs.cpp`, the registers and lamps in `screen.cpp`, the requests where they are asked (`dsky.cpp` for FAR and MATCH FIRST). The master's side is in `KCMk1_Master/ext_link.cpp`. The expansion's selftest covers each verb below; the master's stage 9 covers the four opcodes and the versions frame.

### 10.1 Built as designed

- **Keying (§2).** VERB, two digits, optional NOUN and two digits, ENTR. The VERB and NOUN boxes flash while keyed and are white while a verb runs. NOUN after VERB takes a data noun. An unknown verb, a verb given a noun it does not take, or a noun not in §3 lights OPR ERR; the monitor already running stays.
- **The display verbs:** V05 N09, V06, V16, V64, V82, V83, V90, V91.
- **The control verbs:** V32, V33, V34 (back to the page before when nothing runs: answer 5), V35, V36 (behind a request), V37.
- **The KSP commands (§4.4):** V26, V38, V27, V28, V29, V55, on opcodes `0x63` to `0x66` (I2C spec 2.31 §15.5, `Mission_Autopilot.md` §8). THR CUT and THR FULL are refused on both sides while an autopilot holds the throttle; LOAD and LOAD AS ask first.
- **The requests (§5):** `V50 N54` FAR, `V50 N90` MATCH FIRST, `V50 N25` the checklist, `V36`, `V27` for the loads. PRO answers yes whatever row is highlighted; V34 no. A request waits until answered, or until what it asks about goes (the target cleared, KILL or TRANSFER armed another way, the plane no longer known, V27 ended).
- **The lamps (§6).** Six, in two rows of three: UPLINK ACTY, COMP ACTY, KEY REL; PROG, OPR ERR, REFUSED.
- **Auto program advance (answer 6):** AUTO PROG in the touch menu's settings, off by default (settings layout 3). P11 opens P30 when the ascent ends with an orbital burn armed; P63 opens P23 on touchdown or splashdown. Nothing changes while a verb or an entry is being keyed.

### 10.2 Where the build differs

| Item | Design | Built | Why |
|---|---|---|---|
| The register band (§2) | The instruments shrink below the band | The band takes the top 100 px of the right side; the instrument under it is cut at the band's foot, not shrunk. Not drawn on P01 or P02, with INFO open or with the menu open | Every page's instrument is drawn at fixed coordinates; shrinking them all was a rewrite of `panels.cpp`. A clip at the band's foot (`panelClipTop`) keeps every page as reviewed below it |
| Registers | Three signed five-digit values | Three rows of a label and a value with its unit, in the value's own format (`120.0 km`, `T-10:00`, `ON`) | The values here are not all numbers (a list name, a camera mode, a control level); the labels say which register is which |
| N09 (§3) | The last three reasons | The last twelve, newest first, three at a time; the encoder scrolls. Each line: the reason code and the page it stood on, then its label and MET | FAULT SUMM's list (§7.1); twelve covers a busy flight |
| N33, N36 | MET from Simpit | MET from the flight recorder's mission clock (`---` while it is not recording); N36 R2 the real time of the flight | Simpit sends no MET; the recorder keeps one |
| N34 | Time of the next event | R1 the event V55 has picked, R2 the time to it, R3 SENT or PRO SENDS. No time is shown for the SOI change or the morning | Simpit gives no time to either; the warp itself works |
| N43 | Latitude, longitude, altitude | Not offered (OPR ERR) | Simpit sends no position |
| N44 R3 | Time to the next apsis | The time to whichever apsis comes first, labelled TO Ap or TO Pe | The label says which |
| N45 | Time to AN and DN | The equatorial nodes, by Kepler's equation from the orbit Simpit sends | The relative nodes are N90's |
| N47 | Mass, stage ΔV, vessel ΔV | Stage ΔV, vessel ΔV, stage burn time | Simpit sends no mass |
| N63 | Time to impact, impact speed, stopping distance | P23's own values: time to impact, impact speed, free-fall time | They are P23's rows, so the two cannot disagree |
| N64 R3 | Chute-safe margin | The main chute's safe speed by the shared q rule (`kdcChuteSafeSpeed`, the Annunciator's) less the surface speed; amber when negative | — |
| N68 | Landing target | Not offered until E-36 is built | — |
| N91 | Throttle, TWR, acceleration | G load, the autopilot's commanded throttle (`---` with no autopilot on the throttle), the burn's estimated acceleration | Simpit reports neither the throttle nor the thrust; the master's frames carry the commanded throttle and the burn's acceleration |
| N92 | R1 flashes when recoverable | As designed; R1's label reads CREW RECOVER then | — |
| V32 (§4.1) | Re-plan the armed burn, or re-ask a checklist prompt | Only the checklist prompt (asked again 5 minutes later). On FAR or MATCH FIRST it is OPR ERR | The master re-plans on its own (REPLAN); nothing asked for one by hand |
| V55 | A time typed in | Minutes, 1 to 99,999 | Seconds were too fine for a warp |
| V91 | Every unit's version | The expansion, the master and the System Info Display; `---` for both Information Displays, the Annunciator and the Resource Display | The master does not read those displays' versions. The frame carries them (0xFF), so they can be filled later without a change on the expansion |
| The versions frame | (not designed) | Sync 0xB5, 19 bytes, on finding the expansion and every 2 s | 0xAB is the input test's frame and 0xA0 to 0xA2 are reserved for the frames of `Expansion_Autopilot_Modes.md` |
| The checklist prompt (V50 N25) | On a flight-phase change, with open items | On reaching orbit (ORBIT), a target within 2.3 km (RNDZ & DOCK), entering the atmosphere from orbit (RE-ENTRY) and touchdown (LANDED), each only if that list has open items. Never while on P01, or while an autopilot is armed or flying, or while another request waits: the question waits for a free moment if the phase still holds. Not on arming a burn | PRO arms the burn then; a question that took PRO would get in its way |
| KEY REL (§2) | Gives the registers back to the request | While a monitor runs under a request, KEY REL swaps the registers between the monitor and the request; the request keeps flashing in the VERB and NOUN boxes. On a verb that owns the keys (V05, V26…) KEY REL ends it, as V34 | — |
| CLR while keying | Clears the verb or noun being keyed | As designed: the whole verb, or the whole noun once NOUN is pressed | — |
| The PROG lamp | Lit by an alarm; RSET clears it | Flashes amber on the PROG key; RSET puts it out only once V05 N09 has been read since the newest alarm (the Shuttle's ACK, then MSG RESET) | §7.1 |
| V35 | Every light white for 5 s, then each key | As designed. The keys ignore presses while it runs (about 8 s) | Apollo's V35 |

### 10.3 Not built yet

- **V46, V48 (DAP A / B), V49 (attitude hold), V97 (engine-fail restart):** they need master work first. Until then each is OPR ERR.
- **N68:** with E-36.

## Revision History

| Version | Date | Changes |
|---|---|---|
| 0.6 | 2026-12-28 | As built (expansion 0.11.0, master 0.19.0): §10, what was built and how the build differs (the register band cut, not shrunk; N43 and N68 not offered; N47, N63, N91 redefined; V32 on the checklist only; minutes for V55; the versions frame 0xB5; the checklist prompt's events) |
| 0.5 | 2026-12-28 | Action groups: V26 any group 1–255 by its own number, V38 1–40 within the control group (owner) |
| 0.4 | 2026-12-28 | §4.4 KSP commands: V26 action groups 1–12, V27 key, V28 set camera, V29 next camera; N92 vessel and crew, N93 CommNet; opcodes 0x63–0x66; LOAD behind a request |
| 0.3 | 2026-12-28 | The owner's answers (§9.1). V64 confirmed from Simpit's flight status. §4.4 opened for the extras |
| 0.2 | 2026-12-28 | §7 rewritten from NASA sources (SP-504, the 1981 News Reference, *Wings in Orbit*, the Orion article), the unsourced points marked. V05 N09 with times; question 6, auto program advance |
| 0.1 | 2026-12-28 | First draft for review: the recommended verbs, the data nouns, the requests in place of the second PRO, the Apollo verbs not used, and ideas from the Shuttle, Orion and Dragon |
