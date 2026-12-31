# Kerbal Controller Mk1 — Expansion Module Interface (Design)

**Document:** design for expansion spec item E-47 (the Shuttle-inspired interface)  
**Version:** 0.12 (built; documents updated)  
**Date:** 2026-12-30  
**Status:** Built in expansion firmware 0.12.0 (2026-12-29; the master needs no change). The keyboard (KC-01-2710 to 2714 Rev C) and main board (KC-01-2701 to 2704 Rev D) drawings for it are released (2026-12-29); nothing is ordered.

The expansion was designed around Apollo's DSKY: PROG, VERB and NOUN, and a numbered list of rows worked with highlight and PRO (spec D11). After reviewing the Apollo, Shuttle, Orion and Crew Dragon interfaces, the owner chose **one interface, inspired by the Space Shuttle's keyboard and displays but not copying them** (owner, 2026-12-29):

- the Shuttle's way of keying: **OPS**, **SPEC** and **ITEM**, finished with **PRO** or **EXEC**, and **RESUME** to go back;
- the Shuttle's fault handling: a **fault message line**, **ACK** and **MSG RESET**, and a **FAULT SUMM** page;
- the expansion's **own screens**, which stay as they are apart from the header, the lamps and the banner;
- **no Apollo alternative**: no dual legends, no interface switch and no second set of screens.

Crew Dragon's style of automation is already the expansion's sequencer (E-40) and is not affected.

**Sources.** The Shuttle's keyboard, keying and displays are from the *Space Shuttle Crew Operations Manual* (USA007587, OI-33), §2.6 (Data Processing System) and the MEDS pages, from the Virtual AGC site's Shuttle library (www.ibiblio.org/apollo/Shuttle). Orion's display controls are from NASA's *Software Verification of Orion Cockpit Displays* (NTRS 20170007938, 2017). The panel's measurements are from the owner's model `KerbSKY Complete.step` (revised 2026-12-28 22:27 PST; §2.4).

---

## 1. What Changes

| Today (0.11.0) | This design |
|---|---|
| 25 keys and the encoder in a DSKY layout, VERB and NOUN offset half a key | **32 keys in 4 rows of 8** in three blocks, and the encoder over the gap left of RESUME (§2) |
| PROG nn ENTR | **OPS nn PRO** (§3.2) |
| VERB nn [NOUN nn] ENTR, and three registers R1–R3 | **SPEC nn PRO**: a whole page over the current one, **RESUME** back (§3.3) |
| NOUN nn highlights a row; digits and ENTR set it; PRO acts | **ITEM n +value EXEC** sets row n; **ITEM n EXEC** does its action (§3.4) |
| Fixed decimals per row (D14): no decimal key | A **decimal key**: values are typed as written (§3.4) |
| KEY REL | **RESUME** |
| CLR | **CLEAR** |
| RSET | **MSG RESET**, with **ACK** before it (§4.3) |
| The banner holds the last reason; `V05 N09` lists three | A **fault message line** and **FAULT SUMM** (SPEC 99), the last 15 messages (§4.4) |
| Lamps: UPLINK ACTY, KEY REL, OPR ERR, REFUSED, PROG, COMP ACTY | Lamps: **UPLINK ACTY, COMP ACTY, RESUME, FAULT, ERR, REFUSED** (§4.2) |
| — | **A, B and C** keys under three touch softkeys on the banner (§4.3) |
| — | **SYS SUMM** (SPEC 98): the vessel's systems on one page (§4.5) |

What stays: the programs and their numbers, every row of every page (spec §7.6.4) with its kind, range and command, the page graphics (E-44), the checklists, the recorder, the touch menu, HOLD, INFO, MARK, MENU and PAGE, and every command the master takes. **The master needs no change** (§7.2).

---

## 2. The Panel

![Figure 1: The panel](assets/Expansion_Interface_Panel.png)

*Figure 1: The panel, concept render. The screen shows OPS 30 ORBITAL with a burn armed (Figure 2). The key spacing in the render is the mockup's; the model's is in §2.4.*

### 2.1 Layout

