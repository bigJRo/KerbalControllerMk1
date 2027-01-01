# Kerbal Controller Mk1 — KSP Companion Plugin (Design for Review)

**Document:** design of a small KSP 1 add-on that sends game values Simpit does not, over Simpit's own link  
**Version:** 0.3 (all open questions answered)  
**Date:** 2027-01-01  
**Status:** For the owner's review; nothing is built  
**Related:** `Display_Heritage_Review.md` §5 (the mission clock), `Master_Firmware_Design.md`, `Mission_Autopilot.md`, `Hold_Mode_Autopilot.md`, `Expansion_Flight_Recorder.md` §4  

---

## 1. Purpose and Scope

The controller talks to KSP through Kerbal Simpit Revamped. Simpit sends a fixed set of values, and several parts of the controller estimate or go without the rest:

- **Mission time:** estimated as real time × the warp rate; the sequencer's mission-clock trigger was left out (`Expansion_Autopilot_Modes.md` §12).
- **Time to the next SOI change:** none at all; the SOI warp button cannot tell whether a change is ahead (`Module_UI_Reference.md` §9.6).
- **Mass and thrust:** the acceleration is estimated from stage ΔV ÷ burn time (`Mission_Autopilot.md` §2).
- **Angular rate:** a filtered first difference of attitude samples (`Hold_Mode_Autopilot.md` §2).
- **Position:** dead reckoning on the rover map, in the flight recorder and for Ascent's downrange.
- **The target:** what it is and which body it orbits are inferred or asked of the crew.

This plugin runs inside KSP and sends those values, exactly, on Simpit channels of its own. The owner reviewed every group of values one at a time on 2026-12-31 and 2027-01-01. §4 records what was chosen and §11 what was left for later.

**Phase 1 is read-only** (owner, 2027-01-01): the plugin reads the game and sends values. It takes no commands, so it cannot change anything in the game. Commands (placing maneuver nodes, setting the target) are a later phase.

## 2. How It Works

### 2.1 What Simpit allows

The Simpit Revamped plugin source was read for this design (tag v2.3.1, the newest KSP 1 release, and the `develop` branch; see §13):

1. **Simpit makes a send event for every channel number.** At start-up `KerbalSimpit.cs` (`initPorts`) creates KSP `EventData<byte, object>` events named `toSerial0` to `toSerial254`, `onSerialReceived0`–`254` and `onSerialChannelForceSend0`–`254`, whether or not Simpit uses the channel. KSP keeps named events in a global registry. Simpit's own providers find theirs with `GameEvents.FindEvent<EventData<byte, object>>("toSerial" + id)`; another add-on can do the same.
2. **A device can subscribe to any channel.** A REGISTER message from a device adds that serial port's `sendPacket` to `toSerial<id>` for any id, without checking it against Simpit's list, and then fires `onSerialChannelForceSend<id>` so the provider can send at once (`registerCallback`).
3. **Payloads pass through as they are.** `sendPacket` sends a `byte[]` unchanged, **up to 32 bytes**, and cuts anything longer (`KSPSerialPort.cs`, `MaxPayloadSize`).
4. **The device library is open too.** `registerChannel(byte)` takes any id, and the inbound handler hands every message type to the sketch (`KerbalSimpit.cpp`, Arduino library 2.4.0).
5. **Free ids.** Simpit's outbound ids stop at 60; 61 to 254 are unused.

So the plugin needs no change to Simpit and no reference to Simpit's DLL: it looks the events up by name.

### 2.2 Every Simpit device can use it

Each 7" display (Annunciator, both Information Displays, Resource Display) and the Expansion Module has its own Simpit USB port, as the master does (`Hardware_Reference.md` §3). A channel from the plugin is sent to every port that subscribes to it. §8.2 asks which devices should subscribe to what.

### 2.3 Without the plugin

Everything keeps working. A device that gets no answer from the plugin (§3.6) uses the estimates it uses today (§8.3). Where the value is estimated, the display says so (review R-7).

### 2.4 Risks

- **Not a published interface.** The by-name events are how Simpit is built inside. They are the same in 2.3.1 and `develop`, and they are what Simpit's own providers use, but a future Simpit could change them. The fallback of §2.3 covers that. The owner chose not to ask the Simpit team (2027-01-01).
- **First of its kind.** No other mod was found that sends through Simpit this way.
- **Not buildable here.** The plugin needs KSP's own DLLs to build and KSP to run; it is built and tested on the owner's PC (§9). Its byte encoding is kept in plain C# that can be tested without KSP.
- **The KSP names in §5 are to be checked in the build.** They come from the KSP API reference and Simpit's source; a few (marked *check*) are from memory of the API and must be confirmed against KSP 1.12.

## 3. Link Conventions

### 3.1 Channels

Seventeen channels from **200** up: an identity message, a body list, and the fifteen messages the owner chose. The base number is a setting in the plugin and in the devices, in case another mod takes 200.

