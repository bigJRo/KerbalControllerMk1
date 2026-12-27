![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1000 Final Assembly: drawing sources

Source files for the top-level assembly drawing of the Kerbal Controller Mk1, KC-01-1000. Fusion
cannot export the whole assembly drawing at once, so it comes in parts; the KC drawing combines
them: parts 1 to 11 of the export, which fit every parts-list item. Rev A was released on
2026-11-27 (owner); the released PDF is in `Documents/Drawings`. Rev B was released on 2026-11-28
(owner); it takes the Control Module Rev D into steps 5 and 6. Rev C was released on 2026-11-29
(owner); it adds the cables and harnesses (sheet 4).

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1000.json` | Package config: title, revision, status, view crops, placement and masks, parts list, step tables and notes | the drawing |
| `Fusion_KC-01-1000_Final_Assembly_Pt1_2026-12-26.pdf` | Fusion export part 1 (2 sheets): overall views, front and rear; rebuilt in Fusion on 2026-12-06, re-exported 2026-12-26 for the new grilles (the parts list sheet of the old export is dropped: the drawing's parts list comes from the config) | sheets 1 and 2 |
| `Fusion_KC-01-1000_Final_Assembly_Pt2_2026-11-26.pdf` to `_Pt11_` | Fusion export parts 2 to 11 (1 sheet each): one assembly step each, with its own parts list. Part 11 is the 2026-12-26 re-export (top cover plate grilles). Parts 6 and 7 are the 2026-11-28 re-exports (Control Module Rev D, DC1 screw terminal); the views sit where the 2026-11-26 ones did | sheets 4 to 13 |

## Assembly model errata (Fusion export of 2026-12-05)

The clash check of the full assembly (`1000 STP.zip`, 1,666 part pairs) finds these overlaps. They are left in the
model on purpose (owner, 2026-12-06: modelling glitches, not faults in the parts or the drawings). The parts are made
to their drawings and checked on assembly. History: `Documents/Developer/Preorder_Review.md` 7.5.4, 7.5.5, 14.8, 14.9.

| # | Overlap in the model | Size | Notes | Check on assembly |
|---|---|---|---|---|
| E-1 | Internal brace (KC-01-1071) into panels A1 and B1 | 255 mm³ each, about 0.18 mm deep | In every export since the brace was modelled | The brace sits flat under A1 and B1 without rocking |
| E-2 | Fan bodies (Arctic F12) into the back panel | 217 mm³ each, about 0.2 mm deep | The fan model's frame reaches about 0.2 mm past the panel's inner face | Each fan seats flat on the inside of the back panel |
| E-3 | Joystick seal and mount ring (D400B-M4) into panels A2 and B2 | 1,021–1,743 mm³ | Vendor model; the model's M2 × 12 screws show 2 mm of thread. Decided: the supplied screws, length checked on arrival | The seal seats on the panel; the screws give at least 3 mm of thread |
| E-4 | ABORT button (LA38-11DS-R) body into panel A2 | 452 mm³ | Vendor model (design review 2, X-7) | The button fits the Ø22 hole and its nut tightens |
| E-5 | Toggle switches (FLP12-FJ): washers, bodies, guards and the red cover into panels A2 and B2 | 0.9–21 mm³ each | Vendor models; production holes unchanged (design review 2, 2.2, X-12; decided: test fit) | Each switch fits its keyed hole; the guards and covers seat |
| E-6 | Mode selector (LA38-20X3) lever into panel B2 | 18.5 mm³ | Vendor model; production hole unchanged (design review 2, 2.1; decided: test fit) | The selector turns through all three positions |

Fastener contacts in the same run (screws in standoffs, nuts on screws, screws in brackets) are threads meeting, not
clashes. The gaskets overlap the 7in glass by about 0.5 mm: that is their compression (KC-01-1016). Cables and
harnesses are not modelled (owner, 2026-12-06), the Cat6A patch cord (item 44) included; their runs and lengths are
in the cable and harness tables on sheet 4.

## Layout of the combined drawing

- **Sheets 1 and 2:** the four overall views of part 1, each placed separately at 1.04: the side
  view in line with the front (rear) view, the top view under it, and the isometric view under the
  side view. The side view is centred between the frame and the front (rear) view, about 61 mm
  each side (owner, 2026-11-27). The isometric crop is clipped clear of the top view.
- **Sheet 3:** the parts list as a KC table, from part 1's sheet 3, and the notes. The isometric view on that sheet is
  left out (it repeats sheet 1).
- **Sheets 4 on (5 on from Rev C):** one sheet per step, in assembly order, each with a step title and a table of the
  parts-list items it fits (from the Fusion step's own list). The Fusion tables, title blocks and
  centring marks are masked; each view is scaled (0.84 to 1.0) to fit. Steps 1 to 10: brackets;
  feet and internal brace; rear panel; standoffs; Control Module and Extension; panel brace and
  Panel A1; Panel A2; panel brace and Panel B1; Panel B2; top panel.

## Rev G (2026-12-26)

Top cover plate model of 2026-12-26 (`Preorder_Review.md` 14.14; plate drawing KC-01-1061 Rev B): each speaker
grille is 73 × Ø3.175 holes on a staggered grid, in place of the obround opening with diamond holes.

- **Pt1 and Pt11** re-exported (sheets 1, 2 and 14).
- Compared with the previous exports, they differ only at the two grilles. The views have not moved (no measurable
  shift on Pt1, under 0.3 mm on Pt11), so the crops, masks and drawn-back balloons are unchanged.
- No parts-list change: the plate keeps its part number, KC-01-1061.

## Rev F (2026-12-06)

Views from the owner's Fusion export of 2026-12-06 (`Preorder_Review.md` 14):

- **Pt1** rebuilt in Fusion (two sheets, same views and scale as before, views moved a few mm): sheets 1 and 2
  re-cropped. The notch clip on the sheet 1 isometric is gone; the plan view now sits clear of it.
- **Pt4, Pt6, Pt8, Pt10** replaced (sheets 7, 9, 11, 13). Fusion dropped the balloons on Pt6 and Pt8 and those of the
  replaced parts on Pt4 when the components were swapped; they are drawn back by the generator (`balloons` in the view
  config) at the positions and leader targets of the previous export: Pt6 items 18, 19 (8) and 20, Pt8 items 4, 5 and
  22, Pt4 items 25 (RJ45 coupler), 12 (DC jack) and 42 (bezel, new). Pt10 kept its balloons.
- Layout for the sixth revision row: the right-hand views on sheets 1 and 2 at y 56; the parts lists on sheets 3 and 4
  at y 56 (sheet 4 text 1.95, harness table 1.8); sheets 5, 11 and 13 moved down 5–6 mm; sheet 7 at k 0.775.

## Rev B (2026-11-28)

- **Steps 5 and 6 (sheets 8 and 9):** parts 6 and 7 re-exported by the owner with the Control
  Module Rev D model, whose 12 V input is the DC1 screw terminal. Same view positions and crops.
  Fusion's own parts table on part 6 moved; it is outside the crop.
- **Item 13 (pre-order review 3.2.1):** Adafruit 4218, USB-C round panel mount extension (socket on
  the panel, plug inside), replaces the 4259 adapter; parts list and step 3 table. The Fusion
  model and its Ø22.7 holes are unchanged.
- **Item 20 (3.2.8):** the Control Module Extension is fitted as an assembled card (KC-01-1711 to
  KC-01-1714), not a bare PWB.
- **Step 5 note (3.2.3):** the 5607's leads (item 12) go to DC1 in 0.5 mm² ferrules, red +12 V to
  pin 1, black GND to pin 2.

## Review notes (2026-11-27, parts 1 to 11)

Corrected in the draft:

- **Numbers in the KC form:** Fusion gives KC-01-0170 for the internal brace (it is KC-01-1070),
  "01-xxxx" for the Control Module, Extension, panel brace and panels (KC-01-xxxx), and its own
  auto number for the top panel (KC-01-1060).
- **Item 2:** Fusion's part number starts with a hidden left-to-right mark; the KC table drops it.
- **Items 8 and 9 (owner, 2026-11-27):** the fitted fan guard is the Bnafes B07NYDWPX6 and the
  filter cover the JAMHER B0G2WNNYL9 (magnetic). Fusion's QM092 and B07FYY6641 were stale.
- **Items 14 and 25 (owner, 2026-11-27):** Fusion listed the GX16 as one item under an auto
  number, with the hole plug's description. Item 14 is now the hole plug, qty 2 (one blank, one
  drilled Ø16 mm), and item 25 the GX16-10 connector fitted in it; step 3 notes the drilling.
- **Standoffs (items 15 to 17, owner, 2026-11-27):** all 16 are fitted; the Control Module and
  Extension use 8 and the other 8 are left free for future boards. Step 4 says so.
- **Items 21 and 28 (owner, 2026-11-27):** Fusion's brace description said "installed M3 brass
  inserts"; Rev B has none. Item 21 now says so, and new item 28 is the Dual Lock (3M SJ3560, as
  required) that holds the brace. Note 4 (sheet 3) gives the fitting, and steps 6 and 8 point to it.
- **Item 7:** Fusion's part name is "Arctic F12 fan"; the description and part number are the Antec
  Storm fan, so the name is now "Fan - 120mm PWM".
- **Quantities:** the steps add up to the parts list: 62 washers (item 4) and 54 1/2" screws
  (item 5), 20 + 6 + 8 + 4 + 7 + 4 + 7 + 6 and 20 + 6 + 4 + 7 + 4 + 7 + 6; both panel braces
  (steps 6 and 8).

For the manual (r19):

- **Manual Table 21-1:** the McMaster fasteners here (91772A148, 91772A160, 91841A007,
  92141A008) replace the Fastenal original-build rows; 94868A164 and 93475A210 are new, and
  92000A120 and 92000A114 gain 16 and 8.

## Regenerating the drawing

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1000/KC-01-1000.json --out <output folder>
```

## Rev D (2026-12-05)

The 12 V input (`Preorder_Review.md` 9.1). No Fusion changes; the model still shows the 5607 until
the next export (9.3).

- **Item 12:** Tensility 10-06256 (5.5 × 2.5 mm DC jack, 10 A, 305 mm 18 AWG leads, red centre)
  replaces the Adafruit 5607.
- **Item 42 (new):** the printed DC input bezel KC-01-1015 (bezel and ring nut), which holds item 12
  in a Ø22.70 back-panel hole; the 6 mm acrylic is too thick for the jack alone.
- **Item 43 (new):** 0.75 mm² ferrules (AWG 18) for item 12's leads into DC1. Item 36 no longer
  mentions the 5607.
- **Sheet 4:** the parts list runs to item 43 (text size 2.1 to fit); the cable table's item-12 row;
  the cable and harness tables moved down to make room.
- **Sheet 7 (step 3):** item 42 in the step's item list and a note on fitting the jack in the bezel.

## Rev C (2026-11-29)

Pre-order review 3.1, the owner's cable decisions of 2026-11-29. No Fusion changes.

- **Items 29 to 41 (parts list, continued on sheet 4):** the purchased ribbon cables by length
  and count (Amazon ASINs), five short USB-A to micro-B leads, the 22 AWG hookup wire kit, and the
  harness materials: ferrules (0.5 mm², and 0.25 mm² for thin joystick leads), a 2 × 2 Dupont
  housing with its crimp contacts for the power-button lead, and Ø3 and Ø6 mm heat-shrink.
  Sheet 3 now lists items 1 to 28; `parts_list` takes an `items` range and a `title`.
- **Sheet 4 (new; steps move to sheets 5 to 14, owner: parts list on consecutive sheets):** the parts list
  continued, the cable table (every run, from → to, with the purchased leads of items 7,
  12 and 13) and the harness table (pin by pin with wire colours and cut lengths). Colour rule:
  red supply, black GND; the signal and lamp wires are white, yellow, blue or green, a different
  colour on each pin of a terminal so the harnesses are easy to land (owner, 2026-11-29: ABORT /
  STAGE, the switch groups and the mode selector). The switch-group harness is one row per terminal
  (U16 B16–B19, U17 B20–B23). Every IDC cable is pin 1 to pin 1, both sockets keyed the same way.
- **Cut lengths:** straight run from the assembly model × 1.3 + 60 mm, rounded up to 50 mm.
- **Note 1:** the new sheet numbers. The ferrules are the owner's HKS packs (B0DHRX91G2 0.5 mm²,
  B0DHRVVP8R 0.25 mm²); the Dupont parts and heat-shrink carry no part number (owner, 2026-11-29).

