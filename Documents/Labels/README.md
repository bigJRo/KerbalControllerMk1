![Kerbal Controller Mk1](../Graphics/Social/README_Banner_1280x320.png)

# KCMk1 Panel Label Artwork

Printed artwork for the button labels, keycap legends and 7-segment window graphics of
panels A2 and B2, and the keycap legends of the Expansion Module keyboard. Each file is a 600 dpi PNG on a transparent background (the 7-segment
graphics are on black), at the finished size of the label. Each PNG has a vector copy, as
SVG and PDF, in the `vector/` folder beside it, and each set has a print sheet with cut
outlines (see [Vector files](#vector-files)).

| Set | Folder | Size | Style |
|---|---|---|---|
| Action Control AG 1–12 | `A2/Action_Control_0x22` | 14.5 × 14.5 mm | Bold 12 pt, black, two rows ("AG" / number) |
| UI Control | `A2/UI_Control_0x20` | 14.5 × 14.5 mm | Bold 12 pt, black; arrows as solid triangles |
| Function Control | `A2/Function_Control_0x21` | 25.5 × 14.5 mm | Bold 12 pt, black; long words set smaller to fit |
| Translation joystick buttons | `A2/Translation_Joystick_0x29` | 14.5 × 14.5 mm | Bold 12 pt, black |
| GPWS keycaps (MBK 1u) | `A2/GPWS_0x2A` | 17.5 × 16.5 mm | Regular 12 pt, white, upper legend position |
| GPWS 7-segment window | `A2/GPWS_0x2A` | 40.4 × 16 mm | LED green on black |
| Stability Control | `B2/Stability_Control_0x23` | 14.5 × 14.5 mm | KSP navball markers, in two sets: `colour` and `black`; HOLD and INVERT as text |
| Vehicle Control | `B2/Vehicle_Control_0x24` | 25.5 × 14.5 mm | Bold 12 pt, black |
| Time Control | `B2/Time_Control_0x25` | 14.5 × 14.5 mm | Bold 12 pt, black; arrows as solid triangles |
| AUX CTRL | `B2/AUX_CTRL_0x26` | 14.5 × 14.5 mm | Bold 12 pt, black |
| Rotation joystick buttons | `B2/Rotation_Joystick_0x28` | 14.5 × 14.5 mm | Bold 12 pt, black |
| Pre-Warp Time keycaps (MBK 1u) | `B2/PreWarp_Time_0x2B` | 17.5 × 16.5 mm | Regular 12 pt, white, upper legend position |
| Expansion Module keyboard keycaps (MBK 1u, 32) | `Expansion/Keyboard_0x15` | 17.5 × 16.5 mm | Regular, white; each legend centred on the north-facing LED. See [Expansion keyboard keycaps](#expansion-keyboard-keycaps) |
| Pre-Warp Time 7-segment window | `B2/PreWarp_Time_0x2B` | 40.4 × 16 mm | LED green on black |
| Rear panel: nameplate and port labels | `Rear` | 98 × 34 mm nameplate; 30 × 9 mm port labels | Jost, outlined; `colour` (white on #1A1A1A) and `black` (black on clear), the meatball on the nameplate in both. See [Rear panel](#rear-panel) |
| Internal identification labels: every board as fitted, every completed panel | `Internal` | Boards 50 × 16 mm (large boards) or 40 × 13 mm (2in driver and modules), Encoder 18 × 6 mm; panels 98 × 34 mm | As the rear labels, the meatball on every one. See [Internal labels](#internal-labels) |

## All panel labels on one Letter page

`KCMk1_Panel_Labels_Letter.pdf` puts every A2 and B2 label (button labels, keycap legends,
7-segment windows, both Stability Control sets) on **one US Letter page** (8.5 × 11 in), 1:1, each
in the 0.1 mm magenta cut outline, grouped by module with a small grey caption over each group.
Print it at **100 % / actual size** (not "fit to page"); the margin is 0.25 in. The PDF has three
layers: `artwork`, `captions` and `cut`; `KCMk1_Panel_Labels_Letter_p1.svg` is the same page as SVG.
Only one of the two Stability Control sets is fitted, so cut the one you use. The GPWS and
Pre-Warp keycap legends are white on transparent: they look blank on white paper and need clear
stock (or white ink).

Made by `tools/letter_sheet.py` from the label SVGs (`make_all.py` runs it last); if the labels
outgrow a page it starts another and the PDF gets more pages.

## Expansion keyboard keycaps

The 32 legends for the Expansion Module keyboard (KC-01-2711 Rev C, Expansion Module spec §7.1 and E-17): MBK 1u caps from FKcaps, part number 90000001, with the legends cut for shine-through. They are not on the Letter page: they are for the keycap order, not for printing.

**Placed for the most light.** The keyboard's LEDs are north-facing: each SK6812MINI-EA shines up through the Choc V1's LED window **4.7 mm north of the switch centre** (KC-01-2712 pick-and-place: SW2 at 37.5, −18.7 mm and LED2 at 37.5, −14.0 mm). On the 16.5 mm cap that is **3.55 mm below the cap's top edge**, centred across. Every legend is centred on that point, so its brightest part is under the text:

| Legend | Size | Placement |
|---|---|---|
| One character: A B C, 0–9, −, + | 16 pt | Ink centred on the LED |
| The decimal point | 24 pt (a 0.9 mm dot) | Centred on the LED |
| One word: ITEM, EXEC, CLEAR … | 12 pt; RESUME 10.5 pt to keep within 13 mm | Ink centred on the LED |
| Two words: FAULT SUMM, MSG RESET, SYS SUMM | 10 pt, two lines | Raised until the top line is 1.2 mm from the top edge; the LED lies in the first line, the block's centre 0.6 mm below it |

No ink comes nearer than 1.2 mm to an edge, and no line is wider than 13 mm. The art is the legend's shape, white on transparent; the cap colour (Figure 7-2 of the spec: dark grey for columns 1–3, light grey for the rest, amber for EXEC and PRO) is the cap's own and is chosen when ordering. `_layout.png` previews the 32 on caps of their colours in their panel positions, the legend dark on the light caps so it can be read, with each LED's position as a pink ring about the size of its light.

**File names** are the switch number and the legend, `01_A` … `32_PRO`: switch SWn is key n and LEDn lights it (n = row × 8 + column + 1). `24_POINT`, `29_MINUS` and `31_PLUS` are the `.`, `−` and `+` keys. `vector/Keyboard_0x15_sheet.pdf` has all 32 with cut outlines.

## Rear and internal labels on Letter pages

`KCMk1_Internal_Rear_Labels_Letter.pdf` puts every rear-panel and internal label, in both styles,
on **three US Letter pages** (8.5 × 11 in), 1:1, each in the 0.1 mm magenta cut outline with the
label's own corner radius, under a grey caption per set:

| Page | Sets |
|---|---|
| 1 | Internal boards (colour), rear panel (colour) |
| 2 | Internal panels (colour), internal panels (black) |
| 3 | Internal boards (black), rear panel (black) |

Print only the pages of the style you use (colour: pages 1 and 2; black: pages 2 and 3), at
**100 % / actual size**. `KCMk1_Internal_Rear_Labels_Letter_pN.svg` are the same pages as SVG
(groups `artwork`, `captions`, `cut`). Made by `Documents/Graphics/tools/build_new_art.py` with
the labels.

## Rear panel

`Rear/` holds the rear-panel labels, each in two styles (`_colour` and `_black`), as 600 dpi PNGs
with `vector/NAME.svg` and `.pdf` beside them, and a print sheet per style
(`vector/Rear_colour_sheet` and `Rear_black_sheet`, `.svg` and `.pdf`) with a 0.1 mm magenta cut
outline round each label, rounded as the label is (2.5 mm nameplate, 1.2 mm ports).

| Label | Text |
|---|---|
| `Nameplate` | KERBAL CONTROLLER MK1 / KC-01-1000 · FINAL ASSEMBLY / INPUT 12 V DC, 8 A MAX / S/N and a line to write it on / JEB'S CONTROLLER WORKS |
| `Port_DC_IN` | 12 V DC IN / 8 A MAX |
| `Port_USB_HOST` | USB HOST / TO PC |
| `Port_USB_EXP` | USB EXP / EXPANSION |
| `Port_EXPANSION` | EXPANSION I/O / NOT ETHERNET (the RJ45 carries 12 V; was GX16-10 until 2026-12-06) |

They are made by `Documents/Graphics/tools/build_new_art.py` (typeface Jost, OFL, in
`Documents/Graphics/tools/fonts`), not by the scripts below. The rear sheets' cut outlines are a
separate group named `cut` in the SVG; the PDFs are printed from the SVG by Chromium, so they
have no layers: pick the cut lines out by their colour.

## Internal labels

`Internal/` holds identification labels for surfaces inside the enclosure, in the same two styles
and formats as the rear labels (600 dpi PNG, `vector/NAME.svg` and `.pdf`), with print sheets
`vector/Internal_Boards_{colour,black}_sheet` and `vector/Internal_Panels_{colour,black}_sheet`.
Each has REV and S/N lines to write on.

- **Boards** (`Board_NN_Name`), in two sizes to suit the board (owner, 2026-12-05): **50 × 16 mm**
  on the Control Module, Extension, Panel Hubs, 7in drivers and the expansion; **40 × 13 mm** on
  the 2in driver and the input modules (across the 32 mm Dual Encoder). One per board as fitted, named by its function, with
  its I2C address, panel, slot and interrupt line, and its board name and part number. Numbered by
  address: `01`–`04` Control Module, Extension and the two Panel Hubs; `10`–`14` the display
  drivers; `20`–`2D` the input modules; `90`, `91` the expansion unit and keyboard; `92` the Encoder
  board (18 × 6 mm, lengthwise on the 16 × 22 mm board; generic: it is used on the expansion). Addresses, slots and INT lines are
  from `Documents/Developer/Hardware_Reference.md` §8.3.
- **Panels** (`P1_Panel_A1` … `P5_Top_Panel`, 98 × 34 mm): one per completed panel, with its
  KC-01 number, the boards and controls on it with their addresses and slots, and the cable it
  takes to the Control Module or Extension.

Re-run `Documents/Graphics/tools/build_new_art.py` after a change to the device map.

## File names

- **B2 sets:** named by the module's button input, `B00`–`B11` (Hardware Inventory §10), or `BTN01` / `BTN02` on the joystick. `_layout.png` in each folder is a preview of the labels in their panel positions.
- **Expansion keyboard:** by switch number and legend (see [Expansion keyboard keycaps](#expansion-keyboard-keycaps)).
- **A2 sets:** numbered in panel order, row by row, left to right as seen from the front (for example `01_ENA` … `06_SCREEN_SHOT` on the top row of UI Control).
- **7-segment graphics:** `GPWS_7seg_200.png` shows the GPWS default (200 m). `PreWarp_7seg_60.png` shows 60 (the 1 hour preset); the Pre-Warp default is 0. `GPWS_7seg_8888_fit.png` shows `8.8.8.8.` to check that every digit and decimal point fits the window; it serves both modules.

The Action Control set replaces an earlier set labelled "AP", and the Stability Control icons replace an earlier text-only set.

## Vector files

For a label printer, cutter or print shop. Every label PNG (not the `_layout` previews) has two vector copies of the same name in a `vector/` folder beside it, for example `A2/UI_Control_0x20/vector/01_ENA.svg` and `01_ENA.pdf`. The Stability Control sets have theirs in `colour/vector/` and `black/vector/`.

| File | Contents |
|---|---|
| `NAME.svg` | One label at its finished size: `width` and `height` in mm, `viewBox` in mm (0 0 W H) |
| `NAME.pdf` | One page at the label's finished size (MediaBox = TrimBox), PDF 1.7 |
| `SET_sheet.svg` / `.pdf` | Every label of the set, 1:1, in file name order: 2 mm apart and 2 mm from the edge, in rows up to 110 mm wide. A 0.1 mm magenta (#FF00FF) cut outline runs round each label's edge, on a layer of its own named `cut`; the artwork is on the layer `artwork` (an Inkscape layer in the SVG, an optional content group in the PDF). |

`SET` is the folder name (`UI_Control_0x20_sheet.pdf`, `Stability_Control_0x23_colour_sheet.pdf`). The GPWS and Pre-Warp folders have a second sheet for their 7-segment graphics: `GPWS_7seg_sheet` (200 and the 8.8.8.8. fit check) and `PreWarp_7seg_sheet`.

- **Text is outlined.** The glyphs are paths taken from the same font file at the same weight as the PNG, each at the pen position the PNG layout gave it (advances and kerning), so no font is needed at the printer. The PDFs embed no fonts and no images.
- **Everything is a filled path** in the PNG's colours (sRGB): text, arrows, navball markers, 7-segment segments and decimal points, and the black of the 7-segment window. There are no strokes in the artwork; the only stroke is the cut outline on the sheets. The labels themselves have no outline.
- **The 7-segment glow** is a blur in the PNG. The vector copy builds it from seven translucent outlines stepped out from the lit segments, which follows the blur closely: the two differ by less than 1/255 on average, and by a few levels at most in the glow.
- **Keycap legends** are white on transparent, as the PNGs, so they do not show on a white page in a viewer.
- **Against the PNG,** text and shapes agree to within about one 600 dpi pixel (0.05 mm). The PNG's glyphs are hinted to the pixel grid; the vector glyphs are the font's own outlines.

## Typeface

The labels are rendered in **Jost**, an open-source typeface modelled on Futura: Jost Bold for the button labels and Jost Regular for the keycap legends. The panel engraving is in **Futura PT**; Jost is close enough that the labels are adopted as they are (owner, 2026-12-28), and the manual (Table 18-2) specifies Jost for every label. The scripts below would produce the artwork in Futura PT if given that font file.

The Jost file is the variable font `Jost[wght].ttf`, version 3.710, from the Google Fonts repository (`ofl/jost/` in github.com/google/fonts; SHA-256 `6343b70971000b04c5d401c96ae08ce371086135e999d5e1e1413039c0213076`). With it the scripts reproduce the PNGs here byte for byte.

## Regenerating

The scripts in `tools/` produced this artwork. They need Python 3 with Pillow, and fontTools for the vector files.

To regenerate everything in place, PNGs and vector files:

```
python3 tools/make_all.py FONT
```

It runs the scripts below into a scratch folder and copies each set into its folder here.

| Script | Produces | Usage |
|---|---|---|
| `ag_labels.py` | Action Control | `ag_labels.py FONT OUTDIR` (bold weight fixed at 700) |
| `btn_labels.py` | UI Control | `btn_labels.py FONT OUTDIR` |
| `cam_labels.py` | Translation joystick buttons | `cam_labels.py FONT OUTDIR` |
| `wide_labels.py` | Function Control | `wide_labels.py FONT OUTDIR` |
| `mbk_labels.py` | GPWS keycaps | `mbk_labels.py FONT OUTDIR [--weight 400]` |
| `mbk_warp_labels.py` | Pre-Warp Time keycaps | `mbk_warp_labels.py FONT OUTDIR [--weight 400]` |
| `exp_key_labels.py` | Expansion keyboard keycaps, with the layout preview | `exp_key_labels.py FONT OUTDIR [--weight 400]` |
| `b2_labels.py` | Vehicle, Time, AUX CTRL and Rotation joystick, with layout previews | `b2_labels.py FONT OUTDIR` |
| `sas_labels.py` | Stability Control, both sets, with layout previews | `sas_labels.py FONT OUTDIR` |
| `seg7.py` | 7-segment window graphic | `seg7.py VALUE OUT.png` |
| `vec.py` | The vector copies, used by the scripts above; from the shell, a sheet from label SVGs | `vec.py sheet NAME FILE.svg…` |
| `letter_sheet.py` | Every A2 and B2 label on US Letter pages, with cut outlines and captions | `letter_sheet.py [LABELS_DIR]` |
| `make_all.py` | All of the above, into this folder | `make_all.py FONT [LABELS_DIR]` |

`FONT` is the path to a `.ttf` / `.otf` file. With a variable font, the keycap scripts take `--weight` to select the weight.

Each script writes the vector copies of its labels to `vector/` beside the PNGs, and the sheet of each set it makes. `seg7.py` makes one graphic per run, so its sheets are made with `vec.py sheet`. The scripts' own folder names differ from the folders here in two places, which `make_all.py` sorts out: `b2_labels.py` writes the layout previews as `MODULE_layout.png` beside the module folders, and also writes the earlier text-only Stability Control set, which is not used; `sas_labels.py` writes `Stability_Control_0x23_colour` and `_black` and their previews beside them.
