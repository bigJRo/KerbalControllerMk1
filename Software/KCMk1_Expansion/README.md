# KCMk1_Expansion

Firmware for the Expansion Module's Teensy 4.1 (Expansion Main Board KC-01-2702 Rev B): the controller's autopilot console.

| | |
|---|---|
| **Version** | 0.2.0 (`KCM_EXP_VERSION_MAJOR` / `_MINOR` / `_PATCH`, `config.h`) |
| **Spec** | `Documents/Developer/Expansion_Module_Spec.md` (keypad logic §7.6, pins §4.1) |
| **Protocol** | `I2C_Protocol_Specification.md` §15.5: EXT bus, target 0x15 on `Wire2` (pins 24 / 25); the master side is KCMk1_Master 0.14.0 `ext_link.cpp` |
| **Board** | Teensy 4.1, USB Type "Serial", 600 MHz |
| **Libraries** | WS2812Serial (Teensyduino); from `Software/Displays/libraries`: KerbalDisplayCommon, KCM_Display, KCMk1_SystemConfig, with their TeensyRA8876-8080, TeensyRA8876-GFX-Common and ILI9341_fonts (`Software/Displays/PORTING_7inch_TFT.md`) |

## Milestone 1 (0.1.0): what it does

| Part | Files | Does |
|---|---|---|
| EXT target | `ext_target.*` | The 14-byte status read (sync 0xA4, flags, program, queue, the head command, firmware); the 16-slot command queue (15 usable), each command exposed until the master ACKs its sequence number; EXT_INT_1 (pin 0) low while the queue is not empty; CONTROL, BACKLIGHT and the status frames latched in the ISR and applied on the main thread; the boot hold until the first PROCEED; MASTER SILENT after 1.5 s without CONTROL; a low pulse on RST (pin 1) restarts the target |
| Status frames | `ap_frames.*` | Decodes 0xA5–0xA9 and the 0xAA summary, the layouts of the master's `idlBuild*()`; a wrong length is dropped |
| Keypad, encoder | `keypad.*`, `keys.*`, `local_i2c.*` | TCA8418 at 0x34 on the bit-banged local bus (pins 4 / 5): rows 0–3, columns 0–6, its event FIFO read while INT (pin 2) is low; the matrix map of Figure 7-1; the PEC11R on pin interrupts, one event per detent (`ENC_REVERSE` flips it); the push debounced |
| Key lights | `key_leds.*` | 25 SK6812MINI-EA through WS2812Serial on Serial7 (pin 28); the master's backlight level, then the 0.9 A cap (E-02), estimated from each frame's channel values |
| Autopilot pages | `dsky.*` | §7.6: P00, P11, P30, P63, P81, P91 with every row of §7.6.4; PROG and NOUN with two digits; entries with fixed decimals, sign, range check (flashing OPR ERR), CLR, KEY REL; the encoder (highlight, or steps in an entry, HDG wraps; push as ENTR or opens an entry holding the current value); PRO per row kind, pending until the frame shows it, REFUSED after 3 s; P30 arming moves to N09 EXEC, no value changes while BURNING; MARK on P91 (0x60); the key lights of §7.6.5 |
| Console | `console.*` | `status`, `screen` (the page as text), `key NAME …` (press keys by name, for the bench before the keyboard is wired) |

## Milestone 2 (0.2.0): the 7" pages

`screen.*` draws the panel (spec §8.2) on KerbalDisplayCommon, like the other 7" panels, with the pins of the KC-01-1911 V2.1:

