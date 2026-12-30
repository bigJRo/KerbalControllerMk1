# Kerbal Controller Mk1 — Expansion Autopilot Modes (Design)

**Document:** design for expansion spec items E-31 to E-40 and E-45 (spec §4.6)  
**Version:** 1.7 (every mode designed and built: the event sequencer built, §12.9; the rendezvous group built, §13; AUTO CHUTE and AUTO GEAR built, §4.10; landing TGT built, §10.9; the launch window built, §9.9; TOGA and LAND built, §8.9; the spaceplane ascent built, §7.11)  
**Date:** 2026-12-27  
**Status:** Design. The rendezvous group (CIRC, MATCH PLANE, KILL REL, TRANSFER) is built: master 0.18.0, expansion 0.10.0, Information Display 1.30.0; what the build changed is in §13. AUTO CHUTE and AUTO GEAR are built: master 0.21.0, expansion 0.14.0, Information Display 1.31.0 (§4.10). Landing TGT is built: master 0.22.0, expansion 0.15.0, Information Display 1.32.0 (§10.9). The launch window is built: master 0.23.0, expansion 0.16.0, Information Display 1.33.0 (§9.9). The rest is not built. The modes are designed one at a time, in the order the owner chose (2026-12-27: "work down the list"), smallest first:

| Order | Item | Mode | Page | Section |
|:-:|---|---|:-:|---|
| 1 | E-33 | CIRC | P30 | §2, answers taken |
| 2 | E-31 | MATCH PLANE | P35 | §3, answers taken |
| 3 | E-39 | Auto-chute, auto-gear | P63 | §4, answers taken; built (§4.10) |
| 4 | E-32 | KILL REL | P35 | §5, answers taken |
| 5 | E-35 | TOGA / TAKEOFF | P82 | §6, answers taken |
| 6 | E-34 | LAND (aircraft) | P82 | §8, answers taken |
| 7 | E-45 | SPACEPLANE ASCENT, runway to orbit (owner, 2026-12-27) | P12 | §7, answers taken |
| 8 | E-37 | Launch window | P11 | §9, answers taken (PHASE taken as written); built (§9.9) |
| 9 | E-36 | TGT (landing) | P63 | §10, answers taken; built (§10.9) |
| 10 | E-38 | Rendezvous TRANSFER | P35 | §11, answers taken |
| 11 | E-40 | Event sequencer | P03 SEQUENCER | §12, answers taken |

---

## 1. What Every Mode Shares

From spec §4.6, unchanged here:

- **On the master.** Each mode flies the vessel, so it is an autopilot mode in the master's firmware (`Software/KCMk1_Master`), under the existing arbiter: one attitude owner and one throttle owner (Mission_Autopilot.md §7.6), and the disconnect rules of §7.7 (A/P INHIB, HOLD_AP_OFF drops everything, the RHC button).
- **Worked from the expansion.** Each mode gets rows on its expansion page and opcodes in the console command frame (I2C spec §15.5). The Information Display 2 consoles do **not** gain buttons for it. Where a mode changes a status frame the consoles decode, the console must at least show it correctly (§2.6).
- **Graphics.** Each adds to its page's instrument panel (Expansion_Page_Graphics.md §7).
- **Versions.** Each mode is a minor version of the master and of the expansion.

---

## 2. E-33 CIRC (P30)

### 2.1 What it does

One PRO circularizes the orbit at the next suitable apsis. Today the same result takes setting Pe to the Ap altitude (or Ap to the Pe altitude), reading the altitude off the page, then arming and executing. CIRC is the common case in one row: after a manual ascent, after a capture, or after the burns of a transfer.

The ascent autopilot already circularizes at the end of its own ascent (Ascent_Autopilot.md, `circularize`). CIRC is for every other time.

### 2.2 Where it burns

The operator chooses the apsis, on the row **CIRC AT** (§2.4); the rule below picks the choice it starts at (owner, 2026-12-27).

| Orbit | The rule picks | Direction | Why |
|---|---|---|---|
| Closed, Pe above the safe height | The **next** apsis in time | Prograde at Ap (raises Pe), retrograde at Pe (lowers Ap) | The usual case: the sooner burn |
| Closed, Pe below the safe height (sub-orbital, or into the atmosphere) | **Ap** | Prograde | Lowering Ap to a Pe in the ground or the air would be wrong. After a manual ascent this is the case |
| Hyperbolic (no Ap: e ≥ 1, after an SOI arrival) | **Pe** | Retrograde | A capture straight into a circular orbit |
| Pe already past | Refused (`REFUSED`) | — | As the Ap and Pe burns are now |

**Starting value.** CIRC AT shows the rule's pick, in amber, while CIRC is not armed, and follows the rule as the orbit changes (a new apsis comes next, the vessel climbs out of the atmosphere). Once the operator flips it, it shows in white and stays where it was put until CIRC is disarmed after a burn, the program is left, or the vessel changes; then it follows the rule again. Arming freezes it.

**What cannot be chosen.** Pe on a sub-orbital path (it would lower Ap into the ground or the air) and Ap on a hyperbola (there is none): PRO on CIRC AT leaves it on the other with OPR ERR, and the banner says why (`Pe IN ATMOSPHERE`, `NO Ap`).

The **safe height** is the top of the atmosphere (`lowSpace`), or the highest terrain (`minSafe`) for an airless body, from the body table (`Common/body_params.h`).

The circle's altitude is the burn apsis's altitude as it is when the plan is made: **no setpoint**. A circle at another altitude is what the Ap and Pe rows already do.

### 2.3 The plan and the cut

A new planner beside the four of Mission_Autopilot.md §7.1, `BP_MODE_CIRC`:

- **Plan.** For the apsis chosen, with r its radius, the speed there is from vis-viva, `v = √(μ(2/r − 1/a))` (a is negative for a hyperbola, so the same formula serves), and the circular speed is `v_c = √(μ/r)`. ΔV = `v_c − v`: positive at Ap (prograde), negative at Pe (retrograde). Ignition at the apsis less half the burn time; warp to the apsis instant (`TIMEWARP_TO_APOAPSIS` / `_PERIAPSIS`) with the usual lead. Refused under 0.5 m/s ("already circular").
- **Remaining ΔV for the cut.** Not the apsis error the Ap and Pe burns use: as the orbit passes through circular, Ap and Pe swap ends and that error jumps. Instead, the horizontal speed against the circular speed at the present radius: `|√(μ/r) − v_h|`, with `v_h = √(v² − v_vert²)` from the orbital and vertical speeds Simpit already sends. It falls smoothly to zero at circular whichever apsis it is. The throttle law, the 0.2 m/s cut and the overshoot test are the executor's own (§7.1).
- **Re-plan.** As the other modes (§4.4): a move in the orbit past the thresholds re-plans, and the apsis's new altitude becomes the circle's.
- **DONE.** As the other burns. The banner on P30 adds the eccentricity reached: `DONE  e 0.0008`.

Everything else, ALIGN, WARP READY, auto-stage, the abort tests, is the executor's own and unchanged.

### 2.4 The expansion's P30

Two new rows after INC (owner, 2026-12-27: N05):

| Row | Name | Kind | State | Value |
|---|---|---|---|---|
| N05 | CIRC | *arm*, as NODE, Ap, Pe and INC: PRO arms it and moves the highlight to EXEC, PRO again disarms | ARMED / SAFE | The circle's altitude: `75,214 m` |
| N06 | CIRC AT | *toggle*: PRO flips Ap / Pe (§2.2) | `Ap` or `Pe`; amber while it is the rule's pick, white once chosen | — |

Arming any of NODE, Ap, Pe, INC or CIRC clears the others, as now. Arming sends the choice with it (§2.5), so the master burns where the page says.

APPR and HOLD AT move to the new P35 RENDEZVOUS page (§3.4), so P30 keeps nine rows and EXEC stays at N09: NODE, Ap, Pe, INC, CIRC, CIRC AT, WARP, STAGE, EXEC. The rows are reached with the encoder or NOUN, and arming moves the highlight to EXEC, so the number seldom matters; the manual's Table 10-6 changes with it.

**Panel.** The ORBIT panel already draws the planned orbit for AP and PE mode (Expansion_Page_Graphics.md, P30); with CIRC armed it draws the circle, dashed, at the burn apsis's altitude, with the burn point marked.

### 2.5 The I2C contract

| Change | Where |
|---|---|
| Opcode **`0x45` `ARM_CIRC`**, payload 0 disarm, 1 arm at Ap, 2 arm at Pe; master call `bpArmCirc(at)`. The master checks the choice against the orbit as in §2.2 and refuses one that cannot be made | Console command frame (I2C spec §15.5; Mission_Autopilot.md §8). 0x45 is free |
| Orbital frame `0xA8` byte 2 **mode 5 = CIRC**; byte 6 (reserved until now) **1 at Ap, 2 at Pe** while CIRC is armed, else 0 | Mission_Autopilot.md §8.1. The frame's length stays 52 (as built it is 60 to the expansion for TRANSFER, §11.5; Information Display 2 still gets 52). The expansion works out the altitude it shows from its own Simpit data (the burn apsis) |

### 2.6 The Information Displays

The consoles gain no CIRC button (spec §4.6). Two places read the orbital frame's mode and must take mode 5:

- **ORBITAL AP console** (`Screen_ORBT_AP.ino`): the banner's mode name comes from a four-entry list indexed by the mode, so mode 5 would read past its end. It gains `CIRC`, and the four burn buttons show none armed.
- **ORB screen's planned orbit** (`Screen_ORB.ino`, 1.26.0): draws for modes 1 to 4 only; mode 5 adds the circle.

A minor version of the Information Display (1.30.0), display only (owner, 2026-12-27: yes). The banner reads `CIRC Ap` or `CIRC Pe`.

### 2.7 Checks

Master selftest: the planner at Ap, at Pe; Pe refused on a sub-orbital path and Ap on a hyperbola; refused when circular or the apsis is past; the cut through circular without a jump; re-plan. Expansion selftest: the rows, CIRC AT following the rule until flipped and after disarming, the refused choices, the opcode with its payload, the echo with mode 5, the panel. Information Display selftest: mode 5 in the banner and on ORB.

### 2.8 The owner's answers (2026-12-27)

1. **Which apsis:** the operator chooses, on CIRC AT; the rule gives its starting value (§2.2).
2. **The row:** N05.
3. **The Information Displays:** the update, display only (§2.6).

---

## 3. E-31 MATCH PLANE (P35)

### 3.1 What it does

One plane-change burn that puts the vessel's orbit in the **target's** plane, at the next node where the two planes cross. P42 already works this out (REF TARGET: the relative inclination, the next node, the time to it, the Δv and the direction); MATCH PLANE flies it. It is the first step of a rendezvous, before E-38 TRANSFER.

Both craft must orbit the same body. Simpit does not say which body the target orbits, so the master checks it (§3.3).

### 3.2 The target's plane

The master has what P42 uses: the target's direction and distance, and its velocity relative to the vessel (TARGETINFO, already ingested for APPR, `bpIngestTarget`), and the vessel's orbital velocity direction and speed (ROTATION_DATA and VELOCITY). In the navball frame (north, east, up) at the vessel:

- the vessel's position `r = (0, 0, R + alt)` and velocity `v`;
- the target's position `r_t = r + d·û_tgt` and velocity `v_t = v − v_rel`;
- the two orbit normals `h = r × v`, `h_t = r_t × v_t`, normalized;
- the **relative inclination** `Δi = acos(h · h_t)`;
- the **line of nodes** `n = h × h_t`. The two nodes are where the vessel's position points along +n and −n; their true anomalies are the present one plus the angle from `r` to ±n in the direction of motion. The one whose crossing carries the vessel up through the target's plane is the AN.

This is the expansion's P42 code (`programs.cpp`, `computePlane`), moved into the master as a planner. Taken in one instant, it needs no ephemeris: the two planes are fixed in space, and the nodes are fixed points of the vessel's orbit.

### 3.3 The plan, the checks and the cut

A planner `BP_MODE_MATCH` beside INC (Mission_Autopilot.md §7.1):

- **Plan.** At the node chosen on MATCH AT (§3.4; the nearer in time unless the operator picks the other), ΔV = `2·v_node·sin(Δi/2)` with `v_node` from vis-viva at the node's radius; NORMAL or ANTI-NORMAL by which side of the vessel's plane the target's normal lies at that node (P42's sign). Ignition at the node less half the burn time; warp by time delay as INC does.
- **Pointing.** INC's own: the orbit normal from telemetry (Mission_Autopilot.md §4.3). Nothing new.
- **Cut.** The remaining ΔV is `2·v·sin(Δi/2)` with Δi worked out again from the live target data at every update, so the cut follows the real relative inclination, not a planned one. The executor's taper, 0.2 m/s cut and overshoot test as usual.
- **Re-plan.** INC's thresholds, plus Δi moving by more than 0.1°.
- **Refused** with the banner's reason:
  - `NO TARGET`: no target set, or its data older than the telemetry timeout.
  - `TGT SOI`: the target's computed orbit is not bound to this body (its specific energy `v_t²/2 − μ/|r_t|` is not negative), or `|r_t|` is beyond the body's SOI (`soiAlt` in the body table). This catches a target about another body.
  - `ALIGNED`: Δi under 0.05°.
  - As every burn: no orbit (e ≥ 1), not enough Δv in the stage without auto-stage.
- **Lost target.** If the target is cleared or its data goes stale during ALIGN, WARP READY or WARPING, the burn aborts with `NO TARGET`. During BURN the cut needs the live Δi, so it aborts the same way, leaving the throttle to the pilot as every abort does.

### 3.4 The P35 RENDEZVOUS page

The rendezvous modes get a page of their own (owner, 2026-12-27), so P30 stays the page for changing one's own orbit. **P35 RENDEZVOUS** holds the modes that work against the target, in the order a rendezvous uses them. Rows for modes not built yet are on the page from the start, so no row number changes when they come; until then they read `LATER` and PRO on them is OPR ERR.

