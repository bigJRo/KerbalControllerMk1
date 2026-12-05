# KCMk1 SD Cards

**Every card is the same.** `KCMk1_SD_Card/` holds every file any KCMk1 display reads: copy the
folder's **contents** (not the folder itself) to the root of each card. Any microSD card
formatted FAT32 will do; the image is 275 files, 20.9 MB.

Six cards take it (owner, 2026-12-05: one image for all, so setting up is one job repeated):

| Card | Firmware | Board | Slot | Reads |
|---|---|---|---|---|
| 1 | `KCMk1_Annunciator` | Annunciator (0x10) | Teensy 4.1 built-in slot | The 17 SOI body globes (`*-Display_236x164.bmp`), `KASA_Meatball_236x164.bmp`, `Standby_Annunciator_1024x600.bmp`, vessel icons `VIcon_00`–`VIcon_16.bmp` (72×72) |
| 2 | `KCMk1_Annunciator` (GPWS voice) | Annunciator's DFPlayer Mini | The DFPlayer's own microSD slot | `01/001_PULL_UP.mp3` … `01/034_GROUND_PROX.mp3`, the 34 GPWS voice clips (track list: `../assets/GPWS_Voice/README.md`) |
| 3, 4 | `KCMk1_InfoDisp` | Information Display 1 (0x12) and 2 (0x13) | Teensy 4.1 built-in slot | `Standby_InfoDisp1_1024x600.bmp` or `Standby_InfoDisp2_1024x600.bmp` (each unit its own), vessel icons `VIcon60_00`–`VIcon60_16.bmp` (60×60, VEH screen), the `Rover/` folder (ROVER screen art) |
| 5 | `KCMk1_ResourceDisp` | Resource Display (0x11) | Teensy 4.1 built-in slot | `Standby_ResourceDisp_1024x600.bmp` |
| 6 | `KCMk1_SysInfo` | Sys Info Display (0x14), XIAO RP2350, 2" TFT Display Driver | The 2" driver's microSD slot | `KCMK1/SPLASH.BMP`, the 240×320 power-on splash (the KASA worm and SYSTEM INFO; the firmware, 1.2.1 and later, draws its version below it). Optional: without a card the built-in wordmark shows |

The four 7" displays also read `StandbySplash_1024x600.bmp`, the shared standby screen, when
their own is missing. Each device reads only its own files and ignores the rest: the Teensy
and XIAO sketches open files by name, and the DFPlayer plays by folder and track number
(`/01/NNN…`), so the images beside the clips are not counted as tracks.

> **Bench check (DFPlayer):** the DFPlayer scans its card when it starts, and this card has
> about 240 image files besides the clips. The firmware waits 1 s after resetting it
> (`KCM_DFPlayer::begin()`). On the bench, confirm the first GPWS callout after power-on
> plays. If it does not, give the DFPlayer a card with only the `01` folder.

## Firmware with no card

| Firmware | Board | Card |
|---|---|---|
| `KCMk1_Master` | Control Module Teensy 4.1 | None. The firmware does not use the card |
| ATtiny816 modules | All module boards | No card slot |

## What happens without the card

Nothing stops working. A missing file is skipped and logged to Serial when debug mode is on:

- **Annunciator:** the SOI globe, meatball and vessel icon are left blank.
- **Information Display:** the VEH icon is left blank, and the ROVER screen uses its plain vector rover.
- **The 7" displays:** the standby screen is the shared `StandbySplash_1024x600.bmp` if the display's own file is missing, and plain black if both are.
- **Annunciator DFPlayer:** the GPWS voice is silent; the master-alarm tones still sound.
- **Sys Info Display:** the built-in wordmark splash.

## Keeping the card up to date

The card is a copy. The art is generated and edited in `../assets/` (see its README); the GPWS
clips are recordings kept by hand in `../assets/GPWS_Voice/01`. Rebuild the card with

```
python3 tools/make_sd_cards.py           # rebuild (run in Software/Displays)
python3 tools/make_sd_cards.py --check   # complete, in sync with its sources, every literal
                                         # path in each sketch on the card, one clip per
                                         # GPWS_CLIP_* number
```

Rerun it after changing anything in `assets/`, after `tools/rover_art.py`, or when a sketch
starts reading a new file (add the file to that firmware's list in the script). The body globes
are taken from the shared body table, `Software/Common/body_params.h`, so a new body is picked
up automatically.

To check the card in the host renderer: `python3 tools/render_screen.py --sketch KCMk1_InfoDisp --sd SD_Cards/KCMk1_SD_Card ...`