| Ch | Name | Group | Bytes | Sent |
|---|---|---|---|---|
| 200 | `KCP_IDENTITY` | — | 8 | On subscribe and on a scene change |
| 201 | `KCP_BODIES` | — | ≤ 32 | On subscribe: one message per body |
| 202 | `KCP_TIME` | 1a | 25 | 1 Hz, and at once on warp, pause, vessel switch, load |
| 203 | `KCP_SOI` | 1b | 26 | On change |
| 204 | `KCP_PROP` | 2 | 21 | 8 Hz while engines run, 1 Hz otherwise |
| 205 | `KCP_AERO` | 2b | 8 | 8 Hz in atmosphere, not landed; otherwise silent |
| 206 | `KCP_RATES` | 2c | 12 | 8 Hz in flight |
| 207 | `KCP_AUTH` | 2d | 24 | On change; 1 Hz in atmosphere |
| 208 | `KCP_POS` | 3 | 17 | 4 Hz |
| 209 | `KCP_IMPACT` | 3b | 20 | 1 Hz while the path meets the ground |
| 210 | `KCP_WAYPOINT` | 3c | ≤ 32 | On change |
| 211 | `KCP_BIOME` | 3d | ≤ 32 | On change |
| 212 | `KCP_TGT_ID` | 4a | ≤ 32 | On target change |
| 213 | `KCP_TGT_ORBIT` | 4b | 32 | On target change; 1 Hz while the target's orbit changes |
| 214 | `KCP_TGT_CA` | 4c | 16 | 1 Hz while a target is set |
| 215 | `KCP_DOCK` | 4d | 24 | 8 Hz while the target is a docking port within 200 m |
| 216 | `KCP_STATUS` | 5 | 7 | On change |

8 Hz matches Simpit's default refresh interval (125 ms, `KerbalSimpitConfig.cs`). Every message is also sent at once when a device subscribes to it (Simpit's force-send event), so a device that boots mid-flight has every value within a second.

### 3.2 Encoding

- **Byte order:** little-endian, as on both the PC and the Teensy 4.1; no padding.
- **Types:** `double` (8), `float` (4), `u16`, `u8`. Text is UTF-8 without a terminator; its length is the rest of the payload.
- **Not available:** a float field is NaN when the value does not exist now (e.g. terrain ahead while landed).

### 3.3 Units and frames

- **SI, except where KSP's own units read better:** metres, seconds, m/s, degrees; mass in **tonnes** and force in **kN**, as KSP shows them.
- **Game time** (UT) is seconds since the game's epoch, as `Planetarium.GetUniversalTime()`.
- **Vessel frame** (2c, 2d, 4d): pitch positive nose up, yaw positive nose right, roll positive right wing down, about the part the vessel is controlled from.

### 3.4 Bodies

A body byte is KSP's body index (`CelestialBody.flightGlobalsIndex`). The body list (201) gives each index its name, so a device can match it to `body_params.h` by `soiName`, and a planet pack with other bodies still works. The stock order is 0 Sun (Kerbol), 1 Kerbin, 2 Mun, 3 Minmus, 4 Moho, 5 Eve, 6 Duna, 7 Ike, 8 Jool, 9 Laythe, 10 Vall, 11 Bop, 12 Tylo, 13 Gilly, 14 Pol, 15 Dres, 16 Eeloo. `0xFF` means none.

### 3.5 Versions

The identity message carries a **protocol version**. Fields are only ever added at the end of a message; a device reads the fields it knows and ignores the rest. A change that cannot be read that way takes a new protocol version, and a device that does not know the version falls back as if the plugin were absent.

### 3.6 Presence

A device registers the identity channel with its others. If no identity message arrives within 3 s of registering, the plugin is taken as absent for that Simpit session, and the device falls back (§8.3). Registration is repeated at every Simpit handshake, so installing the plugin needs only a KSP restart.

## 4. Messages

Each message lists its fields, where the value comes from in KSP, when it is sent and what on the controller uses it. "Source" names are KSP API names to be confirmed in the build (§2.4).

### 4.0 Identity (200) and body list (201)

**200 `KCP_IDENTITY`, 8 bytes**

| Off | Type | Field |
|---|---|---|
| 0 | u8 ×2 | `'K'`, `'C'` |
| 2 | u8 | Protocol version (1) |
| 3 | u8 ×3 | Plugin version major, minor, patch |
| 6 | u8 | Flags: b0 an aerodynamics mod (FAR) is loaded; b1 the game uses Earth time |
| 7 | u8 | Number of bodies |

**201 `KCP_BODIES`, ≤ 32 bytes, one message per body**

| Off | Type | Field |
|---|---|---|
| 0 | u8 | Body index |
| 1 | u8 | Parent body index (`0xFF` for the Sun) |
| 2 | text | Name (≤ 30), KSP's internal body name (`CelestialBody.bodyName`), which is what `soiName` matches |

### 4.1 Group 1a: Time (202)

| Off | Type | Field | Source |
|---|---|---|---|
| 0 | double | Game time (UT), s | `Planetarium.GetUniversalTime()` |
| 8 | double | Mission time of the active vessel, s | `Vessel.missionTime` |
| 16 | u8 | Flags: b0 paused; b1 in flight; b2 Earth calendar; b3 in sunlight; b4 mission time valid | `FlightDriver.Pause`; scene; `GameSettings.KERBIN_TIME`; §4.1.1; an active vessel exists |
| 17 | u16 | Year (as KSP shows it, from 1) | The game's date formatter (*check*: `KSPUtil.dateTimeFormatter`) |
| 19 | u16 | Day of the year (from 1) | as above |
| 21 | u8 ×3 | Hour, minute, second | as above |
| 24 | u8 | Warp limit: the highest on-rails warp index allowed here now; 0 = rails warp not allowed | §4.1.2 |

