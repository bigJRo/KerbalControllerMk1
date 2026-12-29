# Kerbal Controller Mk1 — Mission Autopilot (Orbital, Landing, Approach and Navigation Modes)

**Status:** Implemented on branch — design for review, code in review (see §12)
**Project:** Kerbal Controller Mk1
**Organization:** Jeb's Controller Works
**Author:** J. Rostoker
**Runs on:** Master controller (Teensy 4.1), `Software/KCMk1_Master` (ported from `Controller_Main`, now deleted)
**Controlled from:** Info Display 2 (I2C `0x13`), the autopilot console key
**Builds on:** `Hold_Mode_Autopilot.md` (implemented), `Ascent_Autopilot.md`, `Ascent_Autopilot_Interface.md`


> **Port to `KCMk1_Master` (2026-10-26).** The burn and landing autopilots, the arbiter and the stage helpers now run in `Software/KCMk1_Master` (`burn_autopilot.cpp`, `landing_autopilot.cpp`, `ap_arbiter.cpp`, `stage_helpers.cpp`; `Master_Firmware_Design.md` §11), with their control laws unchanged. **The global pilot-input rule (§7.7) is retired:** stick and lever input disconnect nothing. Engaged modes keep authority until the A/P disconnect (rotation stick button), A/P INHIB, a console's A/P OFF, ENGINE SAFE (throttle-using modes), a vessel switch, including going EVA, or scene change, or their own rules. The STICK / LEVER rows of §7.7 no longer apply; `A/P INHIB` (22), `ENG SAFE` (23) and `A/P DISC` (24) are new reasons. The approach hold's translation goes out on the master's translation channel.

---

## 1. Overview

This is the second tranche of autopilot functions: the ones that are realistic with the telemetry
KerbalSimpit actually provides and the machinery the branch already has (the shared attitude
controller, the throttle owner model, the console command channel). They were selected in two
tiers:

**Cheap — composition of what exists**

| Function | Console | What it reuses |
|----------|---------|----------------|
| Maneuver node executor | ORBITAL | Ascent coast + circularisation phases; stock SAS maneuver mode; warp-to |
| Apoapsis / periapsis burns to a target | ORBITAL | Same burn executor, vis-viva planning the circularisation screen already does |
| Re-entry attitude hold | LANDING | Hold autopilot's AOA mode with an orbital-retrograde reference plus roll hold |
| Descent-rate hold and hover | LANDING | The autothrottle loop with vertical speed / radar altitude as the controlled variable |
| Rover arrive-and-stop, follow | ROVER AP | Drive-to-target plus a speed schedule by distance |
| Auto-stage as a standalone option | ORBITAL, LANDING | The ascent module's stage-on-low-ΔV logic |

**Realistic — one new piece of work each**

| Function | Console | The new piece |
|----------|---------|---------------|
| Plane change to a target inclination | ORBITAL | Time-to-node from the orbital elements |
| Approach-rate hold for rendezvous | ORBITAL | Relative-velocity decomposition into along-line-of-sight and lateral, RCS translation |
| Aircraft approach to a targeted flag | AIRCRAFT AP | Lateral navigation to the target bearing and a glide-slope hold on the depression angle to it |
| Suicide-burn cue and auto-ignition | LANDING | An acceleration estimate from stage ΔV and burn time, refined by measured g during the burn |

Two consoles are added to the autopilot key — **ORBITAL AUTOPILOT** and **LANDING AUTOPILOT** —
and the AIRCRAFT AP and ROVER AP consoles gain one row each. Everything runs on the master; the
displays remain consoles. As before, the panel confirms only what the master echoes back.

### 1.1 Mode summary

| Console | Mode | Does | Actuators |
|---------|------|------|-----------|
| ORBITAL | **NODE** | Executes the next maneuver node: align, warp, burn, cut | SAS maneuver mode, throttle, warp-to, stage |
| ORBITAL | **Ap** | Burns at periapsis to put apoapsis at the setpoint | SAS prograde / retrograde, throttle, warp-to |
| ORBITAL | **Pe** | Burns at apoapsis to put periapsis at the setpoint | as Ap |
| ORBITAL | **INC** | Burns at the nearer node to reach the target inclination | SAS normal / anti-normal, throttle, warp-to |
| ORBITAL | **APPR** | Closes on the target at a commanded rate, nulls lateral relative velocity, holds at a distance | SAS target mode, RCS translation |
| ORBITAL | *WARP*, *STAGE* | Options: automatic warp to ignition; auto-stage during burns | warp-to, stage |
| LANDING | **DESC** | Holds a vertical speed with the throttle | throttle; SAS surface-retrograde, or the vertical hold (own attitude loop, SAS off) |
| LANDING | **HOVR** | Holds a radar altitude (cascaded through DESC) | as DESC |
| LANDING | **BRAKE** | Arms a suicide burn: fires at the computed ignition altitude, hands off to DESC | throttle, SAS retrograde |
| LANDING | **ENTRY** | Holds an angle of attack relative to orbital retrograde and a roll angle | attitude loop |
| AIRCRAFT AP | **NAV** | Lateral: banks to the bearing of the targeted flag | roll, cascaded through HDG |
| AIRCRAFT AP | **GS** | Pitch: holds the depression angle to the targeted flag | pitch, cascaded through V/S |
| ROVER AP | **TGT** (extended) | Drives to the target and stops at STOP distance | wheel throttle + steer, brakes |
| ROVER AP | **FOLLOW** | Holds range to a moving target | wheel throttle + steer |

Within a console the burn modes (NODE / AP / PE / INC) are exclusive and APPR is exclusive with
them; the landing modes DESC / HOVR / BRAKE are one group and ENTRY another. Across consoles there is
**one attitude owner and one throttle owner at a time** (§7.6): engaging a mode that needs either
takes it from whichever module has it. Rover modes are independent of all of this.

### 1.2 Files

| File | Role |
|------|------|
| `burn_autopilot.h/.cpp` | Burn executor (align → warp → burn → cut) and the three planners: node, apsis, plane change; approach-rate hold |
| `landing_autopilot.h/.cpp` | DESC / HOVR / BRAKE / ENTRY, acceleration estimate, ignition-altitude computation |
| `hold_autopilot.cpp` | NAV and GS added to the aircraft groups; FOLLOW and arrive-and-stop added to the rover modes |
| `stage_helpers.cpp` | The shared stage-on-low-ΔV helper and the acceleration estimate, used by ascent, burn and landing modules |
| `ap_arbiter.cpp` | Attitude and throttle ownership across ascent, hold, burn and landing modules |
| `infodisp_link.cpp` | Opcodes `0x14`–`0x16`, `0x38`–`0x3A`, `0x40`–`0x5E`; status frames `0xA8`, `0xA9`, summary `0xAA`; grown `0xA6`, `0xA7` |
| `autopilots.cpp` | Feeds the modules (MANEUVER and the rest), runs them, drop notices |
| `KCMk1_InfoDisp/Screen_ORBT_AP.ino`, `Screen_LNDG_AP.ino` | The two new consoles |
| `KCMk1_InfoDisp/Screen_ACFT_AP.ino`, `Screen_ROVR_AP.ino` | The added rows |
| `KCMk1_InfoDisp/I2CSlave.ino`, `AAA_Screens.ino`, `TouchEvents.ino`, `Demo.ino` | Frame dispatch by sync byte, five-console key ring, demo models |