## Rev E (2026-12-06, released)

Expansion link over Cat6 (owner, 2026-12-06; `Documents/Developer/Preorder_Review.md` 13.4, 13.7; Hardware Reference 2.24 §10.2):

- **Item 25** is now the rear RJ45 coupler, PENGLIN PL173 (Amazon B09WM84YRF), in the former GX16 hole; was the
  GX16-10 in a drilled hole plug. If its thread does not pass the hole, file the flats to about 22.3 mm apart; its
  Ø28 mm flange hides the filing. Step 3 note updated.
- **Item 14** (hole plug) is now 1: it closes the spare hole only.
- **Item 44 (new):** Cable Matters 160012 shielded Cat6A patch cord, 1 ft, 5-pack (B0CBHM34ZL); one runs from item 25
  to Extension CN2, low under the Extension-side fan (about 200–220 mm of route, measured in the assembly model). Cable
  table and step 5 (note and items table) updated; step 5 also lists the ferrules (item 43) and its DC1 note now says
  0.75 mm² (was 0.5 mm², out of step with item 43 since Rev D).
- Layout: the fifth revision row needed room. The top-right views on sheets 1 and 2 moved down 6 mm; sheets 6, 7 and 11
  moved down 10 mm and are drawn slightly smaller (k 0.92, 0.80, 0.98); the cable table on sheet 4 is at 2.1 pt.