```
                                                    (encoder)
A           B      C          ITEM   1   2   3      RESUME
FAULT SUMM  ACK    MSG RESET  EXEC   4   5   6      CLEAR
SYS SUMM    INFO   PAGE       OPS    7   8   9      .
MENU        MARK   HOLD       SPEC   −   0   +      PRO
```

The eight columns fall into three blocks:

- **Columns 1–3, the page and message keys.** A, B and C sit under the softkeys at the left of the banner (§4.3), so each key is below its label. The fault keys follow in the order they are used (look, acknowledge, clear), then the keys that stand alone.
- **Columns 4–7, the entry block.** This is the Shuttle keyboard's lower part: ITEM, EXEC, OPS and SPEC down the left of the digits, and − 0 + along the bottom.
- **Column 8, the finishing keys.** RESUME, CLEAR, the decimal point and PRO, with PRO in the bottom-right corner, where the hand ends an entry.

The **encoder** stands at the top right, between the keyboard and the screen, over the gap between the entry block and RESUME (spec E-49; above RESUME until the Rev D keyboard, moved to clear the cover's corner screw). It is clear of the digits and of PRO, and the nearest keys to it (3 and RESUME) are safe to brush.

### 2.2 The keys

| Key | Does |
|---|---|
| **A, B, C** | The softkey above it: a view of the current page (§4.3) |
| **FAULT SUMM** | SPEC 99, the fault summary (§4.4) |
| **SYS SUMM** | SPEC 98, the systems summary (§4.5) |
| **ACK** | Acknowledge the fault message: its flashing stops; a second ACK shows the next unacknowledged one (§4.4) |
| **MSG RESET** | Clear the fault message line and the FAULT lamp. The message stays in FAULT SUMM |
| **INFO** | As now: the highlighted row's range, step, units and command, and the full text of the newest message |
| **PAGE** | As now: cycle the page's views (the same views as A, B and C, in order) |
| **MENU** | As now: the touch menu (spec §8.3) |
| **MARK** | As now: a rover waypoint on P91 (E-22) |
| **HOLD** | As now: freeze an expansion program's values |
| **ITEM** | Start an entry for a row: `ITEM n …` (§3.4) |
| **EXEC** | Finish an ITEM entry. Alone, do the highlighted row's action, which on P30 is the burn's commit when the EXEC row is highlighted (§3.5) |
| **OPS** | Start a change of program: `OPS nn PRO` (§3.2) |
| **SPEC** | Start a special page: `SPEC nn PRO` (§3.3) |
| **0–9, +, −, .** | Digits, signs and the decimal point. **+** and **−** also end an ITEM number and start its value (§3.4) |
| **RESUME** | Go back: abandon the keying in progress; or close a SPEC and return to the OPS page; or answer no to a request (§3.6) |
| **CLEAR** | Delete the last keystroke on the scratch pad; on an empty scratch pad, clear ERR |
| **PRO** | Finish `OPS nn` or `SPEC nn`; answer yes to a request (§3.6) |
| **Encoder** | Turn: move the highlight (the ITEM box follows), or step the value of an open entry. Push: open an entry holding the highlighted row's value, or send the open one, as EXEC |

### 2.3 Why 4 × 8

The keyboard is wider than tall, to sit under a landscape screen. Every function has its own key, so nothing needs a shift or a long press. The decimal point is kept so values can be typed as written. The encoder needs a place clear of the digits and PRO, which the top-right corner above the grid gives without a fifth row.

### 2.4 Check against the model (`KerbSKY Complete.step`, revised 2026-12-28 22:27 PST)

The revisions raise the keyboard 2 mm on 30 mm standoffs (were 28), widen the screen opening, and add a pocket for the encoder in the back of the plate. Nothing else moved. A solid intersection of every part against the plate finds no overlap.

Measured with the model turned square to the 15° front panel.

| Item | Model | Notes |
|---|---|---|
| Panel | 244 × 245 mm; 210 mm front plate between 16 mm side rails; 3 mm plate; tilted back 15° | As spec §5.3 |
| Key holes | 32, 18.5 × 17.5 mm, on a **21 × 21 mm** grid, 4 rows × 8 columns, evenly spaced, centred under the screen | The render's grouping gaps are not in the model. **Changed (owner, 2026-12-30; spec E-49):** the keycaps are one colour, so the blocks get 5 mm gaps after columns 3 and 7 instead; the model is to be revised |
| Keycaps | 32, 17.45 × 16.45 mm, about 0.5 mm clear of each hole | |
| Keycap height | Cap tops **2.48 mm in front of** the panel face | Was 0.48 mm in front (first export) and 2.3 mm behind (2026-12-24 model). A Choc V1 actuates at 1.5 mm and bottoms at 3 mm, so a key actuates 1 mm in front of the face and bottoms 0.5 mm behind it |
| Encoder | Ø7.5 mm hole on the RESUME column, 114.75 mm up; the body on the keyboard board; the 15.8 mm knob 6.3 mm off the face | 4.6 mm from the RESUME hole, 4.4 mm from the screen's frame. The body sits in a pocket in the back of the plate, 16 × 16 mm, 1.5 mm deep with R0.5 corners, centred on the hole: 1.5 mm of plate is left in front, 0.17 mm clear of the body's face and about 1.3 mm round it. The pocket leaves a 4.5 mm web to the RESUME key hole |
| Switches and lights | 32 Choc V1 switches, 32 hot-swap sockets, 32 reverse-mount LEDs | The switches are soldered directly, as the current keyboard BOM (owner, 2026-12-29), so the sockets come out of the model. They sit on the back of the board, so the switch and keycap heights do not change |
| Keyboard board | 180 × 112 × 1.6 mm (was 147 × 100) | |
| Screen | The opening through the plate is **158.3 × 90 mm**, 2 mm round the active area (was 154.3 × 86, the active area itself); a 4 mm step at the face, then a raised frame 2 mm high, 166.3 × 98 inside and 174.3 × 106 outside | The glass sits 3.2 mm below the face, so the 2 mm border keeps the whole picture in view up to about 32° off the panel's axis. The raised frame is 4 mm wide all round (corrected 2026-12-29: it was given as 102 mm outside, 2 mm at the top and bottom) |
| Other front openings | None | No edge keys, no switch |
| Rear connectors | Not checked here | |
| Main board (model of 2026-12-29 08:39 PST) | Re-exported with KC-01-2702 Rev D: CN2 now at board x 53.0 and U4 at 60.3, as the Rev D placement file; the old 5-pin encoder header is gone. Everything else, the keyboard included, is unchanged | No interferences. CN2 now lies within 3.4 mm of the keyboard's CN1 along the panel (was 14.6), so the ribbon runs nearly straight |

---

## 3. Keying

### 3.1 The scratch pad

Everything typed shows on the **scratch pad**, the bottom line of the banner (Figure 2), as the Shuttle's does: `OPS 30 PRO`, `ITEM 2 +120000 EXEC`. It is drawn in white while it is being keyed and stays, in grey, after it is sent, until the next keystroke. The key that started the entry (OPS, SPEC or ITEM) flashes until it is finished or abandoned, as the Shuttle's initiator keys do.

A bad entry flashes **ERR** on the scratch pad and lights the ERR lamp; the entry is not sent. CLEAR takes the bad keystroke off, and RESUME abandons the entry. Out-of-range values are refused, not clamped, as now.

### 3.2 OPS: change program

| Keys | Does |
|---|---|
| `OPS nn PRO` | Open program nn: the autopilots and the expansion's operating programs (question 1) |
| `OPS PRO` | OPS 0, the index |

The numbers do not change: **OPS 30** is today's P30 ORBITAL. The OPS box in the header shows the program. An unknown number is ERR and the program does not change. As now, the expansion never changes program by itself, and the status strip shows every engaged mode whatever page is up.

### 3.3 SPEC: a special page over the current one

| Keys | Does |
|---|---|
| `SPEC nn PRO` | Open special page nn over the OPS page. The SPEC box shows nn and the RESUME lamp lights |
| `RESUME` | Close it and return to the OPS page, with its highlight as it was |
| `SPEC mm PRO` on a SPEC | Replace it; RESUME still returns to the OPS page |

A SPEC takes the page body; the header, the status strip and the banner stay. Rows on a SPEC are worked with ITEM and the encoder like any page.

**Recommended set** (question 1). The expansion's data programs become SPECs, so they can be looked at from any page without leaving the autopilot; Apollo's data nouns fold into the pages that already show them.

| SPEC | Page | Was |
|:-:|---|---|
| **20** | ORBIT DATA | P20; nouns 42, 44, 45 (`V82`) |
| **21** | MANEUVER | P21; nouns 33, 40 |
| **22** | ENTRY | P22; noun 64 |
| **23** | SURFACE | P23; nouns 43, 60, 62, 63 |
| **24** | DELTA-V | P24; nouns 47, 91 |
| **26** | ACTION GROUPS: a group by KSP's number, or 1–40 of the control group | `V26`, `V38` |
| **27** | KEYS: a named KSP key, or any key with a modifier | `V27` |
| **28** | CAMERA: set a mode, or step to the next | `V28`, `V29` |
| **40** | TRANSFER | P40 |
| **41** | TARGET | P41; nouns 54, 90 (`V83`, `V90`) |
| **42** | PLANE CHANGE | P42 |
| **55** | WARP: to the next Ap, Pe, node, SOI or morning, or a time typed in | `V55 N34` |
| **91** | VERSIONS: every unit's firmware | `V91` |
| **98** | SYS SUMM (§4.5) | nouns 92, 93 (`V64`) |
| **99** | FAULT SUMM (§4.4) | `V05 N09` |

The commands on SPEC 26, 27, 28 and 55 work as their verbs do today: pick or type with ITEM or the encoder, then **EXEC** sends it, and again to repeat. Nothing on a SPEC flies the vessel except what its verb already did.

### 3.4 ITEM: set a row or do its action

Rows are numbered **1, 2, 3 …** (today N01, N02, N03 …). The ITEM box in the header shows the highlighted row.

| Keys | Does |
|---|---|
| `ITEM n +value EXEC` | Set row n to the value (today's SET command). `−` instead of `+` for a negative value on a signed row |
| `ITEM n EXEC` | Do row n's action: engage or disengage a mode, arm or disarm a burn, flip a toggle, or act (today's PRO on that row) |
| `ITEM n +v1 +v2 … EXEC` | Set row n to v1, row n+1 to v2, and so on, as the Shuttle's item chaining (question 2). Two delimiters in a row (`++`) skip a row |
| `ITEM n` then a turn | The highlight moves to row n when ITEM's number is finished by +, − or EXEC, or by turning the encoder |

**The value.** Digits are typed as written, with the decimal point where it falls: `ITEM 10 +1.25 EXEC` sets P81 MACH to 1.25. A whole number needs no point. More decimals than the row has, a point on a whole-number row, or − on an unsigned row is ERR. This replaces D14's fixed decimals.

**The sign is the delimiter.** On the Shuttle every value starts with + or −; it is what ends the item number. Here too: an unsigned value is typed with +.

**With the encoder, no typing.** Turn to the row; push opens `ITEM n +current value` on the scratch pad; turn steps the value by the row's step; push (or EXEC) sends it. This keeps today's push, turn, push.

The rules for rows do not change (spec §7.6.2): setting a value never engages a mode, a value may be set whether or not its mode is engaged, and values cannot be changed during BURNING.

### 3.5 EXEC alone, and the burn

EXEC with nothing on the scratch pad does the **highlighted** row's action, so the encoder plus EXEC works a page without typing row numbers.

**The burn.** As now, arming a P30 burn moves the highlight to row 9, EXEC. The **EXEC key flashes** while the armed burn waits for its commit, as the Shuttle's EXEC flashes before an OMS burn, and the banner's hint reads `EXEC: enable the burn`. EXEC then commits it. When a warp is ready the row reads WARP, and EXEC warps.

### 3.6 PRO, RESUME and requests

**PRO** finishes OPS and SPEC entries and answers **yes**. It has no meaning on a row: that is EXEC's job, so a hand reaching for PRO to finish a page change cannot arm a burn.

**Requests** are today's flashing verbs (`Expansion_Verbs.md` §5), shown on the fault message line as a question, with PRO flashing:

| Request | Message line | PRO | RESUME |
|---|---|---|---|
| KILL REL armed far out | `KILL REL FAR?  PRO arm` | Arms with FAR confirmed (opcode 0x47 payload 2) | Does not arm |
| TRANSFER armed with the planes apart | `MATCH FIRST?  PRO arm` | Arms with MATCH FIRST confirmed (0x62 payload 2) | Does not arm |
| A checklist has open items for the phase | `CHECKLIST 9.15 OPEN  PRO open` | Opens it | Dismisses it for the phase (question 4) |
| Sending a load key (SPEC 27) | `LOAD?  PRO send` | Sends it | Cancels |
| Restart the expansion (SPEC 91) | `RESTART?  PRO` | Restarts | Cancels |

While a request waits, PRO answers it whatever row is highlighted, and nothing else is asked until it is answered or what it asks about goes.

**RESUME** goes back one step: it abandons an entry being keyed; with none, it answers no to a request; with none, it closes the SPEC. It never disarms or disconnects anything.

---

## 4. Screens

![Figure 2: OPS 30 ORBITAL](assets/Expansion_Interface_OPS30.png)

*Figure 2: OPS 30 ORBITAL, concept mockup at 1024 × 600. The page body is today's (expansion 0.9.0 with its instrument panel); the header and banner are new. Message and values are illustrative.*

### 4.1 The frame

Every page keeps today's layout: the status strip of engaged modes across the top, the lamps at the left of the header, the title in the middle, three boxes at the right, the rows, the instrument panel, and the banner at the bottom. The changes:

- **The boxes** read **OPS**, **SPEC** and **ITEM** (today PROG, VERB, NOUN). A box is lit green when it holds a value; the one being keyed flashes.
- **The rows** are numbered 1, 2, 3 … in an ITEM column.
- **The lamps** are six (§4.2).
- **The banner** holds the softkeys on the left, and on the right the fault message line above the scratch pad (§4.3).
- **The registers** R1–R3 go: what they showed has a SPEC (§3.3; question 3).

### 4.2 Lamps

| Lamp | Lit when | Was |
|---|---|---|
| **UPLINK ACTY** | As now | |
| **COMP ACTY** | As now: the master sent KSP a command in the last 200 ms | |
| **RESUME** | A SPEC is up, so RESUME returns to the OPS page | KEY REL |
| **FAULT** | A message has not been cleared with MSG RESET; flashing until ACK | PROG |
| **ERR** | A bad entry; CLEAR or RESUME clears it | OPR ERR |
| **REFUSED** | As now: the master refused a command; it is also a fault message | |

### 4.3 The banner and the softkeys

**Softkeys.** Three touch boxes at the left of the banner, labelled for the page, each directly above its key: **A**, **B** and **C** do the same as a tap. They only change what is shown, never the vessel (the rule for touch, spec §8.3, stays). The current view's box is white, the others cyan, and a blank box does nothing, as on the Shuttle's MEDS edge keys. Typical uses:

| Page | A | B | C |
|---|---|---|---|
| OPS 30 ORBITAL | ORBIT | BURN | ORB DATA (SPEC 20) |
| OPS 2 RECORDER | SUMMARY | EVENTS | GRAPHS (PAGE also reaches PROFILES) |
| OPS 1 CHECKLIST | INDEX | LIST | — |
| FAULT SUMM | NEWEST | ALL | — |

**The fault message line** shows the newest message, its source and its mission time, in amber, for example `FAULT  P35 TGT SOI  02:12:40`, or a request (§3.6). It stays until MSG RESET.

**The scratch pad** is the line below it (§3.1). At the right, a short hint says what the next key does where it matters: `EXEC: enable the burn`, `RESUME: back to P30`.

### 4.4 FAULT SUMM (SPEC 99)

![Figure 3: FAULT SUMM](assets/Expansion_Interface_FAULT_SUMM.png)

*Figure 3: FAULT SUMM, concept mockup.*

The last **15 messages**, newest first, each with its source page, its mission time and NEW or ACK (the MEDS fault summary keeps 15). The panel on the right gives the highlighted message in full: the source, what it means, and what clears it.

**What makes a message.** Only what the expansion already knows:

- an autopilot disconnect or refusal reason from the master's frames (today's banner and `V05 N09`), with its program;
- REFUSED: a command the master did not echo;
- the master link or the KSP link lost or back;
- the checklist cautions CHECK CHUTE and CHECK GEAR (today on the status strip and the PROG key light, which stay);
- a microSD card error from the recorder or the checklists.