---

## 2. Telemetry and outputs

| Channel | New on master? | Used for |
|---------|----------------|----------|
| `MANEUVER_MESSAGE` | **yes** | Time to node, node ΔV (live, so also the remaining ΔV during the burn), duration, node heading / pitch |
| `ORBIT_MESSAGE` | no | Eccentricity, semi-major axis, inclination, argument of periapsis, true anomaly, period → apsis and plane-change planning, node timing |
| `APSIDES_MESSAGE`, `APSIDESTIME_MESSAGE` | no | Apsis burn termination and warp lead |
| `DELTAV_MESSAGE`, `BURNTIME_MESSAGE` | no | Stage ΔV and stage burn time → **acceleration estimate** (§7.1), auto-stage, fuel abort |
| `AIRSPEED_MESSAGE` (g-force) | no | Measured acceleration during a burn refines the estimate |
| `ALTITUDE_MESSAGE` (surface) | no | Radar altitude for HOVR and BRAKE |
| `VELOCITY_MESSAGE` | no | Vertical and surface speed; horizontal speed derived |
| `ROTATION_DATA_MESSAGE` | no | Attitude, surface and orbital prograde (retrograde is the antipode) |
| `TARGETINFO_MESSAGE` | no (registered for rover TGT) | Distance, relative speed and its direction, bearing and elevation to target → APPR, NAV, GS, FOLLOW |
| `FLIGHT_STATUS_MESSAGE` | no | Situation (landed), target present |
| `SOI_MESSAGE` + `body_params.h` | no | Body gravity and radius → μ for vis-viva, ignition altitude |

Outputs: `THROTTLE_MESSAGE`, `ROTATION_MESSAGE` (ENTRY only; everything else points with stock SAS),
`TRANSLATION_MESSAGE` (APPR), `WHEEL_MESSAGE`, `setSASMode()` (maneuver, prograde, retrograde,
normal, anti-normal, radial-out, target), `TIMEWARP_TO_MESSAGE`, `STAGE_ACTION`, `BRAKES_ACTION`.

**Acceleration estimate.** Simpit does not send thrust or mass. The stage's average acceleration is
`stageDeltaV / stageBurnTime`, available before any burn from two channels the master already
reads; during a burn in vacuum the felt g from the airspeed message is the thrust acceleration
directly, and the estimate is replaced by a filtered measurement after two seconds of steady
throttle. A TWR override on the landing console bypasses both. Burn duration is `ΔV / a`.

---

## 3. Navigation on Info Display 2

The autopilot key's ring grows from three consoles to five, ordered by mission phase:

| Order | Console | Caption | First press lands here when |
|-------|---------|---------|-----------------------------|
| 1 | ASCENT AUTOPILOT | `ASC` | on the pad, or a rocket / lander climbing under thrust |
| 2 | ORBITAL AUTOPILOT | `ORAP` | in orbit or sub-orbital and not descending in the corridor |
| 3 | LANDING AUTOPILOT | `LDAP` | the RE-ENTRY or POWERED DESCENT ladder rule holds (descending in the corridor, or low with vertical speed negative) |
| 4 | AIRCRAFT AUTOPILOT | `ACAP` | a plane in an atmosphere |
| 5 | ROVER AUTOPILOT | `RVAP` | a rover |

The first-press context reuses the mission ladder's own tests (`missionContextScreen()` rules 2
and 3 for LANDING), so the key and the ladder cannot disagree about what a descent is. The key is
green while any autopilot is armed, engaged or executing.

### 3.1 The ring is filtered by vessel type and situation

A repeat press cycles only through the consoles the current vessel can use, in the order above
(decided as option C in review, §10 q.1). The ring is never deeper than three.

| Vessel type (KSP `vesselType`) | Ring | Situation rule |
|--------------------------------|------|----------------|
| Ship, Lander, Probe, Relay, Station, Base, Unknown | ASC → ORAP → LDAP | — |
| Plane | ACAP → ORAP → LDAP | — |
| Rover | RVAP | **Not landed or splashed**: RVAP → ORAP → LDAP, so a rover still on its lander or skycrane keeps the orbital and landing consoles through delivery |
| EVA, Flag, Debris, Space Object | none | the key does nothing |

Consoles a type cannot reach are ones it cannot use: a rocket has no use for airspeed hold, a
plane none for a vertical gravity turn. Two cases are covered by KSP itself rather than by the
panel: KSP's vessel type is editable in flight from the rename dialog, so a rocket-typed VTOL that
wants the aircraft holds, or a skycrane that reads as Lander after the rover separates, is retyped
by the pilot. The hold autopilot's rocket-steering option for tail-sitters lives on the aircraft
console and is therefore reached by typing such a vessel as Plane. This goes in the operating guide.

The same rule applies to the three-console ring already in the firmware (ASC / ACAP / RVAP), where
it collapses to one console per type until the orbital and landing consoles exist.

Two new screen types, `screen_ORBTAP = 16` and `screen_LNDGAP = 17`; `screen_COUNT` becomes 18.

### 3.2 An engaged autopilot keeps the flight-phase screen

The mission ladder never puts up a console; consoles are opened by the pilot (decided as option B
in review, §10 q.7). Until Information Display 1.24.0 there was one exception: once a console was
flying the vehicle, the ladder routed to it. That replaced the phase screen for as long as the
autopilot flew, so nothing the autopilot knew could be drawn where the pilot was looking. The
owner reversed it in the Info Display pairing review (2026-12-05): **the phase screen stays up,
carrying the autopilot's marks, and the console is one press away.**

- The ladder answers the flight phase whatever is engaged. The A/P key's first press opens the
  console of the autopilot that is flying, else the console for the situation (§3.1).
- Every non-console screen on Information Display 2 shows a mode annunciator in its title bar
  while an autopilot flies (`A/P  GRAVITY TURN`, `A/P  ALT  HDG  IAS`, `A/P  BRAKE`).
