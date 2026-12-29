![Kerbal Controller Mk1](../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KCMk1_Master

The new master firmware for the Kerbal Controller Mk1: Teensy 4.1 on the Ctrl Module (KC-01-1701 V2.0). It replaced `Software/Controller_Main`, deleted at the cutover (stage 8); its autopilots were ported here (stage 7).

| | |
|---|---|
| **Version** | 0.19.0 (`KCM_MASTER_VERSION_MAJOR` / `_MINOR` / `_PATCH`, `config.h`; `KCM_MASTER_VERSION` is built from them). 0.19.0 (expansion spec E-46, `Expansion_Verbs.md` §8): the expansion's command verbs, four opcodes sent to KSP only in flight with the link up, ACKed either way: **0x63 WARP_TO** (1 Ap, 2 Pe, 3 the next node, 4 the SOI change, 5 morning; negative: that many seconds from now), **0x64 CAMERA** (0 the next mode, else flight camera mode 2–6), **0x65 ACTION_GROUP** (1–255 toggles that custom action group; −1 to −40 the group within the panel's control group, through `cagNumber()`), **0x66 KEY** (a virtual key, its modifier in bits 8–10, bit 11 a 1 s hold; X and Z alone, THR CUT and THR FULL, refused while an autopilot holds the throttle). The 19-byte versions frame **0xB5** goes to the expansion on finding it and every 2 s (`extBuildVersions()`): the master's version and the Sys Info Display's, 0xFF for the Information, Annunciator and Resource Displays, whose versions the master does not read; the expansion's V91 lists them. 0.18.0 (expansion spec E-31, E-32, E-33, E-38; `Expansion_Autopilot_Modes.md` §2, §3, §5, §11): the burn executor's rendezvous modes, armed from the expansion. **CIRC** (mode 5, opcode 0x45: 1 at Ap, 2 at Pe): the circular speed at the apsis, cut on the horizontal speed against the circular speed, so it passes through circular smoothly; Pe below the safe height and Ap on a hyperbola refused (`Pe IN ATMOSPHERE`, `NO Ap`). **MATCH PLANE** (mode 6, 0x46: 1 AN, 2 DN): the target's plane from its state vector (the expansion's P42 method), ANTI-NORMAL at the AN, NORMAL at the DN, cut on the live relative inclination; `ALIGNED`, `TGT SOI`, `NO TARGET`. **KILL REL** (mode 7, 0x47: 1, or 2 with FAR confirmed): the straight-line closest approach, the stop point held off at HOLD AT, ignition half the burn before; steered by the master's own attitude loop with SAS off; the engine cut at 1 m/s and, with RCS on, an RCS finish to 0.1 m/s (30 s at most); `FAR` past 1/8 of an orbit, `KILL NOW` when opening, `TOO CLOSE` inside HOLD AT / 2. **TRANSFER** (mode 8, 0x62: 1, or 2 with MATCH FIRST confirmed): a Hohmann half-orbit to the target's orbit, both orbits by Kepler's equation, the burn at the first window found, cut on the opposite apsis, the closest approach over the transfer's last quarter; refused over 5° (`MATCH FIRST`); at DONE the closest approach as flown, and KILL REL armed on it. The orbital frame 0xA8 grows to 60 bytes (byte 6 the mode's choice, byte 7 bit 0 KILL REL armed by TRANSFER, floats [11] [12] the closest approach and its time); the expansion gets 60, Information Display 2 the first 52. P35 gets the orbital frame as P30 does. Reasons 25–32 appended. Fixes: the target's relative velocity is reversed at ingest (Simpit sends the vessel's relative to the target, the master read it the other way round), so APPR closes at its set rate instead of opening and FOLLOW's closing term pushes the right way; the burn module's cross product had the wrong sign in the left-handed navball frame, so APPR's vertical translation pushed a vertical drift the wrong way; a burn waiting more than 10 s after EXEC no longer drops back to PLANNED as RE-PLANNED (ignition times are compared at the same instant); a target cleared in FLIGHT_STATUS is gone at once. Selftest stage 10 flies each mode in a two-body simulator. 0.17.0 (expansion spec §4.4): the build switch `KCM_EXPANSION` (`config.h`, default 1). Built with 0, for a controller that will never have the Expansion Module, nothing of the EXT link is built: Wire1 is not started, no frame goes out, the boot line reads EXPANSION NOT BUILT and `ext` says so; selftest stage 9 checks that build instead. 0.16.0 (expansion spec E-42, the checklists; I2C spec v2.28): every EXT cycle, demo too, the 21-byte panel-state frame 0xA3 goes to the expansion (`extBuildPanelState()`): the 16 switches, which inputs are known, mode and control group, CAG 13–39 at the current control group, the SAS mode, the warp index, the GPWS mode and threshold, the Pre-Warp lead, trim, ACTIONSTATUS, both Information Displays' screens and AUTO bits (status byte 1 bit 3, InfoDisp 1.29.0) and the Resource Display's preset (its status grows to 5 bytes in ResourceDisp 3.18.0; 4 accepted, and a byte padded to 0xFF reads as unknown). 0.15.0 (expansion spec E-22, E-23; I2C spec v2.27): the Information Displays' summary grows to 10 bytes, byte 9 counting the expansion's MARK presses mod 256 (`idlMark()`), so Information Display 2 drops a mark on the ROVER MAP (InfoDisp 1.28.0); the expansion's own summary stays 9 bytes. While an aircraft mode is engaged the aircraft frame (0xA6) also goes to Information Display 1 every 100 ms, for the AIRCRAFT screen's targets. 0.14.0: the Expansion Module (0x15) on EXT, Wire1, per I2C spec §15.5 (`ext_link.*`): the boot probe and line (EXPANSION vX.Y.Z, or EXPANSION NONE as information), the 14-byte status read every 100 ms and at once on EXT_INT_1 (at most every 10 ms), its commands through Info Display 2's handler and engage rules with their own sequence number (HOLD_AP_OFF ACKed and ignored, MARK ACKed), CONTROL, the summary and the frame for the program on screen (every fifth cycle the flying autopilot's, when another flies), BACKLIGHT with the 7" displays; absent after three bad reads, re-probed every 5 s with a stuck-bus recovery on EXT; EXT counts kept apart from the main bus. `KCM_EXT_100KHZ` drops EXT alone to 100 kHz. The Info Display 2 frames are now built by `idlBuildFrame()`, shared by both consoles. 0.13.0: the landing autopilot's BRAKE places its ignition point by integrating the burn (`lpBrakeIgnitionAlt()`): full thrust against the surface velocity, gravity less the centrifugal term of the horizontal speed, the acceleration derated by its source's safety factor; the latest ignition whose burn ends MARGIN above the ground, less the 2 s latency. The closed form took the whole speed as vertical and, from 20 km over the Mun at 480 m/s across, fired at 16.5 km and finished braking about 16 km up; it now fires at about 5.3 km. BRAKE hands over to DESC when the total surface speed is down to the descent rate, not the vertical speed alone (which left horizontal speed for DESC, which holds only vertical). Information Display 1.24.0's DE-ORBIT runs the same integration. 0.12.0: with no console on Info Display 2's screen, the master pushes the full status frame of the autopilot that is flying (orbital, landing, aircraft, rover, then ascent), so the flight-phase screen can draw that autopilot's marks (Info Display 1.24.0, which no longer switches to the console). 0.11.0 (pre-order review follow-ups, `Preorder_Review.md` §5, 7.3.2, 7.3.3): RST (pin 2) is used: open drain, pulled low for `RST_PULSE_MS` (10 ms) at start-up (boot step 1) and on MSTR RESET, then released to an input, never driven high, so the four 7" displays restart their I2C targets (display firmware Annunciator 3.11.0, Info Display 1.20.0, Resource Display 3.16.0); the safe lines (pins 31, 8, 35, 34) have the Teensy's 100 kΩ pull-down, so an unplugged panel cannot float ABORT or STAGE; the EMC2101's FAN pin is kept in open-drain PWM mode (CONFIG bit 4, DAC, cleared at setup; fan curve unchanged); `KCM_I2C_100KHZ` (default 0) drops the BUS to 100 kHz if bench rise times are poor. 0.10.5: versions are three-place (I2C spec v2.22): the 8-byte module identity is read (the 5-byte form, with no sketch version, and the old 4-byte form, with no patch either, accepted) and each module's sketch and library versions show as `2.1.0 / lib 2.5.0` (one X.Y.Z when they are equal, `-` for an unknown sketch version, X.Y for an unknown patch) on the boot lines' Serial form, in `modules` and in the re-probe log; the Sys Info STATUS frame carries the master's patch at byte 27 (28 bytes); the Sys Info Display's 5-byte status read is read (4 accepted) and its version logged. 0.10.4: the A/P switch's on position is named ENAB (was ARM) on the boot screen, console and log, matching the panel engraving. 0.10.3: the INT lines have the Teensy's 100 kΩ pull-down, so an empty slot's line no longer floats during INT learning; EXT_INT_2 has the pull-up. 0.10.2: ENGINE SAFE shows the ENG SAFE reason on the aircraft, rover and landing consoles too, not only the orbital one. 0.10.1: the ascent autopilot disarms on a vessel or scene change, like the other autopilots |
| **Design** | `Documents/Developer/Master_Firmware_Design.md` |
| **Hardware** | `Documents/Developer/Hardware_Inventory.md` |
| **Protocols** | `Documents/Developer/I2C_Protocol_Specification.md` (display carriers, BACKLIGHT and input test frames: §15.3; Sys Info Display: §15.4) |
| **Status** | All eight stages built (design §16); `Controller_Main` deleted. Not yet run on hardware: the bench checks below come next |

## Building

- **Board:** Teensy 4.1, **USB Type: Dual Serial**. `Serial` is the debug console; `SerialUSB1` is the KerbalSimpit link. Point KSP's Simpit `Settings.cfg` at the second COM port.
- **Libraries:** KerbalSimpit 2.4.0; WDT_T4 and EEPROM (ship with Teensyduino); KerbalModuleCommon (`Software/Modules/libraries`, the modules' shared header: type ids, commands, LED states, packet sizes).
- **Expansion Module:** `KCM_EXPANSION` in `config.h` (or `-DKCM_EXPANSION=0`). 1, the default, builds the EXT link and serves a controller with or without the expansion (EXPANSION NONE when it is not fitted). 0 leaves the link out entirely, for a controller that will never have one. The other firmware's switches are listed in `Expansion_Module_Spec.md` §4.4.
- **Layout:** `KCMk1_Master.ino` holds `setup()` and `loop()` only. Every other part is a `.cpp` / `.h` pair, compiled on its own, so nothing depends on the IDE's prototype generation.

## What it does so far

| Part | Files | Does |
|---|---|---|
| Boot | `boot.*` | Runs the start-up steps. Each step reports a line to the Sys Info Display (a short form that fits two rows, `bootLineS()`) and to Serial (the long form); a step that times out shows in red and start-up carries on. The Sys Info Display stays on its boot screen until KSP connects or demo is on |
| Sys Info Display | `sysinfo.*` | Boot lines (short forms; kept and replayed if the display answers late, the first marked REPLAY), heartbeat with the flight-scene bit, the 28-byte status frame (supply, fan, links, module present / FAULT masks, I2C errors, uptime, version X.Y.Z), the switch-error list, the backlight frame. Display firmware: `Software/Displays/KCMk1_SysInfo` |
| Displays | `carriers.*` | The four 7" displays' commands every 100 ms with PROCEED, byte for byte as the old master; status reads every 500 ms (each display's own KSP link, and Info Display 1's screen; the last good packet of each is kept for the input test screen). The BACKLIGHT frame `[0xB8, flight %, standby %, 0]` to all four at once on a change and every 2 s; levels from `BL_FLIGHT_PCT` 70 / `BL_STANDBY_PCT` 20, changed with `backlight` (GitHub #47) |
| Input test | `input_test.*` | While Info Display 1 reports screen 18 (its input test screen, design §13.1), page 0 (every input, 40 bytes, sync 0xAB: presence, FAULT, the button modules' state words as sent) every 100 ms, and page 1 (INT lines, GPWS / Pre-Warp values, lifecycles, 24 bytes) and page 2 (the four 7" displays' last status, 24 bytes) every 500 ms; byte layout in `input_test.h`. Adds up the ENC2 count since boot |
| KSP link | `simpit_link.*` | Non-blocking handshake every 2 s while KSP is down; inbound dispatch by table; SIMPIT LOST after 5 s of silence in flight, re-handshake after 10 s |
| KSP send gate | `ksp_out.*` | The only way to send to KSP; sends nothing in demo or while the link is down |
| I2C | `i2c_bus.*` | Every transaction counted and logged; a bus held low is clocked free. 400 kHz, or 100 kHz with `KCM_I2C_100KHZ` = 1 (`config.h`, or `-DKCM_I2C_100KHZ=1`). EXT (Wire1, the expansion) runs through the same code with its own counts, and its own `KCM_EXT_100KHZ` |
| Board | `board.*` | Reset cause, watchdog (5 s, warning 0.5 s before), breadcrumb, reboot-loop guard, device probes, display reset (RST open drain: 10 ms low, then released; at start-up and on MSTR RESET, from 0.11.0). From stage 8: the 12 V power monitor (INA228, 4 Hz, low-supply warning), the fan from the EMC2101's internal temperature (1 Hz, 30–100 % with 2 °C hysteresis, rpm; FAN pin open-drain PWM), the Sys Info Display's status screen |
| Debug | `debug.*` | Categorised, rate-limited log; serial console |
| State | `state.*`, `config.h` | Shared state; pins, addresses and timings |
| Module bus (stage 2) | `module_bus.*` | The 13 input modules: identity (8 bytes with the library and sketch X.Y.Z; 5 and 4 accepted), INT-line learning at power-on (and the displays' after release), stored map in EEPROM, LEDs off and DISABLE at boot; INT-driven reads (polling for a module with no known line); packet checks (type, lifecycle, fault, missed packets); events pressed / released / tapped / held (2 s) for every packet kind; LED frames (changes only, ≤ one per 50 ms, resent on ENABLE); lifecycle (ACTIVE in a flight scene or demo, DISABLED otherwise; a rebooted module is brought back); re-probe of absent modules every 5 s. From stage 3: the switch modules' inputs in any lifecycle, master reset, and the bulb test (start / stop, at least 0.5 s) |
| Switches (stage 3) | `switches.*` | Switch Group 1 (Function Control B16–B23), Switch Group 2 (Vehicle Control B16–B23), the mode selector (Time Control B12 / B13). The switch modules are polled every 100 ms while not ACTIVE, so demo, debug and the interlocks follow their switches in any scene. The first read sets the master's modes and sends nothing; a flip acts. GEAR, BRAKE, EXT LT, SAS and RCS act on KSP only in a flight scene. SWITCH ERR when one disagrees with the vessel for 1 s (not in demo, not on EVA), with the switches named on the Sys Info Display. MSTR RESET, DISP CLR, LTG TEST |
| Interlocks (stage 3) | `interlocks.*` | ENGINE SAFE / ARMING / ARMED: 0 % to KSP, the lever driven to 0 % (not while touched), FINE only while ARMED; A/P INHIB; drop notices for HOLD and the autopilots |
| ABORT, STAGE (stage 3) | `panel_safe.*` | Safe lines debounced 10 ms, with the 100 kΩ pull-down (an unplugged panel reads open); ABORT action group; STAGE in a flight scene with a 1 s lockout |

| Panels (stage 4) | `panels.*`, `cag.*`, `keys.*` | Shared rules: LEDs set every pass from the current state (dark = unusable, lit = KSP reports it on, demo = ACTIVE while held); presses act only in a flight; CAG numbers with the control-group offset; keyboard taps and held keys (released when a flight ends) |
| Vehicle Control | `panel_vehicle.cpp` | BRAKES held (with the BRAKE switch rule), LIGHTS and GEAR toggles, CAG 13–18, HEAT SHIELD / MAIN / DROGUE state machines from KSP's group states (act on release, 2 s hold resets; chutes need CHUTE ARM) |
| Stability Control | `panel_stability.cpp`, `hold.*` | SAS modes (dark with SAS OFF or when unavailable), HOLD (SPC: SAS stability assist; PLN / RVR from stage 7), INVERT (F held) |
| Action Control | `panel_action.cpp` | AG 1–12 = CAG 1–12, no offset |
| AUX CTRL | `panel_aux.cpp` | EVA keys (dark outside EVA), UN DOCK, PRI / ALT control points |
| Dual Encoder | `panel_encoders.cpp` | Control group 1–6, camera next / previous / reset |

| Control channels (stage 5) | `ksp_frame.*`, `lever.h` | Rotation, translation, wheel, camera and throttle merged every pass and sent on a change; neutral first in each flight; sticks ignored under an autopilot or HOLD; throttle 0 unless ENGINE ARMED, else the autopilot owner (lever driven to match) or the lever; the autopilot interface (`thrAutoThrottle`, `rotSetAutoAxes`, `wheelSetAuto`, …) |
| Sticks | `panel_sticks.cpp` | Mapping by control mode (SPC / PLN / RVR), THC / RHC PREC, trim (BTN02 / BTN01), stick button (A/P disconnect, RVR brakes, EVA run), camera mode and buttons, EVA keys |
| Throttle | `panel_throttle.cpp` | The lever's state and command; FULL / THRTL + / THRTL − / IDLE move the lever |

| UI Control (stage 6) | `panel_ui.cpp` | Keys (F2, Alt+F12, numpad ., ', Tab, Shift+Tab, [ ], M, C), the screenshot macro (F2 F1 F2, 150 ms apart), navball cycle |
| Function Control | `panel_function.cpp` | CAG 25–39 buttons with the control-group offset |
| Time Control | `panel_time.cpp` | WARP TO ApA / PeA / MNVR (burn start) / SOI / MORN less the Pre-Warp lead, dark when not available; STOP, > / <, PHYS + > / < (physics 1×–4×), LOAD (F9 held), PAUSE, SAVE |
| GPWS | `panel_gpws.cpp` | Its state and threshold relayed to the Annunciator |
| Autopilots (stage 7) | `autopilots.*`, `{ascent,hold,burn,landing}_autopilot.*`, `attitude_controller.*`, `ap_arbiter.cpp`, `stage_helpers.cpp`, `control_links.h` | Ported from Controller_Main, control laws unchanged; fed by every inbound Simpit message; their axes on the frame channels; no stick / lever disconnect; A/P INHIB, ENGINE SAFE, A/P disconnect rules; HOLD in PLN / RVR through the hold autopilot |
| Consoles | `infodisp_link.*` | Info Display 2 consoles: one command at a time with ACK, the frame for the console on screen (or, on a phase screen, for the autopilot that is flying), the summary to both Info Displays | board services and cutover (8).
| Expansion | `ext_link.*` | The Expansion Module (0x15) on EXT (I2C spec §15.5): probed at boot (optional), status every 100 ms and on EXT_INT_1, its commands through the consoles' handler, the summary and the frame for its program, BACKLIGHT; absent after three bad reads, re-probed every 5 s |

## Serial console

Open the first serial port at any baud rate and type a command:

| Command | Shows |
|---|---|
| `help` | The command list |
| `status` | Boot phase, reset cause, watchdog, links, annunciator flags, I2C and send counters |
| `simpit` | KSP link, each channel's message count and age |
| `modules` | Each module: present, firmware (sketch and library X.Y.Z, `2.1.0 / lib 2.5.0`; one version when equal; `- / lib …` from a module that sends no sketch version; X.Y with no patch), INT line, lifecycle, reads / missed / faults |
| `intmap [clear]` | Each INT line: level now, owner, source (default / stored / learned); `clear` erases the stored map |
| `switches` | Every switch: position, the vessel's state, SWITCH ERR; the mode selector |
| `interlocks` | ENGINE state, the lever (position, touch, precision), A/P, drop listeners |
| `frame` | Each control channel's last values sent; the throttle owner and autopilot axes |
| `board` | 12 V supply (voltage, current, power), board temperature, fan duty and rpm |
| `ap` / `hp` / `bp` / `lp` | The ascent / hold / burn / landing autopilot's bench line: `STATUS`, `ARM`, `ENG ALT`, `SET IAS 180`, `OFF`, … |
| `log` | Debug categories; `log <cat\|all> on\|off\|auto` |
| `debug on\|off` | Debug output, until the next UPTLM flip |
| `backlight [flight %] [standby %]` | The 7" displays' backlight levels; with values (0–100) sends new levels to all four at once, until a restart. The displays clamp to their 5 % floor |
| `ext` | The expansion: present, firmware, program on screen, flags, commands, bad checksums and reads, the EXT bus counts |
| `wdtest yes` | Hangs the loop, so the watchdog resets the master in 5 s (bench test) |

## Host tools

```
python3 tools/host_build.py --all                         # compile, config check, selftest; then again with KCM_EXPANSION 0
python3 tools/host_build.py --test --no-expansion         # the selftest of the build without the expansion
python3 tools/host_build.py --all --simpit PATH/src       # also compile against the real KerbalSimpit
```

- **Compile:** every file, with `-Wall -Wextra -Werror`, against the stand-ins in `tools/host/`.
- **`--simpit`:** compiles against a clone of `Simpit-team/KerbalSimpitRevamped-Arduino` instead, so every message id and payload is checked against the real library.
- **Config check:** compares the display addresses and sync bytes in `config.h` with `KCMk1_SystemConfig`, and the BACKLIGHT sync, length and default levels (`BL_FLIGHT_PCT` / `BL_STANDBY_PCT` against `KCM_BL_BRIGHTNESS_PCT` / `KCM_BL_STANDBY_PCT`).
- **Console table:** 24 entries (`CON_MAX_CMDS`); a command that does not fit is reported on Serial at start-up rather than dropped silently.
- **Selftest** (`tools/tests/`): runs `setup()` and `loop()` against simulated devices: Sys Info Display, four displays, INA228, EMC2101, KSP. It checks:
  - boot lines, order and colours;
  - the RST pulse at start-up (low once, released to an input, never high), the safe lines' and INT lines' pulls;
  - PROCEED before KSP is tried;
  - the waiting line and the 60 s hint;
  - release on connect or demo;
  - display command bytes;
  - SIMPIT LOST and the re-handshake;
  - display link bits;
  - missing parts;
  - a late Sys Info Display (the replay marked REPLAY, no REPLACE in it);
  - bus recovery;
  - the send gate in demo;
  - the console and the debug rate limit;
  - watchdog reports and the reboot-loop guard;
  - modules (stage 2):
    - discovery and INT-line learning, including re-cabling and a restart with the stored map;
    - lifecycle with the flight scene and demo;
    - every event kind (tap, re-press, hold) and packet kind;
    - LED frames and their order;
    - missed packets, faults, a module reboot;
    - a wrong module type;
    - a late module, polling, a module that stops answering;
    - a watchdog restart in flight;
    - the console.
  - switches and interlocks (stage 3):
    - the first read sets the modes and sends nothing; no switch is enforced on entering a flight;
    - each Switch Group 2 flip in flight, and none outside a flight;
    - SWITCH ERR: settle time, the Sys Info frame, the exceptions, EVA, demo;
    - demo and debug from the switches, in the menus;
    - the mode selector, including both inputs on;
    - ENGINE SAFE / ARM with the lever (touched, held up while arming), FINE, A/P INHIB;
    - Switch Group 1 missing;
    - ABORT and STAGE: debounce, lockout, flight only, a line high at start-up;
    - MSTR RESET (with one RST pulse), DISP CLR (no RST pulse), LTG TEST (start / stop, with a 0.5 s minimum);
    - a watchdog restart in flight with switches on.
  - flight panels (stage 4):
    - Vehicle: CAG buttons and the control-group offset, toggles, LEDs from KSP, BRAKES with REL and LOCK, the state machines (deploy, cut, nothing, 2 s reset, CHUTE SAFE);
    - Stability: SAS modes with the switch and availability, INVERT and SWITCH ERR, HOLD (engage, restore SAS, A/P INHIB, mode change, PLN, MSTR RESET);
    - Action: no offset; AUX: EVA keys, flash, UN DOCK, PRI / ALT; Dual Encoder: group wrap, camera keys;
    - held keys released when the flight ends; demo LEDs.
  - sticks and throttle (stage 5):
    - neutral channels on entering a flight, nothing sent while nothing moves;
    - SPC / PLN / RVR mapping, precision, trim (set, hold, clear, cleared on a mode change);
    - wheel throttle 0 under ENGINE SAFE; the RVR stick button's brakes;
    - sticks ignored under HOLD, camera mode still working, the A/P disconnect;
    - translation and the camera buttons; EVA keys with hysteresis, released when the EVA ends;
    - the lever and its buttons (FINE, ENGINE SAFE); an autopilot owning the throttle (lever driven, pilot ignored, FINE dropped and restored, ENGINE SAFE wins); autopilot rotation axes;
    - demo; the `frame` console command.
  - board (stage 8): the INA228 and EMC2101 set up at boot (the FAN pin kept in open-drain PWM mode), readings, the Sys Info STATUS frame, the fan curve and its hysteresis, the low-supply warning, the `board` command, devices missing; the BACKLIGHT frame to all four displays and the Sys Info Display, its 2 s repeat, the `backlight` command and an out-of-range level refused; the Sys Info STATUS frame's module, I2C, uptime and version bytes, and the CONTROL flight-scene bit.
  - autopilots (stage 7): a console command engages the hold autopilot, ACKed once, its frame and the summary pushed; sticks ignored and nothing disconnects on stick input; ENGINE SAFE refuses and drops IAS (ALT stays); A/P INHIB disconnects and refuses; the A/P disconnect, A/P OFF, telemetry loss, leaving the flight; HOLD in PLN and RVR through the hold autopilot (INHIB leaves it, a console engage releases it, ENGINE SAFE leaves heading only); the ascent's axes and its ENGINE SAFE drop; the bench consoles.
  - remaining panels (stage 6): UI keys, modifiers, navball, the spaced screenshot macro; Function CAGs and offset; Time warp-to with the lead and each availability rule, STOP, warp up / down, PHYS steps, LOAD held, PAUSE, SAVE; the GPWS relay; the input test frames (none while closed, all three pages and their sizes while Info Display 1 reports screen 18, the raw state words of a button and a switch, a module's FAULT bit, axes, lever, touch, ENC2 count, safe lines, INT lines, each module's lifecycle, the displays answering, their flags and Info Display 2's screen, and the frames stopping on close).

  - expansion (stage 9): none at boot (EXPANSION NONE, no error, nothing written, re-probed after 5 s); present at boot (its line, PROCEED first, the status read); a command from it engages the hold autopilot and is ACKed within 25 ms on EXT_INT_1; the two consoles' sequence numbers apart; HOLD_AP_OFF ignored and MARK acknowledged; a bad checksum dropped and read again; the frames by program, every fifth the flying autopilot's; demo; the control byte's bit 2 clear; BACKLIGHT; absent after three bad reads, back on the re-probe with CONTROL and BACKLIGHT at once and its sequence number reset; the main bus never addresses 0x15.

Run it after every change.

## Bench checks

These can only be confirmed on the hardware (design §18):

1. **Breadcrumb retention:** the SNVS general-purpose registers keep the breadcrumb (written by the watchdog warning) through a watchdog reset, and `SRC_SRSR` reports it. Type `wdtest yes` at the console; after the reset the boot screen should say `RESET: WATCHDOG` and `HUNG IN dbgService`. Three in a minute trip the reboot-loop guard (HALTED).
2. **SIMPIT LOST:** a parked vessel still sends inbound Simpit traffic, so SIMPIT LOST and the re-handshake do not trip falsely.
3. **Boot order:** the boot screen shows each step, and a missing display or sensor shows in red without stopping start-up.
4. **INT learning (stage 2):** after a power cycle every module's line shows LEARNED in `intmap`, matching the slot it is in; after moving one module to another slot and power-cycling, its new line is learned.
5. **Empty slots:** an empty slot's INT line is held low by the Teensy's pull-down. `intmap` should show it LOW with no owner, and the master ignores it. Check that the log never shows "lines rose at once" during learning.
6. **LED order:** a known LED frame lights the expected buttons (low nibble = even button).
7. **Switches in the menus (stage 3):** with KSP at the main menu, flip SCE to AUX: demo comes on (Annunciator DEMO, modules lit). This relies on a DISABLED module answering a read with its current inputs.
8. **Switch polarity (stage 3):** in flight, each Switch Group 2 switch's "on" position (GEAR DOWN, BRAKE LOCK, EXT LT ILLUM, SAS ENAB, RCS ENAB) turns its function on, and `switches` shows the vessel agreeing.
9. **ENGINE SAFE (stage 3):** move the lever while SAFE: it goes back to 0 % when released; flip to ARM with the lever held up: inputs are taken only once it is back at 0 %.
10. **LTG TEST (stage 3):** every module lights white (at the RGB cap, 96 / 255, from KerbalModuleCommon 1.10.0) for as long as LTG TEST is held (at least 0.5 s for a flick), and the panel keeps working meanwhile. Needs the start / stop module firmware (KerbalButtonCore 2.3, KerbalJoystickCore 2.1, Throttle 2.2).
10a. **Lever hold:** with an autopilot owning the throttle, hold the lever away from its position: the motor pushes back for about 0.5 s, then lets go; release, and it drives back to the autopilot's value. With no autopilot, a touch stops the motor at once.
11. **Keyboard (stage 4):** on EVA the AUX keys work; INVERT holds F (SAS inverts while held); ENC2 changes the Hullcam camera. KSP must have focus.
12. **Action groups (stage 4):** each CAG button lights with its group in KSP, in control groups 1 and 2; a parachute deploys and cuts from MAIN, and a 2 s hold resets it after a repack.
13. **Stick directions (stage 5):** in SPC, PLN and RVR each axis moves the vessel the expected way (pitch, yaw, roll, translation, steering, wheel throttle), camera mode turns the camera, and on EVA the keys walk the expected way. Fix any wrong sign with `STICK_SIGN` in `panel_sticks.cpp`. Check the THC against the manual's Figures 3-5 to 3-7 (translation, camera, EVA: forward = W, clockwise twist = Left Shift, jetpack up) and the RHC against Figures 3-12 to 3-15; correct the figure if the firmware is right (manual open item 22).
14. **Lever (stage 5):** the FULL / THRTL + / THRTL − / IDLE buttons move the lever; with ENGINE SAFE the throttle stays at 0 % in KSP.
15. **Time Control (stage 6):** each WARP TO stops the Pre-Warp lead short of its event; the buttons go dark as their events disappear (landed, no node, in the atmosphere, escape); the screenshot macro hides the UI in the picture.
16. **Autopilots (stage 7):** each Info Display 2 console engages and disengages its modes and shows them; A/P INHIB and ENGINE SAFE refuse with a message on KSP's screen; the rotation stick button disconnects; HOLD holds altitude and heading in PLN, heading and speed in RVR.
17. **Board (stage 8):** the Sys Info status screen shows the 12 V supply as a meter reads it (this checks the 15 mΩ shunt); the fan speeds up as the board warms, and its rpm is plausible.
18. **Backlight:** `backlight 70 20` dims each 7" display to 20 % on its standby screen and back to 70 % in flight, with a smooth ramp; step down with `backlight 10 5` and `backlight 5 5` and check for flicker at low duty and whether the 5 % floor (`KCM_BL_MIN_PCT`) is still readable. Change the floor in KCMk1_SystemConfig if not.
19. **Input test screen:** on Information Display 1, a two-finger pull down from the top-right corner opens it (LIVE in the title) and the same pull closes it. Press buttons, flip switches, move both sticks and the lever, turn ENC2, close ABORT / STAGE and turn the mode selector: each shows on the screen (the button boxes are the state words as the modules send them). Unplug a module: it reads MISSING. Outside a flight scene the modules read DISABLED. The DISPLAYS rows show each 7" display's LINK and FLIGHT; unplug one and it reads NO ANSWER; Info 2's screen name follows its console.
20. **RST (0.11.0):** scope pin 2 at power-on and on MSTR RESET: one 10 ms low pulse, the line back high on the displays' pull-ups (about 3.3 V), never driven high by the master. Each 7" display restarts its I2C target without rebooting (its Simpit link stays up), and `status` shows all four answering afterwards.
21. **Safe lines (0.11.0):** with the A2 and B2 panel cables unplugged, the input test screen shows ABORT and STAGE open; plugged in and closed, they read high.
22. **I2C rise times:** scope SDA_BUS / SCL_BUS at the far slots. If the edges are poor, build with `KCM_I2C_100KHZ` = 1; the CONFIG boot line then reads `I2C 100 kHz`.
23. **Expansion (0.14.0):** with the expansion on the RJ45 link, the boot screen shows EXPANSION and its version; without it, EXPANSION NONE. `ext` shows no bad reads over a few minutes at 400 kHz (else build with `KCM_EXT_100KHZ` = 1, expansion spec E-13); a key on the expansion reaches the autopilot at once; pulling the RJ45 cable makes it absent and plugging it back brings it back within 5 s.
24. **Marks and targets (0.15.0):** with InfoDisp 1.28.0 on both units: on the expansion's P91, MARK drops a numbered mark on Information Display 2's ROVER MAP where the rover is; engaging the aircraft autopilot's ALT, HDG and IAS draws their targets on Information Display 1's AIRCRAFT screen and its title bar reads `A/P  ALT  HDG  IAS`.
25. **Checklists (0.16.0):** with the expansion 0.7.0, InfoDisp 1.29.0 and ResourceDisp 3.18.0: on the expansion's P01, open BASELINE: each switch moved to the manual's position turns its row DONE within a quarter of a second; picking a screen by hand on an Information Display opens its AUTO row, and MSTR RESET (or a context change) closes it; choosing the ACFT preset on the Resource Display ticks its RD row in ACFT STARTUP.
26. **Rendezvous modes (0.18.0):** with the expansion 0.10.0 and InfoDisp 1.30.0, in orbit with a target in a nearby orbit: P35 MATCH flies the plane change to under 0.05°; TRANSFER waits for the window, burns, and arms KILL REL; KILL REL turns against the relative velocity (SAS off), brakes at the closest approach and, with RCS on, finishes under 0.1 m/s near HOLD AT; then APPR closes at its set rate (it opened before 0.18.0). On P30, CIRC at Ap after a manual ascent. Check the translation axes' signs (`trnSignX/Y/Z`) on the first APPR.
27. **Expansion verbs (0.19.0):** with the expansion 0.11.0 in flight: V26 with a group bound to the lights toggles them; V38 5 with the control group at 2 toggles group 45; V28 picks each camera mode and V29 steps through them; V55 Ap warps to the apoapsis and V55 with a typed 15 minutes stops about 15 minutes on; V27 PRECISION toggles fine control, LOAD opens the load dialogue (F9 held); THR CUT does nothing while the ascent holds the throttle; V91 shows this version and the Sys Info Display's. With the expansion 0.12.0 the same checks go through SPEC 26 ACTION GROUPS, 27 KEYS, 28 CAMERA, 55 WARP and 91 VERSIONS; the master is unchanged.