**ACK and MSG RESET.** A new message flashes the FAULT lamp and the FAULT SUMM key, and takes the message line. ACK stops the flashing and marks it ACK; a second ACK puts the next NEW message on the line. MSG RESET clears the line and the lamp. Nothing is removed from the list except by age. The list is kept in RAM for the session (question 5).

### 4.5 SYS SUMM (SPEC 98)

![Figure 4: SYS SUMM](assets/Expansion_Interface_SYS_SUMM.png)

*Figure 4: SYS SUMM, concept mockup.*

The vessel's systems on one page, each with a state (OK, LOW, WEAK) and its value, and bars on the right. Every value is one the expansion's Simpit link already reads:

| Row | Value | State |
|---|---|---|
| EC | Now / capacity | LOW under 10 % |
| LIQ FUEL, OXIDIZER, MONOPROP, SOLID | Now / capacity, whole vessel | LOW under 10 %; a row is hidden when the vessel carries none |
| HEAT | The hottest part, as a percentage of its limit | HOT above 80 % |
| COMM | Signal strength and control level | WEAK under 25 %; NO CONTROL at level 0 |
| CREW | Aboard / capacity, and the stage | |
| STAGE ΔV | Stage and vessel Δv | |

The expansion's own health (links, keypad, touch, card, key light draw, LAMP TEST) stays on the touch menu's Status page.

