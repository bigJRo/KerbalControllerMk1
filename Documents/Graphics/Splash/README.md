# Display screens (vector)

The 1024 × 600 screens of the 7in displays (`Software/Displays/assets/*_1024x600.bmp`), rebuilt
as vectors at the same size and placed to match the bitmaps (`.ai` PDF-compatible and `.svg`; each
element its own group):

| File | Screen | Background |
|---|---|---|
| `StandbySplash_1024x600` | standby screen: STAND BY FOR LINK, meatball, JCW (white lettering) | black |
| `KASA_Meatball_1024x600` | spare: meatball, centred | #231F20 |
| `KASA_Retro_1024x600` | spare: retro shield, centred | #231F20 |
| `CompanyLogo_1024x600` | spare: JCW (white lettering), centred | #231F20 |
| `KASA_Worm_1024x600` | spare: red worm lettering | black |

The logos come from `../Logos`. The 800 × 480 bitmaps are legacy (RA8875) sizes and have no
vector copy; scale these to 0.78125 for them.

## Standby screens, one per display (1024 × 600)

`Standby_Annunciator`, `Standby_InfoDisp1`, `Standby_InfoDisp2`, `Standby_ResourceDisp` (`.svg`,
`.ai`): the meatball on a star field, the display's name over a red rule, STAND BY FOR LINK and
KERBAL CONTROLLER MK1 (owner's choice, 2026-12-05: concept B with the meatball in place of the
retro shield; `../Concepts`). Background #0B1020. `build_display_bitmaps.py` makes
`Software/Displays/assets/Standby_<display>_1024x600.bmp`, and each display reads its own from
Annunciator 3.12.0, Information Display 1.21.0 and Resource Display 3.17.0 (KerbalDisplayCommon
3.13.0). `StandbySplash_1024x600` stays on every card as the fallback for a card without them.

## Sys Info Display splash (240 × 320)

`SysInfo_Splash_240x320` (`.svg`, `.ai`): the power-on splash of the 2" Sys Info Display: the
red KASA worm and `SYSTEM INFO` (Jost, outlined) on black (owner's choice, 2026-12-05). The band below y 280 is left black:
the firmware (`KCMk1_SysInfo` 1.2.1 and later) draws its own version there, so the card file never
goes out of date. `Documents/Graphics/tools/build_display_bitmaps.py` makes the card file,
`Software/Displays/assets/KCMK1/SPLASH.BMP` (24-bit), and `tools/make_sd_cards.py` copies it to the
`KCMk1_SysInfo` card folder. Without the card the firmware draws its built-in wordmark, as before.
The source is `Documents/Graphics/tools/build_new_art.py`.