- Screens add the autopilot's targets where they have a place for them: NAVIGATION a heading bug
  and an AUTOPILOT box (aircraft), DE-ORBIT the landing autopilot's ignition point (BRAKE),
  ASCENT the target apoapsis and the pitch and heading bugs (1.25.0), ORBIT the armed plan:
  the orbit after the burn, the burn point, *now → planned* values and a PLAN line with the
  Δv and the time to ignition (1.26.0), the ROVER MAP the rover autopilot's modes and held
  heading (1.27.0).
- The master pushes the full status frame of the engaged autopilot when no console is on screen
  (master 0.12.0); before, only the console on screen got its frame and other screens had the
  summary's flags alone.

---

## 4. Orbital Autopilot console

![Orbital Autopilot console](assets/Mission_ORAP_Console.svg)

*A node burn armed and aligning; the PLAN column shows what EXEC will do.*

### 4.1 Layout

| Region | Content |
|--------|---------|
| Banner | Armed mode; **phase** in orange (`ALIGNING`, `WARPING`, `BURNING`, `DONE`) or a disconnect reason; body · vessel; `ARMED` / `EXECUTING` / `A/P OFF` |
| Column 1 **BURN** | NODE (box: node ΔV, or `NO NODE`), AP (target apoapsis), PE (target periapsis), INC (target inclination). Arming one clears the others |
| Column 2 **TARGET / OPTIONS** | APPR (closing-rate setpoint, negative = closing), HOLD AT (hold distance), WARP toggle, STAGE toggle; **EXEC** (relabels itself **WARP** when a warp is ready, §4.3) and **A/P OFF** side by side |
| Column 3 **PLAN** | ΔV.TOT, ΔV.REM, T+IGN (counts down, negative once passed), BURN DUR, ACCEL estimate, ΔV.STG, DIST to target |

### 4.2 Arm, review, execute

Burns are two-step, like the ascent console's ARM: **arming** a mode runs the planner and fills the
PLAN column but moves nothing; **EXEC** starts the executor. The pilot sees the ΔV, ignition time and
burn duration before committing, and a plan that cannot be made (no node, no target, apsis
already past the setpoint, ΔV beyond the stage) is refused with the reason in the banner.

Setpoint boxes edit at any time; editing an armed mode's setpoint re-plans. Editing during
`BURNING` is refused.

APPR is a hold, not a burn: tapping it engages immediately, as on the other consoles.

### 4.3 Phases

```
IDLE ──arm──▶ PLANNED ──EXEC──▶ ALIGN ──pointing OK──▶ WARP READY ──WARP tap──▶ WARPING ──T-ign──▶ BURN ──ΔV rem ≤ cut──▶ DONE
                                  │                         │  (or wait it out)      │                  │
                                  └── any abort test ───────┴───────────────────────┴──────────────────┴──▶ ABORT (throttle unchanged, SAS stability)
```

- **ALIGN** sets the SAS mode for the burn and waits until **both** hold: the pointing error is
  under 2°, and the attitude rate estimate has been under 0.5°/s for 3 s (the settle backstop).
  The pointing reference is the node vector (maneuver message), the orbital prograde or retrograde
  vector (rotation data), or the **orbit normal computed from telemetry**: the normal is
  perpendicular to the radius vector, so it is always horizontal in the navball frame, and its
  heading is the orbital prograde heading − 90° (anti-normal + 90°). If the error has not fallen
  under 2° within 30 s the burn aborts with reason `ALIGN` rather than firing in the wrong
  direction — this catches a craft SAS cannot turn (torque imbalance, no reaction wheels). Decided
  as option C plus the settle backstop in review (§10 q.2).
- **WARP READY / WARPING.** The panel never warps unasked (decided as option C in review, §10
  q.3). With the WARP option on, once aligned the banner shows `WARP READY`, the EXEC button
  relabels itself **WARP**, and a second tap sends a warp-to for ignition minus the align lead —
  the plugin's warp-to-node / apoapsis / periapsis instants with a negative delay, or a plain time
  delay for a plane-change node. The pilot commits to the burn once and to the warp once, each with
  the PLAN column on screen. With no tap the executor simply waits for ignition. With the WARP
  option off the button stays EXEC-disabled during the wait and the pilot may warp from the Time
  module; the executor re-runs ALIGN on exit from any warp. The executor refuses to warp if the
  plan has changed since EXEC (§4.4), so a stale plan cannot warp the craft to the wrong place.
- **BURN** runs the throttle law of §7.1 and auto-stage if enabled.
- **DONE** cuts the throttle, returns SAS to stability assist and disarms. This is the only
  throttle cut: an abort (pilot, A/P OFF, telemetry, fuel, SOI, another autopilot), a re-plan
  or APPR off leaves the throttle where it is for the pilot to take over. The banner holds
  `DONE` for five seconds.

### 4.4 Re-planning

