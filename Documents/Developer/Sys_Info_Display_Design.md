# KCMk1 Sys Info Display — Design

| | |
|---|---|
| **Document type** | Developer — design for approval |
| **Location** | `Documents/Developer/Sys_Info_Display_Design.md` |
| **Status** | Draft 3, approved and **built** (2026-11-01): `Software/Displays/KCMk1_SysInfo` v1.0.0 and master v0.10.0 (I2C spec v2.21); three-place versions on the bus from SysInfo v1.1.0 and master v0.10.5 (I2C spec v2.22, 2026-11-26). Notes marked *(built)* record where the build settled a detail. Bench checks are in §9.3 |
| **Board** | 2" TFT Display Driver, KC-01-1901 / 1902 V2.0: XIAO RP2350, **ER-TFTM020-2** 240×320 IPS (ST7789), microSD. Panel A2 slot P2, I2C 0x14 |
| **Builds on** | `Master_Firmware_Design.md` §5 and §14; `Hardware_Inventory.md` §5.7 and §8.12; `I2C_Protocol_Specification.md` §15.4; the ER-TFTM020-2 datasheet (Eastrising, rev 1.0, 2023-07-07) |
| **Mockups** | `assets/sysinfo/*.png` (1:1) and `*_x3.png` (3×), from `assets/gen_sysinfo_mockups.py`. They are drawn with the panels' own fonts. The script refuses any text below the size rule of §1.1. **Firmware renders** of the same scenarios, drawn by the sketch itself: `Documents/User/assets/sysinfo/` (`tools/sysinfo_host.py render`) |

---

## At a glance

The Sys Info Display is the small portrait screen on Panel A2, between THROTTLE and FUNC CTRL. It has no touch and no buttons: it shows what the master sends it.

- **Boot screen,** from power-on until KSP connects or demo mode is switched on:
  - the master's newest boot line;
  - counts of OK, warning and error lines;
  - the newest problem.