---

## 5. The Verbs, Each to Its New Home

| Verb | Today | This design |
|---|---|---|
| V05 N09 | The last three reasons | SPEC 99 FAULT SUMM, fifteen |
| V06, V16 | Show a noun once, or live | The SPEC page that shows it (§3.3) |
| V32 | Re-ask a checklist prompt in 5 minutes | Dropped (question 4) |
| V33 | Proceed on a request | PRO |
| V34 | No; stop a monitor; to P00 | RESUME; `OPS PRO` for the index |
| V35 | Lamp test | The touch menu's LAMP TEST (it is there today), extended to the whole sequence |
| V36 | Restart the expansion | SPEC 91, ITEM with a PRO request |
| V37 | Change program | OPS |
| V50 N25 | Checklist request | A request on the message line (§3.6) |
| V55 N34 | Warp to an event | SPEC 55 |
| V64 | CommNet | SPEC 98, COMM row |
| V82, V83, V90 | Orbit, rendezvous, out-of-plane | SPEC 20, SPEC 41 |
| V91 | Versions | SPEC 91 |
| V26, V38 | Action groups | SPEC 26 |
| V27 | Keys | SPEC 27 |
| V28, V29 | Camera | SPEC 28 |
| V46, V48, V49, V97 | Master options (open item #28) | Built (E-48, master 0.20.0, expansion 0.13.0; `Expansion_Master_Options_Design.md`): V97 the ENG FAIL request, V46 / V48 SPEC 25 DAP, V49 OPS 31 POINTING |

---

## 6. Key Lights

| Key | Lit |
|---|---|
| EXEC | White when it would act on the highlighted row; flashing white while an armed burn waits for its commit; amber while an ITEM entry is open; green while the row's mode is engaged |
| PRO | Flashing while a request waits or an OPS or SPEC entry is open; otherwise off |
| ITEM, OPS, SPEC | Flashing while their entry is being keyed |
| 0–9, ., +, − | White while the highlighted row takes a value; . only on rows with decimals; − only on signed rows |
| CLEAR, RESUME | White while an entry is open; RESUME also while a SPEC is up or a request waits |
| FAULT SUMM | Amber flashing on a NEW message, steady until MSG RESET |
| ACK | Amber while a message is NEW |
| MSG RESET | Amber while the message line holds a message |
| A, B, C | White when their softkey is labelled; off when blank |
| SYS SUMM | Dim white; amber while a row is LOW, WEAK or HOT |
| MARK | White on P91 only |
| INFO, MENU, PAGE, HOLD | Dim white where they act |

The brightness cap of E-02 (0.9 A at 5 V) applies to 32 LEDs; the firmware's scaling covers the extra seven.

---

## 7. Changes by Area

### 7.1 Hardware

| Board or part | Change |
|---|---|
| **Keyboard PCB (KC-01-2711 / 2712)** | **Done: Rev C (exports of 2026-12-28 and 2026-12-29, released 2026-12-29); Rev D (2026-12-30): 5 mm gaps between the blocks and the encoder over the gap left of RESUME (spec E-49).** 32 switches (SW1–SW32) and diodes in a 4 × 8 matrix on the 21 mm grid, row by row from A; 32 SK6812MINI-EA LEDs chained from LED1 at A, left to right and top to bottom, each with its 100 nF (C1–C32); the bulk capacitor is C33; the encoder SW33 above RESUME with R1–R5, C34, C35; 2 layers (5 V pour on top, GND on the bottom), 180 × 112 mm, six mounting holes; the switches soldered directly (question 7). Not ordered |
| **Keyboard connector CN1 / CN2** | **Done.** The owner re-pinned the 34-pin connector rather than use pin 34: COLUMN_7 is on pin 8, LED_DOUT on pin 5, and the rest moved to suit (spec §7.4). Both ends match pin for pin |
| **Expansion Main Board (KC-01-2701 / 2702)** | **Done: Rev D (exports of 2026-12-28 and 2026-12-29).** The TCA8418's COL7 goes to CN2 and its 10 kΩ pull-up (R11) is gone; CN2 re-pinned to match the keyboard. Nothing else changed (checked against the Rev C netlist) |
| **Keycaps (E-17)** | 32 MBK caps, single legends (§2.1), was 25 |
| **Enclosure** | As modelled (§2.4), with any change from question 7 |

### 7.2 Firmware

| Unit | Change |
|---|---|
| **Expansion (0.12.0)** | `keys.*`: the 32-key map. `dsky.cpp`: the keying of §3 (scratch pad, OPS, SPEC, ITEM, EXEC, PRO, RESUME, CLEAR, chaining, decimals, ERR). `verbs.*`: becomes the SPEC pages and the requests. `screen.cpp`: the boxes, the lamps, the banner with softkeys, message line and scratch pad, FAULT SUMM and SYS SUMM. `touch.cpp`: the softkeys. `key_leds.cpp`: 32 LEDs and §6. The selftest's key sequences rewritten |
| **Master** | None. The commands, the request payloads (0x47 and 0x62 with payload 2), opcodes 0x63–0x66 and the versions frame 0xB5 are unchanged |
| **Information Displays** | None |

### 7.3 Documents

| Document | Change |
|---|---|
| Expansion spec | **Done (spec 0.51, 2026-12-29):** D11–D16, §4.5–4.6, §7.1, §7.6, §8.2–8.3 and §9 rewritten for this design; E-47 closed |
| `Expansion_Verbs.md` | Superseded by this design; kept as the record of 0.11.0 |
| Technical Information Manual, chapter 10 | Rewritten for this interface. The uncommitted verbs draft (2026-12-28) is replaced, not committed |
| `assets/Expansion_Keypad_Layout.svg` | **Done (2026-12-29):** redrawn for 4 × 8 with the keycap colours of question 6; spec Figure 7-2. Redrawn 2026-12-30: one cap colour, 5 mm block gaps (E-49) |

---

## 8. Questions for the Owner

**The owner's answers (2026-12-29):** questions 1 to 6 accepted as recommended. Question 7: the keycaps are raised and the screen opening widened in the revised model (§2.4); the encoder pocket is added (22:27 PST revision); the switches are soldered, not hot-swap. All seven questions are answered.

1. **What is OPS and what is SPEC?** Recommended: **OPS** for what you fly or work through, which replaces the page: OPS 0 index, 1 CHECKLIST, 2 RECORDER, 3 SEQUENCER (planned), 11, 30, 35, 63, 81, 91. **SPEC** for what you look at or use in passing over any page, with RESUME back: the data programs (20–24, 40–42) and the pages of §3.3. Alternative: keep every program an OPS, as today, and use SPEC only for the new pages and the verbs' replacements.
2. **Item chaining** (`ITEM 2 +120000 +80000 EXEC` sets rows 2 and 3)? Recommended: yes. It is the Shuttle's way, and costs little.
3. **The registers R1–R3 go**, with SPEC pages in their place. A monitor (V16) stays up through page changes today; a SPEC does not. Recommended: drop them. Alternative: keep a three-value band that a SPEC row can pin.
4. **The checklist request.** RESUME dismisses it for the flight phase; today's V32 "ask again in 5 minutes" is dropped. Recommended: yes.
5. **FAULT SUMM:** 15 messages, kept for the session in RAM. Recommended: yes. Alternative: kept on the microSD card across sessions, as the recorder's events are.
6. **Keycap colours.** *Superseded (owner, 2026-12-30): the caps are one colour and 5 mm gaps mark the blocks (spec E-49).* The model's keys are evenly spaced, so colour can mark the blocks. Recommended: dark grey for columns 1–3, light grey for the entry block and column 8, and PRO and EXEC in a third colour.
7. **The model** (§2.4): ~~raise the keycaps to 2–3 mm in front of the panel~~ (done, 2.48 mm); ~~give the screen opening a 1–2 mm border~~ (done, 2 mm); ~~add the encoder pocket in the back of the plate~~ (done, 16 × 16 × 1.5 mm); ~~choose hot-swap sockets (the model) or soldered switches (the current BOM)~~ (soldered).

---

## Revision History

| Version | Date | Description |
|---|---|---|
| 0.12 | 2026-12-30 | §2.4 and question 6: one keycap colour; 5 mm gaps between the blocks instead (spec E-49) |
| 0.11 | 2026-12-29 | §5: V46, V48, V49 and V97 built (E-48, master 0.20.0, expansion 0.13.0) |
| 0.10 | 2026-12-29 | §7.3: the expansion spec (0.51) and the keypad figure are updated for this design |
| 0.9 | 2026-12-29 | §2.4: the screen's raised frame is 174.3 × 106 outside, 4 mm wide all round. The enclosure drawings are redrawn from the 08:39 model (Cover B, Base B, Back D, assembly C) |
| 0.8 | 2026-12-29 | §2.4: the model of 2026-12-29 08:39 with the Rev D main board, no interferences |
| 0.7 | 2026-12-29 | §7.1: the boards re-issued from the re-exports of 2026-12-29 (keyboard on 2 layers, LED_DOUT on pin 5) |
| 0.6 | 2026-12-29 | §7.1: the boards are released, the keyboard as Rev C and the main board as Rev D; the connector re-pinned (COLUMN_7 on pin 8) in place of the pin-34 proposal |
| 0.5 | 2026-12-29 | Question 7 closed: the switches are soldered. Every question answered |
| 0.4 | 2026-12-29 | §2.4 against the 22:27 revision: the encoder pocket, no clashes left. Question 7 has only the switch mounting open |
| 0.3 | 2026-12-29 | §2.4 against the revised model: keycaps 2.48 mm proud, screen opening 158.3 × 90, and the encoder's body now 1.33 mm into the plate |
| 0.2 | 2026-12-29 | The owner accepted the recommendations of questions 1 to 6; question 7 open |
| 0.1 | 2026-12-29 | First draft for the owner's review: the 4 × 8 keyboard and encoder, OPS / SPEC / ITEM keying, the new header, lamps and banner, FAULT SUMM and SYS SUMM, the verbs' new homes, the hardware and firmware changes, and a check against `KerbSKY Complete.step` |