| Part | Shows |
|---|---|
| Status strip (top) | Every engaged autopilot mode, on every page: ASC ARMED, ORB with its burn and phase, LDG, ACFT with its pitch, lateral and thrust modes, ROVER; NO MASTER while the master is silent |
| Lamps | UPLINK ACTY (a command queued or awaiting its echo), KEY REL (an entry, PROG or NOUN open), OPR ERR, REFUSED |
| Title | The page's name and state (ENGAGED, ARMED, the burn and its phase) |
| PROG, VERB, NOUN | The program and the highlighted row; PROG and NOUN flash amber while their digits are typed. VERB stays blank until the expansion programs |
| Rows | N01… with name, state (ON, OFF, ARMED, SAFE, a toggle's word, PENDING in cyan), value (green when its mode is engaged, amber while typed, red flashing out of range, sky blue sent and not yet echoed) and range with the encoder step |
| INFO | The highlighted row's kind, range, decimals and commands, and the last message, over the range column |
| Banner (bottom) | The standing message (REFUSED; a disconnect reason, such as ROVER: BRAKES, from the frames, until RSET; OPR ERR), and what PRO and ENTR do on the highlighted row |
| Boot screen | During the boot hold: WAITING FOR THE MASTER, then WAITING FOR PROCEED; the backlight at the master's standby level |

Each part is redrawn only when what it shows changes (at most every 50 ms). MENU opens a placeholder until the touch menu.

A disconnect reason now stands until RSET, as §7.6.3 asks: a reason the master reports (age 5 s or less) is raised once per event, and lights RSET.

**Not yet:** the touch menu, the Simpit link (status flags bits 0–2 read 0) and the flight data it would add to the pages, the expansion programs and VERB (E-15).

One choice the spec leaves open: a value sent with ENTR that the master does not echo within 3 s reverts and lights REFUSED, as a PRO does (§7.6.3 gives the timeout for PRO only).

## Host tools

```
python3 tools/host_build.py --all
```

- **Compile:** every file with `-Wall -Wextra -Werror` against the stand-ins in `tools/host/` (the master's, with I2C target mode, pin interrupts, WS2812Serial and the local bus). The displays' library is built with it, against the displays' framebuffer stand-in for the LT7683 (`Software/Displays/tools/host_stubs_fb`).
- **Config check:** the EXT address, sync byte and status length, the BACKLIGHT frame, and every status frame's sync byte and length, against KCMk1_Master's `config.h` and `infodisp_link.*`.
- **Selftest** (`tools/tests/selftest.cpp`), 83 checks: the boot hold; the status read; PROG, NOUN and OPR ERR; PRO with its command, checksum, EXT_INT_1, ACK and echo; entries (fixed decimals, too many digits, sign, range, CLR, KEY REL); the encoder (highlight, steps, HDG wrap, push, the quadrature decoder, push debounce); REFUSED, MASTER SILENT, a full queue; P30 arm and EXEC and BURNING, a setting's PRO, a toggle; P91 MARK; P00; the key lights (PRO cyan and green, RSET flashing, MARK), brightness and the cap; dropped frames; the summary; RST; the pages (the highlight, an entry in amber, nothing redrawn when nothing changes, a disconnect reason standing until RSET and not raised again, NO MASTER).

```
python3 tools/host_build.py --test --shots <folder>
```

writes each page the selftest draws as a PNG (boot, P00, P11, P30, P63 with a reason, P81 with an entry, pending, REFUSED and INFO, P91, PROG typed, MENU, NO MASTER).

## Bench checks

1. **Boot hold:** with the master running, the expansion's `status` shows released, and the master's `ext` shows it present with its firmware.
2. **Keys:** each key's press appears (`screen` after `PROG 8 1 ENTR` on the keyboard). A wrong key means the matrix map in `keys.cpp` differs from the board.
3. **Encoder:** one detent moves one row; if the direction is wrong, build with `ENC_REVERSE=1`.
4. **Key lights:** the chain order matches Figure 7-1 (PROG first, KEY REL last); with every key white at full brightness the 5 V_LED current stays under about 0.9 A.
5. **Echo:** an ALT engaged from P81 shows ON within a cycle; with A/P INHIB, PRO shows pending then REFUSED.
6. **Panel:** the boot screen, then P00; a page change repaints without flicker; the backlight follows the master's level.