- **Status screen,** after boot:
  - the 12 V supply;
  - board temperature and fan;
  - KSP links up (master and the four 7" displays);
  - modules present.

  Below these, a two-line message area names any problem in turn, or reads `ALL SYSTEMS NOMINAL`.
- **SWITCH ERR,** while any switch disagrees with the vessel: each switch and the vessel's state.
- **MASTER SILENT** if no frame arrives for 5 s, on either screen.

**Readability drives the design.** At about 600 mm from the eye, the ER-TFTM020-2's 0.1275 mm pixels make ordinary small text unreadable. Every character on this screen is at least 2.8 mm tall (§1.1). That allows about 11 characters a line and 8 lines, so the screens show few things, large, and name a problem only when there is one.

Decided in the review of 2026-10-31:

| # | Decision |
|---|---|
| D1 | **Icons are built into the firmware.** The microSD card is optional and only replaces the power-on splash; a missing card is not an error |
| D2 | **The status screen adds module health:** modules present / missing / in FAULT, I2C error count, master uptime and firmware version. The STATUS frame grows to carry it (§7.2) |
| D3 | **The backlight follows the master,** as the four 7" displays do (#47): the same BACKLIGHT frame, flight and standby levels, 5 % floor, 300 ms ramp (§6) |
| D4 | **Everything must be readable on the ER-TFTM020-2** (owner, 2026-10-31): the size rule of §1.1, applied to every string by the mockup script and by the firmware itself: `Gfx.ino` counts any string below the rule or outside the margins, and the host tests fail on either *(built)* |
| D5 | **Portrait orientation,** 240 wide × 320 tall (owner, 2026-10-31), matching the A2 window. The ST7789 runs in a portrait rotation (0 or 2), chosen on the bench so the image is upright as mounted (§9.3 #1) |

Answered in the review of 2026-10-31 (§10):

| # | Decision |
|---|---|
| D6 | **Design eye distance 600 mm** (§1.1) |
| D7 | **Current caution above 4.5 A (yellow), warning above 5 A (red)** (§4.2). Revised by the owner on 2026-12-04 (`Preorder_Review.md` §5): the rear 12 V input is a 5.5 × 2.1 mm barrel whose contacts are about 5 A class, so both thresholds sit at or below it. The review of 2026-10-31 had set 7 A and 8 A |
| D8 | **Temperature caution 50 °C, warning 60 °C** (§4.2) |
| D9 | **No screen saver:** the screen always shows its information (§2.4) |
| D10 | **Shorter boot lines** from the master, each fitting two rows, with the long forms kept on Serial (§8.2) |
| D11 | **Demo mode:** the status screen works as normal. The KSP row is drawn in the Annunciator's DEMO colour: white on `TFT_BLUE`, as its lit DEMO tile (`ScreenMain.ino` `modeGrid`) (§4.1) |

---

## Contents

1. [Hardware and readability](#1-hardware-and-readability)
2. [Firmware structure](#2-firmware-structure)
3. [Boot screen](#3-boot-screen)
4. [Status screen](#4-status-screen)
5. [SWITCH ERR](#5-switch-err)
6. [Backlight](#6-backlight)
7. [Protocol changes](#7-protocol-changes)
8. [Master changes](#8-master-changes)
9. [Verification](#9-verification)
10. [Questions for review](#10-questions-for-review)

---

## 1. Hardware and readability

### 1.1 The panel and the size rule

From the ER-TFTM020-2 datasheet:

| Item | Value | What it means here |
|---|---|---|
| Format | 240 × 320, IPS, ST7789, 4-wire SPI | Used **portrait** (the A2 window is taller than wide, KC-01-1030) |
| Active area | 30.00 × 40.80 mm | |
| Dot pitch | 0.125 × 0.127 mm | Text height is set by the 0.1275 mm vertical pitch (40.80 / 320) |
| Brightness, contrast | 400 cd/m², 500:1 | Indoor panel, **not sunlight-readable**: saturated colours on black, no dim text for anything that matters |
| Viewing angle | 80° all four ways | Fine for a panel seen from the side |
| Backlight | 4 LEDs in parallel, 60 mA; BLK high = on | PWM on BLK (§6) |
| Supply | 3.0–3.5 V, up to 90 mA | For `Power_Budget.md` |
| Image sticking | A fixed image held for more than 2 h can leave a ghost. Advice: block patterns rather than thin lines; shift borders now and then; black or mid-grey backgrounds | §2.4 |

**Size rule.** The common legibility guidance (ANSI/HFES 100, ISO 9241-303) asks for a capital letter to subtend at least **16 minutes of arc**, and 20–22′ is preferred. The design viewing distance is **600 mm** (an arm's length to Panel A2; D6). That gives:

| | Cap height | Pixels (0.1275 mm) |
|---|---|---|
| Minimum, 16′ | 2.8 mm | **22 px** |
| Preferred, 20′ | 3.5 mm | 27 px |

Measured on the panels' fonts (capital H):

| Font | Cap height | At 600 mm | Characters per 240 px | Use |
|---|---|---|---|---|
| KcmTerm 16 | 10 px, 1.3 mm | 7′ | 30 | **Not usable** (Draft 1's boot log) |
| Roboto Black 20 | 14 px, 1.8 mm | 10′ | 18 | Not usable |
| Roboto Black 28 | 20 px, 2.6 mm | 15′ | 13 | Not usable (just under) |
| KcmTerm 36 | 24 px, 3.1 mm | 17.5′ | 12 | Usable, but its 2 px strokes look faint next to Roboto; not used |
| **Roboto Black 32** | 23 px, 2.9 mm | **17′** | ~11 | **All text** |
| **Roboto Black 48** | 34 px, 4.3 mm | **25′** | ~8 | The bus voltage, the headline value |

So the screen carries **Roboto Black 32 and 48 only**. Icons are 32 px.

### 1.2 Pins

From the KC-01-1901 V2.0 schematic. GPIO numbers are from Seeed's XIAO RP2350 pinout and are confirmed at the first build (§9.3).

| XIAO pin | GPIO | Net | Use |
|---|---|---|---|
| D0 | 26 | BACKLITE | Backlight PWM (panel BLK, H3 pin 8) |
| D1 | 27 | TFT_CS | ST7789 chip select (10 k pull-up R3) |
| D2 | 28 | TFT_DC | ST7789 data / command |
| D3 | 5 | RESET | ST7789 reset |
| D4 | 6 | SDA_BUS | I2C data, slot pin 11 (RP2350 **I2C1**) |
| D5 | 7 | SCL_BUS | I2C clock, slot pin 12 (I2C1) |
| D6 | 0 | INT_BUS | Slot pin 13 → master INT_2. Not used by this protocol: driven high (idle) |
| D7 | 1 | SD_CS | microSD chip select (10 k pull-up R4) |
| D8 | 2 | SCK | SPI0 clock (panel and card) |
| D9 | 4 | MISO | SPI0 in (card only) |
| D10 | 3 | MOSI | SPI0 out |

- **Power:** the board has its own 12 V → 5 V (MPM3610) → 3.3 V (AP2112K) supplies. The panel runs on 3.3 V.
- **Not connected:** slot pins 9 (3.3 V), 14 (RST) and 16. The master cannot reset this board; its own watchdog does (§2.3).
- **SPI sharing:** the panel and the card share SPI0. The card is read only at power-on (§3.4), so the loop never shares the bus.

## 2. Firmware structure

### 2.1 Toolchain

- **Core:** Earle Philhower's `arduino-pico`, board *Seeed XIAO RP2350*.
- **Panel driver:** `Adafruit_ST7789`, for the init sequence and to push pixels. All drawing is our own, into a frame buffer.
- **Frame buffer:** 240 × 320 × 16 bit = 150 KB of the RP2350's 520 KB.
  - A change is drawn into the buffer, then the whole frame is pushed at up to 62.5 MHz SPI (about 20 ms).
  - A push happens only when something changed, and at most 10 times a second. No flicker, and no partial redraws to get wrong.
- **Fonts:** Roboto Black 32 and 48 from the shared ILI9341_t3-format set in `KerbalDisplayCommon/src/fonts_ili`, the same faces as the 7" panels. The glyph drawer is a few dozen lines over that format.
- **Icons:** 16 × 16 1-bit arrays, drawn at 2× (32 px).
- **Card:** the core's `SD` library on SPI0 with SD_CS.

### 2.2 Sketch layout

`Software/Displays/KCMk1_SysInfo/`, tabs as in the other display sketches:

| Tab | Content |
|---|---|
| `KCMk1_SysInfo.ino` | `setup()`, `loop()`, version |
| `AAA_Config.ino` | Pins, thresholds, timings, colours, icons (text art, `#` = lit) |
| `I2CSlave.ino` | `Wire1` slave at 0x14: the receive callback queues whole frames; the request callback answers the status read (4 bytes; 5 from v1.1.0, I2C spec v2.22) |
| `Frames.ino` | Takes frames off the queue and updates the model |
| `Gfx.ino` | Frame buffer, fills, text, icons, the anti-sticking shift, push to the panel |
| `Screen_Boot.ino` | Boot screen |
| `Screen_Status.ino` | Status screen and its message list |
| `Screen_SwitchErr.ino` | SWITCH ERR, and the switch name table |
| `Backlight.ino` | Level choice, ramp, PWM |
| `SdSplash.ino` | Optional splash from the card |

### 2.3 Run loop

- **I2C callbacks** run in interrupt context. They only copy each frame (≤ 48 bytes) into a 32-deep queue; a full queue drops the new frame and counts it *(built: 32 deep, since a burst of boot lines can arrive during one 20 ms push; dropping the new frame keeps the queue single-producer safe)*. The request callback answers from a status word the loop keeps.
- **`loop()`:**
  1. drain the queue;
  2. check the 5 s silence timer;
  3. step the message rotation and the backlight ramp;
  4. redraw if anything changed (≤ 10 Hz);
  5. feed the watchdog.
- **Watchdog:** the RP2350 hardware watchdog, 2 s. A reset restarts only this display. The master sees it answer again and replays the boot, or sends BOOT_DONE (`sysinfo.cpp`, late start).
- **Model:** the newest boot line and the newest warning / error line, with the running counts. The newest STATUS, SWITCH_ERR, CONTROL and BACKLIGHT frames, as they arrived.

### 2.4 Image sticking

The status screen can sit unchanged for hours, the case the datasheet warns about. So:
- **No thin lines.** Groups are separated by space and solid colour blocks, never by 1–2 px rules (datasheet §8.3).
- **Black background,** as the datasheet advises for long-held images.
- **Shift:** every 10 minutes the whole image moves to the next of five positions: centre, then 2 px up, right, down, left. Every layout keeps a 2 px margin, so nothing is cut off. The move is too small to notice.
- **The message area changes** every 2.5 s (§4.3), so its block is never held.
- **No screen saver** (D9): the screen always shows its information. The shift, the black background and the changing message area are the measures against sticking. Bench check #8 looks for a ghost after a day.

## 3. Boot screen

![Boot screen, waiting for KSP](assets/sysinfo/SysInfo_BOOT_WAIT_x3.png) ![Boot screen, master silent](assets/sysinfo/SysInfo_BOOT_HUNG_x3.png)

*Left: a boot with warnings and errors, now waiting for KSP (short boot lines, §8.2). Right: the master stopped sending 12 s ago, after its last step.*

### 3.1 Layout

| Area | y (px) | Content |
|---|---|---|
| Title | 0–43 | `BOOT` left, seconds since power-up right; white on navy |
| Newest line | 42–145 | The master's newest boot line, word-wrapped, up to 3 rows, coloured by severity |
| Counts | 160–200 | ✓ OK lines (green), ⚠ warnings (yellow), ✕ errors (red). A count of 0 is grey |
| Newest problem | 206–319 | The newest warning or error line, up to 3 rows, in its colour; `NO FAULTS` in green if none |

### 3.2 Lines

- **Severity colours** (BOOT_LINE `attr` bits 1:0): info light grey, OK green, warning yellow, error red.
- **REPLACE** (attr bit 7) overwrites the newest line: this is the live `WAITING FOR KSP  74 S  TRY 15`. A replaced line does not count again.
- **Wrapping** is by pixel width at word breaks; runs of spaces collapse. A line longer than 3 rows is cut. The master sends a short form of each line that fits in two rows (§8.2, D10); a line that still runs longer is cut at 3 rows.
- **Full log:** the whole boot is on the master's Serial (unchanged) and is replayed to a display that starts late.

### 3.3 Master silent

- No frame of any kind for **5 s** while the boot screen is up: the problem area becomes a red block reading `MASTER` / `SILENT n S`.
- The newest line above it stays, so the stalled step is visible. It clears on the next frame. The CONTROL heartbeat (every 500 ms) keeps it from tripping during slow steps.

### 3.4 Splash (optional)

- At power-on the display shows a splash for 2 s, or until the first BOOT_LINE, whichever comes later, and never more than 5 s *(built: the cap, so a master that never speaks still gets MASTER SILENT)*. Frames that arrive meanwhile still update the model.
- The built-in splash is the card splash's own art, the red KASA worm and SYSTEM INFO, built into the firmware (`src/splash_art.h`, 4-bit coverage, from `Documents/Graphics/Splash/SysInfo_Splash_240x320.svg`), with the version below *(built: v1.3.0; was the `KCMk1` wordmark in Roboto Black 48)*.
- If a card mounts and holds `/KCMK1/SPLASH.BMP` (240 × 320, uncompressed 16- or 24-bit), that is shown instead. The card is read once, then left alone. Status read flag bit 1 = *card mounted*; a clear bit is not an error.

### 3.5 Leaving the boot screen

BOOT_DONE switches to the status screen, unchanged from today. A display that starts late gets the boot replayed. If boot is already over, it gets BOOT_DONE and goes straight to status.

## 4. Status screen

![Status, all well](assets/sysinfo/SysInfo_STATUS_x3.png) ![Status, service item](assets/sysinfo/SysInfo_STATUS_SERVICE_x3.png) ![Status with faults, demo on](assets/sysinfo/SysInfo_STATUS_FAULTS_x3.png) ![Status, master silent](assets/sysinfo/SysInfo_STATUS_STALE_x3.png)

*Left to right:*
1. *normal;*
2. *the message area on a service item;*
3. *low supply, current above 5 A, hot board with the fan stopped, two displays down, a module missing;*
4. *no frame for 7 s.*

![Supply caution, current caution](assets/sysinfo/SysInfo_STATUS_FAULTS_2_x3.png) ![Demo mode, message entry](assets/sysinfo/SysInfo_STATUS_DEMO_x3.png) ![Demo mode, all well](assets/sysinfo/SysInfo_STATUS_DEMO_2_x3.png)

*Left: supply and current both in caution (yellow), a display not answering. Middle and right: demo mode. The KSP row is on the DEMO tile's blue; the message area shows `DEMO MODE / ON` on the same blue once per rotation.*

### 4.1 Layout

| Row | y (px) | Content | Font |
|---|---|---|---|
| Voltage | 0–45 | Bolt icon; **bus voltage**, right-aligned, `12.08V` | Roboto Black 48 |
| Current, power | 46–80 | `1.84A` left, `22.3W` right | 32 |
| Thermal | 92–126 | Thermometer, **board temperature** `38C`; fan icon, **rpm** `2140` (or `STOP`) | 32 |
| KSP links | 138–172 | Link icon, `KSP`, **links up / 5** | 32 |
| Modules | 180–214 | Chip icon, `MOD`, **present / 13** | 32 |
| Messages | 228–296 | Two lines (§4.3) | 32 |

**Demo mode** (D11): the status screen keeps working, and every reading is live. The KSP row is drawn as the Annunciator's lit DEMO tile: a `TFT_BLUE` band behind white icon and text. It still shows the links up, since the displays keep their own Simpit links in demo. Blue *text* on black is not used: pure blue is too dark to read on this panel. White on a blue block reads well and matches the tile.

### 4.2 Colours and thresholds

| Row | Green | Yellow | Orange | Red |
|---|---|---|---|---|
| Voltage | ≥ 11.5 V | 11.0–11.5 V | | < 11.0 V (the master's `POWER_LOW_V`) |
| Current, power | white, ≤ 4.5 A | > 4.5 A | | > 5 A (D7). Power takes the current's colour |
| Temperature | < 50 °C | 50–59 °C | | ≥ 60 °C. The fan reaches 100 % at 50 °C (`board.cpp`) |
| Fan rpm | white | | | `STOP`, when the duty is above 0 and the rpm reads 0 |
| KSP | 5 / 5 | | fewer | |
| MOD | 13 / 13 | | | fewer present; any FAULT turns it orange |
| Not valid | `--` in grey, when its `valid` bit is clear | | | |

Each colour comes with a word or a number that says the same thing, so nothing depends on colour alone.

### 4.3 Message area

Two lines of Roboto Black 32, about 11 characters each. The firmware keeps a list and shows each entry for **2.5 s**. **Problems come first, worst first.** With no problems it shows `ALL SYSTEMS / NOMINAL` in green, then the service items in light grey.

| Entry | Line 1 | Line 2 | Colour |
|---|---|---|---|
| Master silent | (replaced by the red block, §4.4) | | |
| Supply low | `SUPPLY LOW` | `10.84 V` | red / yellow |
| Current high | `CURRENT` | `HIGH 5.31 A` | red / yellow |
| Board hot | `BOARD TEMP` | `62 C` | red / yellow |
| Fan stopped | `FAN STOPPED` | `DUTY 100 %` | red |
| A sensor missing | `POWER MON` / `FAN CTRL` | `NO READING` | yellow |
| Master's own KSP link down | `MASTER` | `NO KSP LINK` | orange |
| A 7" display not answering | `RESOURCE` (`ANNUNCIATOR`, `INFO DISP 1`, `INFO DISP 2`) | `NO ANSWER` | red |
| A 7" display without its link | `INFO DISP 2` | `NO KSP LINK` | orange |
| A module missing | `GPWS` (the master's short name) | `MISSING` | red |
| A module in FAULT | `THROTTLE` | `FAULT` | orange |
| I2C errors rising | `I2C BUS` | `17 ERRORS` | yellow (shown while the count rose in the last minute) |
| Demo | `DEMO MODE` | `ON` | white on the DEMO blue block |
| Debug | `DEBUG` | `ON` | sky |
| *All well* | `ALL SYSTEMS` | `NOMINAL` | green |
| *Service* | `UPTIME` / `MASTER FW` / `SYSINFO FW` / `FAN DUTY` / `I2C ERRORS` | `01:23:45` / `v0.10.5` / `v1.1.0` / `40 %` / `0` | light grey. Both versions X.Y.Z from SysInfo 1.1.0 and master v0.10.5; MASTER FW is X.Y from a 27-byte STATUS (the mockups show the two-place form of Draft 3) |

The longest fixed string, `ANNUNCIATOR`, is 225 px of the 236 available.

### 4.4 Master silent

If no frame arrives for 5 s after BOOT_DONE:
- every value turns grey but is kept, so the last reading stays visible;
- the message area becomes a red block reading `MASTER` / `SILENT n S`.

This is new: today's spec covers only the boot screen (§7.4).

## 5. SWITCH ERR

![SWITCH ERR, three switches](assets/sysinfo/SysInfo_SWITCH_ERR_x3.png) ![SWITCH ERR, seven switches, first page](assets/sysinfo/SysInfo_SWITCH_ERR_PAGED_x3.png)

- **Takes the whole screen** on a SWITCH_ERR frame with n > 0, and gives it back on n = 0. A small window over the status screen cannot hold readable text.
- **Title** `SWITCH ERR`, white on red. Under it, `VESSEL IS:` in grey.
- **One row per switch:** its name (white) left, and the vessel's state right (red). The switch is in the other position, since every one has two, so a row reads *GEAR — vessel is UP*.
  - Up to **5 rows** a page. More errors (the protocol allows 10) page every 3 s, with `PAGE 1/2` at the bottom.
  - The widest row, `THC/RHC` with `NORM`, fits with 4 px to spare.
- **Backlight** at the flight level while it shows (§6).
- **Switch table** (id → name, first / second position), copied from `kSw[]` in `switches.cpp`. Ids 1–8 are Switch Group 1, 9–16 Switch Group 2. An unknown id shows as `SW nn`, so a table that falls behind the master is visible:

| Id | Switch | 0 | 1 | | Id | Switch | 0 | 1 |
|---|---|---|---|---|---|---|---|---|
| 1 | MSTR | OPER | RST | | 9 | CHUTE | SAFE | ARM |
| 2 | DISPL | OPER | CLR | | 10 | GEAR | UP | DOWN |
| 3 | SCE | NORM | AUX | | 11 | BRAKE | REL | LOCK |
| 4 | UPTLM | INHIB | XMIT | | 12 | EXT LT | OFF | ILLUM |
| 5 | LTG | NORM | TEST | | 13 | SAS | OFF | ENAB |
| 6 | A/P | INHIB | ENAB | | 14 | RCS | OFF | ENAB |
| 7 | ENGINE | SAFE | ARM | | 15 | THC/RHC | NORM | PREC |
| 8 | THRTL | STD | FINE | | 16 | AUDIO | MUTE | LIVE |

## 6. Backlight

As the 7" displays (#47; `KCM_Display.h` `kcmBacklight*`):
- **Levels:** flight % and standby % from the master's BACKLIGHT frame. Defaults before the first frame are 70 / 20 %. Floor 5 % (`KCM_BL_MIN_PCT`), 300 ms ramp (`KCM_BL_RAMP_MS`). PWM on D0 to the panel's BLK input.
- **Standby level:** the status screen while the master is not in a flight scene (new CONTROL bit 2, §7.1). This matches the 7" panels, which dim on their standby screens.
- **Flight level:** in a flight scene, and always on the boot screen, SWITCH ERR, MASTER SILENT, or any red value. An alert is never shown dimmed.
- **Never off:** there is no screen saver (D9).
- **The panel is not sunlight-readable** (datasheet), so the standby level and the 5 % floor are checked on the real panel under the room's lighting (§9.3).

## 7. Protocol changes

To go into `I2C_Protocol_Specification.md` §15.4 as v2.21. Every change keeps an older master or an older display working.

### 7.1 CONTROL (0xB0)

`ctrl` gains **bit 2 = flight scene** (the master's SCENE_CHANGE state). An older master sends 0, which reads as *not in flight*: the status screen uses the standby level.

### 7.2 STATUS (0xB3): 13 → 27 bytes

Bytes 0–12 unchanged. Appended:

| Byte | Field | Notes |
|---|---|---|
| 13 | fan duty, % | `g_bs.fanDuty`; valid with bit 2 |
| 14 | module count | 13 today (`MOD_COUNT`); higher mask bits are ignored |
| 15–16 | present mask, u16 | bit n = module n answering. Order: UI, FUNCTION, ACTION, STABILITY, VEHICLE, TIME, AUX, ROTATION, TRANSLATION, GPWS, PRE-WARP, THROTTLE, DUAL ENC |
| 17–18 | FAULT mask, u16 | status byte bit 2 in the module's last packet (as the input test screen) |
| 19–20 | I2C errors, u16 | NACKs, short reads and other errors since boot (`busStats()`), saturating |
| 21–24 | master uptime, u32 s | `millis() / 1000` |
| 25–26 | master version | major, minor |
| 27 | master version patch | from I2C spec v2.22 (master v0.10.5): STATUS is 28 bytes. A display shows a 27-byte frame's version as X.Y |

The display also keeps the master's module short names, in the same order, for the message area. A 13-byte STATUS (an older master) shows `MOD --` in grey and leaves out the module and service entries.

### 7.3 BACKLIGHT (0xB8): new for 0x14

`[0xB8, flight %, standby %, 0]`, the frame the 7" displays already take (§15.3). The master sends it to 0x14 along with the others: every 2 s, and at once on a change.

### 7.4 Behaviour

- **MASTER SILENT** applies on the status screen too (§4.4), not only during boot.
- **Status read** `[0xAF, flags, fwMajor, fwMinor]`: flag bit 1 means *card mounted*. A card is optional (D1). From I2C spec v2.22 (SysInfo 1.1.0) it is 5 bytes, `[0xAF, flags, fwMajor, fwMinor, fwPatch]`; the master accepts 4 and shows that version as X.Y.

## 8. Master changes

### 8.1 Required

| File | Change |
|---|---|
| `sysinfo.h/.cpp` | `SI_STATUS_LEN` 27, and `SiStatus` gains fan duty. `sendStatus()` appends §7.2 from `modulePresent()`, the last packets' FAULT bits, `busStats()`, `millis()` and the version. `sendControl()` sets bit 2 from `g_vessel.flightScene` |
| `carriers.cpp` | `pushBacklight()` also writes 0x14, through `sysinfo`, so an absent display is not written |
| `board.cpp` | Passes `fanDuty` into `SiStatus` |
| `tools/tests` | The new STATUS layout, CONTROL bit 2, and the backlight frame to 0x14 |
| `boot.cpp`, `module_bus.cpp`, `carriers.cpp`, `switches.cpp` | The short boot lines (§8.2) |
| `config.h` | Version 0.10.0 |

### 8.2 Short boot lines (D10)

`bootLine()` gains a short form. Each call gives both: Serial prints the long line as today, and the Sys Info Display gets the short one. Every short form below fits in two rows of Roboto Black 32 (236 px), measured on the real font widths. A value too long for its row (an unknown stage name, say) is cut at 3 rows.

| Today (Serial) | To the Sys Info Display |
|---|---|
| `KCMk1 MASTER v0.10.1` | `MASTER v0.10.1` |
| `RESET: POWER ON` (`WATCHDOG`, `OVER TEMPERATURE`, …) | unchanged |
| `RESET: WATCHDOG (3 IN A ROW)` | `RESET: WATCHDOG x3` |
| `HUNG IN MODULES @0x2C` | `HUNG IN MODULES @2C` |
| `I2C BUS WAS HELD LOW: RECOVERED` | `I2C BUS RECOVERED` |
| `CONFIG  I2C 400 kHz` | `I2C 400 kHz` |
| `POWER MON  INA228   OK` / `MISSING` | `POWER MON OK` / `POWER MON MISSING` |
| `FAN CTRL   EMC2101  OK` / `MISSING` | `FAN CTRL OK` / `FAN CTRL MISSING` |
| `INT MAP: STORED` / `DEFAULT` | `INT MAP STORED` / `INT MAP DEFAULT` |
| `29 TRANSLATION INT_7    OK` | `TRANSLATION OK` (address and INT line on Serial) |
| `2C THROTTLE    INT_5    LEARNED` | `THROTTLE INT LEARNED` |
| `2A GPWS        MISSING` / `WRONG TYPE` | `GPWS MISSING` / `GPWS WRONG TYPE` |
| `MODULES  12 OF 13` | `MODULES 12/13` |
| `ANNUNCIATOR      OK  KSP UP` | `ANNUNCIATOR OK KSP UP` (`INFO DISP 1`, `INFO DISP 2`, `RES DISP`) |
| `RESOURCE DISPLAY NO ANSWER` | `RES DISP NO ANSWER` |
| `DISPLAY INT LINES  3 OF 4 SEEN` | `DISP INT 3/4` |
| `SW GRP 1  ENGINE SAFE  A/P INHIB` | `ENGINE SAFE A/P INHIB` |
| `SW GRP 1  NOT READ: ENGINE SAFE` / `SW GRP 2  NOT READ` | `SW GRP 1 NOT READ` / `SW GRP 2 NOT READ` |
| `CTRL MODE  SPC` / `CTRL MODE  NOT READ: SPC` | `CTRL MODE SPC` / `MODE NOT READ: SPC` |
| `WATCHDOG ON  5 S` | `WATCHDOG 5 S` |
| `KSP: CONNECTING ...` / `KSP: NOT CONTACTED (DEMO)` | `KSP CONNECTING` / `KSP: DEMO` |
| `WAITING FOR KSP  74 S  TRY 15` | `KSP WAIT 74 S` (the try count on Serial) |
| `KSP RUNNING? SIMPIT COM PORT? USB?` | `CHECK KSP, SIMPIT, USB` |
| `KSP: CONNECTED` / `DEMO MODE` | `KSP CONNECTED` / `DEMO MODE` |
| `3 WATCHDOG RESETS IN 60 S: HALTED` | `HALTED: 3 WDT RESETS` |
| `FIX THE FAULT, THEN POWER CYCLE` | `FIX, THEN POWER CYCLE` |

The replay buffer in `sysinfo.cpp` keeps the short forms, as they are what the display shows.

## 9. Verification

### 9.1 Host checks (no hardware)

These follow `Software/Displays/tools`:
*(built)* One tool, `tools/sysinfo_host.py`, since this is not a Teensy / RA8876 sketch:
- **fonts:** the sketch's copies in `src/fonts/` are byte-identical to `fonts_ili`;
- **build:** the tabs concatenated as the IDE does, prototypes hoisted, `-Wall -Wextra -Werror`, against `tools/host_stubs_sysinfo/` (arduino-pico core, `Wire1`, `SPI`, `SD`, and an `Adafruit_ST7789` that captures the pushed frame);
- **renders:** a scenario for each mockup here, drawn by the firmware's own code, to `Documents/User/assets/sysinfo/`;
- **tests:** frames in, model and screen state out. They cover:
  - REPLACE, the counts and wrapping;
  - the 5 s silence on both screens, and recovery;
  - a 13-byte STATUS;
  - SWITCH_ERR open, close, paging and an unknown id;
  - message order and rotation;
  - backlight level by screen, flight bit and alert;
  - the shift, and that nothing ever blanks the screen;
  - demo: the KSP row on the DEMO blue;
  - the current caution and warning;
  - a full frame queue.
- **The size rule and margins** on every string of every test and render (`Gfx.ino`'s counters).
- **`panel_lint.py KCMk1_SysInfo`:** stale comments and dead constants, as the other sketches.

### 9.2 Master host tests

`test_stage8.cpp`: STATUS bytes 13–26, CONTROL bit 2, BACKLIGHT to 0x14 only while present.

### 9.3 Bench (with the board)

| # | Check |
|---|---|
| 1 | The §1.2 GPIO map against the XIAO RP2350 (I2C1 on GPIO 6 / 7; SPI0 pins), and the image upright in portrait as mounted (else rotation 2) |
| 2 | The ST7789 at 62.5 MHz on this wiring; drop to 40 MHz if the image tears |
| 3 | **Readability on the mounted panel** at the real eye distance: every screen, at the flight level and at the standby level, in the room's normal light |
| 4 | Backlight: no flicker at low duty; the 5 % floor and the standby level readable |
| 5 | Splash: a card with `/KCMK1/SPLASH.BMP` shows it; no card and a bad card both show the built-in splash, the same screen |
| 6 | Power-on order: the display ahead of the master, and behind it (replay) |
| 7 | Watchdog: a hung loop restarts the display within 2 s, and the master brings it back to status |
| 8 | Image sticking: a day on the status screen leaves no ghost on the next screen |
| 9 | Power draw of the board (the panel is up to 90 mA), for `Power_Budget.md` |

## 10. Review answers

The questions of Draft 2, answered by the owner on 2026-10-31:

| # | Question | Answer |
|---|---|---|
| Q1 | Design eye distance to Panel A2 | **600 mm** (D6) |
| Q2 | A current warning? | **Yellow above 7 A, red above 8 A** (D7); revised on 2026-12-04 to 4.5 A and 5 A |
| Q3 | Temperature thresholds 50 / 60 °C | **As proposed** (D8) |
| Q4 | Screen saver outside flight | **No:** the screen always shows its information (D9) |
| Q5 | Shorter master boot lines | **Yes** (D10, §8.2) |
| Q6 | How to show demo mode | **The screen stays active, with the KSP row in the Annunciator's DEMO colour** (D11). The magenta border is dropped |

Nothing in the design is still open. The remaining checks are on the bench (§9.3).

---

## Revision history

| Draft | Date | Changes |
|---|---|---|
| 1 | 2026-10-31 | First draft: hardware map from KC-01-1901, three screens with mockups, D1–D3, protocol v2.21 proposal |
| 2 | 2026-10-31 | **Redesigned for readability on the ER-TFTM020-2** (D4); portrait confirmed (D5). Draft 1's text was 1.2–1.8 mm tall (7–10′ at 600 mm). New size rule: a 22 px (2.8 mm, 16′) minimum, so Roboto Black 32 / 48 only. Boot screen: the newest line, counts and newest problem, in place of a log. Status: six large rows and a rotating message area, in place of a dense list. SWITCH ERR takes the whole screen and pages. From the datasheet: active area 30.00 × 40.80 mm, image-sticking measures (no thin lines, a 2 px shift every 10 min, a screen saver), not sunlight-readable, backlight on BLK. The mockup script enforces the size rule and the margins |
| 3 | 2026-10-31 | Review answers D6–D11: 600 mm; current caution > 7 A and warning > 8 A; 50 / 60 °C; no screen saver; short boot lines (full table, §8.2); demo keeps the screen live, with the KSP row on the Annunciator's DEMO blue (white on `TFT_BLUE`) in place of the magenta border. New mockups: current caution / warning, demo |
| 3 (built) | 2026-11-01 | Built: `KCMk1_SysInfo` v1.0.0, master v0.10.0, I2C spec v2.21. The frame queue is 32 deep and drops new frames when full; the size rule is checked by the firmware's own counters and `tools/sysinfo_host.py`; replayed boot lines carry REPLAY and never REPLACE. Firmware renders in `Documents/User/assets/sysinfo/` |
| 3 (built), rev 1 | 2026-11-26 | Versions three-place on the bus (I2C spec v2.22): STATUS byte 27 carries the master version's patch (28 bytes, master v0.10.5), the status read appends the display's patch (5 bytes, `KCMk1_SysInfo` v1.1.0), and MASTER FW / SYSINFO FW show X.Y.Z. §2.2, §4.3, §7.2 and §7.4 note the change; the Draft 3 mockups are not redrawn |
| 3 (built), rev 2 | 2026-12-05 | D7 revised (owner, 2026-12-04, `Preorder_Review.md` §5): current caution above 4.5 A and warning above 5 A, at or below the 5 A class of the 5.5 × 2.1 mm barrel input (were 7 A and 8 A); `KCMk1_SysInfo` v1.2.0 (`A_CAUTION_MA` / `A_WARNING_MA`). §4.1, §4.2, §4.3 and Q2 updated; the firmware renders are redrawn (`STATUS_FAULTS` now 5.31 A, red; `STATUS_FAULTS_2` 4.72 A, yellow); the Draft 3 mockups are not redrawn and still show 8.31 A and 7.24 A |
| 3 (built), rev 3 | 2026-12-05 | §3.4: the splash is the red KASA worm and SYSTEM INFO, from the card (`/KCMK1/SPLASH.BMP`, version drawn below from v1.2.1) or, with no card, from art built into the firmware (`KCMk1_SysInfo` v1.3.0; was the `KCMk1` wordmark) |
| 3 (built), rev 4 | 2026-12-30 | §5: the switch table reads MSTR OPER / RST and DISPL OPER / CLR, as the panel engraving (owner, 2026-12-28; `Preorder_Review.md` 18.2); `KCMk1_SysInfo` v1.3.1 and master 0.26.1 |
