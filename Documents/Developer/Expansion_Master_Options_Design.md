![Kerbal Controller Mk1](../Graphics/Social/README_Banner_1280x320.png)

# KCMk1 Expansion Module: Engine-Fail Restart, DAP Sets and Attitude Hold

**Version:** 0.2 (built)  
**Date:** 2026-12-29  
**Open item:** expansion spec E-48 (task #28)  
**Replaces:** the verbs V97, V46 / V48 and V49 of `Expansion_Verbs.md` §4.2, never built  
**Status:** The owner accepted the six recommendations of §6 (2026-12-29). Built in master 0.20.0 and expansion 0.13.0; §7 lists where the build differs from the text.

---

## 1. Summary

Three master options from the verbs design were never built: the engine-fail restart (V97), two sets of autopilot limits (V46 select, V48 load) and a hold of a typed attitude (V49). The 0.12.0 interface gives each a home that follows its rules (`Expansion_Interface_Design.md` §3): what flies the vessel is an OPS program, a SPEC page only shows and sets, and a question is a request answered with PRO.

| Verb | New home | Kind | Why there |
|---|---|---|---|
| **V97** engine-fail restart | A **request** on the message line: `ENG FAIL  PRO stage + finish` | Request (§3.6) | It answers one event, a burn that stopped short. Nothing to keep on a page |
| **V46 / V48** DAP A / B | **SPEC 25 DAP**: two columns of four limits, and the set in use | SPEC | Settings, like the Shuttle's DAP CONFIG; nothing on it flies |
| **V49** attitude hold | **OPS 31 POINTING**: pitch, heading and roll, and HOLD | OPS program | It flies the vessel, so it is an autopilot page with its own status frame |

All three need master work (§5); the expansion side is two new pages and one request. Nothing changes for Information Display 2.

---

## 2. V97: Engine-Fail Restart

### 2.1 Today

With AUTO STAGE off, a burn on OPS 30 or 35 stops when the stage runs dry: the master aborts with reason **FUEL** once the stage's ΔV estimate is below 5 m/s with more than 5 m/s to go (`burn_autopilot.cpp`). The pilot then stages by hand and arms the mode again, which re-plans from the orbit as it now is. A flameout with fuel left (an engine off, a ullage failure, a flamed-out air-breather) is not caught: the burn throttles on with no thrust until the timeout.

### 2.2 The request

When a burn aborts on **FUEL** or the new reason **ENG** (§2.3), the master offers a restart, and the expansion shows it on the message line, on any page, with PRO flashing:

| Request | Message line | PRO | RESUME |
|---|---|---|---|
| A burn stopped short | `ENG FAIL  PRO stage + finish` | Sends **0x67 FINISH**: the master stages once and finishes the burn (below) | Leaves it aborted, as today |

**What FINISH does on the master:**

1. Checks that the burn's mode still has a target (a node, a target, an orbit), that A/P INHIB is off and the ENGINE is ARMED; otherwise refused with that reason.
2. Stages once (as the STAGE button), holds the throttle at zero for 1 s, then waits up to 5 s for thrust (§2.3's measure). No thrust: aborted again with **ENG**, and no second offer (one stage per FINISH).
3. Re-plans the same mode from the orbit as it now is, as arming again does: Ap, Pe, INC, CIRC and MATCH give the ΔV still needed; NODE takes the node's remaining ΔV from KSP; KILL REL takes the relative velocity now; TRANSFER re-plans its burn.
4. If the new plan's ignition is due (within the alignment lead), the burn goes on at once. If not (a TRANSFER that has moved to a later orbit, say), the mode is left **armed** and EXEC goes on as usual, and the message line says `FINISH ARMED`.

The offer lapses after 120 s, when another burn is armed, or when the vessel leaves orbit or the SOI; it is offered once per abort. MSG RESET clears the message but not the offer while it lasts; RESUME declines it.

**Without the expansion,** nothing changes: the FUEL abort shows on Information Display 2 as now.

### 2.3 Flameout: the reason ENG

During a burn at more than 50 % throttle, if the measured acceleration (`aeAccel`, source MEAS) stays below 20 % of the planned acceleration for 2 s, the master aborts with **ENG** (a new reason, shown as `ENG` like `FUEL`). With AUTO STAGE on, the stager is tried first, as now; ENG only follows if staging does not bring thrust back.

---

## 3. V46 / V48: SPEC 25 DAP

### 3.1 What a set holds

A **DAP set** is the limits every autopilot of the master uses. The master keeps two, **A** and **B**, in EEPROM, and flies with one at a time. Set A's defaults are today's values, so a controller that never opens SPEC 25 flies exactly as now.

| Limit | What it limits | Range | A default | B default |
|---|---|---|---|---|
| **AUTH** | Control authority: every attitude loop's stick limit, as a share of its own default (ascent, landing, aircraft, KILL REL, POINTING) | 10 – 100 % | 100 | 40 |
| **RATE** | Slew rate: how fast POINTING moves its target from the present attitude to the one keyed (§4.3) | 0.5 – 20 °/s | 10 | 2 |
| **MAX-G** | The ascent's acceleration cap (today OPS 11 ITEM 6) | 0 – 20 g (0 = off) | Today's setting | 3.0 |
| **BANK** | The aircraft's bank limit in HDG and NAV (today fixed at 30°) | 5 – 60 ° | 30 | 15 |

Set B is the gentle set: for docking, for large or flexible craft, and for passengers. The rates and deadbands of the Shuttle's DAP have no exact match here: the master's attitude loops have no rate limit, so AUTH stands for them; RATE is POINTING's own.

**MAX-G** moves into the sets: OPS 11 ITEM 6 shows and sets the **set in use**, so keying it there or on SPEC 25 is the same thing.

### 3.2 The page

```
SPEC 25  DAP                                IN USE  A
              SET A          SET B
IN USE     1  [A]               B
AUTH       2  100 %       6  40 %
RATE       3  10.0 °/s    7  2.0 °/s
MAX-G      4  0.0 g       8  3.0 g
BANK       5  30 °        9  15 °
```
Each limit is two rows, one per set (the ITEM number beside each value), so `ITEM n +v EXEC` keys any value the usual way:

| ITEM | Name | Kind | Range | Dec. | Step | EXEC / SET |
|:-:|---|---|---|:-:|---|---|
| 1 | IN USE | Toggle | A / B | — | — | 0x68 (0 A, 1 B) / — |
| 2 | AUTH A | Setting | 10 – 100 % | 0 | 5 | — / 0x70 |
| 3 | RATE A | Setting | 0.5 – 20 °/s | 1 | 0.5 | — / 0x71 |
| 4 | MAX-G A | Setting | 0 – 20 g | 1 | 0.1 | — / 0x72 |
| 5 | BANK A | Setting | 5 – 60 ° | 0 | 1 | — / 0x73 |
| 6 | AUTH B | Setting | as 2 | | | — / 0x74 |
| 7 | RATE B | Setting | as 3 | | | — / 0x75 |
| 8 | MAX-G B | Setting | as 4 | | | — / 0x76 |
| 9 | BANK B | Setting | as 5 | | | — / 0x77 |

The body draws them as the sketch: a column per set, the set in use in green. The status strip shows `DAP B` while B is in use (nothing while A is: the default needs no note). A change takes effect at once, in flight too, and is saved to EEPROM 2 s after the last one.

**Softkey C on SPEC 25** reads `A <> B` (as built: the screen's font has no ⇄), so the set can be changed without the ITEM.

---

## 4. V49: OPS 31 POINTING

### 4.1 What it flies

POINTING holds the vessel at a pitch, heading and roll on the navball, with SAS off and the master's own attitude loop, the one KILL REL uses (`attSteerRocket`). It is the Shuttle's universal pointing in the one frame the master has: the navball's surface frame (Simpit gives no inertial attitude). Holding a fixed pitch and heading in orbit therefore keeps the vessel fixed **to the horizon** (local vertical, local horizontal), turning once an orbit: right for a vessel pointed at the ground, a solar panel turned to the side, or a docking port held level.

It takes the attitude like any autopilot: engaging it disconnects the one that had the attitude (reason OTHER AP), and an armed burn's EXEC takes it back. It needs no throttle, so the ENGINE switch does not matter; A/P INHIB refuses it and the A/P disconnect drops it, as every mode.

### 4.2 The page

| ITEM | Name | Kind | Range | Units | Dec. | Signed | Step | EXEC / SET |
|:-:|---|---|---|---|:-:|:-:|---|---|
| 1 | HOLD | Mode | — (shows the error from the target, the largest axis) | — | — | — | — | 0x6A (1 on, 0 off) / — |
| 2 | PITCH | Setting | −90 – 90 | ° | 1 | yes | 1 | — / 0x6B |
| 3 | HDG | Setting | 0 – 359 | ° | 0 | — | 1 | — / 0x6C |
| 4 | ROLL | Setting | −180 – 180, or FREE | ° | 0 | yes | 5 | — / 0x6D (1e9 = FREE, roll not held) |
| 5 | NOW | Action | — | — | — | — | — | 0x6E: PITCH, HDG and ROLL take the present attitude |
| 6 | DAP | Toggle | A / B | — | — | — | — | 0x68, as SPEC 25 ITEM 1 |

`ITEM 2 +10 +90 +0 EXEC` keys a whole attitude in one entry (chaining, §3.4 of the interface design). Changing a setting while HOLD is on moves the target at once; the vessel turns at the DAP's RATE. HDG wraps on the encoder. ROLL steps through FREE below −180 (as built: EXEC on ROLL frees it, and again holds 0; §7).

**Softkeys:** A NOW (the live attitude beside each target), B PANEL (the instrument panel), C `SPEC 25` (the DAP). The right side draws a small navball sketch: the target marker and the vessel's nose, as the KILL REL graphic of OPS 35.

### 4.3 The slew

On HOLD, and on each change, the master does not step the target: it moves the commanded attitude from where it is to the new target along the shortest way, at the DAP's RATE (great circle for pitch and heading, roll on its own), and the attitude loop follows the moving command with the DAP's AUTH. A slew larger than 90° is done at RATE too; nothing faster is offered.

---

## 5. What Each Firmware Needs

### 5.1 Master

| Item | Work |
|---|---|
| V97 | `bpFinish()`: offer, stage, wait for thrust, re-plan, burn or arm (§2.2); the ENG reason and its check (§2.3); opcode 0x67 |
| DAP | Two sets in EEPROM (its own block, beside the INT map), the set in use, `dapAuth()`, `dapRate()`, `dapMaxG()`, `dapBank()` read by the autopilots in place of their fixed values; opcodes 0x68, 0x70–0x77; console `dap` |
| POINTING | A new module (`point_autopilot.*`), an arbiter owner `AP_OWNER_POINT`, the slew and the loop; opcodes 0x6A–0x6E; console `point` |
| Frame | A new **0xB6** frame to the expansion every 100 ms (§5.3) |
| Summary | POINT among the engaged modes of the 9-byte summary, so the Information Displays' status lines can name it (bit to be given in the I2C spec) |

### 5.2 Expansion

OPS 31 and SPEC 25 as pages (rows, softkeys, the POINTING graphic), the ENG FAIL request, the status strip's `DAP B` and `POINT`, the index rows (OPS 31, SPEC 25).

### 5.3 The 0xB6 frame (master → expansion)

| Byte | Field |
|---|---|
| 0 | Sync **0xB6** |
| 1 | Bit 0 DAP B in use; bit 1 POINT engaged; bit 2 ROLL FREE; bit 3 FINISH offered; bit 4 FINISH armed |
| 2 | POINT reason (as the other autopilots' reasons), and its age in byte 3 |
| 4–15 | POINT targets: pitch, heading, roll (3 floats) |
| 16–19 | POINT error, degrees (float) |
| 20–35 | Set A: AUTH, RATE, MAX-G, BANK (4 floats) |
| 36–51 | Set B, likewise |

52 bytes every 100 ms: at 400 kHz, about 1.4 ms of the EXT bus.

### 5.4 Opcodes (expansion → master)

| Op | Command | Payload |
|---|---|---|
| 0x67 | FINISH | 0 |
| 0x68 | DAP_SELECT | 0 A, 1 B |
| 0x6A | POINT | 1 engage, 0 disengage |
| 0x6B, 0x6C, 0x6D | POINT_PITCH, _HDG, _ROLL | Degrees; ROLL 1e9 = FREE |
| 0x6E | POINT_NOW | 0 |
| 0x70–0x73 | DAP_A_AUTH, _RATE, _MAXG, _BANK | The value |
| 0x74–0x77 | DAP_B_AUTH, _RATE, _MAXG, _BANK | The value |

Information Display 2 does not send them; the master accepts them only from the expansion.

---

## 6. Questions for the Owner

1. **Homes.** V97 as a request, the DAP as SPEC 25, attitude hold as OPS 31 POINTING (§1). Recommended as written.
2. **V97 scope.** FINISH stages once and finishes, or arms if the re-plan moves the burn (§2.2). Recommended. The alternative is to offer FINISH only for NODE, Ap, Pe, INC and CIRC, and leave MATCH, TRANSFER and KILL REL to arming again by hand.
3. **The ENG flameout check** (§2.3): build it with V97 (recommended), or keep FUEL only.
4. **What a DAP set holds** (§3.1): AUTH, RATE, MAX-G and BANK, with MAX-G moving into the sets. Recommended. Others are possible (the burn's throttle floor, the landing's MARGIN, the rover's ROLL limit), but they belong to one autopilot and are better left on its page.
5. **Set B's defaults** (40 %, 2 °/s, 3 g, 15°).
6. **POINTING's frame.** The navball's surface frame only, so a held attitude turns with the horizon in orbit (§4.1). An inertial hold would need the master to integrate the orbit's rotation; not recommended now.

**Answers (owner, 2026-12-29):** all six as recommended.

## 7. As Built

Master 0.20.0 and expansion 0.13.0 follow this design but for these points:

1. **After FINISH stages, no separate 5 s wait for thrust** (§2.2 step 2). The restarted burn runs under the ENG check of §2.3 like any other, so a stage with no thrust aborts it again with ENG 2 s into the burn; FINISH is not offered a second time.
2. **The ENG check needs fresh felt acceleration**: a `G_FORCE` reading within the last second. Without one (an older Simpit, or none yet), the check does nothing and only FUEL applies. It is off in the atmosphere, below half throttle, and for the first 2 s.
3. **A restart that is due at once stays due.** When the re-plan puts ignition at or before now, the master keeps the burn due through ALIGN (a latch), so the restart does not cross the apsis and roll to the next orbit as a REPLAN. When ignition is later than the alignment lead, the burn is armed and the expansion shows `FINISH ARMED`.
4. **ROLL FREE** is EXEC on OPS 31's ROLL row (FREE, then 0 again), not a step of the encoder past −180; the row shows `FREE`.
5. **SPEC 25's softkey C** reads `A <> B`.
6. **Either answer to ENG FAIL holds until the offer goes**: PRO or RESUME, the request is not raised again for the same offer.
7. **POINTING** reports its error as the larger of the nose's and the roll's; the 0xB6 reason age is in seconds.

---

## Revision History

| Version | Date | Changes |
|---|---|---|
| 0.2 | 2026-12-29 | The owner accepted §6's recommendations; built in master 0.20.0 and expansion 0.13.0; §7 As Built |
| 0.1 | 2026-12-29 | First draft for the owner's review: V97 as the ENG FAIL request and FINISH (0x67), with the new reason ENG; V46 / V48 as SPEC 25 DAP with two sets of AUTH, RATE, MAX-G and BANK; V49 as OPS 31 POINTING; the 0xB6 frame and opcodes 0x67–0x6E, 0x70–0x77 |
