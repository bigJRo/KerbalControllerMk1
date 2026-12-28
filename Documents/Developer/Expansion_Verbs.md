# Kerbal Controller Mk1 — Expansion Module Verbs (Design)

**Document:** design for expansion spec item E-46 (the VERB key)  
**Version:** 0.1 (for the owner's review)  
**Date:** 2026-12-28  
**Status:** Design. Nothing is built. The questions in §9 are open.

Since the keypad was designed (expansion spec D11, 2026-12-24), VERB has been reserved: it lights OPR ERR on every page. The work Apollo's verbs did (display, load, proceed) went to the highlight-and-PRO model. A row is picked with NOUN or the encoder, a value is set with digits and ENTR, and PRO does what the row does. This design gives VERB the jobs that model cannot do. It does not repeat what PRO and the rows already do.

**Sources.** The Apollo lists come from the AGC listings on the Virtual AGC site, www.ibiblio.org/apollo:

- the command module's Comanche 055 (Apollo 11), `listings/Comanche055/ASSEMBLY_AND_OPERATION_INFORMATION.agc`;
- the lunar module's Luminary 099, the same file under `listings/Luminary099/`.

The notes on the Space Shuttle, Orion (Artemis) and Crew Dragon are from general knowledge, not from documents read for this design (§7).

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

**Not carried over:** the Apollo nouns for IMU and CDU angles, the optics, the radars, machine addresses and the state vectors. KSP has nothing they would show.

---

## 4. The Verbs

### 4.1 Recommended set

| Verb | Apollo | Here | Notes |
|:-:|---|---|---|
| **V05** | Display octal | `V05 N09`: the last three disconnect and refusal reasons as codes, newest first, with their labels on the banner as each is selected with the encoder | The Shuttle's FAULT SUMM in Apollo form. The banner keeps only the last one today |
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

### 4.2 Options for discussion

| Verb | Apollo | Here | Needs |
|:-:|---|---|---|
| **V46** | Establish G&C control (activate the DAP) | Two sets of autopilot limits, A and B (TWR, MAX-G, roll limit, rates), switched with `V46`; the status strip shows which. The Shuttle's DAP A / DAP B | The master stores two sets; a new opcode |
| **V48** | DAP data load (R03) | Step through the active set's limits in R1 to R3 and load them | With V46 |
| **V49** | Crew-defined maneuver (R62) | Hold an attitude typed in R1 to R3 (pitch, heading, roll) with the master's own attitude loop, the one KILL REL uses | The master; a new hold mode |
| **V50 N25** | Please perform checklist | A request: a checklist for the flight phase now has open items. PRO opens it; V34 dismisses it for this phase (§5) | Expansion only |
| **V64** | S-band antenna routine | CommNet: signal strength and the control state | If Simpit sends them (not checked) |
| **V96** | Terminate integration, go to P00 | Disconnect every autopilot, after a flashing `V96` asks for PRO: what `HOLD_AP_OFF` does | The A/P switch already does it. Offered only as a keyboard backup |
| **V97** | Perform engine-fail procedure | After a burn aborts on `FUEL` or a flameout, stage and finish it: a flashing `V97 N40` asks for PRO, then the master stages and re-plans the remaining ΔV | The master; works with AUTO STAGE off |
| **V99** | Please enable engine | Ignition GO: with the GO setting on, the master holds at T−5 s with the engine ready and waits for PRO; V34 aborts the burn | The master; a new setting and phase (question 4) |

### 4.3 Not used

- **V01 to V05 (octal), V11 to V15, V27 (fixed memory), V71 to V74 (uplink, erasable dump).** No machine memory to show; nothing is uplinked.
- **V40 to V45 (IMU, CDU and surface flag), V51 to V54 and V57 to V60 (marks, landing radar), V65, V67, V75 to V81, V85 to V89, V92 to V95 (optics, AGS, state vector, W matrix, prelaunch).** KSP has no IMU, optics or state vectors to keep.
- **V21 to V25 (load).** The rows load values; a second way would make two references.
- **V30 and V31 (request executive / waitlist).** Test verbs inside the AGC.

---

## 5. Requests (the flashing verbs)

| Request | When | PRO | V34 | V32 |
|---|---|---|---|---|
| `V50 N54` | KILL REL armed beyond an eighth of an orbit (FAR) | Arms with FAR confirmed (opcode `0x47` payload 2) | Does not arm | — |
| `V50 N90` | TRANSFER armed with the planes more than 0.5° apart (MATCH FIRST) | Arms with MATCH FIRST confirmed (`0x62` payload 2) | Does not arm | — |
| `V50 N25` | Option, §4.2 | Opens the checklist | Dismisses it for the flight phase | Asks again in 5 minutes |
| `V36`, `V96` | After the verb is keyed | Does it | Cancels | — |
| `V97 N40`, `V99 N40` | Options, §4.2 | Does it | Aborts the burn | Re-plans |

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

These come from general knowledge of those cockpits, not from documents read for this design. With access to NASA's technical reports server (`ntrs.nasa.gov`) they could be checked against the flight software manuals and crew checklists.

- **Space Shuttle (GPC keyboard and displays).**
  - Flight phases were OPS and major modes (OPS 1 ascent, MM 101 to 106; OPS 2 on orbit; OPS 3 entry). The program numbers already work this way.
  - **SPEC** displays opened over the current OPS without leaving it: the display verbs (V06, V16, V82, V83, V90) play that part here.
  - **SYS SUMM** and **FAULT SUMM** became V91 and `V05 N09`.
  - **ITEM** entries set a value by number and EXEC; NOUN and ENTR on a row already do that.
  - **RESUME** went back to the last display: question 5 suggests it for V34.
  - **DAP A / B** became the V46 option.
- **Orion (Artemis).** A glass cockpit with cursor control and display formats, few hard keys, and automated sequences run by the flight software with the crew monitoring. The event sequencer (E-40) is that idea here. A verb could start or stop the sequencer from any page (V40-series numbers are free once the IMU verbs are gone), but P03's rows already do that.
- **Crew Dragon.** Touchscreens for nearly everything, with a few critical commands (abort among them) kept as guarded physical controls that take a deliberate second action. Its idea is kept here as the request pattern: a critical action on this panel always needs a deliberate PRO on a flashing verb (`V36`, `V96`, `V97`, `V99`).

---

## 8. What Changes

| Unit | Change |
|---|---|
| Expansion | The verb parser, the noun table, the register band, the requests, the PROG and COMP ACTY lamps, V35's lamp test. Everything in §4.1 except V55 is the expansion's alone |
| Master | V55's warp: an opcode taking the instant and the delay (`kspTimewarpTo`). The confirmations move to the request but keep their opcodes. The options of §4.2 each need their own master work |
| Information Displays | Nothing. A verb on the expansion is not shown on the consoles |
| Manual | Chapter 10: a section on verbs and nouns, with tables of both, and the request pattern in place of the second PRO |

---

## 9. Questions for the Owner

1. **The register band.** I recommend 100 px at the top of the right panel, the instruments shrinking below it. The alternative is to put R1 to R3 in the banner line, which would push the banner's message aside while a monitor runs.
2. **The COMP ACTY lamp.** I recommend adding it: the expansion sees every command it sends acknowledged. The alternative is to leave the header at five lamps (the four now and PROG).
3. **V55 warp.** The master sends it, as for every command to KSP. I recommend V55 with the five Simpit instants and a typed time. A warp to a typed time needs a delay from now, which `TIMEWARP_TO_NOW` with a delay gives.
4. **Which of §4.2 to build.** I recommend V50 N25 (checklist prompts) and V97 (the engine-fail restart) first. The rest when you want them.
5. **V34 on a page with nothing to terminate.** I recommend that it goes back to the page before, like the Shuttle's RESUME. The alternative is P00, as Apollo's V34 left a program.

---

## Revision History

| Version | Date | Changes |
|---|---|---|
| 0.1 | 2026-12-28 | First draft for review: the recommended verbs, the data nouns, the requests in place of the second PRO, the Apollo verbs not used, and ideas from the Shuttle, Orion and Dragon |
