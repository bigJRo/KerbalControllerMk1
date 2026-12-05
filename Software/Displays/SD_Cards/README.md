![Kerbal Controller Mk1](../../../Documents/Graphics/Social/README_Banner_1280x320.png)

# KCMk1 SD Cards

Two card images:

| Folder | For | Load |
|---|---|---|
| `KCMk1_Display_Card/` | **Every display's card** (five cards, all the same) | Copy the folder's **contents** (not the folder itself) to the root of each card: 241 files, 20.4 MB |
| `KCMk1_Annunciator_DFPlayer/` | **The Annunciator's DFPlayer Mini** (GPWS voice), its own microSD slot | Copy the `01` folder to the root of the card. The DFPlayer has its own rules for folder and file names (see that folder's README); keep nothing else on this card |

Any microSD card formatted FAT32 will do. The Annunciator therefore takes two cards: the display
card in the Teensy, the voice card in the DFPlayer.

## The display card

The display cards are identical (owner, 2026-12-05: one image, so setting up is one job
repeated). Each display reads only its own files and ignores the rest; it opens them by name.

| Firmware | Board | Slot | Reads |
|---|---|---|---|
| `KCMk1_Annunciator` | Annunciator (0x10) | Teensy 4.1 built-in slot | The 17 SOI body globes (`*-Display_236x164.bmp`), `KASA_Meatball_236x164.bmp`, `Standby_Annunciator_1024x600.bmp`, vessel icons `VIcon_00`–`VIcon_16.bmp` (72×72) |
| `KCMk1_InfoDisp` | Information Display 1 (0x12) and 2 (0x13) | Teensy 4.1 built-in slot | `Standby_InfoDisp1_1024x600.bmp` or `Standby_InfoDisp2_1024x600.bmp` (each unit its own), vessel icons `VIcon60_00`–`VIcon60_16.bmp` (60×60, VEH screen), the `Rover/` folder (ROVER screen art) |
| `KCMk1_ResourceDisp` | Resource Display (0x11) | Teensy 4.1 built-in slot | `Standby_ResourceDisp_1024x600.bmp` |
| `KCMk1_SysInfo` | Sys Info Display (0x14), XIAO RP2350, 2" TFT Display Driver | The 2" driver's microSD slot | `KCMK1/SPLASH.BMP`, the 240×320 power-on splash (the KASA worm and SYSTEM INFO; the firmware, 1.2.1 and later, draws its version below it). Optional: without a card the firmware (1.3.0 and later) shows the same screen from built-in art |

The four 7" displays also read `StandbySplash_1024x600.bmp`, the shared standby screen, when
their own is missing.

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
- **Annunciator DFPlayer card:** the GPWS voice is silent; the master-alarm tones still sound.
- **Sys Info Display:** the same splash, from art built into the firmware.

## Keeping the cards up to date

The display card is a copy: the art is generated and edited in `../assets/` (see its README).
The DFPlayer folder holds recorded clips, so it is kept by hand, but `--check` also confirms it
has exactly one clip for every number the GPWS firmware plays.

```
python3 tools/make_sd_cards.py           # rebuild the display card (run in Software/Displays)
python3 tools/make_sd_cards.py --check   # complete, in sync with assets/, every literal path
                                         # in each sketch on it; the DFPlayer clips
```

Rerun it after changing anything in `assets/`, after `tools/rover_art.py`, or when a sketch
starts reading a new file (add the file to that firmware's list in the script). The body globes
are taken from the shared body table, `Software/Common/body_params.h`, so a new body is picked
up automatically.

To check the card in the host renderer: `python3 tools/render_screen.py --sketch KCMk1_InfoDisp --sd SD_Cards/KCMk1_Display_Card ...`
