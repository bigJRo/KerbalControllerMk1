![Kerbal Controller Mk1](../Social/README_Banner_1280x320.png)

# Display screens (vector)

The screens of the displays as vectors (`.ai` PDF-compatible and `.svg`; each element its own
group). `Documents/Graphics/tools/build_display_bitmaps.py` makes the card bitmaps from them.
The spare logo screens (meatball, retro shield, JCW, worm) were removed on 2026-12-05.

| File | Screen | Background |
|---|---|---|
| `StandbySplash_1024x600` | the shared standby screen, the fallback when a display's own is missing: STAND BY FOR LINK, meatball, JCW (white lettering) | black |
| `Standby_<display>_1024x600` | each 7in display's own standby screen (below) | #0B1020 |
| `SysInfo_Splash_240x320` | the Sys Info Display's power-on splash (below) | black |

The logos come from `../Logos`.

## Standby screens, one per display (1024 × 600)

`Standby_Annunciator`, `Standby_InfoDisp1`, `Standby_InfoDisp2`, `Standby_ResourceDisp` (`.svg`,
`.ai`): the meatball on a star field, the display's name over a red rule, STAND BY FOR LINK and
KERBAL CONTROLLER MK1 (owner's choice, 2026-12-05: concept B with the meatball in place of the
retro shield). Background #0B1020. `build_display_bitmaps.py` makes
`Software/Displays/assets/Standby_<display>_1024x600.bmp`, and each display reads its own from
Annunciator 3.12.0, Information Display 1.21.0 and Resource Display 3.17.0 (KerbalDisplayCommon
3.13.0). `StandbySplash_1024x600` stays on every card as the fallback for a card without them.

## Sys Info Display splash (240 × 320)

`SysInfo_Splash_240x320` (`.svg`, `.ai`): the power-on splash of the 2" Sys Info Display: the
red KASA worm and `SYSTEM INFO` (Jost, outlined) on black (owner's choice, 2026-12-05). The band below y 280 is left black:
the firmware (`KCMk1_SysInfo` 1.2.1 and later) draws its own version there, so the card file never
goes out of date. `Documents/Graphics/tools/build_display_bitmaps.py` makes the card file,
`Software/Displays/assets/KCMK1/SPLASH.BMP` (24-bit), and `tools/make_sd_cards.py` copies it to the
`KCMk1_SysInfo` card folder. Without the card the firmware (1.3.0 and later) draws the same screen from art built into it
(`KCMk1_SysInfo/src/splash_art.h`, made from this SVG by `Software/Displays/tools/sysinfo_splash_art.py`;
rerun that after changing the SVG).
The source is `Documents/Graphics/tools/build_new_art.py`.