**Sent** once a second of real time, and at once on a warp change, pause or unpause, vessel switch, scene change or game load.

**Rules** (owner, 2026-12-31 to 2027-01-01):
- The date comes from the game's own calendar, so it follows the Kerbin / Earth time setting and planet packs with other day lengths.
- During EVA the mission time is the kerbal's own; on boarding or a vessel switch it is the new active vessel's. Devices need no special handling: a vessel switch sends a new message at once.
- The actual warp rate is not sent: Simpit's FLIGHT_STATUS already carries the rate index.

**4.1.1 In sunlight.** True when no body's sphere lies on the line from the vessel to the Sun. The plugin's own check; bodies treated as spheres of their radius.

**4.1.2 Warp limit.** The highest index KSP allows at the current altitude over the current body (*check*: `TimeWarp.fetch.GetMaxRateForAltitude`), and 0 where KSP allows only physics warp (in atmosphere, or under acceleration).
- Why it matters: Simpit turns KSP's "Cannot warp faster than …" message off (`WarpControl.cs`: it crashed KSP for the author), so a press of [TIME WARP] > at the limit gives no feedback.
- With this byte the **>** key goes dark at the limit, as the WARP TO keys do when their event does not exist, and the Annunciator's TIMEWARP readout can show **MAX**.

**Used by:** the master's mission clock and its distribution (review §5); every display's MET (review AN-3, ID-12, R-7); the flight recorder (`Expansion_Flight_Recorder.md` §4); the Expansion's N33 / N36; the sequencer's mission-clock trigger; the Annunciator fault log times (AN-2); display sleep on pause (`Master_Firmware_Design.md`: "Simpit has no pause signal"); the Resource Display's rates in game time (below); the calendar date on any screen; the **>** key.

**Resource rates.** The Resource Display works out consumption rates over a time window and corrects them for warp. With game time in each sample, rate = change in level ÷ change in UT, exact at any warp, so no rate message is needed.

### 4.2 Group 1b: SOI change (203)

| Off | Type | Field | Source |
|---|---|---|---|
| 0 | double | Game time of the next SOI change; 0 = none | `Orbit.EndUT` when `patchEndTransition` is ENCOUNTER or ESCAPE |
| 8 | u8 | Next body | `Orbit.nextPatch.referenceBody` |
| 9 | u8 | Kind: b0–1 0 none, 1 encounter, 2 escape; b2 captured | transition; captured = the next patch is closed (eccentricity < 1) and does not end in an escape |
| 10 | float | Periapsis altitude at the next body, m (negative = below the surface datum) | `nextPatch.PeA` |
| 14 | float | Inclination at the next body, ° | `nextPatch.inclination` |
| 18 | double | Game time of periapsis at the next body | from the next patch (*check*: its time of periapsis) |

**Sent** when a device subscribes, on a vessel switch or load, when the body or kind changes, and when the time of the change moves by more than 1 s (at most once a second during a burn). Nothing is sent while it does not change.

**Rules:** the countdown is the device's job (field 0 minus 1a's UT), so it ticks smoothly between messages. Left out (owner): the next stock alarm, and the SOI change after next.

**Used by:** the SOI WARP TO key (lit only when a change is ahead, `Module_UI_Reference.md` §9.6); T+SOI and the Expansion's N34; encounter and escape cues; the periapsis at the next body (pass, aerobrake or impact, with `body_params.h` radius and atmosphere) and its inclination (capture orbit); the countdown to the capture burn.

### 4.3 Group 2: Propulsion (204)

| Off | Type | Field | Source |
|---|---|---|---|
| 0 | float | Vessel mass, t | `Vessel.GetTotalMass()` |
| 4 | float | Thrust now, kN | Σ `ModuleEngines.finalThrust` of running engines |
| 8 | float | Thrust available now, kN (in the current air pressure) | Σ each active engine's maximum at the current pressure (*check*: `ModuleEngines.MaxThrustOutputAtm`) |
| 12 | float | Isp now, s | Thrust-weighted: Σ thrust ÷ Σ (thrust ÷ `realIsp`); with no thrust, weighted by thrust available |
| 16 | float | Throttle actually applied, 0–1 | `Vessel.ctrlState.mainThrottle` |
| 20 | u8 | Engine status: b0–6 engines running (0–127); b7 flameout (an active engine has flamed out) | `EngineIgnited`, `flameout` |

**Sent** at 8 Hz while any engine runs, 1 Hz otherwise, and at once on staging or a flameout.

**Rule:** TWR is not sent. A device works it out as thrust ÷ (mass × local g), local g from `body_params.h` and the altitude.