An armed plan is recomputed whenever the orbital elements move by more than a threshold
(semi-major axis 0.5 %, eccentricity 0.005, inclination 0.1°, or the node's ΔV by 1 m/s) — an
unplanned burn, a staging event that changed the acceleration estimate, or a new node. The PLAN
column updates. If this happens after EXEC and before ignition the executor drops back to
`PLANNED` with the banner reading `RE-PLANNED`, and EXEC must be tapped again; it never warps on
a plan the pilot has not seen.

---

## 5. Landing Autopilot console

![Landing Autopilot console](assets/Mission_LDAP_Console.svg)

*BRAKE armed at 4.3 km with ignition computed at 2,140 m; DESC will take over at −4 m/s.*

### 5.1 Layout

| Region | Content |
|--------|---------|
| Banner | Engaged modes; `IGN IN m:ss` while BRAKE is armed, `FIRING` during the burn, or a reason; body · vessel; `ENGAGED` / `A/P OFF` |
| Column 1 **DESCENT** | DESC (vertical-speed setpoint, negative), HOVR (radar-altitude setpoint), BRAKE (box shows the computed ignition altitude), ENTRY (angle-of-attack setpoint) |
| Column 2 **OPTIONS** | ATT REF toggle (RETR / VERT), TWR (override; `MEAS` when 0), MARGIN (metres added to the ignition altitude), ROLL (ENTRY roll hold); **A/P OFF** |
| Column 3 **DESCENT DATA** | ALT.RDR, V.VRT, H SPD, ACCEL estimate with its source (`MEAS` / `EST` / `TWR`), IGN ALT (orange when marginal), T+GRND (radar altitude over descent rate), THRTL |

### 5.2 Behaviour

- **DESC** holds vertical speed with the throttle (§7.2). Attitude follows ATT REF:
  - **RETR** — stock SAS surface-retrograde. In a descent that points straight up and tilts
    against drift, so it also cancels horizontal velocity. Its direction is undefined when the
    *total* surface speed is near zero (a hover, the moment before touchdown), so below 1.5 m/s
    (`vertHoldEnterSpeed`) the vertical hold takes over, handing back above 3 m/s
    (`vertHoldExitSpeed`).
  - **VERT** — the vertical hold at every speed: a pure vertical descent, drift left to the pilot.
  - **The vertical hold** is the autopilot's own attitude loop with SAS off: `attSteerRocket()` driven
    to pitch 90° with the heading target set to the current heading, as the ascent autopilot's
    VERTICAL phase holds the pad attitude. The pitch error is the tilt, rotated into the body axes
    by roll, so a lean is taken out in whatever direction it lies and heading (meaningless when
    pointing straight up) is never fought; roll is not commanded. The status frame's bit 7
    (`vertHold`) reports it flying, so the Info Display shows SAS off as intended, not as an alarm.
  - *Why not SAS RADIAL OUT* (the original design, #68): radial out is "up" with the velocity
    direction removed, so it is vertical only while moving horizontally. In a vertical descent it
    lies near the horizon — 0.5 m/s of drift at −4 m/s puts it 83° off vertical, toward the drift —
    and with no drift it is undefined. The old automatic switch to it (horizontal speed under
    1 m/s) fired in exactly that case. It also depended on the navball's orbit/surface mode,
    which the autopilot never sets.
  - *To confirm in flight:* a Mun DESC at −4 m/s with a little drift (retrograde, then the hold
    near touchdown), a HOVR (hold from the start), and VERT from altitude with a 10–20° lean.
    The loop's signs and gains are the ascent autopilot's.
- **HOVR** holds radar altitude by commanding a vertical speed to DESC (cascade, capped ±10 m/s).
  Engaging captures the current radar altitude.
- **BRAKE** arms: it points retrograde, computes the ignition altitude continuously and shows it,
  fires full throttle when radar altitude falls to it, and hands off to DESC at DESC's setpoint once
  the vertical speed reaches it. DESC engages automatically at that moment if it was not already.
  Arming BRAKE with no DESC setpoint uses −3 m/s.
- **ENTRY** holds an angle of attack relative to orbital retrograde plus a roll angle through the
  attitude controller. **Where it hands off depends on the vessel type** (decided as option B in
  review, §10 q.5):
  - *Ship, Lander, Probe* and everything else: disconnects at 250 m/s surface speed, leaving stock
    SAS in stability assist, which is where the descent screens' parachute logic takes over.
  - *Plane*: hands off when the wings are flying — Mach below 2.5, dynamic pressure above 5 kPa
    (from air density and surface speed) and altitude below the body's `flyHigh` boundary — and
    hands off **into the aircraft console**: ATT and ROLL engage there with the current pitch and
    bank captured, so the airframe is held while the pilot selects modes. The hand-off is the
    aircraft console's ordinary capture-on-engage, called across modules through the arbiter; the
    banner shows `HANDOFF` on both consoles for five seconds.
- **Throttle on a mode change** (#82): no mode change cuts the throttle. Tapping a mode off,
  A/P OFF, the A/P disconnect, A/P INHIB, telemetry loss or another autopilot taking over all
  leave it where it is; switching between DESC and HOVR starts the new loop from the current
  throttle. BRAKE itself holds zero until its ignition altitude, as it always has.
- **Touchdown**: on landed or splashed the throttle goes to zero and everything disconnects with
  reason `LANDED`. This is the only place the landing autopilot cuts the throttle on its way out.

---

## 6. Extensions to the aircraft and rover consoles

![Aircraft Autopilot console, extended](assets/Mission_ACFT_Console_Ext.svg)

*GS and NAV flying an approach to a flag on the runway threshold; the buttons move under the pitch column.*

- **GS** joins the pitch group. Its setpoint is the depression angle to the target (3° default).
  It needs a target; it refuses without one and drops if the target is lost. Disconnects at 200 m
  range: the flare is the pilot's.
- **NAV** joins the lateral group and banks toward the target bearing through the HDG cascade.
  Same target rules.
- The LVL and A/P OFF buttons move to the foot of the pitch column so both columns take five rows;
  the hint and legend move under the lateral column. Flight data gains DIST and ELV (elevation
  to target) in place of IAS and MACH, which remain visible as their own setpoint rows.

![Rover Autopilot console, extended](assets/Mission_ROVR_Console_Ext.svg)

*Arriving: TGT is slowing the rover to stop 15 m from the target.*

- **TGT** gains arrive-and-stop: the cruise setpoint is capped by `√(2·a·(dist − stop))` with a
  decel constant of 2 m/s², and at the stop distance the wheels go to zero and the brakes are
  applied, reason `ARRIVED`. The banner shows `STOPPING` while the cap is below the cruise setpoint.
- **FOLLOW** holds range to a moving target: speed setpoint from the range error plus the closing
  rate, steering as TGT. It is exclusive with HDG and TGT. STOP is the guard column's fourth row.

---

## 7. Master modules and control laws

### 7.1 Burn executor

One executor, three planners. A planner returns:

```
struct BurnPlan {
  uint8_t  sasMode;        // AP_MANEUVER, AP_PROGRADE, AP_RETROGRADE, AP_NORMAL, AP_ANTINORMAL
  float    dvTotal;        // m/s
  float    tIgnition;      // s from now (already includes the half-duration lead)
  uint8_t  warpInstant;    // TIMEWARP_TO_NEXT_MANEUVER / _APOAPSIS / _PERIAPSIS / _NOW
  float    warpDelay;      // s, negative = before the instant
  float  (*remaining)();   // live remaining ΔV for the cut test
};
```

- **Node**: `dvTotal` and `remaining()` come straight from the maneuver message; `sasMode` is
  maneuver mode; ignition at `timeToNode − duration/2`.
- **Apsis**: μ = g₀·R² from the body table. AP burns at periapsis: with r = R + Pe the current
  speed is `v = √(μ(2/r − 1/a))` and the target `v' = √(μ(2/r − 1/a'))` with `a' = (r + R + Ap_target)/2`;
  ΔV = v' − v, prograde if positive. PE is the mirror at apoapsis. `remaining()` is the apsis error
  converted at the current rate of change, so the cut anticipates the telemetry lag.
- **Plane change**: node true anomalies are `ν_AN = 360° − ω` and `ν_DN = 180° − ω`. Time to each
  is from the mean anomaly difference over the mean motion `2π/period`, via the eccentric anomaly.
  The nearer node is used; ΔV = `2·v_node·sin(Δi/2)` with `v_node` from vis-viva at
  `r = a(1 − e²)/(1 + e·cos ν)`; normal at the ascending node to raise inclination, anti-normal to
  lower, mirrored at the descending node. `remaining()` is `2·v·sin(|i − i_target|/2)`.

Throttle law: full throttle until `remaining < a_est · 3 s`, then taper linearly to a 5 % floor,
cut at `remaining < 0.2 m/s` or when it starts increasing (overshoot). Duration and ignition lead
use the acceleration estimate of §2.

### 7.2 Landing loops

- **DESC**: throttle PI on vertical-speed error, `Kp` 0.05 per m/s, `Ki` 0.02, integrator initialised
  to the current throttle for a bumpless engage, slew 0.5/s. Output floor 0 and ceiling 1.
- **HOVR**: `vsCmd = clamp(0.3 · (alt_sp − radarAlt), ±10)` into DESC.
- **BRAKE** (master 0.13.0): the ignition point is found by **integrating the burn**, not by a
  closed form. From each trial point on the no-burn path the burn is stepped at 0.25 s: thrust
  `a/(1 + k)` against the surface velocity, gravity less the centrifugal term of the horizontal
  speed, until the speed is down to |DESC rate|. Bisection finds the latest ignition whose burn
  ends MARGIN above the ground; 2 s of fall (latency) is taken off it, and its radar altitude is
  IGN ALT. BRAKE hands over to DESC when the total surface speed reaches |DESC rate|. The closed
  form it replaced, `h_ign = v²/(2(a − g)) · (1 + k) + |vs| · 2 s + MARGIN` (option C in review,
  §10 q.4), takes the whole speed as vertical: right for a final descent, but from 20 km over the
  Mun at 480 m/s across it fired at 16.5 km and finished braking about 16 km up. The integrated
  point there is about 5.3 km. Information Display DE-ORBIT draws the same integration. The safety factor `k` follows the **source of the acceleration number**: 5 % for a
  pilot-entered TWR, 10 % when measured during a burn on this stage, 25 % for the stage-average
  estimate. The `|vs| · 2 s` term covers telemetry and throttle-spool latency and is the part that
  scales with descent speed, where a fixed margin fails. The console shows the source beside ACCEL
  (`14.2 m/s² MEAS` / `EST` / `TWR`), so a short test burn on the way down visibly upgrades the
  estimate and lowers the ignition altitude. Refused if `a ≤ 1.2 g`; IGN ALT is shown orange when
  the current descent would need more than 90 % of `a`. T+GRND is `radarAlt / |vs|`, shown orange
  under 30 s.
- **ENTRY**: reference heading = orbital prograde heading + 180°, reference pitch = −orbital
  prograde pitch; commanded pitch = reference + AOA; heading held at the reference; roll held at
  ROLL. Through the rocket entry of the attitude controller.

### 7.3 Approach-rate hold

SAS target mode keeps the nose on the target, so the body frame is approximately the
line-of-sight frame. Relative velocity `v_rel` (magnitude from the target message, direction from
its heading and pitch) and the line of sight (target heading and pitch) are both navball-frame
vectors; rotate them into the body frame with the vessel's heading, pitch and roll. Then:

- forward translation = `k_a · (rate_sp − v_along)`, with `rate_sp` scaled toward zero as the
  range approaches HOLD AT (`rate_sp = max(rate_sp, −range/20)`),
- lateral translation = `−k_l · v_lateral` on each body axis,
- all clamped to ±1, deadbanded at 0.05 m/s.

Disconnects when the target is lost or the closing rate exceeds `range/5`.

### 7.4 Aircraft NAV and GS

- **NAV**: `bank = clamp(hdgKp · wrap180(bearing − heading), ±bankMax)` — the HDG cascade with the
  bearing as setpoint.
- **GS**: the depression angle to the target is `−targetPitch`. `vsCmd = −V_gnd · tan(gs_sp) + K_gs · V_gnd · (gs_sp − (−targetPitch))`
  with `K_gs` 0.1 per degree, capped ±vsMax, into the V/S loop. Ground speed is surface speed.

### 7.5 Rover arrive-and-stop and follow

- **TGT**: `v_cap = √(2 · 2 m/s² · max(0, dist − stop))`; cruise setpoint = `min(cruise, v_cap)`;
  at `dist ≤ stop` wheels to zero, brakes on, TGT and CRUISE disconnect with reason `ARRIVED`.
- **FOLLOW**: `v_sp = clamp(0.5 · (dist − range) − closing, −maxSpeed, maxSpeed)` where `closing`
  is the relative speed projected on the line of sight (the same projection the display's target
  screens do). Steering as TGT.

### 7.6 Ownership and arbitration

| Resource | Owners | Rule |
|----------|--------|------|
| Attitude (rotation channel / SAS mode) | ascent, hold-aircraft pitch/lateral, burn, landing | One at a time. Engaging takes it; the previous owner disconnects with reason `OTHER AP`. Rover steering is a separate channel |
| Throttle (game + lever) | ascent, hold-aircraft thrust, burn, landing | One at a time, same rule; `THR_OWNER_BURN` and `THR_OWNER_LANDING` join the enum in `control_links.h` |
| Translation | approach hold only | — |
| Wheels | rover modes only | — |
| Warp | burn executor only | Never warps while another owner holds attitude or throttle |
| Staging | `auto_stage.ino` | Fires when the current throttle owner is above 10 % throttle, stage ΔV < 5 m/s, and the owner's remaining ΔV exceeds the threshold; 2 s lockout |

The arbiter is a small tab that the modules call on engage; it holds nothing itself.

### 7.7 Disconnect rules

**Stick and lever input disconnect nothing** in the KCMk1 master (port note at the top). The
original global pilot-input rule, where any stick or lever input disconnected everything, is
retired; reasons `STICK` and `LEVER` are never set. A burn abort or a landing-mode drop leaves the
throttle where it is, except on ENGINE SAFE, which holds it at 0.

| Trigger | Burn / APPR | Landing | NAV / GS | TGT / FOLLOW | Reason |
|---------|-------------|---------|----------|--------------|--------|
| Telemetry timeout | **throttle unchanged**, SAS stability | **throttle unchanged**, SAS unchanged, disconnect | as aircraft rules | wheels 0 | `TELEMETRY` |
| Node removed | NODE aborts | — | — | — | `NO NODE` |
| Target lost | APPR drops | — | drop | drop | `NO TARGET` |
| SOI change | abort | disconnect | — | — | `SOI` |
| Pointing error not under 2° within 30 s of ALIGN | abort | — | — | — | `ALIGN` |
| Stage ΔV exhausted, auto-stage off | abort | BRAKE / DESC keep the throttle, annunciate | — | — | `FUEL` |
| A/P disconnect (rotation stick button, SPC and PLN) | abort | drop | drop | drop | `A/P DISC` |
| A/P set to INHIB | abort | drop | drop | drop | `A/P INHIB` |
| ENGINE set to SAFE | a planned or running burn aborts | DESC / HOVR / BRAKE drop | — | FOLLOW drops | `ENG SAFE` |
| Vessel switch, including going EVA, or scene change | all off, silently | all off, silently | all off, silently | all off, silently | — |
| Landed / splashed | — | throttle 0, all off | — | — | `LANDED` |
| ENTRY hand-off reached | — | ENTRY off; plane: ATT + ROLL engage on the aircraft console | — | — | `HANDOFF` |
| Another autopilot engages | drop | drop | drop | — | `OTHER AP` |
| Below 200 m range | — | — | GS drops | — | `FLARE` |

---

## 8. I2C contract

The transport is unchanged. New opcodes:

| Opcode | Name | Payload | Master call |
|--------|------|---------|-------------|
| `0x14` | `ENGAGE_NAV` | 1/0 | `hpEngage(HP_MODE_NAV, on)` |
| `0x15` | `ENGAGE_GS` | 1/0 | `hpEngage(HP_MODE_GS, on)` |
| `0x16` | `SET_GS` | ° | `hpSetGs(v)` |
| `0x17` | `ENGAGE_TOGA` | 1/0 | `hpEngageToga(on)` (master 0.24.0, E-35) |
| `0x18`–`0x1B` | `SET_VR`, `SET_ROTATE`, `SET_CLIMB_VS`, `SET_GEAR_UP` | m/s, °, m/s, m | `hpSetVr`, `hpSetRotate`, `hpSetClimb`, `hpSetGearUp` |
| `0x1C` | `ENGAGE_LAND` | 1/0 | `hpEngageLand(on)` (master 0.24.0, E-34) |
| `0x1D`–`0x1F` | `SET_FLARE`, `SET_SINK`, `SET_RWY_HDG` | m, m/s, ° | `hpSetFlare`, `hpSetSink`, `hpSetRwyHdg` |
| `0x38` | `ENGAGE_FOLLOW` | 1/0 | `hpEngage(HP_MODE_FOLLOW, on)` |
| `0x39` | `SET_FOLLOW_RANGE` | m | `hpSetFollowRange(v)` |
| `0x3A` | `SET_STOP_DIST` | m | `hpSetStopDist(v)` |
| `0x3B` | `SET_WINDOW` | 0 off, 1 AN, 2 DN, 3 nearer | `lwSetWindow(v)` (master 0.23.0, E-37) |
| `0x3C` | `SET_LEAD` | s | `lwSetLead(v)` |
| `0x3D` | `SET_WINDOW_MODE` | 0 PLANE, 1 PHASE | `lwSetMode(v)` |
| `0x3E` | `SET_PHASE` | ° | `lwSetPhase(v)` |
| `0x40`–`0x43` | `ARM_NODE`, `ARM_AP`, `ARM_PE`, `ARM_INC` | 1 arm / 0 disarm | `bpArm(mode, on)` |
| `0x44` | `ENGAGE_APPR` | 1/0 | `bpEngageApproach(on)` |
| `0x45` | `ARM_CIRC` | 0 disarm / 1 at Ap / 2 at Pe | `bpArmCirc(at)` — the expansion's (master 0.18.0; `Expansion_Autopilot_Modes.md` §2) |
| `0x46` | `ARM_MATCH` | 0 disarm / 1 at the AN / 2 at the DN | `bpArmMatch(at)` — the expansion's (§3) |
| `0x47` | `ARM_KILL` | 0 disarm / 1 arm / 2 arm with FAR confirmed | `bpArmKill(confirm)` — the expansion's (§5) |
| `0x48`–`0x4C` | `SET_AP`, `SET_PE`, `SET_INC`, `SET_APPR_RATE`, `SET_APPR_DIST` | m / m / ° / m/s / m | `bpSet*()` |
| `0x4D` | `SET_WARP` | 1/0 | `bpSetAutoWarp(on)` |
| `0x4E` | `SET_AUTOSTAGE` | 1/0 | `asSetEnabled(on)` (shared with LANDING) |
| `0x4F` | `EXEC` | 0 | `bpExecute()` — also the WARP tap when the phase is `WARP READY` |
| `0x50`–`0x53` | `ENGAGE_DESC`, `ENGAGE_HOVR`, `ENGAGE_BRAKE`, `ENGAGE_ENTRY` | 1/0 | `lpEngage(mode, on)` |
| `0x58`–`0x5D` | `SET_DESC_RATE`, `SET_HOVR_ALT`, `SET_TWR`, `SET_MARGIN`, `SET_ENTRY_AOA`, `SET_ENTRY_ROLL` | m/s / m / — / m / ° / ° | `lpSet*()` |
| `0x5E` | `SET_ATT_REF` | 0 retro / 1 radial | `lpSetAttRef(v)` |
| `0x62` | `ARM_TRANSFER` | 0 disarm / 1 arm / 2 arm with MATCH FIRST confirmed | `bpArmTransfer(confirm)` — the expansion's (§11) |

The consoles get no buttons for `0x45`–`0x47` and `0x62`: CIRC, MATCH PLANE, KILL REL and TRANSFER are armed from the expansion's P30 and P35 (expansion spec §4.6). Information Display 2 shows them in the ORBITAL AP banner (InfoDisp 1.30.0).

The expansion's verbs (expansion spec E-46, `Expansion_Verbs.md` §4.4; master 0.19.0) add four commands that go to KSP, not to an autopilot. They are sent only in flight with the Simpit link up, never in demo, and acknowledged either way:

| Opcode | Name | Payload | Master call |
|--------|------|---------|-------------|
| `0x63` | `WARP_TO` | 1 Ap / 2 Pe / 3 next node / 4 SOI change / 5 morning; < 0 −seconds from now | `kspTimewarpTo(instant, delay)` |
| `0x64` | `CAMERA` | 0 next mode / 2–6 AUTO, FREE, ORBITAL, CHASE, LOCKED | `kspSend(CAMERA_CONTROL_MODE, m)` |
| `0x65` | `ACTION_GROUP` | 1–255 that group / −1 to −40 that group in the control group | `kspCag(CAG_TOGGLE, n)`, `cagNumber(−v)` for the second |
| `0x66` | `KEY` | key + modifier × 256 + 2048 for a 1 s hold | `keyTap(vk, mod)` or `keyHold`; X and Z alone refused while `thrAutoOwned()` (§7.6) |

`HOLD_AP_OFF` (`0x12`) **always drops everything**: every mode in every module (ascent disarmed,
burns aborted, hold, landing and rover modes disconnected), throttle released to the pilot where it is (no module commands it on the way out), stock
SAS returned to stability assist (decided as option B in review, §10 q.6). A single mode is
disengaged by tapping its own button. The ascent console's DISARM stays an ascent-only disarm.

### 8.1 Status frames

**Dispatch changes from length to sync byte.** The Info Display's receive handler reads any
inbound write of 3 bytes or more into one 64-byte buffer and the main thread dispatches on byte 0.
Lengths stay fixed per frame but no longer need to be unique. The 2-byte control write is
unchanged.

| Sync | Console | Length | Layout |
|------|---------|--------|--------|
| `0xA5` | ASCENT | 40 | unchanged, except (master 0.23.0, E-37): byte 1 bits 3–7 the launch window (WINDOW on, the DN window, NO PASS, PHASE, PHASE not met); byte 2 phase 12 WAIT; in WAIT float [6] the launch azimuth and [8] the time to launch, s |
| `0xA1` | (expansion only) | 46 | the launch window, while OPS 11 is shown with WINDOW on: page, mode, side, flags, then ten floats (I2C spec §15.5) |
| `0xA6` | AIRCRAFT AP | **48** | as before, `latMode` 3 = NAV, `pitchMode` 5 = GS, float [8] = gs angle, [9] = cmdThrottle; master 0.24.0 (E-35, E-34): `latMode` 4 = RWY (LAND's centreline), `thrMode` 3 = TOGA (full or idle), byte 7 TOGA's phase in bits 0–2 (1 ROLL, 2 ROTATE, 3 CLIMB, 4 HANDOVER), LAND's in bits 4–6 (1 APPROACH, 2 FLARE, 3 ROLLOUT, 4 DONE), bit 7 UNSTABLE; reasons 34 RTO, 35 NOT LINED UP, 36 UNSTABLE |
| `0xA2` | (expansion only) | 44 | TOGA and LAND, while OPS 82 is shown: the phases, the failing stability item, then ten floats (I2C spec §15.5) |
| `0xA7` | ROVER AP | **36** | as before plus flags bit6 follow, floats [5] followRange, [6] stopDist, [7] cmdWheel |
| `0xA8` | ORBITAL | 60 to the expansion, its first 52 to Information Display 2 (master 0.18.0) | byte 1 flags: bit0 armed, bit1 executing, bit2 autoWarp, bit3 autoStage, bit4 targetAvailable, bit5 nodeAvailable, bit6 apprEngaged; byte 2 mode (0 none, 1 NODE, 2 AP, 3 PE, 4 INC, 5 CIRC, 6 MATCH, 7 KILL, 8 TRANSFER); byte 3 phase (0 IDLE, 1 PLANNED, 2 ALIGN, 3 WARP READY, 4 WARPING, 5 BURN, 6 DONE, 7 ABORT; a re-plan returns to 1 PLANNED with reason REPLAN); byte 4 reason (25–32 for the rendezvous modes: TOO CLOSE, TGT SOI, ALIGNED, FAR, MATCH FIRST, NO ORBIT, NO Ap, Pe IN ATMOSPHERE; 33 ENG, a flameout, master 0.20.0); byte 5 reasonAge; byte 6 the mode's choice (CIRC 1 Ap / 2 Pe; MATCH 1 AN / 2 DN; KILL bit1 FAR, bit2 KILL NOW, bit3 on RCS; TRANSFER bit0 lowering, bit1 MATCH FIRST; else 0); byte 7 bit0 KILL armed by TRANSFER; floats [0] targetAp, [1] targetPe, [2] targetInc (MATCH: the relative inclination), [3] apprRate, [4] apprDist, [5] dvTotal, [6] dvRemaining, [7] tIgnition, [8] burnDuration, [9] accelEst, [10] cmdThrottle; expansion only: [11] closest-approach distance (m), [12] time to it (s) |
| `0xAA` | SUMMARY (every screen) | 9 | byte 1 ascent flags (as `0xA5` byte 1), 2 aircraft flags (as `0xA6` byte 1), 3 rover flags (as `0xA7` byte 1), 4 orbital flags (as `0xA8` byte 1; bit 7 POINTING engaged, master 0.20.0), 5 landing flags (as `0xA9` byte 1), 6 landing mode, 7 entryEngaged, 8 the master's control group 1–6 (for the CAG indicators; added 2026-10-27) |
| `0xA9` | LANDING | 44 | byte 1 flags: bit0 engaged, bit1 brakeArmed, bit2 brakeFiring, bit3 attRefVert (ATT REF = VERT), bit4 autoStage, bit5 landed, bit6 brakeMarginal, bit7 vertHold (the vertical hold is flying; SAS off); byte 2 mode (0 OFF, 1 DESC, 2 HOVR, 3 BRAKE); byte 3 bit 0 entryEngaged, bits 1–5 TGT (master 0.22.0, E-36: 0x02 on, 0x04 BESIDE, 0x08 WAIT, 0x10 OVER, 0x20 FAR); byte 4 reason; byte 5 reasonAge; byte 6 accelSource (0 EST, 1 MEAS, 2 TWR); byte 7 the landing options (master 0.21.0, E-39: bit0 AUTO CHUTE armed, bit1 drogue fired, bit2 main fired, bit3 AUTO GEAR armed, bit4 gear fired, bit5 waiting on CHUTE SAFE; reserved before); floats [0] descRate, [1] hovrAlt, [2] twrOverride, [3] margin, [4] entryAoa, [5] entryRoll, [6] ignitionAlt, [7] accelEst, [8] cmdThrottle; expansion only (52 bytes from 0.21.0): [9] MAIN AT, [10] GEAR AT (m); 64 bytes from 0.22.0: [11] APPR SPD (m/s), [12] the distance to the aim (m), [13] the lean commanded (deg) |

**Summary frame (#83).** The full frame goes only to Info Display 2 and only for the console on
screen, so neither display would otherwise know an autopilot is engaged off its console: the
mission ladder's rule 0 and the console ring could not see it. Every 100 ms the master also
writes the 9-byte `0xAA` summary to **both** Info Displays. Its bytes are the same flag bytes the
full frames carry, built by the same helpers, so the two can never disagree; a display applies
the summary after any full frame in the same cycle. Demo mode ignores it.

Live data shown on the consoles (node ΔV, T-node, radar altitude, vertical speed, target range…)
comes from the display's own Simpit link as on the other consoles. `AppState` gains the `ob*` and
`ld*` echo fields plus the new aircraft and rover ones.

New reasons: `NO NODE`, `NO TARGET`, `SOI`, `FUEL`, `LANDED`, `OTHER AP`, `FLARE`, `ARRIVED`, `ALIGN`.

---

## 9. Work list

In dependency order.

1. **Arbiter and throttle owners** (`ap_arbiter.ino`, `control_links.h`): the cross-module
   ownership rule, applied retroactively to ascent and hold modules.
2. **Auto-stage helper** factored out of the ascent module.
3. **Burn executor + node planner** — the first end-to-end deliverable, testable on any node.
4. **Apsis and plane-change planners.**
5. **Landing module** (DESC, HOVR, then BRAKE, then ENTRY).
6. **Approach-rate hold** (needs the navball-to-body rotation, reused by nothing else).
7. **Aircraft NAV / GS and rover FOLLOW / arrive-and-stop** in the hold module.
8. **Display**: sync-byte dispatch, two consoles, extended rows, five-console key, demo models.
9. Documents: interface doc, I2C spec §15, display README, this document's implementation notes.

---

## 10. Open questions for review

1. ~~**Key ring depth.**~~ **Resolved:** one key, ring filtered by vessel type with the
   not-landed rover extension (§3.1). Rejected: splitting the consoles across the ORB and LNDG
   keys, which would have spread the command channel and the green annunciation over three keys.
2. ~~**Burn alignment for normal / anti-normal.**~~ **Resolved:** compute the normal from telemetry
   (horizontal, prograde heading ∓ 90°) and test the pointing error like every other burn, with the
   rate-settle test kept as a backstop and a 30 s `ALIGN` abort (§4.3).
3. ~~**Warp authority.**~~ **Resolved:** the executor never warps unasked. After ALIGN the EXEC
   button becomes WARP and a second tap warps to ignition minus the lead; a changed plan drops the
   executor back to PLANNED before it will warp (§4.3, §4.4).
4. ~~**BRAKE safety factor.**~~ **Resolved:** the factor follows the acceleration source (5 % TWR,
   10 % measured, 25 % stage average), a `|vs| · 2 s` latency term is added, the source is shown
   beside ACCEL, and IGN ALT goes orange when the landing is marginal (§7.2).
5. ~~**ENTRY disconnect speed.**~~ **Resolved:** vessel type chooses — rockets hand off at 250 m/s
   to stability assist, planes hand off into the aircraft console with ATT and ROLL captured when
   Mach, dynamic pressure and altitude say the wings are flying (§5.2). A pilot-set hand-off speed
   was rejected as a field most pilots would not change on a console that is already full.
6. ~~**HOLD_AP_OFF scope.**~~ **Resolved:** always everything. The button a pilot reaches for when
   something is going wrong must not depend on which console holds what; individual mode buttons
   already give the surgical option. A double-tap "all off" gesture was rejected as new and
   accident-prone.
7. ~~**The mission ladder.**~~ **Resolved:** the ladder routes to a console only while that
   console has a mode engaged (§3.2). Routing on readiness was rejected.

---

## 11. Mockup sources

Generated by `assets/gen_hold_mode_mockups.py` alongside the hold-mode mockups.

---

## 12. Implementation notes

What the build turned up, and what a reviewer should look at first. The code is on the branch;
both sketches pass a stub syntax check but nothing has run on hardware or against KSP yet.

- **Where things went.** `burn_autopilot.h/.ino` holds the executor and the three planners plus
  the approach-rate hold; `landing_autopilot.h/.ino` holds DESC / HOVR / BRAKE / ENTRY;
  `stage_helpers.ino` (not `auto_stage.ino`) holds the shared auto-stage helper *and* the
  acceleration estimate (§5.3), since both consume the same stage ΔV / burn-time telemetry;
  `ap_arbiter.ino` is the ownership table of §3.1. `BurnPlan` lives in the header because the
  Arduino prototype pass needs the type before the planners' static signatures.
- **One translation unit, four prefixes.** Burn state is `bp_`, landing state is `lp_`, the
  arbiter is `arb_`, staging and acceleration are `as_` / `ae_`. `KSP_SIT_LANDED` and
  `KSP_SIT_SPLASHED` moved to `control_links.h` so the hold and landing tabs share one definition.
- **The global pilot-input rule** *(retired in the KCMk1 master, see the port note)* was one detector, `pilotOverrideDetected()` in
  `rotation_link.ino`, polled at the top of every module's update: stick or translation input
  above 10 % for 150 ms, or a throttle-lever touch or move while the lever is not being driven.
  Any hit runs `arbAllOff()`, which disarms the ascent autopilot, disconnects every hold mode,
  aborts a planned or running burn and disconnects the landing modes, and stamps reason STICK or
  LEVER on every console. `thrTakeMovedEvent()` was added to the throttle link for the lever half.
- **Phase byte.** The executor has eight phases (IDLE, PLANNED, ALIGN, WARP READY, WARPING, BURN,
  DONE, ABORT). There is no separate RE-PLANNED phase: a re-plan after staging or a target edit
  returns to PLANNED and reports reason `REPLAN` (20), which the console shows for 5 s in place
  of the phase name.
- **Frame dispatch by sync byte.** `I2CSlave.ino` now reads any inbound write of three bytes or
  more into one 64-byte buffer and `processStatusPush()` dispatches on byte 0. The aircraft frame
  grew to 48 bytes and the rover frame to 36; the ascent frame is unchanged at 40; orbital is 52
  and landing 44. The InfoDisp README and `I2C_Protocol_Specification.md` §15.3 carry the table.
- **Node execution assumes `timewarpToMessage()`** and the approach hold assumes
  `translationMessage()` from the KerbalSimpit library at the versions the master already builds
  against. If either name differs in the installed library the two call sites in
  `burn_autopilot.ino` are the only places to change.
- **Two signs to confirm on hardware.** The approach hold's translation axis senses and the rover
  FOLLOW / arrive-and-stop wheel-steer sense are behind config fields (`trnSignX/Y/Z` in
  `BurnConfig`, `steerSign` in the hold config) defaulting to +1; the first bench test with a
  target should confirm both.
- **Orbit normal pointing** for INC burns is horizontal at `orbVelHeading − 90°` (anti-normal
  at `+ 90°`), which is exact only for a circular orbit; the planner burns at the node where the
  approximation is smallest, and the residual is within the 2° alignment tolerance for e < 0.1.
- **The console key ring** is filtered by vessel type and situation (`apConsoleNext()`), so a
  landed rover cycles RVAP only, a plane cycles ACAP → ORAP → LDAP, and a
  rocket cycles ASC → ORAP → LDAP. The ladder's rule 0 routes to a console only while that
  console has a mode engaged (`apConsoleEngaged()`), as §3.2 decided.
- **Key caption.** The sixth key reads `A/P` from any screen outside the cluster and the console's
  own caption (ASC / ORAP / LDAP / ACAP / RVAP) while one is on screen, so at rest it names the
  cluster rather than one console of five.
- **Demo mode** models the orbital and landing consoles well enough to lay them out and walk
  every button with no master attached, but it does not integrate orbits; the burn "executes"
  on a timer and the landing "descends" at the commanded rate.
