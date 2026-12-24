# KCMk1_Expansion

Firmware for the Expansion Module's Teensy 4.1 (Expansion Main Board KC-01-2702 Rev B): the controller's autopilot console.

| | |
|---|---|
| **Version** | 0.1.0 (`KCM_EXP_VERSION_MAJOR` / `_MINOR` / `_PATCH`, `config.h`) |
| **Spec** | `Documents/Developer/Expansion_Module_Spec.md` (keypad logic §7.6, pins §4.1) |
| **Protocol** | `I2C_Protocol_Specification.md` §15.5: EXT bus, target 0x15 on `Wire2` (pins 24 / 25); the master side is KCMk1_Master 0.14.0 `ext_link.cpp` |
| **Board** | Teensy 4.1, USB Type "Serial", 600 MHz. Library: WS2812Serial (Teensyduino) |

## Milestone 1 (0.1.0): what it does

| Part | Files | Does |
|---|---|---|
| EXT target | `ext_target.*` | The 14-byte status read (sync 0xA4, flags, program, queue, the head command, firmware); the 16-slot command queue (15 usable), each command exposed until the master ACKs its sequence number; EXT_INT_1 (pin 0) low while the queue is not empty; CONTROL, BACKLIGHT and the status frames latched in the ISR and applied on the main thread; the boot hold until the first PROCEED; MASTER SILENT after 1.5 s without CONTROL; a low pulse on RST (pin 1) restarts the target |
| Status frames | `ap_frames.*` | Decodes 0xA5–0xA9 and the 0xAA summary, the layouts of the master's `idlBuild*()`; a wrong length is dropped |
| Keypad, encoder | `keypad.*`, `keys.*`, `local_i2c.*` | TCA8418 at 0x34 on the bit-banged local bus (pins 4 / 5): rows 0–3, columns 0–6, its event FIFO read while INT (pin 2) is low; the matrix map of Figure 7-1; the PEC11R on pin interrupts, one event per detent (`ENC_REVERSE` flips it); the push debounced |
| Key lights | `key_leds.*` | 25 SK6812MINI-EA through WS2812Serial on Serial7 (pin 28); the master's backlight level, then the 0.9 A cap (E-02), estimated from each frame's channel values |
| Autopilot pages | `dsky.*` | §7.6: P00, P11, P30, P63, P81, P91 with every row of §7.6.4; PROG and NOUN with two digits; entries with fixed decimals, sign, range check (flashing OPR ERR), CLR, KEY REL; the encoder (highlight, or steps in an entry, HDG wraps; push as ENTR or opens an entry holding the current value); PRO per row kind, pending until the frame shows it, REFUSED after 3 s; P30 arming moves to N09 EXEC, no value changes while BURNING; MARK on P91 (0x60); the key lights of §7.6.5 |
| Console | `console.*` | `status`, `screen` (the page as text), `key NAME …` (press keys by name, for the bench before the keyboard is wired) |

**Not yet:** the 7" display pages and the status strip, the touch menu (MENU and INFO only toggle a flag), the Simpit link (status flags bits 0–2 read 0), the expansion programs and VERB (E-15), the disconnect-reason banner.

One choice the spec leaves open: a value sent with ENTR that the master does not echo within 3 s reverts and lights REFUSED, as a PRO does (§7.6.3 gives the timeout for PRO only).

## Host tools

```
python3 tools/host_build.py --all
```

- **Compile:** every file with `-Wall -Wextra -Werror` against the stand-ins in `tools/host/` (the master's, with I2C target mode, pin interrupts, WS2812Serial and the local bus).
- **Config check:** the EXT address, sync byte and status length, the BACKLIGHT frame, and every status frame's sync byte and length, against KCMk1_Master's `config.h` and `infodisp_link.*`.
- **Selftest** (`tools/tests/selftest.cpp`), 72 checks: the boot hold; the status read; PROG, NOUN and OPR ERR; PRO with its command, checksum, EXT_INT_1, ACK and echo; entries (fixed decimals, too many digits, sign, range, CLR, KEY REL); the encoder (highlight, steps, HDG wrap, push, the quadrature decoder, push debounce); REFUSED, MASTER SILENT, a full queue; P30 arm and EXEC and BURNING, a setting's PRO, a toggle; P91 MARK; P00; the key lights (PRO cyan and green, RSET flashing, MARK), brightness and the cap; dropped frames; the summary; RST.

## Bench checks

1. **Boot hold:** with the master running, the expansion's `status` shows released, and the master's `ext` shows it present with its firmware.
2. **Keys:** each key's press appears (`screen` after `PROG 8 1 ENTR` on the keyboard). A wrong key means the matrix map in `keys.cpp` differs from the board.
3. **Encoder:** one detent moves one row; if the direction is wrong, build with `ENC_REVERSE=1`.
4. **Key lights:** the chain order matches Figure 7-1 (PROG first, KEY REL last); with every key white at full brightness the 5 V_LED current stays under about 0.9 A.
5. **Echo:** an ALT engaged from P81 shows ON within a cycle; with A/P INHIB, PRO shows pending then REFUSED.