**Used by:** every acceleration and burn-length figure (replacing `Mission_Autopilot.md` §2's estimate: the burn and landing autopilots, the suicide-burn cue and auto-ignition, the landing console's TWR override); the Expansion's N47 (mass) and N91 (TWR, throttle); Powered Descent's T/W meter and thrust pair (review ID-8); the NO THRUST checks (the spaceplane's SWITCH, the restart after FINISH stages, `Expansion_Master_Options_Design.md` §2), which can react to a flameout at once instead of after up to 5 s of measured acceleration.

### 4.4 Group 2b: Aerodynamics (205)

| Off | Type | Field |
|---|---|---|
| 0 | float | Drag, kN (the aerodynamic force against the surface velocity) |
| 4 | float | Lift, kN (the aerodynamic force across the surface velocity) |

**Sent** at 8 Hz while in atmosphere and not landed or splashed; silent otherwise.

**How it is measured:** not by adding up KSP's per-part drag, which is wrong when FAR or another aerodynamics mod is loaded. The plugin takes the vessel's non-gravitational acceleration (what KSP's g-meter shows; *check*: `Vessel.perturbation`) × mass, subtracts the thrust vector (Σ each running engine's thrust along its thrust transforms), and splits the rest along and across the surface velocity. Parachute drag is included, which is what a trajectory needs.

**Rules:** the drag coefficient is not sent: a device works out Cd·A = 2 × drag ÷ (air density × speed²) from Simpit's air density (ATMO_CONDITIONS) and speed, and the ballistic coefficient mass ÷ Cd·A with 2's mass. Angle of attack and sideslip come from Simpit's attitude and surface-velocity directions.

**Used by:** impact and landing predictions with drag on RE-ENTRY and POWERED DESCENT (today the impact figures assume none, `programs.cpp`); the suicide-burn calculation in air; the ascent predictors (review ID-5); terminal velocity.

### 4.5 Group 2c: Angular rates (206)

| Off | Type | Field |
|---|---|---|
| 0 | float | Pitch rate, °/s |
| 4 | float | Yaw rate, °/s |
| 8 | float | Roll rate, °/s |

**Source:** `Vessel.angularVelocity` (rad/s, in the vessel frame; *check* its axes), converted to §3.3's signs. **Sent** at 8 Hz in flight, computed in the physics step.

**Used by:** every attitude loop's damping, replacing the filtered first difference (`Hold_Mode_Autopilot.md` §2): KILL REL, POINTING, the hold modes, the entry autopilot's rotation commands (`attitude_controller.cpp`, `point_autopilot.cpp`, `hold_autopilot.cpp`); the rate pointers on the SPACECRAFT attitude indicator (review ID-1).

### 4.6 Group 2d: Control authority (207)

| Off | Type | Field |
|---|---|---|
| 0 | float ×3 | Maximum angular acceleration about pitch, yaw, roll, °/s² |
| 12 | float ×3 | Maximum RCS translation acceleration fore/aft, up/down, left/right, m/s² |

**Source:** the available torque of every torque provider (reaction wheels, RCS, engine gimbals, control surfaces; *check*: `ITorqueProvider.GetPotentialTorque`) ÷ the vessel's moment of inertia (`Vessel.MOI`). RCS translation: Σ of each RCS thruster's force along the axis ÷ mass. Each axis gives the **smaller** of its two directions. RCS counts only while RCS is on.

**Sent** on change (staging, docking, undocking, RCS switched, a part lost), when a value drifts by more than 5 % (fuel burn changes the moment of inertia), and at 1 Hz in atmosphere, where control surfaces' authority changes with speed.

**Used by:** autopilot gains that scale to the craft, addressing `Hold_Mode_Autopilot.md`'s "very light or very draggy craft will need gain changes"; docking approach speeds matched to the RCS available; the burn autopilot's turn time to the burn attitude, so it starts turning on time.

### 4.7 Group 3: Position (208)

| Off | Type | Field | Source |
|---|---|---|---|
| 0 | float | Latitude, ° | `Vessel.latitude` |
| 4 | float | Longitude, ° (−180 to 180) | `Vessel.longitude` |
| 8 | float | Terrain height under the vessel above sea level, m (negative = sea floor) | `CelestialBody.TerrainAltitude(lat, lon, true)` |
| 12 | u8 | Surface slope under the vessel, ° (0–90); `0xFF` unknown | §4.7.1 |
| 13 | float | Terrain ahead: the highest terrain along the ground track over the next 20 s, m; NaN unless flying | §4.7.2 |

Floats are exact to about 0.1 m on Kerbin and about 1 m on Jool. **Sent** at 4 Hz.

**4.7.1 Slope.** From terrain heights sampled 5 m either side of the vessel, north–south and east–west. Sent below 5 km over the terrain; `0xFF` above, where it means nothing.

**4.7.2 Terrain ahead.** Terrain heights sampled each second along the surface velocity's track for 20 s; the highest is sent. Only while flying (situation FLYING).

**Rules:** distance and bearing to any point (KSC, a flag, a landing site) are worked out on the device from latitude and longitude.

**Used by:** the rover map, replacing dead reckoning (`Screen_ROVR_Map.ino`); downrange on ASCENT and in the flight recorder (`Expansion_Flight_Recorder.md` §5a); the Expansion's N43, now offered; the landing target mode E-36; slope as a landing and rover roll-over caution; terrain ahead as a look-ahead terrain warning for the aircraft GPWS, which has none today (`KCMk1_Annunciator/README.md`, GPWS).

### 4.8 Group 3b: Predicted impact point (209)

| Off | Type | Field |
|---|---|---|
| 0 | float | Latitude of impact, ° |
| 4 | float | Longitude of impact, ° |
| 8 | double | Game time of impact; 0 = the path does not meet the ground |
| 16 | float | Terrain height at the impact point, m |

**How:** the plugin steps along the current orbit (`Orbit.getPositionAtUT`), turning the body underneath by its rotation for the time elapsed, compares the altitude with `TerrainAltitude` at each point, and narrows the crossing by halving. A few hundred terrain lookups a second.

**Sent** at 1 Hz while the path meets the ground, and once with time 0 when it stops doing so.

**Rules:** no drag. On airless bodies the point is exact; during a burn it is where the vessel would hit if the engines stopped now. On a body with an atmosphere it is a vacuum figure, and the display says so; a device may correct it roughly with 2b.

**Used by:** POWERED DESCENT and the landing autopilot (ground height where the vessel will arrive, not under it now); the landing point on the rover and landing maps; time to impact, which assumes flat sea-level ground today (the Expansion's P23 and N63).

### 4.9 Group 3c: Active navigation waypoint (210)

| Off | Type | Field |
|---|---|---|
| 0 | float | Latitude, ° |
| 4 | float | Longitude, ° |
| 8 | float | Altitude above sea level, m |
| 12 | u8 | Body (`0xFF` = no waypoint) |
| 13 | text | Name (≤ 19) |

**Source:** the waypoint selected for the navball (a contract site or a custom waypoint placed in map view; *check*: `NavWaypoint` / `FinePrint.WaypointManager`). **Sent** on change.

**Used by:** landing targets for E-36 (`Expansion_Autopilot_Modes.md`); the destination for the aircraft NAV screen and the rover map, picked in KSP's map instead of typed on the keypad.

### 4.10 Group 3d: Biome (211)

Payload: the biome's display name (≤ 32), empty where there is none. **Source:** the biome at the vessel's latitude and longitude (*check*: `ScienceUtil.GetExperimentBiome`). **Sent** on change.

**Rule** (owner, 2027-01-01): no science-situation byte. A device works out the situation (landed, splashed, flying low or high, in space near or high) from Simpit's situation and `body_params.h`'s `flyHigh`, `lowSpace` and `highSpace`.

**Used by:** any screen that names the place (e.g. VEHICLE INFO, the flight recorder's events); science, if it comes to the controller.

### 4.11 Group 4a: Target identity (212)

| Off | Type | Field |
|---|---|---|
| 0 | u8 | Type: 0 none, 1 vessel, 2 body, 3 flag, 4 docking port, 5 other |
| 1 | u8 | The body it orbits (for a body, its parent) |
| 2 | text | Name (≤ 30) |

**Source:** `FlightGlobals.fetch.VesselTarget` (an `ITargetable`: a `Vessel`, with `vesselType` Flag for flags; a `CelestialBody`; a `ModuleDockingNode`), its display name and `GetOrbit().referenceBody`. **Sent** on target change.

**Used by:** the target's name on TARGET and DOCKING; the same-body check for rendezvous (`Expansion_Autopilot_Modes.md` §3.3); TGT's vessel-or-flag choice on landing, which the crew makes by hand today (`Expansion_Autopilot_Modes.md` §10.2).

### 4.12 Group 4b: Target orbit (213)

Payload: **the same eight floats, in the same order and units, as Simpit's ORBIT message** for the vessel's own orbit (eccentricity, semi-major axis, inclination, longitude of the ascending node, argument of periapsis, true anomaly, mean anomaly, period), copied from the target's `Orbit` as Simpit's `Telemetry.cs` copies the vessel's. One parser reads both. The anomalies are for the moment of sending.

**Sent** on target change, and at 1 Hz only while the target's orbit is changing (a vessel under thrust). A body's orbit is sent once.

**Used by:** the rendezvous transfer, which works the target's orbit out today (E-38); relative AN / DN (N90); with a body as target, a **live phase angle** and ejection timing on P40 TRANSFER, which assumes no body positions today (`programs.h`).

### 4.13 Group 4c: Closest approach (214)

| Off | Type | Field |
|---|---|---|
| 0 | double | Game time of the closest approach; 0 = none found |
| 8 | float | Distance at closest approach, m |
| 12 | float | Relative speed at closest approach, m/s |

**Source:** the search KSP uses for its map markers (*check*: `Orbit.SolveClosestApproach`), within KSP's own window (the next orbit or two, and the current patch). **Sent** at 1 Hz while a target is set.

Simpit's Arduino library 2.4.0 has an "intersects" message (60), but it is sent only by Simpit for KSP 2; the KSP 1 plugin has no such provider.

**Used by:** the rendezvous modes (how close the transfer gets, when to brake); TARGET's "closest 1.2 km in 14:32"; the R against Ṙ plot (review ID-10).

### 4.14 Group 4d: Docking alignment (215)

| Off | Type | Field |
|---|---|---|
| 0 | float | Axis pitch error, ° (own axis against the target port's axis, up positive) |
| 4 | float | Axis yaw error, ° (right positive) |
| 8 | float | Roll difference, ° (−180 to 180) |
| 12 | float | Sideways offset from the port's axis, horizontal, m (right positive) |
| 16 | float | Sideways offset, vertical, m (up positive) |
| 20 | float | Distance along the port's axis, m |

**Source:** the transform of the part the vessel is controlled from (`Vessel.ReferenceTransform`) against the target port's node transform (`ModuleDockingNode.nodeTransform`, forward = the way the port faces). Offsets and distance are measured in the target port's frame, with the own vessel's roll. **Sent** at 8 Hz, computed in the physics step, while the target is a docking port within 200 m; silent otherwise and once docked.

**Rule:** measured from the part controlled from. KSP's docking practice is to "control from here" on the own port; if the cockpit is the control point the figures are for the cockpit's axis, and the DOCKING screen should remind the pilot.

**Used by:** review ID-9's standoff cross, separating rotate (axis errors) from translate (offsets); a docking approach autopilot that flies down the axis; ports that must be clocked (non-round mod ports) through the roll difference.

### 4.15 Group 5: Vessel status (216)

| Off | Type | Field |
|---|---|---|
| 0 | u8 | Parachutes: b0–1 safety (0 none, 1 safe, 2 risky, 3 unsafe); b2–4 state (0 none, 1 stowed, 2 armed, 3 partly open, 4 open, 5 cut) |
| 1 | u8 | Docking port of the part controlled from: 0 none, 1 ready, 2 acquiring, 3 docked, 4 disengaging, 5 closed (shielded) |
| 2 | u8 | Ground contact: high nibble legs and wheels touching, low nibble how many there are (each 0–15) |
| 3 | u16 | Deployables, 3 bits each from b0: gear, solar panels, antennas, radiators. 0 none fitted, 1 retracted, 2 moving, 3 deployed, 4 broken, 5 mixed |
| 5 | u8 | Next stage: engines it will ignite |
| 6 | u8 | Next stage: high nibble decouplers, low nibble parachutes it will fire |

**Sources:**
- Parachutes: the worst `deploymentSafeState` among chutes not yet open, and the furthest `deploymentState` (*check* both names), over all `ModuleParachute`.
- Docking: `ModuleDockingNode.state` of the part controlled from.
- Ground contact: `ModuleWheelBase.isGrounded` (landing legs are wheel modules in KSP 1.12).
- Deployables: `ModuleWheelDeployment`, `ModuleDeployableSolarPanel`, `ModuleDeployableAntenna`, `ModuleDeployableRadiator` and their `deployState`. Any broken reads broken; any moving reads moving; all one state reads that state; otherwise mixed.
- Next stage: parts whose `inverseStage` is the next stage, counting engines, decouplers (`ModuleDecouple`, `ModuleAnchoredDecoupler`) and parachutes.

**Sent** on change. 7 bytes: the deployables take 3 bits each, not the 2 first discussed, so that "none fitted" and "mixed" can be told apart.

**Rule** (owner, 2027-01-01): control level is not sent; Simpit's FLIGHT_STATUS carries it (flags b4–5, `getControlLevel()`), and the Information Display and the Expansion already read it.

**Used by:**
- Parachutes: the CHUTE buttons and the Annunciator's chute cues take KSP's own verdict in place of the dynamic-pressure rule (`Expansion_Page_Graphics.md` §6.2); whether the chutes actually opened.
- Docking port: the DOCKING screen and C&W (acquiring, docked).
- Ground contact: touchdown confirmed by contact (review AN-5's blue CONTACT); uneven settling.
- Deployables: review AN-4's talkbacks (stripes while moving, red when broken).
- Next stage: auto-staging checks the next stage has engines; the STAGE key or a display can show what is coming.

## 5. The Plugin

### 5.1 Shape

One assembly, `KCMk1Companion.dll`, in `GameData/KCMk1Companion/Plugins/`, with:

| Class | Job |
|---|---|
| `Companion` | `[KSPAddon(KSPAddon.Startup.Instantly, true)]`, kept across scenes (`DontDestroyOnLoad`). Finds Simpit's events (§5.2), holds the channel table, runs the schedule |
| `Channel` | One per message: its id, its `toSerial` and force-send events, its send rule, the last payload sent, its timer |
| One builder per message | Reads the game and fills a payload. Builders for 3b, 4c and 2d run only for channels a device has asked for (§5.3) |
| `Encoder` | Writes little-endian fields into a `byte[]`. Plain C#, no KSP types, so it can be unit-tested without the game |
| `Settings` | Reads `GameData/KCMk1Companion/PluginData/Settings.cfg`: channel base, rates, verbose logging |

### 5.2 Start-up

Simpit creates its events in its own `Start()` (also `Startup.Instantly`). The companion looks them up in `Start()` and, if Simpit is not ready yet, again once a second until it is. If Simpit is not installed, the companion logs one line and does nothing.

### 5.3 Schedule

- **Update (every frame, real time):** timers for the time-based rules of §3.1; change detection for the on-change messages (a message is sent when its payload differs from the last one sent, with the thresholds of §4).
- **FixedUpdate (physics step):** 2b, 2c and 4d, whose values are physics quantities.
- **Events:** KSP's game events trigger immediate sends: warp change, pause and unpause, vessel switch, scene change, game load, staging, target change (*check* the event names in `GameEvents`).
- **Force-send:** each channel listens on `onSerialChannelForceSend<id>` and sends at once. The first force-send on a channel also marks it **wanted**: the costly builders (3b, 4c, 2d) run only for wanted channels. Simpit does not tell an add-on when a device unsubscribes, so a channel stays wanted until KSP restarts.
- **Thread:** everything is fired on Unity's main thread, as Simpit's own providers do; Simpit queues the bytes for its serial thread.
- **Faults:** each builder runs in its own try/catch; a failing builder logs once and its channel stays silent, so one bad value cannot stop the rest.

### 5.4 Cost in the game

All builders except three are field reads. 3b does a few hundred terrain lookups a second, 4c one closest-approach search a second, 2d a sum over torque providers only on change. Nothing allocates per frame (payload buffers are reused).

## 6. Bandwidth

Per Simpit port, with every channel wanted at its highest rate and about 5 bytes of Simpit framing per message:

| Message | Bytes with framing | Rate | B/s |
|---|---|---|---|
| 2 Propulsion | 26 | 8 Hz | 208 |
| 2b Aerodynamics | 13 | 8 Hz | 104 |
| 2c Rates | 17 | 8 Hz | 136 |
| 4d Docking | 29 | 8 Hz | 232 |
| 3 Position | 22 | 4 Hz | 88 |
| 1a, 3b, 4b, 4c | about 30 each | 1 Hz | about 120 |
| **Total, worst case** | | | **about 900 B/s** |

That worst case never occurs (4d and 2b are not sent together in practice, and most channels are on-change). It is well under 10 % of even a 115,200-baud link, and the Teensy's USB serial is faster than that.

## 7. What Each Device Does

### 7.1 The master

- **Receiving:** the plugin's channels join the `kInbound` table in `simpit_link.cpp`, so they get the same receive counts and message ages on the `simpit` console command as Simpit's own. Parsers store into a new `g_plugin` structure beside `g_vessel`, each group with the time it arrived.
- **Freshness:** a group older than twice its send interval (on-change groups: never stale while the link is up) is stale, which review R-3 shows as grey with `M`.
- **Presence:** §3.6. `g_plugin.present` and the protocol version are on the console and in the Sys Info Display's version list.

### 7.2 The displays and the Expansion

**Direct subscription** (owner, 2027-01-01). Each 7" display and the Expansion subscribes on its own Simpit port to the channels it draws, and gets the game's value with no I2C traffic. The master subscribes to what its own logic needs. The same value reaches every device from the same game frame, so the panels agree without the master relaying it.

| Device | Channels | For |
|---|---|---|
| Master | 200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 212, 213, 214, 215, 216 | The autopilots and arbiter, the sequencer, the Time Control keys (SOI, the **>** limit), display sleep on pause, the clock fallback |
| Annunciator | 200, 201, 202, 203, 204, 208, 216 | MET and fault-log times, MAX on TIMEWARP, SOI cues, flameout, the GPWS look-ahead, chute state, CONTACT, talkbacks |
| Information Display 1 (vehicle) | 200, 201, 202, 204, 206, 208, 216 | MET, TWR and thrust, rate pointers, position, status |
| Information Display 2 (mission phase) | 200, 201, 202, 203, 204, 205, 208, 209, 210, 211, 212, 213, 214, 215, 216 | Every phase screen: SOI, impact, waypoint, target, docking |
| Resource Display | 200, 202 | Rates in game time, in sunlight |
| Expansion | 200, 201, 202, 203, 204, 205, 208, 209, 210, 211, 212, 213, 214, 216 | The recorder, the programs and nouns, the sequencer's display |

The two Information Displays run the same firmware; each subscribes by its unit role (`INFO_DISP_UNIT`). Lists are a starting point and follow the features as they are built.

**The clock without the plugin.** Each device sees for itself whether the plugin is there (§3.6). While it is absent, the master sends its estimated clock over I2C, as review §5 decided, and the displays use it, marked estimated (R-7). When the plugin is present the master stops sending it and every device reads 202.

**Pause.** The master still sends CMD_SLEEP and CMD_WAKE on pause, now driven by 202's paused flag, so the panels that do not subscribe to 202 sleep too.

## 8. Fallbacks and Open Questions

### 8.1 Build order

Recommended in four steps, each useful alone:

1. **Identity, body list, 1a Time, 1b SOI change.** The clock for review §5, the SOI key, display sleep on pause.
2. **2 Propulsion, 2c Rates, 5 Status.** The biggest estimate removed; the attitude loops; talkbacks and chute state.
3. **3 Position, 3b Impact, 4a–4c Target.** The maps, landing, rendezvous.
4. **2b Aerodynamics, 2d Authority, 4d Docking, 3c Waypoint, 3d Biome.**

### 8.2 Questions for the owner (all answered)

1. **Who subscribes to what.** Decided (owner, 2027-01-01): direct subscription; §7.2.
2. **Channel base.** Decided (owner, 2027-01-01): 200, a setting on both sides (§3.1).
3. **Name and place.** Decided (owner, 2027-01-01): `KCMk1Companion` (the DLL and `GameData/KCMk1Companion/`), source in `Software/KCMk1_Companion/` (C#), MIT like the rest of the repository.
4. **Distribution.** Decided (owner, 2027-01-01): a zip of `GameData/KCMk1Companion/` attached to this repository's releases. SpaceDock or CKAN only if other builders want it.
5. **Asking the Simpit team** whether the by-name events are meant to stay. Decided (owner, 2027-01-01): not asked; the fallback of §2.3 covers a change.

### 8.3 Without the plugin

| Group | What devices do without it (today's behaviour) |
|---|---|
| 1a Time | The master's estimated clock (real time × warp), shown as estimated (R-7) |
| 1b SOI | The SOI key lit whenever out of atmosphere; no T+SOI |
| 2 Propulsion | The acceleration estimate (`Mission_Autopilot.md` §2); NO THRUST after 5 s |
| 2b Aerodynamics | No drag in predictions |
| 2c Rates | The filtered first difference |
| 2d Authority | Fixed gains |
| 3 Position | Dead reckoning; N43 OPR ERR |
| 3b Impact | Flat sea-level ground |
| 3c, 3d | Nothing |
| 4a–4c | As today |
| 4d | Nos.Off and the approach path only |
| 5 Status | The dynamic-pressure chute rule; commanded states only |

## 9. Build, Install and Test

- **Build:** a .NET Framework class library (Simpit targets v4.0; KSP 1.12's Mono runs 4.x), referencing `Assembly-CSharp.dll`, `Assembly-CSharp-firstpass.dll` and the `UnityEngine*.dll` files from the player's own `KSP_x64_Data/Managed`, which cannot be put in the repository. Two ways: Visual Studio with a `KSPDIR` variable, as Simpit's `BUILDING.md`; or `dotnet build` with the community's KSPBuildTools package.
- **No Simpit reference:** the plugin finds Simpit's events by name, so it does not link against Simpit's GPL-3 DLL.
- **Install:** copy `GameData/KCMk1Companion/` into KSP's `GameData`, beside `KerbalSimpit/`. No Simpit settings change.
- **Tests without KSP:** `Encoder` and each payload layout, with `dotnet test`, against the byte tables of §4. The same byte sequences become fixtures for the master's host tests (`Software/KCMk1_Master/tools/host_build.py`), so both ends are checked against one definition.
- **Tests in KSP (owner's PC):** a bench list per build step of §8.1. First: the identity and body list arrive after a handshake; 1a's UT matches KSP's clock through warp, pause, a quicksave and quickload, and a revert; 1b counts down to a Mun encounter and to an escape.

## 10. Revision Plan

All of §8.2 is answered. Next, step 1 is built (the plugin and the master's receiving side, with the fixtures).

## 11. Later

Considered with the owner and left for later: science ready, part count, sunrise and sunset at the vessel, the node's burn direction in the orbital frame (Simpit already gives its navball heading and pitch), thrust at sea level for planning landings. Out: crew names and roles, the hottest part by name, crew unconscious, the next stock alarm, the SOI change after next, the actual warp rate, TWR, the drag coefficient. Phase 2: commands (maneuver nodes, target selection, the stock Alarm Clock).

## 12. Owner's Decisions

| Date | Item | Decision |
|---|---|---|
| 2026-12-31 | Source of game time | Research a companion plugin before committing |
| 2027-01-01 | Phase 1 | Read-only values; no commands |
| 2027-01-01 | 1a | UT, MET, flags (paused, in flight, Earth calendar, in sunlight), the game's calendar date, warp limit. EVA: the kerbal's own MET. No actual warp rate (Simpit has the index) |
| 2027-01-01 | 1b | SOI change as its own on-change message: time, next body, kind with a captured bit, periapsis, inclination and periapsis time at the next body. No stock alarm |
| 2027-01-01 | 2 | Mass, thrust, thrust available, Isp, throttle, engine status. No TWR |
| 2027-01-01 | 2b, 2c, 2d | Drag and lift (in atmosphere only); angular rates; control authority |
| 2027-01-01 | 3, 3b–3d | Position with slope and terrain ahead; predicted impact; active waypoint; biome name (no situation byte) |
| 2027-01-01 | 4a–4d | Target identity, orbit, closest approach, docking alignment |
| 2027-01-01 | 5 | Parachutes, docking port, ground contact, deployables, next stage. No control level (in Simpit) |
| 2027-01-01 | Subscription | Each display and the Expansion subscribes directly to what it draws; the master to what its logic needs, and sends its estimated clock over I2C only while the plugin is absent (§7.2) |
| 2027-01-01 | Channel base | 200 (channels 200–216), a setting in the plugin and in each device |
| 2027-01-01 | Name | `KCMk1Companion`; source in `Software/KCMk1_Companion/`; MIT |
| 2027-01-01 | Distribution | A zip in this repository's releases |
| 2027-01-01 | Simpit team | Not asked; rely on the fallback |

## 13. References

- Kerbal Simpit Revamped, KSP 1 plugin: github.com/Simpit-team/KerbalSimpitRevamped, tag v2.3.1 (29 Sep 2023) and branch `develop` (29 Apr 2024). Files: `KerbalSimpit/KerbalSimpit.cs`, `KSPSerialPort.cs`, `KerbalSimpitPackets.cs`, `Providers/Telemetry.cs`, `Providers/FlightProviders.cs`, `Providers/WarpControl.cs`, `KerbalSimpitConfig.cs`, `BUILDING.md`.
- Kerbal Simpit Revamped Arduino library 2.4.0 (20 Feb 2024): github.com/Simpit-team/KerbalSimpitRevamped-Arduino; `src/KerbalSimpit.cpp`, `src/PayloadStructs.h`, `src/KerbalSimpitMessageTypes.h`.
- KSP API reference: anatid.github.io/XML-Documentation-for-the-KSP-API (older KSP; names confirmed there: `Planetarium.GetUniversalTime`, `Vessel.missionTime`, `Vessel.launchTime`, `Orbit.patchEndTransition`, `Orbit.EndUT`, `Orbit.UTsoi`, `Orbit.nextPatch`).
- KSPBuildTools: github.com/KSPModdingLibs/KSPBuildTools.
- Version note: the repository lists "Kerbal Simpit Revamped 2.4.0" (`Hardware_Reference.md` §2); 2.4.0 is the Arduino library, and the newest KSP 1 plugin is 2.3.1 (`Display_Heritage_Review.md` §5).
