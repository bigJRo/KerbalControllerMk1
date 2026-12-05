![Kerbal Controller Mk1](../Social/README_Banner_1280x320.png)

# Logos (vector)

Vector versions of the logos used on the manual cover, the drawing title blocks and the display
splash screens, traced from the existing rasters (2026-12-05). Each logo comes as:

- `.ai`: PDF-compatible Illustrator file (opens directly in Illustrator; every colour is one
  compound path on its own layer group, no embedded images);
- `.svg`: the same paths, one `<g>` per colour.

| File | Source raster | Colours |
|---|---|---|
| `KASA_Meatball` | `Documents/Drawings/tools/assets/kasa_meatball.png` (900 × 776) | blue #2E3192, white, red #DF2226 |
| `JCW_Logo` | `Documents/Drawings/tools/assets/jcw_logo.png` (640 × 555) | grey #606060, white, black |
| `JCW_Logo_White` | `Software/Displays/assets/CompanyLogo_1024x600.bmp` (logo cropped, 672 × 529): the variant with white lettering for dark backgrounds | grey #58595B, white |
| `KASA_Worm` | `Software/Displays/assets/KASA_Worm_1024x600.bmp`, lettering cropped (818 × 214) | red #FF0000 |
| `KSP_Logo` | manual cover (`Technical_Information_Manual.docx`, header image), about 470 × 670 px | red #EE0000 |
| `KASA_Retro_Shield` | `Software/Displays/assets/KASA_Retro_1024x600.bmp`, shield cropped (395 × 546) | white, black, red #ED2024 / #D22026 / #B82025, light blue #3B99D4, navy #14234A, pale #D1E8F7 |

Lettering is outlined (no fonts needed). The KSP logo and the three JCW versions were retraced
(2026-12-05) in the tracer's soft mode to take out the wavy edges the source pixels left: each
colour's coverage is upsampled and blurred by 1.6 source pixels before the boundary is traced
(the KSP lettering by 0.7), and potrace fits longer curves (alphamax 1.3). Corners are very slightly
rounder than in the rasters. The meatball, retro shield and worm were retraced the same way
(blur 0.6 to 1.2 px); the meatball also unmixes each pixel into its two nearest palette colours
(`mix`), so the hairline orbit tail stays a solid line (its faintest last few millimetres at full
size, under a pixel wide in the source, are left out). The traces follow their rasters, so detail below the
source resolution is approximate: the meatball's hairline orbit tail is partly lost, and the
retro shield comes from the smallest source; redraw or clean up in Illustrator where a large
print needs it. The KSP logo is the game publisher's trademark; it is here for the manual cover of
this fan-built controller only.

## Standby splash

`../Splash/StandbySplash_1024x600.ai` / `.svg` rebuild the 7in displays' standby screen
(`Software/Displays/assets/StandbySplash_1024x600.bmp`) at its 1024 × 600 size: black background,
"STAND BY / FOR LINK" in green #008000 (traced from the splash), and the meatball and white-lettered
JCW logo above, placed to match the bitmap. Each element is its own group.

`../Splash/KASA_Worm_1024x600.ai` / `.svg` is the spare worm screen (red lettering on black) at
its 1024 × 600 size.

## Regenerating

`tools/trace_logo.py` separates a raster into its palette colours (4× upsampled, nearest colour,
median-cleaned, each colour grown 1 px so neighbours overlap) and traces each colour with potrace
(`pip install potracer`); `soft` (blur in source pixels), `weights` (bias a thin colour so it
isn't eroded), `alphamax` and `opttol` control the smoothing; `tools/render.js` (Node + Playwright Chromium) writes a PNG preview and
the vector PDF that is saved as the `.ai`.
