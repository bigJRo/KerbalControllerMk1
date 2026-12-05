# Concepts

Ideas for the owner to choose from; nothing here is used by the firmware or the documents yet.

## Standby screens (`Standby/`)

One standby screen per 7in display instead of the shared `StandbySplash_1024x600`, so each panel
names itself while waiting for the game link. Four styles, each drawn for all four displays
(1024 × 600, `.svg` and `.png`); `Standby_Concepts_sheet.png` shows all sixteen.

| Style | Idea |
|---|---|
| `A_Named` | Today's screen, with the display's name under STAND BY FOR LINK |
| `B_Patch` | The retro shield as a mission patch on a star field, with the display's name |
| `C_Terminal` | A green mission-control terminal: KASA MISSION CONTROL, KCMk1 // display name, status lines |
| `D_Worm` | Minimal: the red worm lettering, the display's name and STAND BY FOR LINK small |

To adopt one, the card for each display needs its own file and the sketch its own path (today all
three sketches read `/StandbySplash_1024x600.bmp`; the two Information Displays share one card
image, so they would need to tell themselves apart, for example by I2C address).

Made by `Documents/Graphics/tools/build_new_art.py`.