| Row | Name | Kind | State | Value |
|---|---|---|---|---|
| N01 | MATCH | *arm*, as the burns on P30 | ARMED / SAFE | The relative inclination: `3.42°`; `NO TARGET` without one |
| N02 | MATCH AT | *toggle*: PRO flips AN / DN | `AN` or `DN`; amber while it is the nearer node, white once chosen | The Δv there: `48.1 m/s` |
| N03 | TRANSFER | *arm* (E-38) | `LATER` | |
| N04 | KILL REL | *arm* (E-32) | `LATER` | |
| N05 | APPR | *mode*, moved from P30 | ON / OFF | The closing rate |
| N06 | HOLD AT | *setting*, moved from P30 | | The hold distance |
| N07 | WARP | *toggle*, the same setting as P30's | AUTO / OFF | |
| N08 | STAGE | *toggle*, the same setting as P30's | ON / OFF | |
| N09 | EXEC | *action*, as P30's | | |

- **One executor.** P30 and P35 drive the same burn executor on the master. Arming a burn on either page clears one armed on the other, and WARP and STAGE are one setting shown on both. The title of each page shows a burn armed on the other: `Ap ARMED ON P30`.
- **MATCH AT** works as CIRC AT (§2.2): it starts at the **nearer** node and follows it while MATCH is not armed; once flipped it stays until MATCH is disarmed after a burn, the program is left, or the vessel or the target changes. Its value shows the Δv at the node it shows, so the dearer and cheaper nodes can be compared by flipping it (owner, 2026-12-27: the near node by default, selectable).
- **The index and the menu.** P00 lists P35 between P30 and P40; the touch menu's PROGRAMS gains it. HOLD does not freeze P35: it is an autopilot page, as P30.
- **The Information Display 2 consoles** keep their APPR and HOLD AT buttons on the ORBITAL AP console: the master is unchanged there.

