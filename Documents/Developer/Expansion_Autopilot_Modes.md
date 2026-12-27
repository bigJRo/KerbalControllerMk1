# Kerbal Controller Mk1 — Expansion Autopilot Modes (Design)

**Document:** design for expansion spec items E-31 to E-40 (spec §4.6)  
**Version:** 0.1 (E-33 CIRC, for review)  
**Date:** 2026-12-27  
**Status:** Design. Nothing is built. The modes are designed one at a time, in the order the owner chose (2026-12-27: "work down the list"), smallest first:

| Order | Item | Mode | Page | Section |
|:-:|---|---|:-:|---|
| 1 | E-33 | CIRC | P30 | §2, this version |
| 2 | E-31 | MATCH PLANE | P30 | to come |
| 3 | E-39 | Auto-chute, auto-gear | P63 | to come |
| 4 | E-32 | KILL REL | P30 | to come |
| 5 | E-35 | TOGA / TAKEOFF | P81 | to come |
| 6 | E-34 | LAND (aircraft) | P81 | to come |
| 7 | E-37 | Launch window | P11 | to come |
| 8 | E-36 | TGT (landing) | P63 | to come |
| 9 | E-38 | Rendezvous TRANSFER | P30 | to come |
| 10 | E-40 | Event sequencer | new page | to come |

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

| Orbit | Burns at | Direction | Why |
|---|---|---|---|
| Closed, Pe above the safe height | The **next** apsis in time | Prograde at Ap (raises Pe), retrograde at Pe (lowers Ap) | The usual case: the sooner burn |
| Closed, Pe below the safe height (sub-orbital, or into the atmosphere) | **Ap** | Prograde | Lowering Ap to a Pe in the ground or the air would be wrong. After a manual ascent this is the case |
| Hyperbolic (no Ap: e ≥ 1, after an SOI arrival) | **Pe** | Retrograde | A capture straight into a circular orbit |
| Pe already past | Refused (`REFUSED`) | — | As the Ap and Pe burns are now |

The **safe height** is the top of the atmosphere, or 5 km above the surface for an airless body (the body table, `body_params.h`).

The circle's altitude is the burn apsis's altitude as it is when the plan is made: **no setpoint**. A circle at another altitude is what the Ap and Pe rows already do.

### 2.3 The plan and the cut

A new planner beside the four of Mission_Autopilot.md §7.1, `BP_MODE_CIRC`:

- **Plan.** With r the radius of the burn apsis, the speed there is from vis-viva, `v = √(μ(2/r − 1/a))` (a is negative for a hyperbola, so the same formula serves), and the circular speed is `v_c = √(μ/r)`. ΔV = `v_c − v`: positive at Ap (prograde), negative at Pe (retrograde). Ignition at the apsis less half the burn time; warp to the apsis instant (`TIMEWARP_TO_APOAPSIS` / `_PERIAPSIS`) with the usual lead. Refused under 0.5 m/s ("already circular").
- **Remaining ΔV for the cut.** Not the apsis error the Ap and Pe burns use: as the orbit passes through circular, Ap and Pe swap ends and that error jumps. Instead, the horizontal speed against the circular speed at the present radius: `|√(μ/r) − v_h|`, with `v_h = √(v² − v_vert²)` from the orbital and vertical speeds Simpit already sends. It falls smoothly to zero at circular whichever apsis it is. The throttle law, the 0.2 m/s cut and the overshoot test are the executor's own (§7.1).
- **Re-plan.** As the other modes (§4.4): a move in the orbit past the thresholds re-plans, and the apsis's new altitude becomes the circle's.
- **DONE.** As the other burns. The banner on P30 adds the eccentricity reached: `DONE  e 0.0008`.

Everything else, ALIGN, WARP READY, auto-stage, the abort tests, is the executor's own and unchanged.

### 2.4 The expansion's P30

One new row, **N05 CIRC**, after INC, kind *arm* (as NODE, Ap, Pe and INC: PRO arms it and moves the highlight to EXEC, PRO again disarms). It takes no value. Arming any of NODE, Ap, Pe, INC or CIRC clears the others, as now.

| Row | Name | State | Value |
|---|---|---|---|
| N05 | CIRC | ARMED / SAFE | The circle's altitude and where it burns: `75,214 m AT Ap` |

APPR, HOLD AT, WARP, STAGE and EXEC move down one (EXEC becomes N10). The rows are reached with the encoder or NOUN, and arming moves the highlight to EXEC, so the number seldom matters; the manual's Table 10-6 changes with it.

**Panel.** The ORBIT panel already draws the planned orbit for AP and PE mode (Expansion_Page_Graphics.md, P30); with CIRC armed it draws the circle, dashed, at the burn apsis's altitude, with the burn point marked.

### 2.5 The I2C contract

| Change | Where |
|---|---|
| Opcode **`0x45` `ARM_CIRC`**, payload 1 arm / 0 disarm, master call `bpArm(BP_MODE_CIRC, on)` | Console command frame (I2C spec §15.5; Mission_Autopilot.md §8). 0x45 is free |
| Orbital frame `0xA8` byte 2 **mode 5 = CIRC** | Mission_Autopilot.md §8.1. No new bytes: the frame's length stays 52. The expansion works out the altitude it shows from its own Simpit data (the burn apsis) |

### 2.6 The Information Displays

The consoles gain no CIRC button (spec §4.6). Two places read the orbital frame's mode and must take mode 5:

- **ORBITAL AP console** (`Screen_ORBT_AP.ino`): the banner's mode name comes from a four-entry list indexed by the mode, so mode 5 would read past its end. It gains `CIRC`, and the four burn buttons show none armed.
- **ORB screen's planned orbit** (`Screen_ORB.ino`, 1.26.0): draws for modes 1 to 4 only; mode 5 adds the circle.

A patch version of the Information Display (1.29.2 or 1.30.0), display only.

### 2.7 Checks

Master selftest: the planner at Ap, at Pe, for a sub-orbital path (always Ap), for a hyperbola (Pe); refused when circular or the apsis is past; the cut through circular without a jump; re-plan. Expansion selftest: the row, the opcode, the echo with mode 5, the panel. Information Display selftest: mode 5 in the banner and on ORB.

### 2.8 Questions for the owner

1. **Which apsis (§2.2).** The rule picks it: the next one, Ap when sub-orbital, Pe when hyperbolic. Or a toggle on the row as well, **AT: NEXT / Ap / Pe**, to choose the other one by hand? The proposal is the rule alone.
2. **The row (§2.4).** N05, with EXEC moving to N10, keeps the burns together. Or at the end, N10, after EXEC, so no row moves?
3. **The Information Displays (§2.6).** The proposed display-only patch, so a CIRC armed from the expansion shows on the ORBITAL AP console and on ORB. Or leave them showing a blank mode name?