**Panel.** P35's panel shows the plane while MATCH is armed or nothing is: the vessel's orbit, the line of nodes, AN and DN, the chosen one highlighted (P42's PLANE drawing). While APPR or KILL REL is engaged, P41's range against closure-rate plot.

### 3.5 The I2C contract

| Change | Where |
|---|---|
| Opcode **`0x46` `ARM_MATCH`**, payload 0 disarm, 1 arm at the AN, 2 arm at the DN; master call `bpArmMatch(at)`. The master works out both nodes itself and burns at the one named | Console command frame. 0x46 is free |
| Orbital frame `0xA8` byte 2 **mode 6 = MATCH**; byte 6 1 AN, 2 DN (as CIRC uses it); float [2], `targetInc`, carries the relative inclination at the plan while MATCH is armed | Mission_Autopilot.md §8.1. The length stays 52 (60 to the expansion as built, §11.5) |

### 3.6 The Information Displays

As CIRC (§2.6): the ORBITAL AP console's banner reads `MATCH AN` or `MATCH DN`; the ORB screen draws the planned orbit as the present one (a plane change does not change its shape). Part of the same Information Display 1.30.0.

### 3.7 Checks

Master selftest: the plane, nodes and Δv against P42's for the same inputs (the two must agree); the AN and DN and the direction on both sides, armed at either; refused with no target, a target about another body, and Δi under 0.05°; the cut on a live Δi falling through zero; abort on a lost target in each phase.

### 3.8 The owner's answers (2026-12-27)

1. **The page:** the rendezvous modes move to a new P35 RENDEZVOUS page (§3.4); APPR and HOLD AT go with them.
2. **Which node:** the nearer by default, selectable on MATCH AT (§3.4).

Expansion selftest for P35: the rows, LATER rows refusing PRO, MATCH AT following the nearer node until flipped, a burn armed on one page shown and cleared on the other, WARP and STAGE shared, APPR and HOLD AT working as they did on P30.

---

## 4. E-39 AUTO CHUTE and AUTO GEAR (P63)

### 4.1 What they do

Two options on the landing page, each armed on its own, that do once what the crew would do at the right moment:

- **AUTO CHUTE** deploys the drogue chute as soon as it is safe to, and the main chute once that is safe and the vessel is below a radar height.
- **AUTO GEAR** lowers the landing gear below a radar height on the way down.

They work whether or not a landing mode (DESC, HOVR, BRAKE, ENTRY) is engaged: a capsule on chutes has none. They never fly the vessel (no attitude, no throttle), so they take neither the attitude nor the throttle owner (Mission_Autopilot.md §7.6) and run beside any other autopilot.

### 4.2 AUTO CHUTE

**The rule is the shared one** (Expansion_Page_Graphics.md §6.2): the chute envelope by dynamic pressure, q = ½ ρ v², against `KCM_CHUTE_DROGUE_MAX_Q` and `KCM_CHUTE_MAIN_MAX_Q`, the rule of the Annunciator's CHUTE ENV light and the expansion's CHUTE FAST caution. The master already receives the air density (ATMO_CONDITIONS) for the ascent and landing autopilots.

| Chute | Deploys when all hold |
|---|---|
| Drogue | Armed; CHUTE at **ARM**; in the atmosphere, descending, not landed; the envelope YELLOW or GREEN (safe for the drogue) |
| Main | As the drogue, with the envelope **GREEN** (safe for the mains) and the radar altitude below **MAIN AT** (the row's value, default 1,000 m) |

- **Deploying** is the Vehicle Control's own state machine for that button (DROGUE B11, MAIN B10: `panel_vehicle.cpp`): it activates the button's deploy group (CAG 23 or 21 with the control-group offset), as a press would, and only from READY. A chute already deployed or cut is left alone, and the panel's LEDs and a 2 s hold reset work as now.
- **Once each.** Each chute fires once per arming. When both have fired (or the main has, on a vessel without a drogue), AUTO CHUTE disarms and its row reads `DONE`.
- **CHUTE SAFE is never overridden.** With CHUTE at SAFE, AUTO CHUTE waits and its row reads `CHUTE SAFE`; the expansion's CHECK CHUTE caution stays as it is.
- **The drogue alone:** if no drogue group is set up for the craft, deploying it does nothing in KSP; the main follows its own condition.

### 4.3 AUTO GEAR

- Lowers the gear (the GEAR action, as the GEAR switch sends it) once, when armed, descending faster than 1 m/s, not landed, and the radar altitude falls below **GEAR AT** (the row's value, default 200 m, the height of the CHECK GEAR caution). If the gear is already down it does nothing. Then it disarms and its row reads `DONE`.
- **The GEAR switch** still reads UP. The master does not light SWITCH ERR for GEAR while the gear is down by AUTO GEAR (a new exception, `SUPP_AUTO_GEAR`, as the BRAKES button has its own); the exception ends when the crew sets the switch DOWN, so the switch and the vessel agree again, or when the crew raises the gear another way.
- **The CHECK GEAR caution** on the expansion is satisfied by the gear being down, not only by the switch: KSP's action state, from one more Simpit channel on the expansion (ACTIONSTATUS, 24 in all). With AUTO GEAR armed it does not show at all: the gear is in hand.

### 4.4 Disarming

Either option disarms on firing (§4.2, §4.3), on the vessel landing or splashing down, on a vessel change, on leaving the flight scene, on A/P INHIB and on HOLD_AP_OFF (Mission_Autopilot.md §8), as every autopilot. PRO on its row disarms it by hand. Neither is armed at power-up.

### 4.5 The expansion's P63

Two rows after ROLL, kind *mode*: PRO arms at the value shown, a value typed sets the height.

| Row | Name | Kind | State | Value |
|---|---|---|---|---|
| N09 | AUTO CHUTE | *mode* | ARMED / OFF / CHUTE SAFE / DROGUE OUT / DONE | MAIN AT, radar m (100 to 5,000, step 50; default 1,000) |
| N10 | AUTO GEAR | *mode* | ARMED / OFF / DONE | GEAR AT, radar m (20 to 2,000, step 10; default 200) |

P63 then has ten rows; nothing moves. The status strip's landing entry adds `CHUTE` and `GEAR` while they are armed.

**Panel.** The radar-altitude tape on P63's DESCENT panel marks MAIN AT and GEAR AT as bugs (cyan while armed, grey when not), with a chute window beside it in the envelope's colour (Expansion_Page_Graphics.md §7, E-39).

### 4.6 The chute rule in one place

The master needs the rule the displays and the expansion use. It moves to **`Software/Common/flight_rules.h`**: the two q limits (`KCM_CHUTE_MAIN_MAX_Q`, `KCM_CHUTE_DROGUE_MAX_Q`), the dynamic pressure, the safe speed and the envelope. KCMk1_SystemConfig keeps the two names by including it, and KerbalDisplayCommon's `kdcChuteEnvelope` and the others call it, so the Annunciator, the Information Display and the expansion are unchanged in behaviour. The master includes it as it includes `body_params.h`.

### 4.7 The I2C contract

| Change | Where |
|---|---|
| Opcodes **`0x54` `ENGAGE_AUTO_CHUTE`**, **`0x55` `ENGAGE_AUTO_GEAR`** (1 arm / 0 disarm), **`0x56` `SET_MAIN_AT`**, **`0x57` `SET_GEAR_AT`** (m) | Console command frame. 0x54 to 0x57 are free |
| Landing frame `0xA9` byte 7 (reserved until now): bit 0 AUTO CHUTE armed, bit 1 drogue fired, bit 2 main fired, bit 3 AUTO GEAR armed, bit 4 gear fired, bit 5 waiting on CHUTE SAFE | Mission_Autopilot.md §8.1 |
| Landing frame grows **44 → 52 bytes**: float [9] MAIN AT, [10] GEAR AT, for the rows' echo | The Information Display reads frames into a 64-byte buffer and dispatches on the sync byte (§8.1), so it takes the longer frame; the build checks that it ignores the two new floats. The expansion's `LEN_LANDING` follows |
| Summary frame `0xAA`: no change | |

The Information Display 2 LANDING console gains no buttons. Its banner shows `CHUTE` / `GEAR` while they are armed, in the same Information Display 1.30.0 as CIRC and MATCH.

### 4.8 Checks

Master selftest: the drogue at the drogue limit and not before, the main only when GREEN and below MAIN AT; nothing with CHUTE SAFE, then firing when it goes to ARM; once each; a chute already deployed left alone; the gear below GEAR AT once, the SWITCH ERR exception and its end; disarming on landing, A/P INHIB and HOLD_AP_OFF; both running beside DESC. Expansion selftest: the rows, the echo, CHECK GEAR satisfied by the gear down and silent with AUTO GEAR armed, the panel bugs. The displays' existing chute selftests, after the move to `flight_rules.h`.

### 4.9 The owner's answers (2026-12-27)

1. **The main's height:** when safe **and** below MAIN AT (§4.2).
2. **The GEAR switch:** the SWITCH ERR exception until the crew sets the switch DOWN (§4.3).
3. **AUTO CHUTE at SAFE:** accepted when armed, the row reading `CHUTE SAFE` until the switch goes to ARM (§4.2).

### 4.10 As built (2026-12-29)

Built in master 0.21.0 (`landing_options.*`, selftest stage 12), expansion 0.14.0 and Information Display 1.31.0, as designed except for these points:

| Where | As designed | As built | Why |
|---|---|---|---|
| Rows | N09, N10 | ITEM 9 and ITEM 10 (E-47's keying): EXEC arms or disarms, `ITEM 9 +800 EXEC` sets MAIN AT | The keying changed after this design |
| The chute rule | `flight_rules.h` included by KCMk1_SystemConfig and KerbalDisplayCommon | `Software/Common/flight_rules.h` for the master (a sketch copy, as `body_params.h`); the displays keep their own two `#define`s and functions, and the master's host build checks that the limits agree | The display libraries include Common headers by an absolute path; a second such include was not worth the risk for two numbers |
| CHECK GEAR's gear state | one more Simpit channel on the expansion (ACTIONSTATUS) | the master's panel-state frame `0xA3` byte 16, which already carries ACTIONSTATUS | No new channel needed |
| Landing frame to the displays | 52 bytes, the displays ignoring the new floats | 52 to the expansion, the first 44 to the Information Displays (as the orbital frame's 60 / 52) | Information Display 1.30.0 and earlier check the length at 44 exactly |
| The frame while only an option is armed | not set out | the master sends the landing frame whenever an option is armed, so the banners and the strip can show it | With no landing mode engaged nothing else would send it |
| Arming on the ground | not set out | accepted; disarmed on the next touchdown (the change into LANDED, SPLASHED or PRELAUNCH), not by being on the ground | A hop from the pad, armed before launch |
| A chute already out | left alone | left alone and counted as fired, so AUTO CHUTE still reaches DONE | |
| AUTO CHUTE's end | when both have fired, or the main on a vessel without a drogue | when the main has fired (the drogue's condition is met first, so it has gone or been tried) | The master cannot tell whether a drogue group is set up |
| The SWITCH ERR exception | until the switch says DOWN, or the gear is raised another way | the same, the second only once KSP has reported the gear down | Otherwise it ended before KSP's reply arrived |
| Information Display banner | `CHUTE` / `GEAR` | after the landing modes, or alone as `A/P  CHUTE  GEAR`; lapses 1.5 s after the last landing frame | The frame stops when nothing is armed |
| Panel | bugs on the radar tape, a chute window | `M` and `G` marks inside the tape's left edge (cyan armed, grey not; hidden under the pointer), and a line under the tapes: the envelope (CHUTE OK, DROGUE ONLY, CHUTE FAST, NO AIR) and the options' state | Room on the panel |

Bench checks: master README item 29, expansion README item 16.

---

## 5. E-32 KILL REL (P35)

### 5.1 What it does

Cancels the speed relative to the target at the closest approach: the braking burn at the end of a rendezvous. Armed ahead, it works out when the two craft will be closest, turns the vessel against the relative velocity, waits (or warps), burns so the relative speed reaches zero at that point, and finishes with RCS. Today this is done by hand with the navball in target mode.

### 5.2 When and where to stop

The master has the target's line of sight and distance, and the relative velocity (TARGETINFO, as APPR uses). Taking the relative motion as a straight line, in the navball frame, with `r` the target's offset and `v` the relative velocity (the target's velocity relative to the vessel, so the offset changes as `r + v·t`):

- the time to closest approach `t_ca = −(r·v)/|v|²`, and the miss distance `d_ca = |r + v·t_ca|`;
- the **stop point** is the closest approach, unless that is nearer the target than HOLD AT (P35 N06): then it is where the straight line first comes within HOLD AT, `s = √(HOLD_AT² − d_ca²)` before the closest approach, at `t_s = t_ca − s/|v|`. A collision course (d_ca ≈ 0) stops HOLD AT short of the target;
- **ignition** half the burn time before the stop point, `t_s − T/2`: a burn at constant thrust from speed |v| stops the vessel where it would have been, coasting, at mid-burn.

The straight line is good while the approach is short against the orbit: the curvature of the two orbits moves the real closest approach. When `t_ca` is more than **1/8 of the orbital period** the plan is flagged, not refused (owner, 2026-12-27): the row reads `FAR` in amber, and arming takes a **confirmation**: the first PRO shows `FAR: PRO TO CONFIRM` on the banner and flashes the row, a second PRO within 5 s arms it, anything else cancels. While armed the row keeps `FAR` in amber, so the crew can watch the estimate improve as the range closes (the plan is remade at every update). TRANSFER (E-38) and KSP's own closest-approach marker are the better tools at that range. The plan is remade at every update until ignition (it is cheap), so the time and the miss distance follow the real motion as it comes closer; a change of more than 5 s or 10 % moves the executor back to PLANNED with `RE-PLANNED`, as the other burns do.

**Opening.** If the craft are already moving apart (`t_ca` ≤ 0), the stop point is now: KILL REL burns at once after ALIGN (`KILL NOW` on the row).

### 5.3 Pointing, burning and the finish

- **Pointing.** Against the relative velocity: heading `tgtVelHeading + 180°`, pitch `−tgtVelPitch`. Stock SAS points there only in the navball's target mode, which the master cannot read back, so KILL REL steers with the master's own attitude loop (`attitude_controller.cpp`, `attSteerRocket`, SAS off), as the ascent autopilot does, holding the reference as the relative velocity turns. ALIGN completes on the executor's usual test (under 2°, settled 3 s); 30 s without it aborts with `ALIGN`.
- **Burn.** The executor's throttle law on the remaining ΔV, here the relative speed `|v|`. The main engine cuts at **1 m/s** or the overshoot test (a small craft's 5 % throttle floor would overshoot below that).
- **Finish with RCS.** If RCS is on, the APPR translation law (Mission_Autopilot.md §7.3) with a rate of zero then nulls what is left, on all three axes, until the relative speed is under 0.1 m/s or 30 s have passed. With RCS off, it ends at the engine's cut. Then DONE: the throttle cut, SAS back to stability assist.
- **Close to the target.** The burn and the RCS finish stop if the range falls under HOLD AT / 2, with the reason `TOO CLOSE`, leaving the vessel to the crew.
- **Lost target** in any phase: abort with `NO TARGET`, as MATCH.

### 5.4 The expansion's P35

The row is already there, N04 KILL REL, reading `LATER` until this is built (§3.4).

| Row | Name | Kind | State | Value |
|---|---|---|---|---|
| N04 | KILL REL | *arm*: PRO arms and moves the highlight to EXEC; beyond 1/8 of an orbit a second PRO confirms (§5.2) | ARMED / SAFE / KILL NOW / FAR (amber) | The closest approach and its time: `CA 240 m  T-04:12` |

**Panel.** P35 draws P41's range against closure-rate plot while KILL REL is armed (§3.4), with the planned stop point marked and the ignition time in a window.

### 5.5 The I2C contract

| Change | Where |
|---|---|
| Opcode **`0x47` `ARM_KILL`**, payload 0 disarm, 1 arm, 2 arm with the FAR warning confirmed; master call `bpArmKill(confirm)`. The master refuses 1 when its own plan is FAR (`FAR`), so a console that skipped the confirmation cannot arm it | Console command frame. 0x47 is free |
| Orbital frame `0xA8` byte 2 **mode 7 = KILL**; floats [5] to [8] (ΔV total and remaining, ignition, duration) as for every burn; float [4], `apprDist`, is HOLD AT as now | Mission_Autopilot.md §8.1. The length stays 52 (60 to the expansion as built, §11.5) |

The Information Display's ORBITAL AP console banner reads `KILL REL` (Information Display 1.30.0, with CIRC and MATCH).

### 5.6 Checks

Master selftest: t_ca and d_ca for crossing, head-on and opening cases; the stop point moved to HOLD AT on a collision course; ignition half the burn before it; FAR beyond 1/8 of the period, armed only on the second PRO; re-plan on a moving closest approach; the pointing reference against the relative velocity; the engine cut at 1 m/s, the RCS finish to 0.1 m/s and its 30 s limit; TOO CLOSE; abort on a lost target.

### 5.7 The owner's answers (2026-12-27)

1. **After the kill:** end at DONE; APPR is the crew's next PRO.
2. **Too far:** flag it and make the pilot confirm actively, rather than refusing (§5.2).
3. **Steering:** the master's own attitude loop (§5.3).

---

## 6. E-35 TOGA / TAKEOFF

### 6.1 What it does

From the runway, one PRO takes off: full throttle, the runway heading held, rotate at Vr, climb at a set V/S, gear up once climbing, then the usual hold modes take over. In the air the same mode is the **go-around**: full throttle, wings level, climb, gear up. It is the aircraft's counterpart of the ascent autopilot's ARM.

### 6.2 The phases

| Phase | Starts | Does | Ends |
|---|---|---|---|
| **ROLL** | PRO on the ground (LANDED or PRELAUNCH) | Brakes off; full throttle (the throttle owner); the heading at engage held as the runway heading, by the wheel steering (the rover's steering loop on the wheel channel) and the rudder; wings level; the nose held down (pitch at its ground attitude) | IAS reaches **VR** |
| **ROTATE** | IAS ≥ VR | Pitch raised at 3°/s to **ROTATE** (pitch, °), wings level, the runway heading by rudder | Airborne (FLYING) and radar altitude over 10 m |
| **CLIMB** | Airborne | V/S hold at **CLIMB** (m/s), HDG at the runway heading, full throttle | Radar altitude over **GEAR UP**: the gear goes up (positive climb only) |
| **HANDOVER** | Gear up | The modes P81 shows are engaged at their setpoints: **ALT** (the climb continues at CLIMB V/S until ALT captures), **HDG**, and **IAS** (full throttle until IAS reaches its setpoint, then the hold) | TOGA disengages; the three modes stay, on the status strip |

**Go-around.** PRO in the air starts at CLIMB: full throttle at once, wings level, V/S to CLIMB, the heading at engage held; the gear goes up after GEAR UP's height is passed with a positive climb, then HANDOVER. It drops LAND (E-34) and GS, which a go-around ends.

### 6.3 Rules and aborts

- **Needs** A/P at ENAB and ENGINE at ARM (the throttle), an atmosphere, fresh telemetry. On the ground it needs the vessel not moving faster than 5 m/s (a takeoff starts from a stop or a taxi).
- **Rejected takeoff.** During ROLL, any of the BRAKES button, the BRAKE switch to LOCK, the throttle lever pulled back past 50 %, or A/P OFF aborts it: the throttle goes **to idle** (the one exception to "an abort leaves the throttle where it is", because full power on a runway with the crew braking is never wanted), brakes as the crew set them, reason `RTO`.
- **After ROLL**, an abort leaves the throttle where it is, as every autopilot.
- **No VR.** The master cannot see the end of the runway. If IAS stops rising for 5 s below VR during ROLL (the engines cannot reach VR), it aborts with `RTO` and idles the throttle.
- **The gear.** Up by the GEAR action. The GEAR switch, still DOWN, gets the SWITCH ERR exception of AUTO GEAR (§4.3) until the crew sets it UP.
- **Exclusive** with every other attitude or throttle owner (the arbiter), as the aircraft modes are now: engaging TOGA drops ATT, AOA, V/S, ALT, ROLL, HDG, NAV, GS, IAS and MACH, and HANDOVER engages three of them again.

### 6.4 The page

TOGA needs four settings, and LAND (E-34) brings two more and its own mode. P81 has eleven rows already, so they get a page of their own (owner, 2026-12-27), as P35 did for the rendezvous modes, **P82 TAKEOFF & LANDING**:

| Row | Name | Kind | Value (default) |
|---|---|---|---|
| N01 | TOGA | *mode*: PRO engages (takeoff on the ground, go-around in the air), PRO again disengages | The phase: ROLL, ROTATE, CLIMB |
| N02 | VR | *setting* | IAS, m/s (60; 20 to 300) |
| N03 | ROTATE | *setting* | Pitch, ° (10; 3 to 25) |
| N04 | CLIMB | *setting* | V/S, m/s (15; 2 to 60) |
| N05 | GEAR UP | *setting* | Radar m (30; 10 to 500) |
| N06 | LAND | *mode* (E-34) | `LATER` until built |
| N07 | FLARE | *setting* (E-34) | `LATER` |
| N08 | SINK | *setting* (E-34) | `LATER` |

ALT, HDG and IAS stay on P81, where HANDOVER takes their setpoints from. The P00 index and the touch menu gain P82.

**Panel.** P82 draws P81's IAS tape with VR as a bug, a pitch window with ROTATE as its target, and the radar-altitude tape with GEAR UP marked; a phase strip across the top (ROLL, ROTATE, CLIMB, GEAR, HANDOVER) lights each in turn.

### 6.5 The I2C contract

| Change | Where |
|---|---|
| Opcodes **`0x17` `ENGAGE_TOGA`** (1/0), **`0x18` `SET_VR`**, **`0x19` `SET_ROTATE`**, **`0x1A` `SET_CLIMB_VS`**, **`0x1B` `SET_GEAR_UP`** | Console command frame. 0x17 to 0x1B are free |
| Aircraft frame `0xA6`: **byte 7** (reserved now) carries the TOGA phase in bits 0–2 (0 off, 1 ROLL, 2 ROTATE, 3 CLIMB, 4 HANDOVER) and LAND's in bits 4–6 (§8.6) | The length stays **48**. Information Display 1's AIRCRAFT screen and Information Display 2's console show `TOGA ROLL` and the like in their mode annunciators (Information Display 1.30.0). *Revised in 0.8: the first draft grew the frame to 64 bytes for the settings' echo, which LAND's settings would have overflowed; the echo moved to the P82 frame below* |
| New **P82 frame**, sync **`0xA2`** (free), master to the expansion only, every 100 ms while P82 is shown: the settings' echo for P82's rows (VR, ROTATE, CLIMB, GEAR UP, and LAND's FLARE, SINK, RWY HDG) and LAND's live numbers (§8.6) | Expansion I2C contract (spec §6); the Information Displays never see it |
| New reason **`RTO`** | Mission_Autopilot.md §8.1 reasons |

### 6.6 Checks

Master selftest: the phases in order on a simulated takeoff; VR, ROTATE's 3°/s, the 10 m and GEAR UP heights; HANDOVER engaging ALT, HDG and IAS at P81's setpoints; the go-around from the air, dropping GS; refusals; RTO on each of brakes, lever, A/P OFF and a stalled IAS, with the throttle to idle; aborts after ROLL leaving the throttle; the GEAR SWITCH ERR exception. Expansion selftest: P82's rows, the echo, the phase strip.

### 6.7 The owner's answers (2026-12-27)

1. **The page:** P82 TAKEOFF & LANDING (§6.4).
2. **The rejected takeoff:** the throttle to idle on an abort during ROLL (§6.3).
3. **HANDOVER's heading:** P81's HDG setpoint (§6.2).

### 6.8 As built

Built with LAND (E-34) in master 0.24.0; see §8.9.

---

## 7. E-45 SPACEPLANE ASCENT

Added by the owner on 2026-12-27: a spaceplane's takeoff from the runway to orbit, in one mode. It joins the list after LAND, because it is built from TOGA (§6) and the ascent autopilot's last phases (Ascent_Autopilot.md). §7.1 to §7.3 were the outline and the owner's answers; §7.4 on is the full design, written once TOGA and LAND were settled.

### 7.1 The profile

An air-breathing spaceplane (in KSP, RAPIER or Whiplash engines, then rockets or the RAPIER's closed cycle) flies a different ascent from a rocket: it takes off as an aircraft, climbs, gathers speed low in the air while the jets still give thrust, then pulls up and goes to rockets for the last of the climb.

| Phase | Does | Ends |
|---|---|---|
| **TAKEOFF** | TOGA's ROLL and ROTATE (§6.2), gear up at GEAR UP | Gear up |
| **CLIMB** | Pitch at **CLIMB PITCH** (default 15°), on the launch heading for the target inclination (as P11's INC) | Altitude **RUN ALT** (default 10 km) |
| **SPEED RUN** | A shallow climb that keeps the vessel accelerating: V/S held so the dynamic pressure stays near **RUN Q** (default 40 kPa), within the heating limit (TEMP_LIMIT under 80 %) | The jets fade: the acceleration falls under **SWITCH ACCEL** (default 2 m/s²) for 3 s, or the speed passes **SWITCH SPEED** |
| **SWITCH** | The engine change: activates the custom action group **ENGINE AG** (the RAPIER's mode toggle, or the rocket engines on), and **INTAKE AG** if set (close the intakes) | At once |
| **ZOOM** | Pitch up to **ZOOM PITCH** (default 25°), full throttle, then follow the orbital prograde down as the ascent autopilot's gravity turn does | Ap reaches **TGT Ap** |
| **COAST / CIRC** | The ascent autopilot's own COAST and CIRCULARIZE (throttle off, prograde, the burn at Ap) | Pe at TGT Ap: COMPLETE |

Steering is the aircraft attitude loop (`attSteerAircraft`) while the wings work (below 25 km or while q is over 5 kPa) and the rocket loop (`attSteerRocket`, the ascent autopilot's) above. The ascent autopilot uses only the rocket loop today; the hand-over between the two, with their different gain sets, is new and part of the design.

### 7.2 Its place

- **The page.** A page of its own beside P11 ASCENT, **P12 SPACEPLANE**: TGT Ap, INC, the phase, and the settings above. A page shared with P11 would mix two profiles' settings on one list.
- **The master.** A new ascent profile inside the ascent autopilot (the same owner of attitude and throttle, the same ARM, the same COAST and CIRCULARIZE), not a new module: its first phases come from TOGA's code.
- **Aborts.** TOGA's rejected takeoff during the roll; after that, as the ascent autopilot (the throttle left where it is). A SPEED RUN that overheats (TEMP_LIMIT over 90 %) pulls up into ZOOM early rather than holding.

### 7.3 The owner's answers (2026-12-27)

1. **The engine change:** when the jets fade, by the acceleration (§7.1), firing ENGINE AG (and INTAKE AG if set); SWITCH SPEED stays as the backstop.
2. **The speed run:** holds the dynamic pressure, RUN Q (§7.1).
3. **The page:** a new page, **P12 SPACEPLANE**, beside P11 (§7.2).


### 7.4 The phases in full

The master runs E-45 as a second **profile** of the ascent autopilot (`AP_PROFILE_SPACEPLANE`), armed from P12 as P11 arms the rocket profile. The shared phases (COAST, CIRCULARIZE, COMPLETE, ABORT) are the ascent autopilot's own code; the new ones are:

- **TAKEOFF** is TOGA's ROLL and ROTATE (§6.2), with P82's **VR**, **ROTATE** and **GEAR UP** (the settings are shared, as P30 and P35 share WARP and STAGE), its rejected takeoff (§6.3: the throttle to idle, reason `RTO`) and its gear-up with the SWITCH ERR exception. Arming on the ground is the takeoff: PRO on ARM, then the roll starts. Arming in the air is refused (`AIRBORNE`): a spaceplane already flying arms nothing from P12 and climbs by hand or on the hold modes.
- **CLIMB.** Pitch at CLIMB PITCH, wings level, then a turn onto the **launch azimuth** for INC (the ascent autopilot's azimuth solution, `launchSoutherly` included) at no more than 20° of bank, once above 500 m radar. Full throttle.
- **SPEED RUN** from RUN ALT. The outer loop holds the dynamic pressure: the error `q − RUN Q` sets a V/S command (more q than wanted: climb; less: descend), clamped to −20 to +50 m/s, flown by the hold autopilot's V/S cascade (the same law as V/S hold, `hp` gains). Two guards:
  - **heating:** over 80 % of the skin temperature limit, the V/S command is raised by 10 m/s per 1 % over (it climbs out of the heat, the throttle stays full: a jet needs the speed); over 90 % for 3 s, ZOOM starts at once (reason `HEAT` on the banner, not an abort);
  - **the floor:** the V/S command is never below 0 under RUN ALT, so the run cannot dive back into the low air.
- **The fade.** The acceleration along the flight path, `dv/dt` of the surface speed filtered over 1 s, with gravity's share taken out (`a + g·sin γ`, γ the flight-path angle), so a climb is not mistaken for a fade. When it is under **FADE ACCEL** (2 m/s²) for 3 s, or the surface speed passes **SWITCH SPEED** (backstop, 1,500 m/s), SPEED RUN ends.
- **SWITCH.** Fires **ENGINE AG** (custom action group 1 to 10), then **INTAKE AG** if set, 0.5 s later. Then 5 s for the rockets: if the acceleration is not back over FADE ACCEL by then, the banner reads `NO THRUST` and the master aborts (§7.6). With **ENGINE AG at OFF** nothing is fired and SWITCH only marks the moment, for engines that switch themselves, such as a RAPIER left on automatic; SPEED RUN still ends on the fade, so one rule covers both kinds of craft (owner, 2026-12-27).
- **ZOOM.** Pitch raised at 2°/s to ZOOM PITCH and held until the flight-path angle reaches it, then the pitch follows the **surface prograde** down to the orbital prograde as q falls under 1 kPa, as the ascent autopilot's gravity turn ends; full throttle, the apoapsis taper and cutoff as the rocket profile (`apoTaperStart`). At Ap ≥ TGT Ap: COAST.
- **COAST, CIRCULARIZE, COMPLETE** as the rocket profile.

### 7.5 The two attitude loops

A spaceplane flies on its wings in the low air and on its reaction wheels and engine gimbals above. The master has both loops (`attitude_controller.cpp`): `attSteerAircraft`, which turns by **bank** with yaw only for coordination, and `attSteerRocket`, which turns by **yaw**. E-45 uses:

| Dynamic pressure | Loop | Gains |
|---|---|---|
| over **5 kPa** | aircraft: pitch command, bank toward the azimuth (20° limit) | `attAircraftGains()` |
| 2 to 5 kPa, falling | **blend** over 5 s: the two loops' stick commands mixed linearly, the rocket loop's integrators seeded from the aircraft loop's output at the start so it takes over without a step | both |
| under **2 kPa** | rocket: pitch and heading, roll held at 0 | `attRocketGains()` |

The hand-over goes one way: once on the rocket loop, a rise of q (a dip back into the air) does not return to the aircraft loop; the rocket loop flies on, and the heading error stays small because the heading was already on the azimuth. The loop in use is on the P12 row and in the frame (§7.8).

### 7.6 Aborts

- **During TAKEOFF's roll:** TOGA's rejected takeoff (§6.3), the throttle to idle.
- **After the roll,** any abort (A/P OFF, the stick past its deadband, telemetry lost, `NO THRUST`, the crew's DISARM) leaves the throttle where it is, as the ascent autopilot does. On the aircraft loop it also engages **LVL** (wings level, V/S 0) on the hold autopilot with the heading at the abort, so the aircraft is never left with nothing holding it low in the air; the crew takes it from there. On the rocket loop the ascent autopilot's own abort (control released, SAS stability) applies (owner, 2026-12-27): high in thin air LVL's wing-based holds cannot work.
- **The arbiter.** E-45 is the ascent autopilot: it owns attitude and throttle, and every hold mode, burn or landing mode is refused while it is armed (`ASCENT ARMED`), as now.

### 7.7 P12 SPACEPLANE

Eleven rows, the screen's maximum:

| Row | Name | Kind | Value (default; range) |
|---|---|---|---|
| N01 | TGT Ap | *setting*, shared with P11 | m (80,000) |
| N02 | INC | *setting*, shared with P11 | ° (0) |
| N03 | CLIMB | *setting* | Climb pitch, ° (15; 5 to 30) |
| N04 | RUN ALT | *setting* | m (10,000; 3,000 to 25,000, step 500) |
| N05 | RUN Q | *setting* | kPa (40; 10 to 80) |
| N06 | FADE | *setting* | m/s² (2.0; 0.5 to 5.0, step 0.1) |
| N07 | SW SPEED | *setting* | m/s (1,500; 800 to 2,200, step 50) |
| N08 | ZOOM | *setting* | ° (25; 10 to 45) |
| N09 | ENGINE AG | *setting* | OFF, 1 to 10 (1) |
| N10 | INTAKE AG | *setting* | OFF, 1 to 10 (OFF) |
| N11 | ARM | *action*: arms on the ground, disarms | The phase and the loop: `SPEED RUN  AIR` |

TOGA's VR, ROTATE and GEAR UP are set on P82; the P12 title shows them in its range text (`VR 60  ROT 10°  GEAR 30 m`). Arming P12 disarms P11 and the reverse (one ascent autopilot). P00 and the touch menu list P12.

**Panel.** The ascent drawn as **speed against altitude**, the way spaceplane ascents are planned: the RUN Q line (where q equals the setting, from the body's air density, `body_params.h`, as P22's corridor is drawn), the heating line where the skin limit was reached on this flight, RUN ALT, SW SPEED, and the track so far as a yellow line (as P22's). A phase strip across the top (TAKEOFF, CLIMB, SPEED RUN, SWITCH, ZOOM, COAST, CIRC) and a window with q, the acceleration against FADE, and the skin temperature fraction.

### 7.8 The I2C contract

| Change | Where |
|---|---|
| Opcodes **`0x07` `SET_CLIMB_PITCH`**, **`0x08` `SET_RUN_ALT`**, **`0x09` `SET_RUN_Q`**, **`0x0A` `SET_FADE`**, **`0x0B` `SET_SW_SPEED`**, **`0x0C` `SET_ZOOM`**, **`0x0D` `SET_ENGINE_AG`**, **`0x0E` `SET_INTAKE_AG`**, **`0x0F` `ARM_SPACEPLANE`** (1 arm, 0 disarm; 0x10 / 0x11 stay the rocket profile's) | Ascent command set (Ascent_Autopilot_Interface.md §4). 0x07 to 0x0F are free |
| Ascent frame `0xA5`: **byte 3** (reserved) = the profile (0 rocket, 1 spaceplane) in bit 0 and the loop in bits 1–2 (0 aircraft, 1 blend, 2 rocket); **byte 2** gains phases 7 TAKEOFF, 8 CLIMB, 9 SPEED RUN, 10 SWITCH, 11 ZOOM | Length stays 40. The Information Display's `apPhaseName()` shows an unknown phase as IDLE, so it needs the new names: Information Display 1.30.0, with the console banner reading `SPACEPLANE` |
| New **ascent pages frame**, sync **`0xA1`** (free), master to the expansion only, every 100 ms while P11 (§9.5) or P12 is shown, 44 bytes. For P12: sync, the page (12), phase, profile and loop, ENGINE AG, INTAKE AG, two reserved bytes, then eight float32: CLIMB, RUN ALT, RUN Q, FADE, SW SPEED, ZOOM (echoes), the measured acceleration, the skin temperature fraction | Expansion I2C contract (spec §6) |
| New reasons **`AIRBORNE`** (arm refused in the air), **`NO THRUST`**, and **`HEAT`** (the banner only, not an abort) | Mission_Autopilot.md §8.1 reasons |

### 7.9 Checks

Master selftest: the phases in order on a simulated ascent; arming refused in the air; CLIMB's turn onto the azimuth under 20° of bank; SPEED RUN's q law and its two guards; the fade with gravity's share removed (a steep climb at constant thrust is not a fade); SW SPEED as backstop; SWITCH firing ENGINE AG then INTAKE AG 0.5 s later; NO THRUST at 5 s; ENGINE AG OFF firing nothing; ZOOM's pitch-up and hand-over to prograde; the loop hand-over at 5 and 2 kPa with no step in the stick command and no return; aborts: RTO in the roll, LVL on the aircraft loop, the ascent abort on the rocket loop. Expansion selftest: P12's rows, the 0xA1 echo, P11 / P12 arming each other off, the panel's q line.

### 7.10 The owner's answers (2026-12-27)

1. **Engines that switch themselves:** with ENGINE AG at OFF, SPEED RUN still ends on the fade, firing nothing (§7.4).
2. **The loop hand-over:** by dynamic pressure, 5 kPa down to 2 kPa, one way only (§7.5).
3. **Abort on the rocket loop:** the ascent autopilot's release, SAS stability (§7.6).

### 7.11 As built (master 0.25.0, expansion 0.18.0, Information Display 1.35.0)

Built as designed, with these differences:

| Design | As built | Why |
|---|---|---|
| SPEED RUN's q error to a V/S command | 0.002 m/s per Pa over RUN Q (10 kPa over: climb 20 m/s), clamped −20 to 50 m/s after the heat term, then V/S ≥ 0 under RUN ALT; flown by the hold autopilot's V/S law and gains in the ascent module (`spVsPitch`), not by engaging the hold autopilot | One owner (the ascent) for the whole ascent; the hold autopilot is free for LVL on an abort |
| The fade's acceleration | dv/dt per velocity sample on the samples' own spacing (a jump limited to 60 m/s²), filtered over 1 s, plus g sin γ with the body's surface gravity | The loop runs faster than the telemetry; a per-loop difference counted each sample many times |
| SWITCH's recovery | ZOOM once at least 1 s into SWITCH with the acceleration above FADE | Without the 1 s the filter's memory of the jets would pass for the rockets |
| ZOOM's prograde | Surface prograde blended to orbital as q falls under 1 kPa | KSP's surface and orbital prograde part with speed |
| The 0xA1 frame for P12: 44 bytes, eight floats | **46 bytes** (the window frame's length, so one length reads both pages): sync, page 12, phase, byte 3, ENGINE AG, INTAKE AG, two reserved, then **nine** float32 from byte 8: CLIMB, RUN ALT, RUN Q (kPa), FADE, SW SPEED, ZOOM, the acceleration, the skin fraction and **q (kPa)** | q added for the panel; one length for both pages of 0xA1 |
| New reasons AIRBORNE, NO THRUST, HEAT | No new master reason codes: byte 3 of the ascent frame (and the 0xA1 frame) carries bit 3 HEAT, bit 4 NO THRUST, bit 5 AIRBORNE and bit 6 RTO, cleared at the next arm; the expansion raises each as a fault message on OPS 12 as it comes on (its own labels 37 NO THRUST and 38 HEAT beside the master's 4 AIRBORNE and 34 RTO) | The ascent autopilot has no reason field; the flags fit the reserved byte |
| P12 title's range text with VR, ROT, GEAR | Not shown | The title line has the phase and loop |
| P00 and the touch menu list P12 | P00 only, after ASCENT | The menu's program buttons are full (as P82) |
| Panel: the RUN Q line from the body's air; the heating line; a phase strip | The RUN Q line from Kerbin's air (ρ = 1.225 e^(−h / 5,600 m)), a guide; RUN ALT, SW SPEED and the track; the phase, the loop and q at the right; the acceleration against FADE; the skin against 80 % and 90 % marks. No heating line or phase strip | `body_params.h` has no density profile; the strip and title show the phase |
| Information Display 1.30.0 | 1.35.0 | Its version had moved on |

The takeoff is TOGA's own (the brakes released at arm, the wheels and rudder on the heading at arm, 3°/s to ROTATE at VR, RTO with the throttle at idle 1.5 s) but flown by the ascent module with P82's VR, ROTATE and GEAR UP read from the hold autopilot. The rocket ARM (0x10) arms the rocket profile over a spaceplane ascent, and ARM_SPACEPLANE disarms a rocket ascent first. Console: `ap SP ARM|OFF|CLIMB|RUNALT|RUNQ|FADE|SWSPEED|ZOOM|ENGAG|INTAKEAG`. Master selftest stage 16; expansion `testSpaceplane`.

---

## 8. E-34 LAND (aircraft)

### 8.1 What it does

Flies an approach the crew has set up with a target on the runway (a flag on the threshold, as GS and NAV use today, Mission_Autopilot.md §6) down to a stop on the centreline: on the glide slope, lined up with the runway, the gear down, a flare at a set height, the touchdown, then the rollout on the brakes. It is the end of a flight that TOGA (§6) starts, on the same page, P82.

### 8.2 The runway

One flag gives a point but not a direction. LAND holds a runway heading, **RWY HDG** (P82 N09): when LAND is engaged it is set to the bearing to the target **rounded to the nearest 10°**, which is how runways are numbered (the KSC runway is 090 / 270), and the crew can change it. With the target as the threshold and RWY HDG as the direction, the master has the runway's centreline:

- the cross-track error, `x = −dist·sin(bearing − RWY HDG)`, positive right of the centreline, the same before and after the threshold (it is worked from the vessel's position, not the bearing);
- the distance along the runway, `a = −dist·cos(bearing − RWY HDG)`, negative before the threshold.

Engaging is refused if the vessel is more than 30° off RWY HDG's line as seen from the threshold (`NOT LINED UP`): LAND flies a straight-in approach, not a circuit.

### 8.3 The phases

| Phase | Starts | Does | Ends |
|---|---|---|---|
| **APPROACH** | PRO on P82 N06 in the air | GS for the glide slope (it engages it if off), and the lateral loop on the **centreline** in place of NAV's bearing: the bank toward the line from `x` and its rate, as NAV's HDG cascade with the cross-track as the outer loop; IAS holds P81's IAS setpoint as the approach speed. GS does **not** disconnect at 200 m as it does alone: LAND keeps the slope down to FLARE | Radar altitude ≤ FLARE |
| **GEAR** | Inside APPROACH, radar under 300 m | The gear down if up (GEAR action), the SWITCH ERR exception of AUTO GEAR (§4.3) until the switch is DOWN | — |
| **FLARE** | Radar ≤ **FLARE** (15 m) | The throttle to idle; V/S commanded from the current sink down to **SINK** (1 m/s) in proportion to the radar height, so it reaches SINK at the wheels; wings level, the rudder on the centreline; the crab taken out in the last 5 m (yaw to RWY HDG) | LANDED |
| **ROLLOUT** | LANDED | The nose down (pitch held at its ground attitude), the throttle idle, the wheel steering and rudder on the centreline (the rover's steering loop on `x`); after 2 s the brakes, through the brake hold (`vehicleBrakeHold`, a new source BRAKE_SRC_LAND, so SWITCH ERR stays dark as it does for the BRAKES button) | Ground speed under 1 m/s |
| **DONE** | Stopped | The brakes held (the source stays until the crew sets the BRAKE switch to LOCK or presses BRAKES, then hands over), the throttle at idle, every hold mode off, reason `LANDED` | — |

### 8.4 Stable and unstable

At **100 m radar** the master checks the approach: cross-track within 20 m, on the slope within 1°, the sink under 6 m/s, IAS within 10 m/s of the setpoint, the gear down. If it is not stable the banner reads `UNSTABLE` with the first failing item and a caution sounds on the expansion's strip. If it is still unstable at **50 m**, LAND flies TOGA's go-around (§6.2) on its own, reason `UNSTABLE` (owner, 2026-12-27).

### 8.5 Rules and aborts

- **Needs** A/P at ENAB, ENGINE at ARM (the autothrottle), a target, an atmosphere, fresh telemetry; in the air, under 50 km from the target; lined up (§8.2).
- **Exclusive** with every other aircraft mode: engaging LAND takes GS and IAS into itself and drops NAV, HDG, ROLL, ALT, V/S, ATT and AOA; the status strip shows LAND, GS and IAS.
- **Go-around:** TOGA's PRO (P82 N01) at any point before LANDED drops LAND and flies the go-around (§6.2).
- **Lost target:** before FLARE, abort with `NO TARGET`, the aircraft left wings level on RWY HDG in V/S 0 (LVL with the heading), never with nothing holding it at low height. From FLARE on, the target is no longer needed: the flare and rollout use the radar and RWY HDG, and go on.
- **Crew input:** the stick past its deadband or A/P OFF disconnects as for every hold mode; in ROLLOUT the brakes stay held until the crew takes them, as at DONE.

### 8.6 The page and the frames

P82 gains its last three rows (§6.4):

| Row | Name | Kind | Value (default) |
|---|---|---|---|
| N06 | LAND | *mode*: PRO engages, PRO again disengages | The phase, and the distance to the threshold: `APPR 4.2 km` |
| N07 | FLARE | *setting* | Radar m (15; 5 to 50) |
| N08 | SINK | *setting* | Touchdown sink, m/s (1.0; 0.3 to 3.0, step 0.1) |
| N09 | RWY HDG | *setting* | °, step 10 (set at engage; 0 to 350) |

**Panel.** While LAND is engaged P82 draws the approach in two views: a profile, the glide slope from the threshold with the flare height and the vessel's track, as P22's corridor draws the entry; and a plan, the centreline and the vessel's cross-track. Below them the 100 m stability items, green or amber.

**Frames.**

- Aircraft frame `0xA6` byte 7, bits 4–6: LAND's phase (0 off, 1 APPROACH, 2 FLARE, 3 ROLLOUT, 4 DONE); bit 7 UNSTABLE. The Information Displays show `LAND FLARE` and the like (Information Display 1.30.0).
- P82 frame `0xA2` (§6.5), 44 bytes: sync, TOGA phase, LAND phase and flags, one reserved byte, then ten float32: VR, ROTATE, CLIMB, GEAR UP, FLARE, SINK, RWY HDG, the distance along the runway `a`, the cross-track `x`, the slope error (°).
- Opcodes **`0x1C` `ENGAGE_LAND`** (1/0), **`0x1D` `SET_FLARE`**, **`0x1E` `SET_SINK`**, **`0x1F` `SET_RWY_HDG`**: free.
- New reasons **`LANDED`**, **`NOT LINED UP`**, **`UNSTABLE`** (Mission_Autopilot.md §8.1).

### 8.7 Checks

Master selftest: `x` and `a` either side of the threshold; RWY HDG rounded at engage; NOT LINED UP; GS kept below 200 m; the gear at 300 m; the flare's sink law reaching SINK at the wheels; the decrab; the rollout steering on `x`; the brakes after 2 s through BRAKE_SRC_LAND, held at DONE and handed back; the stability check at 100 m on each item; the lost target before and after FLARE; TOGA dropping LAND. Expansion selftest: P82's rows N06 to N09, the 0xA2 frame, the panel.

### 8.8 The owner's answers (2026-12-27)

1. **Unstable at 100 m:** go around automatically (TOGA's go-around) if still unstable at 50 m (§8.4).
2. **The runway heading:** the bearing to the flag at engage, rounded to 10°, editable on N09 (§8.2).
3. **The rollout:** brake to a full stop and hold the brakes (§8.3).

### 8.9 As built (2026-12-29)

TOGA and LAND were built together in master 0.24.0 (`hold_autopilot.cpp`, the hold autopilot's own loops; selftest stage 15), expansion 0.17.0 (OPS 82) and Information Display 1.34.0, as designed except for these points:

| Where | As designed | As built | Why |
|---|---|---|---|
| The rows | PRO on N01 and N06 | `ITEM 1 EXEC` and `ITEM 6 EXEC` engage, EXEC again disengages; `ITEM 2 +70 EXEC` and the like set the rest | E-47's keying |
| Where it lives | a new owner beside the hold modes | inside the hold autopilot: TOGA and LAND set its pitch, lateral and throttle modes and step them through the phases. Two modes were added for them: the lateral **RWY** (LAND's centreline) and the throttle **TOGA** (full or idle, not a speed loop). Engaging any hold mode by hand ends TOGA and LAND | The phases are sequences of hold modes; one owner means the arbiter needs nothing new |
| ROLL | the nose held down, the rover's steering loop | ATT at the pitch at engage, ROLL 0; the wheel steering (the rover's speed-scheduled gain) and the rudder (0.03 of full per degree) on the heading at engage, which becomes RWY HDG | |
| The brakes in ROLL | the BRAKES button or the BRAKE switch at LOCK | the brakes on in ACTIONSTATUS, which both give, ignored for the first second (KSP shows them off a moment after the release is sent) | KSP's own state covers both |
| The lever in ROLL | pulled back past 50 % | pulled back past 50 % while touched | The lever is driven to full under TOGA |
| RTO | the throttle to idle | every end in ROLL (the brakes, the lever, A/P OFF, TOGA off, no IAS gain for 5 s) is reason 34 RTO; the throttle is held at 0 for 1.5 s, then the lever has it | A moment for the crew to pull the lever back |
| CLIMB to HANDOVER | gear up, then HANDOVER | past GEAR UP and climbing (V/S over 0): the gear raised and, in the same step, ALT, HDG and IAS engaged at P81's setpoints; TOGA ends at once, so phase 4 (HANDOVER) is never sent | Nothing waits in HANDOVER |
| The gear | AUTO GEAR's SWITCH ERR exception | a source of its own, `SUPP_TL_GEAR`, cleared when the GEAR switch agrees with the gear | AUTO GEAR's is cleared on its own events |
| NOT LINED UP | engaging refused more than 30° off | engaging sets RWY HDG to the bearing rounded to 10°, so it is lined up by construction; NOT LINED UP (35) refuses a RWY HDG keyed during APPROACH more than 30° from the bearing | |
| The centreline | NAV's HDG cascade with the cross-track outside | the lateral mode RWY: the track RWY HDG − 0.1° per metre off, 30° at most, against the surface velocity's heading, through the bank loop | |
| Stability | checked at 100 m, a caution sounds | checked from 100 m down, each cycle while unstable (an approach that recovers clears it); still unstable at 50 m: TOGA's go-around on RWY HDG, reason 36 UNSTABLE. The row reads UNSTABLE in amber, the status line and the strip too; no sound | The expansion has no sound for it |
| FLARE | wings level, the rudder on the centreline, the crab out in the last 5 m | V/S from the sink at FLARE to SINK in proportion to the radar, ROLL 0, the throttle idle; the rudder on RWY HDG in the last 5 m | |
| ROLLOUT | the nose at its ground attitude | ATT 0; the wheels on RWY HDG less 0.5° per metre off (10° at most), the rudder on RWY HDG; the brakes after 2 s through `BRAKE_SRC_LAND` | |
| DONE | the brakes held until LOCK or BRAKES | the same, or LAND off; reason LANDED; every hold mode off | |
| Lost target | LVL with the heading | V/S 0 and HDG at RWY HDG, IAS kept; NO TARGET | |
| Telemetry | radar altitude | the master now reads ALTITUDE's surface height and the gear's action state | |
| 0xA2 byte 3 | reserved | the first failing item of the stability check (1 centreline, 2 slope, 3 sink, 4 speed, 5 gear) | |
| Panel | the IAS tape with VR, the pitch window, the radar tape; the profile and the plan with the stability items | the runway from above with the vessel on it (the distance to go and off the centreline), the slope from the side with the slope error, TOGA's and LAND's phases, IAS against VR | One panel for both modes |
| The touch menu | gains P82 | not changed: OPS 82 is on the P00 index and by keying | The menu's program buttons are full |
| Information Displays | 1.30.0 | 1.34.0: the A/P banner reads `A/P  TOGA ROLL  ATT  ROLL` and the like, UNSTABLE first; the NAV screen's A/P box reads RWY CL and TOGA with the throttle; reasons 33–36 named | |

Bench checks: master README item 32, expansion README item 19.

---

## 9. E-37 LAUNCH WINDOW (P11)

### 9.1 What it does

For a launch to meet a target in orbit: on the pad, with a target set, P11 works out when the launch site will pass under the target's orbital plane, waits for that moment (warping if allowed), then launches on the azimuth that puts the vessel in that plane. The plane change saved in orbit (E-31's MATCH) is the reason: a few degrees of inclination cost hundreds of m/s up there and nothing on the pad.

### 9.2 Where the plane is

Everything is worked on the pad from what the master already receives:

- **The target's plane**, as P42 works it for MATCH (`programs.cpp`, `computePlane`; §3): the target's position and velocity are the vessel's own plus the relative ones (TARGETINFO), and the target's orbit normal **n** = r_t × v_t, in the local east-north-up frame.
- **The site.** On the pad the vessel's own orbit (ORBIT_INFO) is the ground's motion: its inclination is the site's latitude |φ|, the sign from `sin φ = sin i · sin(argPe + ν)`; and the body's spin rate is `ω = v_orb / ((R + alt) · cos φ)`. No table of rotation periods is needed, and it holds on any body.
- **The spin axis** in the local frame is **Z** = (0, cos φ, sin φ). As the body turns, the site's up vector sweeps a circle about it: `up(θ) = sin φ·Z + cos θ·e1 + sin θ·e2`, with `e1 = up − sin φ·Z` and `e2 = Z × e1`, θ = ω·t.
- **The windows** are where the plane contains the site, `n · up(θ) = 0`: `A cos θ + B sin θ + C = 0`, with A = n·e1, B = n·e2, C = sin φ (n·Z). Two solutions a day when `C² < A² + B²`, `θ = atan2(B, A) ± acos(−C / √(A² + B²))`, each turned into a time ahead, `t = θ / ω` (wrapped forward).
- **Northerly or southerly.** At each window the launch direction is along the plane, the way the target goes, `d = n × up(θ)`: its north component says whether the window is the **AN** one (a north-easterly launch) or the **DN** one (south-easterly). The azimuth is `atan2(d_E, d_N)`, and P11's INC is set to the target's inclination `acos(n · Z)` with the ascent autopilot's `launchSoutherly` set for a DN window; its own azimuth law (`ascent_autopilot.cpp`) then flies it as now.
- **No pass.** If the site's latitude is above the target's inclination (`C² ≥ A² + B²`), the plane never passes overhead: the best moment is where `|n · up|` is least, `θ = atan2(B, A) + π`, with the inclination left over shown. The row reads `NO PASS 1.2°` in amber, and arming takes a second PRO within 5 s, as KILL REL's FAR (§5.2; owner, 2026-12-28).
- **Any time.** A target in an equatorial orbit launched from the equator (`√(A² + B²)` under sin 0.05°): every moment is a window, and the row reads `ANY TIME`.

The plan is remade every second while waiting, so it follows any drift; the master holds it fixed in the last 30 s.

### 9.3 Waiting and launching

- **Arming.** With WINDOW on, ARM arms the ascent autopilot into a new first phase, **WAIT**: no control taken except the throttle held at zero, the countdown running.
- **The lead.** The launch goes **LEAD** seconds before the plane passes (P11 setting, default 0 s, −300 to +300). The vessel flies downrange along the plane, so 0 is right to first order; a craft whose ascent drifts can be trimmed by it, and any inclination left over is MATCH's job in orbit.
- **Warp.** With the shared **WARP** setting on (P30 N07 / P35 N07), the master warps on the pad to 30 s before the launch (the burn executor's rails-warp steps), and drops to 1× there. With it off it waits at 1×.
- **The launch.** At T−0: with P11's **LAUNCH** on, the ascent autopilot's own launch (`autoLaunch`, the stage fired); with it off, the banner reads `GO` and the crew stages, the ascent autopilot taking over at lift-off as it does now. A launch more than 20 s late (the crew did not stage) leaves the plan standing: the banner reads `LATE +25 s`, and the inclination left over grows as the row shows.
- **Ends WAIT:** DISARM; the target lost (`NO TARGET`) or changed (the plan is redone, the countdown with it); the vessel no longer LANDED or PRELAUNCH.

### 9.4 P11

P11 gains four rows; it has seven. P11 only: the spaceplane's P12 is full, and a runway takeoff turns onto the azimuth only after the climb (owner, 2026-12-28).

| Row | Name | Kind | Value |
|---|---|---|---|
| N04 | WINDOW | *mode*: PRO steps OFF → PLANE → PHASE → OFF (§9.8); needs a target | The time to the window chosen: `T-1:23:45` |
| N05 | WIN AT | *toggle*: AN / DN, starting at the nearer (PLANE) or the one found (PHASE), in amber until flipped (as CIRC AT and MATCH AT) | The azimuth and the inclination: `AN  087.6°  6.0°` |
| N06 | PHASE | *setting*, used in PHASE only (`---` in PLANE) | The target's angle ahead of the site at launch, ° (15; −180 to 180) |
| N07 | LEAD | *setting* | s (0; −300 to 300, step 5) |

P11 then reads TGT Ap, INC, LAUNCH, WINDOW, WIN AT, PHASE, LEAD, LOFT, ROLL, MAX-G, ARM: eleven rows, the maximum. INC reads `TGT` while WINDOW is on (the target's inclination is used). The P11 panel, while waiting, draws a small globe: the site, the target's ground track sweeping toward it, and the countdown in a window.

### 9.5 The I2C contract

| Change | Where |
|---|---|
| Opcodes **`0x3B` `SET_WINDOW`** (0 off, 1 AN, 2 DN, 3 the nearer or the one found), **`0x3C` `SET_LEAD`**, **`0x3D` `SET_WINDOW_MODE`** (0 PLANE, 1 PHASE), **`0x3E` `SET_PHASE`** | Command set. 0x3B to 0x3F are free |
| Ascent frame `0xA5`: **byte 1** bit 3 WINDOW on, bit 4 the DN window chosen, bit 5 NO PASS, bit 6 PHASE mode, bit 7 PHASE not met (the best window shown); **byte 2** phase **12 WAIT**; in WAIT, float [6] (`cmdHeading`) is the launch azimuth and float [8] (`dynPressure`, 0 on the pad) is the **time to launch**, s | Length stays 40. The Information Display's console shows `WINDOW T-1:23:45` (Information Display 1.30.0, with the other names) |
| The **`0xA1`** frame (§7.8) serves both ascent pages: **byte 1** is the page it carries (11 or 12). For P11, sent while P11 is shown and WINDOW is on: the window mode, the side, the flags, one reserved byte, then float32: the target's angle ahead at the window, PHASE (echo), the phase error, the time to the window, the azimuth, the inclination left over, LEAD (echo), the windows searched | Expansion I2C contract |
| New reasons **`NO PASS`**, **`LATE`**, **`NO PHASE`** | Mission_Autopilot.md §8.1 |

### 9.6 Checks

Master selftest: the site's latitude and spin rate from a pad orbit; the two windows for targets of several inclinations, against a brute-force sweep of θ; AN and DN told apart and the azimuth matching the ascent law's for the target's inclination; NO PASS and ANY TIME; the lead; the warp to T−30 s; the launch with LAUNCH on and the `GO` with it off; LATE; DISARM, NO TARGET and a changed target in WAIT. PHASE mode (§9.8): the target's angle propagated against a brute-force Kepler step, the first window within 5°, the best shown with NO PHASE after 60 windows and armed on a second PRO, the plan holding fixed in the last 30 s. Expansion selftest: P11's four rows, WINDOW's three states, PHASE reading `---` in PLANE, WIN AT's amber start, INC reading TGT, the 0xA1 frame for P11.

### 9.7 The owner's answers (2026-12-28)

1. **Plane or plane and phase:** both, as a **selectable option** on the WINDOW row: PLANE waits for the plane only, PHASE for the plane with the target at a set angle ahead (§9.8).
2. **No pass:** offer the best moment, amber, armed on a second PRO (§9.2).
3. **The spaceplane:** P11 only (§9.4).

### 9.8 PHASE

PLANE (§9.2) gives the two windows a day. PHASE keeps only those windows at which the **target is PHASE degrees ahead** of the site, so the vessel reaches orbit a short catch-up behind it and TRANSFER (E-38) has little to do.

- **The target's angle ahead.** From the target's position and velocity on the pad (§9.2), its orbit is propagated by Kepler's equation to each window's time. At the window the site lies in the target's plane, so the angle is measured in that plane, from the site's up vector to the target's position, positive in the target's direction of motion.
- **PHASE** (P11 N06, default 15°) is that angle at launch. The ascent carries the vessel some way downrange and the target moves meanwhile, so the right value depends on the craft and the orbit; 15° suits a Kerbin ascent to a station in a low orbit and the crew tunes it. After each windowed launch the master shows on the banner, at COMPLETE, the angle the target was ahead at insertion (`TGT +3.2° AHEAD`), so the next launch's PHASE can be corrected.
- **The search.** The windows ahead are taken in order, both sides (AN and DN) unless WIN AT has been flipped to one, and the **first within 5°** of PHASE is chosen. The target's angle moves by its orbital rate times the time between windows, so a window within 5° comes round every few days for a low station. The search goes **60 windows** ahead (30 days on Kerbin).
- **None within 5°.** The best of the 60 is shown with its error, `NO PHASE +11°` in amber, and armed on a second PRO, as NO PASS.
- **Waiting.** As PLANE: WAIT, warp to T−30 s with WARP on, LEAD, the launch, LATE. The row shows days when the wait is long: `T-2d 04:12:30`. The plan is remade every 10 s (the propagation is longer than PLANE's), and held fixed in the last 30 s.
- **Ends WAIT:** as PLANE; a target whose orbit changes (it burns) moves the window, and the countdown with it.

PHASE (§9.8) was taken as written by the owner on 2026-12-28.

### 9.9 As built (2026-12-29)

Built in master 0.23.0 (`launch_window.*`, the ascent autopilot's WAIT; selftest stage 14), expansion 0.16.0 and Information Display 1.33.0, as designed except for these points:

| Where | As designed | As built | Why |
|---|---|---|---|
| The rows | N04–N07, PRO steps | ITEM 4–7. EXEC on WINDOW steps OFF → PLANE → PHASE → OFF (0x3D 0 then 0x3B 3; 0x3D 1; 0x3B 0); `ITEM 6 -20 EXEC` sets PHASE, `ITEM 7 +30 EXEC` LEAD | E-47's keying |
| WINDOW's value | `T-1:23:45` | the chip reads PLANE, PHASE, NO PASS, NO PHASE (amber), ANY TIME or LATE (amber); the value column the time to the window, `T-h:mm:ss` (hours past 24 rather than days) | |
| WIN AT | a toggle starting at the nearer, its value the azimuth and inclination | the chip reads AN or DN, the plan's side; EXEC forces the other side (0x3B 1 or 2, amber), EXEC again goes back to the nearer (0x3B 3). The azimuth and inclination are on the panel | The row has one value column |
| NO PASS, NO PHASE | a second PRO within 5 s | ARM asks `NO PASS?  PRO arm` (or `NO PHASE?`) on the message line; PRO sends ARM with payload 2, which the master requires; ARM 1 is refused | The question pattern of FAR and MATCH FIRST |
| LAUNCH | P11's LAUNCH row turns the stage on | P11's LAUNCH row is the launch direction (0x03, N/S) and stays so; the stage at T−0 is the ascent autopilot's existing `autoLaunch` config (`ap AUTOLAUNCH 1` on the master's console, off by default, so `GO` is printed and the crew stages) | The row already had another meaning |
| LATE | the banner `LATE +25 s` | the 0xA1 flag LATE (bit 6), set while still on the ground 20 s after T−0; WINDOW reads LATE in amber and the panel's clock goes red | The 0xA1 frame carries it; nothing is printed |
| Warp | the burn executor's rail steps, 1× at T−30 s | one KSP warp-to (`TIMEWARP_TO`) to T−30 s, on arming into WAIT, with the burn executor's WARP on | KSP's warp-to stops on time by itself |
| The plan | remade every second | every 1 s (PLANE) or 10 s (PHASE) from fresh telemetry, so warp does not throw it; held in the last 30 s, then counted on the wall clock | |
| The site | ORBIT_INFO's angles | the inclination and argument of periapsis in degrees and the true anomaly in radians (KSP's `Orbit` units, as Simpit sends them); μ = g·R² from the body's surface gravity | |
| NO PASS | the nearest moment, `θ = atan2(B, A) + π` | `atan2(B, A) + π` when C > 0, `atan2(B, A)` when C < 0 (the least `|n · up|` either way); WIN AT is ignored | The sign of C picks the side |
| PHASE's search | both sides unless flipped | as designed; the side forced by WIN AT limits it | |
| The insertion angle | the banner at COMPLETE, `TGT +3.2° AHEAD` | float [9] of the 0xA1 frame, worked at COMPLETE from the target's line of sight; P11's status line reads `TGT +3.2 AHEAD` | |
| The 0xA1 frame | eight floats | ten (46 bytes): adds the plan's inclination and the insertion angle; sent only for P11 (P12 comes with E-45) | INC reads `TGT` and its value from it |
| Reasons | new reasons NO PASS, LATE, NO PHASE | flags in the ascent frame (bits 5, 7) and the 0xA1 frame; WAIT ending prints `NO TARGET - disarmed` or `left the ground in WAIT - disarmed` | The ascent frame has no reason byte |
| A changed target | the plan redone | the same: the next refresh solves for the new one | |
| Panel | the site and the target's ground track sweeping toward it | a schematic globe: the equator, the target's plane at its inclination, the launch heading from the site; the countdown, the side and azimuth, INC, PHASE's angle and error, NO PASS with what is left over | The expansion knows no spin rate to sweep a track |
| Information Displays | `WINDOW T-1:23:45`, 1.30.0 | phase 12 is `WAIT`; the banner reads `WINDOW T-mm:ss` from float [8]; Information Display 1.33.0 | |
| Strip | | `ASC WAIT` while waiting; P11's status line `WAIT T-mm:ss` | |

Bench checks: master README item 31, expansion README item 18.

---

## 10. E-36 TGT (landing, P63)

### 10.1 What it does

Lands on a target: a flag planted beforehand, or beside a vessel (a base, a rover). While DESC or HOVR flies the vertical, TGT tilts the vessel to fly sideways to the target, slows over it and settles there. It is the only way to say where to land without coordinates, and it ends the drift that a hand-flown landing fights at the bottom.

### 10.2 Where the target is

From TARGETINFO, as APPR and LAND use it: the distance `D`, the line of sight's heading `β` and pitch `ε` in the navball frame.

- the horizontal distance `d = D·cos ε`, toward `β`; the height difference `D·sin ε` is shown, not used (the vertical is DESC's or HOVR's, on the radar altitude);
- the horizontal velocity from the surface velocity's speed, heading and pitch. The landing autopilot does not take the surface velocity's direction yet; it gets it from the same Simpit message the hold autopilot reads (`srfVelHeading`, `srfVelPitch`), a new `lpIngest…` argument.

**A vessel, not a flag.** Simpit's target message does not say what the target is, so the crew chooses: TGT's row steps **OFF → ON → BESIDE**. ON lands on the target (a flag, which a lander can stand on). BESIDE lands **25 m** short of it, on the side approached from: the aim point is the target less 25 m along the horizontal line from the vessel to the target as it was at engage, held fixed against the target after that, so the aim does not swing round as the vessel closes. (Owner, 2026-12-28.)

### 10.3 The lateral law

Three loops, outermost first, run at the landing autopilot's rate:

1. **Speed toward the aim:** `v_want = min(APPR SPD, √(2·a_h·d), 0.3·d)` toward the aim, where `a_h = ½·g·tan(TILT)` is half the sideways acceleration the tilt limit allows (the margin for stopping); `0.3·d` gives a gentle final closing.
2. **Acceleration:** `a = 0.5·(v_want − v_h)`, a horizontal vector, capped at `g·tan(TILT)`.
3. **Attitude:** the vertical hold's reference (`lpVertHold`, the master's own attitude loop with SAS off) is tilted from straight up by `tilt = atan(|a| / g)` toward `a`'s direction: pitch `90° − tilt`, heading `a`'s bearing. The thrust then pushes sideways by `g·tan(tilt)` while its vertical share holds DESC's rate.

**The throttle.** DESC and HOVR keep the throttle; TGT adds the feedforward `1 / cos(tilt)` so a tilt does not sink the vessel.

**Attitude reference.** TGT always flies the vertical hold, whatever ATT REF says: retrograde would cancel the very speed toward the target. When TGT ends, ATT REF applies again.

**Tilt limit.** **TILT**, 20° by default. A lander's legs and its tip-over margin limit how far it should lean.

### 10.4 Near the ground

- **Holding height.** Under **50 m** radar, if the aim is more than **10 m** away, DESC's rate is clamped at 0 (no descent) until it is within 10 m: the banner reads `TGT WAIT`. A lander never comes down off the target because the descent outran the translation. With HOVR this is already so (HOVR holds its height). (Owner, 2026-12-28.)
- **Over.** Within **3 m** and under **0.5 m/s** sideways: `OVER`, the row's state turns green.
- **The last 10 m.** Under 10 m radar the position loop stops (loop 1 sets `v_want = 0`): only the sideways speed is nulled, the tilt limited to 5°, so the vessel lands upright, not leaning into a last correction.
- **Touchdown.** LANDED ends TGT with DESC, as the landing autopilot ends now.

### 10.5 Rules and aborts

- **Needs** DESC or HOVR engaged, or BRAKE armed (TGT starts when BRAKE hands over to DESC; it does not steer the braking burn itself), a target, a valid radar altitude, not landed. Engaging with neither DESC, HOVR nor BRAKE engages **HOVR** at the current radar altitude first.
- **Far.** Beyond **5 km** horizontally the row reads `FAR` in amber, and TGT engages on a second PRO, as KILL REL's FAR (§5.2). A lander far from its target usually has the wrong plan, not a long hop ahead.
- **Lost target:** the aim becomes the vessel's own position (`v_want = 0`, the drift nulled) until the sideways speed is under 0.5 m/s, then upright; TGT ends with `NO TARGET`. DESC or HOVR stays. The vessel is never left leaning.
- **Crew input:** the rotation stick past its deadband ends TGT (`STICK`), DESC or HOVR staying, the crew flying the attitude; the translation stick does not (RCS is the crew's).
- **ENTRY** engaged refuses TGT: it is for the last part of the descent.

### 10.6 The page, the panel and the frames

P63 has eight rows, and E-39 adds AUTO CHUTE and AUTO GEAR (N09, N10): ten. One row is left before the screen's maximum of eleven, so TGT is a **mode row whose value is its approach speed**, as DESC's value is its rate:

| Row | Name | Kind | State | Value |
|---|---|---|---|---|
| N11 | TGT | *mode*: PRO steps OFF → ON → BESIDE → OFF | ON / BESIDE / WAIT / OVER (green) / FAR (amber) | **APPR SPD**, m/s (10; 1 to 50) |

TILT has no row: 20° in the master's landing config, changed over the master's serial console like its other tuning (owner, 2026-12-28: TILT rarely changes per landing).

**Panel.** While TGT is engaged, P63 draws a **plan view** in place of the radar tape: the aim at the centre with 3 m and 10 m rings, the vessel, its sideways velocity as an arrow, the target vessel's position when BESIDE, the distance and bearing, and a tilt gauge against TILT.

**Frames.**

- Landing frame `0xA9` byte 3 (entryEngaged) keeps bit 0; **bit 1** TGT on, **bit 2** BESIDE, **bit 3** WAIT, **bit 4** OVER, **bit 5** FAR. The frame grows 52 → **64** bytes (after E-39's 52): float [11] APPR SPD, [12] the horizontal distance to the aim, [13] the tilt commanded. 64 is the Information Displays' buffer; the build checks it. Their LANDING console shows `TGT 120 m` (Information Display 1.30.0).
- Opcodes **`0x5F` `ENGAGE_TGT`** (payload bits: 0 on, 1 BESIDE, 2 FAR confirmed; 0 = off. The master refuses an engage beyond 5 km without bit 2, so a console that skipped the confirmation cannot engage it) and **`0x61` `SET_APPR_SPD`**. 0x5F is the landing range's last free opcode; 0x61, next to MARK, is the expansion's (the Information Displays' consoles get no TGT button).
- Reasons: `NO TARGET` and `STICK` as now; **`OVER`** is a state, not a reason.

### 10.7 Checks

Master selftest: `d` and the aim from the target's line of sight; BESIDE's aim 25 m short on the approach side and held against the target; the three loops (the speed profile, the acceleration cap at TILT, the tilted reference); the throttle feedforward; the holding height (DESC clamped at 0 under 50 m beyond 10 m); OVER; the last 10 m upright at 5°; HOVR engaged when nothing is; starting at BRAKE's hand-over; FAR and its confirmation; the lost target nulling the drift before ending; the stick ending TGT; ENTRY refusing it. Expansion selftest: N11's three states and the speed value, the plan view, the 64-byte frame.

### 10.8 The owner's answers (2026-12-28)

1. **The rows:** one row, TGT with APPR SPD as its value; TILT fixed at 20° in the master's config (§10.6).
2. **Holding height:** the descent stops under 50 m until within 10 m of the aim (§10.4).
3. **Vessels:** BESIDE as the row's third state, 25 m short on the approach side (§10.2).

### 10.9 As built (2026-12-29)

Built in master 0.22.0 (`landing_autopilot.*`, selftest stage 13), expansion 0.15.0 and Information Display 1.32.0, as designed except for these points:

| Where | As designed | As built | Why |
|---|---|---|---|
| The row | N11, PRO steps | ITEM 11: EXEC steps OFF → ON → BESIDE → OFF (payload 1, 3, 0); `ITEM 11 +20 EXEC` sets APPR SPD | E-47's keying |
| FAR | a second PRO | the expansion works out the horizontal distance from its own Simpit line of sight; beyond 5 km the row reads FAR and EXEC asks `TGT FAR?  PRO engage` on the message line (as KILL REL's FAR); PRO sends 0x5F 5. The master refuses an engage beyond 5 km without bit 2 (reason FAR), and flags FAR while engaged beyond it | The question pattern the rendezvous modes use |
| Steering | the vertical hold's reference tilted toward `a` | the nose's wanted horizontal component less its own, split along and across the current heading into a pitch error and a heading error for the shared loop, the heading rate scaled by cos(pitch) | The shared loop's heading error is a heading, which near the zenith is not the angle the nose must move |
| Feedforward | `1 / cos(tilt)` on the throttle | on DESC's and HOVR's loop output; the loop slews from its own value before the feedforward | So the lean does not wind the integrator |
| The far flag | `FAR` (bit 5) | set while engaged and the aim is beyond 5 km (after a confirmed engage) | The row stays amber while it flies a long way |
| A lost target | the aim becomes the vessel's own position | the speed wanted is zero (the drift nulled), then TGT ends with `NO TARGET` once under 0.5 m/s | The same, without a position to hold |
| The stick | past its deadband | the pilot's pitch or yaw demand over 0.1 | The master keeps the pilot's demand while an autopilot flies |
| ON → BESIDE | not set out | the approach side is fixed when BESIDE is chosen, from ON or OFF; the FAR check applies only from OFF | |
| Panel | the plan view in place of the radar tape | in place of the 1 g stop plot; the radar and V/S tapes stay. The vessel is drawn on the target's bearing at the master's distance to the aim; BESIDE's target is drawn 25 m beyond the aim on that line; TILT is drawn against 20° (the master's default; the frame does not carry the limit) | The tapes are still needed in the last 50 m; the frame carries a distance but no bearing |
| Information Displays | `TGT 120 m` on their LANDING console | the banner adds `TGT`, `TGT BESIDE`, `TGT WAIT` or `TGT OVER`; no distance | They still get 44 bytes (as §4.10); 1.31.0 and earlier read byte 3 whole as ENTRY, so 1.32.0 is needed with master 0.22.0 |
| TILT | the master's config | the config and `lp SET TILT 20` on the master's console (1–45°) | |

Bench checks: master README item 30, expansion README item 17.

---

## 11. E-38 TRANSFER (P35)

### 11.1 What it does

The middle of a rendezvous. With the planes matched (MATCH, §3), TRANSFER waits until the target is at the right angle ahead, then raises (or lowers) the orbit so that the vessel arrives at the target's orbit as the target does. The rest is the chain P35 already holds: KILL REL at the closest approach (§5), then APPR to HOLD AT.

### 11.2 The plan

- **The two orbits.** The vessel's from ORBIT_INFO. The target's from its state vector, as MATCH and the launch window work it (`computePlane`, §3, §9.2): `r_t = r + D·los`, `v_t = v − V·rel`, then its elements (a, e, the argument of periapsis and the true anomaly, in the vessel's plane).
- **The transfer** is a half-orbit from the burn point at radius `r1` to the opposite point at `r2`, the target orbit's radius there: semi-major axis `a_x = (r1 + r2) / 2`, time `T = π·√(a_x³ / μ)`.
- **The phase.** At the burn the target must be ahead by `θ = π − (the angle the target covers in T)`. The target's angle ahead now, `φ`, closes at the difference of the two angular rates, so the burn is at the first time `t_b` ahead where the angle ahead is θ.
- **Elliptic orbits.** Neither orbit has to be circular: the master propagates both by Kepler's equation and solves for `t_b` by iteration (r1 at the burn, r2 at the arrival point, the target's angle covered in T, then again), three passes being enough for the near-circular orbits a rendezvous starts from. It is the same Kepler step as PHASE (§9.8).
- **The burn** is prograde (r2 > r1) or retrograde, sized by vis-viva at r1 as `bpPlanApsis` sizes its burns, and the executor's usual live cut: it ends when the **opposite apsis** reaches r2 (the AP or PE mode's cut, the apsis being the one the transfer raises or lowers).
- **The closest approach** after the burn: both orbits propagated over the transfer's last quarter in 200 steps, the least distance and its time. Shown before the burn (as planned) and after it (as flown).

### 11.3 Refusals and warnings

- **NO TARGET**, **TGT SOI** (the target not in the same sphere of influence): refused, as MATCH.
- **Planes.** The plan assumes one plane. Over **0.5°** of relative inclination the row reads `MATCH FIRST` in amber and arming takes a **second PRO** (the pattern of FAR and NO PASS); over **5°** it is refused (`MATCH FIRST`), since the transfer cannot meet the target at all.
- **Close orbits.** When the two orbits are within 1 % in radius, the phase closes so slowly that the wait runs to weeks: the row shows the wait in days (`T-12d 03:10`), and the crew can lower or raise the orbit first. A phasing option is left for later (owner, 2026-12-28).
- **Hyperbolic** either orbit: refused (`NO ORBIT`).

### 11.4 Waiting, the burn and after

As every burn on P30 and P35: PLANNED shows the time to the burn, the ΔV and the planned closest approach; EXEC aligns; with WARP on, a second EXEC warps to the burn (the executor's own lead); the burn; DONE shows the closest approach as flown (`CA 840 m  T-31:12`).

The plan is remade while PLANNED and ALIGN, as the others: a move of more than 5 s or 10 % returns to PLANNED with `RE-PLANNED`.

**After DONE**, KILL REL is armed automatically, with the highlight on EXEC (owner, 2026-12-28): the transfer has no other sensible next step, and EXEC keeps the crew's go-ahead. (KILL REL itself still ends at DONE, §5.7.)

### 11.5 The row, the panel and the frames

P35 N03, `LATER` until now:

| Row | Name | Kind | State | Value |
|---|---|---|---|---|
| N03 | TRANSFER | *arm*: PRO arms and moves the highlight to EXEC; a second PRO over 0.5° (§11.3) | ARMED / SAFE / MATCH FIRST (amber) | Before the burn the time and the planned closest approach, `T-24:10  CA 1.2 km`; after it the closest approach as flown |

**Panel.** P35 draws the two orbits from above, the vessel's and the target's, with the burn point, the transfer half-ellipse (yellow, as the other planned tracks), the arrival point and the target's position at arrival; the phase angle now against the one wanted in a window.

**Frames.**

- Orbital frame `0xA8` byte 2 **mode 8 = TRANSFER**; floats [5] to [8] as every burn; byte 6 bit 0 raising (0) or lowering (1), bit 1 MATCH FIRST.
- The frame grows 52 → **60** bytes: float [11] the closest approach (m), [12] the time to it (s). Both are used by KILL REL as well, which can show the transfer's closest approach before its own plan takes over. Within the Information Displays' 64 bytes; their ORBITAL AP console banner reads `TRANSFER` (Information Display 1.30.0).
- Opcode **`0x62` `ARM_TRANSFER`**: 0 disarm, 1 arm, 2 arm with MATCH FIRST confirmed; the expansion's, next to 0x61 (the consoles get no TRANSFER button). The master refuses 1 over 0.5°.
- Reasons **`MATCH FIRST`**, **`NO ORBIT`**; `NO TARGET`, `TGT SOI`, `RE-PLANNED` as now.

### 11.6 Checks

Master selftest: the target's elements from its state vector against known orbits; the Hohmann time and phase on circular orbits against the closed form; the iteration on elliptic ones, checked by propagating both to the arrival; raising and lowering; the cut on the opposite apsis; the closest approach search; MATCH FIRST's warning and refusal; TGT SOI, NO ORBIT; the wait shown in days; re-planning. Expansion selftest: N03's states, the value before and after the burn, the 60-byte frame.

### 11.7 The owner's answers (2026-12-28)

1. **After the transfer:** KILL REL is armed automatically at DONE, the highlight on EXEC (§11.4).
2. **Long waits:** the wait shown only; a phasing burn may come later (§11.3).
3. **A correction on the way:** none; a miss is KILL REL's to take out (§11.4).

---

## 12. E-40 EVENT SEQUENCER (P03)

### 12.1 What it does

A list of rules for one craft, each **when** a condition **then** an action, each firing once when its condition first holds while the list is armed. It does the small jobs that otherwise need a special mode or a hand at the right second: drop the fairings at 55 km, extend the antennas once in orbit, lights on below 2 km, stage the drop tanks when they run dry, stop the warp at 5 km before a landing.

It **runs on the master** (spec §4.6), so it works whatever page the expansion shows; the expansion edits and stores the lists and shows them.

### 12.2 A rule

| Part | Choices |
|---|---|
| **WHEN** (the trigger) | ALT (sea level), RADAR, SRF SPD, ORB SPD, V/S, Ap, Pe, T-Ap, T-Pe, T-NODE, LF STAGE %, OX STAGE %, SF STAGE %, LF TOTAL %, MONO %, EC % (electric charge), Q (dynamic pressure), MACH, SITUATION, ATMO (in or out), SOI (any change) |
| **IS** (the comparison) | ABOVE, BELOW, RISES THRU, FALLS THRU (a crossing: the value was on the other side at the last sample), for SITUATION: BECOMES (LANDED, SPLASHED, FLYING, SUB-ORBIT, ORBIT, ESCAPE); for ATMO: ENTERS or LEAVES; for SOI: CHANGES |
| **VALUE** | A number in the trigger's unit (m, m/s, s, %, kPa) |
| **THEN** (the action) | CAG 1–10 (custom action group, toggled), STAGE, GEAR, LIGHTS, BRAKES (on or off), RCS (on or off), SAS (on or off), SAS MODE (a mode), THROTTLE (a %), STOP WARP, and AUTOPILOT: arm or engage one mode (CIRC, AUTO CHUTE, AUTO GEAR, HOVR, DESC) |
| **WITH** | The action's argument: the group number, on or off, the SAS mode, the %, the mode |
| **AFTER** | An optional delay, 0 to 60 s, from the condition holding to the action (a staging pause, say) |

**Firing.** A rule is checked every 100 ms while the list is armed and its trigger's data is fresh. ABOVE and BELOW fire as soon as the condition holds, even at once on arming (so "LIGHTS on BELOW 2 km" fires straight away if already below); the crossings need the value seen on both sides. Each rule fires **once**, then shows FIRED.

**Order.** Rules are independent: two may fire in the same 100 ms, in list order. A rule can also be made to wait for the one above it (**THEN NEXT**, the rule's chain flag): it is not checked until the rule above has fired, so a list can be a sequence (stage, 2 s, then CAG 3).

**The missing mission clock.** Simpit sends no mission time, and the master's own clock is wrong under warp, so the spec's mission-clock trigger is left out; T-Ap, T-Pe and T-NODE cover the timed cases that matter.

### 12.3 Safety

- **ABORT is never an action.** The abort action group, the ABORT button's job, is not on the THEN list at all.
- **The panel's rules hold.** STAGE and THROTTLE obey ENGINE SAFE (refused at SAFE, the rule showing BLOCKED and staying armed, so it fires when ENGINE goes to ARM if the condition still holds). AUTOPILOT actions obey A/P at ENAB and the arbiter, as a PRO on the page would. GEAR, BRAKES and LIGHTS take the SWITCH ERR exceptions their autopilot actions use (the gear's of §4.3).
- **Disarm.** The list disarms on a vessel change, a scene change, A/P INHIB, the crew's DISARM, and when every rule has fired (`DONE`).
- **Throttle** is set once, not held: the throttle owner (the crew or an autopilot) has it the next moment. A THROTTLE rule while an autopilot owns the throttle is refused (`BLOCKED`, `OTHER AP`).
- **Shown.** A firing lights the expansion's banner for 3 s (`SEQ 4: CAG 3`), even on another page, and the master logs it.

### 12.4 P03 SEQUENCER

A page beside P01 CHECKLIST and P02 RECORDER. Two views (PAGE):

**The list** (eleven rows): N01 to N10 the rules, `ALT RISES 55.0 km → CAG 3` and their state (ARMED, WAIT for a chained rule, FIRED, BLOCKED, OFF for a rule switched off), and **N11 ARM** (PRO arms or disarms the list; its value the count fired, `4 / 7`). PRO on a rule row switches that rule off or on, so one rule can be skipped for one flight. Ten rules a list.

**The rule** (ENTR on a rule row opens it, PAGE returns): its parts as rows, N01 WHEN, N02 IS, N03 VALUE, N04 THEN, N05 WITH, N06 AFTER, N07 THEN NEXT, and N08 DELETE (PRO twice). The encoder steps a list part (WHEN, IS, THEN, WITH) through its choices, as WIN AT steps; VALUE and AFTER take digits as any value row. A part that does not fit the others (a % on ALT) is refused with OPR ERR. A list cannot be changed while it is armed (OPR ERR): disarm first.

**Storage.** One list **per craft**, by the vessel's name, on the expansion's SD card as the checklists' N/A records are (`cl_store.cpp`): `SEQ` files, a record of ten rules of 12 bytes, a name and a checksum. A craft with no list gets an empty one. One list per craft (owner, 2026-12-28): a mission's phases are separated by the triggers themselves.

### 12.5 Arming: to the master

PRO on N11 sends the list, then arms it:

- **`0x63` `SEQ_CLEAR`**; then per rule **`0x64` `SEQ_RULE_A`** (payload: the index, the trigger, the comparison with the chain flag in its top bit, the action) and **`0x65` `SEQ_RULE_B`** (the value, float) and **`0x66` `SEQ_RULE_C`** (the argument, the delay in s, two reserved); then **`0x67` `SEQ_ARM`** (payload: the count of rules and a checksum of all of them; 0 disarms). The master refuses SEQ_ARM if the checksum does not match what it received (`SEQ ERROR`), so a lost command cannot arm a wrong list.
- The master reads the expansion at once while commands wait (every 10 ms, `EXT_INT_READ_MS`), so thirty-one commands take about half a second; the row reads `LOADING` until the master's frame shows the list armed.
- **On the master** a new module, `sequencer.cpp`, holds the list in RAM (ten rules of 12 bytes) and runs it in the autopilots' loop. Its actions go through the calls the panel and autopilots use already (`kspCag`, `kspActionGroup`, the staging path, `thrSet…`, the arbiter's engage calls), so every rule above holds by construction.
- **Resources.** The master does not take Simpit's resource channels now. While an armed list has a resource trigger it registers the channel it needs (LF_STAGE_MESSAGE and the like), and deregisters it at disarm, so the link carries nothing extra otherwise.

### 12.6 The master's frame and the displays

- **`0xA0` SEQUENCER frame** (sync free), master to the expansion every 100 ms while a list is armed or P03 is shown, 8 bytes: sync, flags (bit 0 armed, bit 1 DONE, bit 2 SEQ ERROR), the count, the fired mask (2 bytes, one bit a rule), the blocked mask (2 bytes), the rule that fired last.
- **The summary** `0xAA` is full; the Information Displays show nothing of the sequencer. The banner on the expansion is the crew's notice of a firing.
- Reasons **`SEQ ERROR`**, **`BLOCKED`** (a rule's state, not a disconnect).

### 12.7 Checks

Master selftest: every trigger against its telemetry, ABOVE and BELOW firing at once, the crossings needing both sides, SITUATION, ATMO and SOI; the delay; the chain; once only; every action through its existing call; ENGINE SAFE blocking STAGE and THROTTLE and the rule firing later at ARM; A/P INHIB, vessel change and scene change disarming; DONE; the checksum refusing a list with a lost rule; the resource channels registered and released. Expansion selftest: P03's two views, the parts' choices and refusals, editing refused while armed, the SD record written and read back per vessel, the upload commands and LOADING, the banner on another page.

### 12.8 The owner's answers (2026-12-28)

1. **Lists per craft:** one list per craft, by the vessel's name (§12.4).
2. **Rules:** ten a list, one view with ARM (§12.4).
3. **Arming:** only on PRO; the list never arms itself (§12.3).

### 12.9 As built (master 0.26.0, expansion 0.19.0)

Built as designed, with these differences:

| Design | As built | Why |
|---|---|---|
| Opcodes `0x63`–`0x67` | **`0x78` SEQ_CLEAR, `0x79` SEQ_RULE_A, `0x7A` SEQ_RULE_B, `0x7B` SEQ_RULE_C, `0x7C` SEQ_ARM** | 0x63–0x67 were taken by WARP_TO, CAMERA, ACTION_GROUP, KEY and FINISH (E-48) |
| SEQ_RULE_A's payload | `index \| trigger << 4 \| comparison byte << 9 \| action << 17` (exact in a float); the comparison byte's bits 0–3 the comparison, bit 6 the rule switched OFF, bit 7 THEN NEXT. RULE_B (the value) and RULE_C (`argument \| delay << 8`) go to the rule the last RULE_A named | A float payload holds 24 bits exactly |
| "A checksum" | Fletcher-16 over the rules as 12-byte records (trigger, comparison byte, action, argument, delay, three zero, the value as a little-endian float); SEQ_ARM's payload `count \| checksum << 4` | One sum both sides compute; an OFF rule is sent (it keeps its place and number) |
| The frame, 8 bytes | **10 bytes**: the 8 designed, then the checksum the master holds (2 bytes); flags bit 3 **REFUSED** (armed under A/P INHIB). Sent every 100 ms while armed or P03 is shown, and for 2 s after any change | The expansion leaves LOADING only on a frame with its own checksum armed, so a stale frame cannot pass for the new list |
| PRO arms, PRO on a rule switches it off, ENTR opens a rule, PRO twice deletes | E-47 keying: ITEM 11 EXEC arms or disarms; EXEC on a rule row switches it off and on; PAGE (or softkey A, EDIT and LIST) opens the highlighted rule and returns; EXEC steps a list part; ITEM n +v EXEC sets VALUE, WITH and AFTER; DELETE asks `DELETE RULE n?  PRO`. EXEC on the first empty row makes a new rule (ALT ABOVE 0, CAG 1) and opens it | The keying the expansion took after this design (E-47) |
| OPR ERR for a part that does not fit | No refusal needed: stepping WHEN keeps IS and VALUE valid for the new source (SITUATION starts at ORBIT); WITH out of range is ERR; THEN NEXT on rule 1 is ERR | The choices are lists, so a bad pair cannot be keyed |
| `SEQ` files with ten 12-byte rules | `/SEQ/<FNV-1a of the vessel's name>.SEQ`: `KCSQ`, layout 1, the name (32 bytes, to tell a hash collision), the count, the 12-byte records, an XOR; saved 2 s after a change; an empty list deletes the file | The name may hold characters a FAT name cannot |
| AUTOPILOT: CIRC, AUTO CHUTE, AUTO GEAR, HOVR, DESC | WITH 1 CIRC AP, 2 CIRC PE, 3 AUTO CHUTE, 4 AUTO GEAR, 5 HOVR, 6 DESC: through the verbs' idle-engage path (0x45, 0x54, 0x55, 0x51, 0x50) after A/P ENAB and the throttle checks | The arbiter's own checks hold by construction |
| SWITCH ERR exceptions for GEAR, BRAKES, LIGHTS | GEAR through the gear autopilot's own path; LIGHTS, BRAKES, RCS, SAS with the master's switch-error suppression (`SUPP_SEQ`) on that switch until it agrees | The crew's switch is left where it was; the light shows the mismatch once they look |
| Fresh data | Each source's last sample within 3 s (Q from the air density and surface speed, 0.5 ρ v²); a stale source neither fires nor crosses. A BLOCKED rule is retried every second; ABOVE or BELOW no longer holding clears a waiting delay | A gap in the link cannot fire a crossing |
| The master's log | `SEQ n: action` to KSP's screen (Simpit's print) and the console's `seq` (the list and its state) | |

---

## 13. As Built: the Rendezvous Group (2026-12-28)

CIRC (§2), MATCH PLANE (§3), KILL REL (§5) and TRANSFER (§11) are built in master 0.18.0, expansion 0.10.0 and Information Display 1.30.0, as designed except for the points below. The closed-loop checks run in the master's host build (`tools/tests/test_stage10.cpp`, a two-body orbit simulation); the expansion's rows and panels in its selftest.

| Where | As designed | As built | Why |
|---|---|---|---|
| Orbital frame `0xA8` | 52 bytes until TRANSFER, then 60 | 60 bytes to the expansion; the first 52 to Information Display 2, which reads either length | One packer; the displays never need the closest approach |
| Byte 6, KILL | not set out | bit 1 FAR, bit 2 KILL NOW (inside the window), bit 3 on RCS | The row's state and the panel's STOP point |
| Byte 7 | reserved | bit 0: KILL REL armed by TRANSFER at its DONE | The expansion moves P35's highlight to EXEC for it |
| KILL REL re-plan | the closest approach followed throughout | re-planned only on a jump in the predicted time within 1 s of the last plan; otherwise the plan stands | Keeps the ignition time steady from frame to frame |
| TRANSFER / KILL time check | not set out | a predicted time off by more than 10 % of the time to ignition re-plans (`REPLANNED`) | The plan is kept while the prediction agrees with it |
| `TOO CLOSE` | at arming | in every executing phase, not only at arming | A target that drifts within HOLD AT before ignition |
| A plan dropped in PLANNED | silently | with its reason (`NO TARGET`, `TGT SOI`, `NO ORBIT`) | The row says why it went SAFE |
| TRANSFER over 5° | the master refuses | the expansion refuses it too (`OPR ERR`, `MATCH FIRST`) and sends nothing; the master's own refusal stays | No round trip for a refusal the expansion can see |
| Safe heights (CIRC Pe, the plan colours) | the body's | the expansion's own table in Simpit's body order, checked against `body_params` at build | The master's table is not sent |

Reasons 25–32, as built: `TOO CLOSE`, `TGT SOI`, `ALIGNED`, `FAR`, `MATCH FIRST`, `NO ORBIT`, `NO Ap`, `Pe IN ATMOSPHERE`.

Bench checks: master README item 26, expansion README item 12.
