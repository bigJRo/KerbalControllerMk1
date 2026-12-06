![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1015 DC Input Bezel (printed)

A printed adapter that mounts the 12 V input jack in the back panel (owner, 2026-12-05;
`Preorder_Review.md` 9.1). The jack is a **Tensility 10-06256**: a 5.5 × 2.5 mm panel-mount DC
jack (54-00402) rated 10 A at 48 V, with 305 mm 18 AWG leads, red to the centre pin. It takes
panels 1.5–4.5 mm thick. The back panel (KC-01-1014) is 6 mm acrylic with Ø22.70 holes that
have two flats 21.2 mm apart (design review 2, `Review2/mechanical.md`), so the jack cannot
go in directly. The bezel fills one of those holes and gives the jack a 3 mm web to clamp.

![Views](KC-01-1015_Views.png)

![Section](KC-01-1015_Section.png)

## Parts

| Part | File | What it is |
|---|---|---|
| -1 Bezel | `KC-01-1015-1_Bezel.step` / `.stl` | Ø30 × 2 mm flange outside. A sleeve through the panel with a 2.0 mm pitch, 60° external thread (22.3 mm major), flats 21.0 mm apart to pass the hole's 21.2 mm flats and stop it turning. A Ø16.5 bore for the plug, with a 1 mm chamfer at the mouth. A 3 mm web at the inner end with the jack's double-D hole (Ø11.1 with two flats 10.0 apart: Tensility's Ø10.9 / 9.8 cut-out plus 0.2 mm for printing), its flats parallel to the sleeve's |
| -2 Ring nut | `KC-01-1015-2_Ring_Nut.step` / `.stl` | Ø30 × 4.5 mm, fluted for the fingers, internal thread with 0.3 mm radial clearance on the bezel's thread. Clamps the bezel to the panel from inside |
| Assembly | `KC-01-1015_Assembly.step` | The two parts as fitted, with the nut at the panel's inside face |
| Source | `dc_input_bezel.py` | The parametric model (build123d with bd_warehouse threads). It checks the design rules, exports the files, and runs the fit check below |

Stack-up along the axis (z = 0 at the outer face): flange 0–2, panel 2–8, ring nut 8–12.5,
sleeve end 15, web 12–15. The jack's 2.5 mm front moulding sits on the web, so its face is 9.5 mm
in from the outer face, inside the bore.
The jack's washer and M11 nut sit behind the bezel, inside the case, where a 13 mm spanner
reaches them.

The jack's spec sheet is `Tensility_10-06256.pdf` (cable assembly 10-06256, jack 54-00402).

## Change (2026-12-06)

The jack hole in the web was a single-flat D; the 10-06256's cut-out is a double-D, Ø10.9 with two flats 9.8
apart (owner, 2026-12-06, from the spec sheet). The hole is now Ø11.1 with flats 10.0 apart, and the script checks
both sizes by probing the web. The ring nut, thread, sleeve and bore are unchanged; STEP, STL and the views
picture re-exported.

## Change (2026-12-06): longer thread

The sleeve is 2 mm longer (owner, 2026-12-06): 7 mm beyond the panel's inner face (was 5), so the thread runs
12.5 mm (was 10.5) and stands 2.5 mm proud of the ring nut. The web stays at the sleeve's end, now 12–15 mm, so the
jack sits 2 mm deeper: its face is 9.5 mm in from the outer face (was 7.5). A plug with the standard 9.5 mm barrel
still seats fully with its body at the bezel's face, and a plug body under Ø16.5 goes into the bore. Ring nut
unchanged.

## Printing

- PETG or ABS (the panel brace KC-01-1080 is ABS); 0.2 mm layers or finer, 4 perimeters,
  40 % infill or more.
- Bezel: flange face down on the bed (outer face is the first layer), no supports. The bore,
  web and thread are all self-supporting in that orientation; the web's double-D hole bridges its flats.
- Ring nut: flat on the bed, no supports.
- Print the ring nut first and try it on the bezel before fitting; if the thread is tight, the
  clearance is `NUT_CLR` in the script (0.30 mm radial).

## Assembly

1. Bezel into the hole from outside, flats to the hole's flats.
2. Ring nut onto the sleeve from inside, finger-tight against the panel.
3. Jack in from outside, down the bore, its flats to the web's flats. Washer and nut from inside,
   tightened with a 13 mm spanner; hold the jack's front with a finger so it does not turn.
4. Leads to Control Module DC1 in 0.75 mm² ferrules (KC-01-1000 item 43): red to pin 1 (+12 V),
   black to pin 2 (GND). Check with a meter first: there is no reverse-polarity protection
   (Hardware Reference §6.1).
5. The supply plug must be 5.5 × 2.5 mm. First build: run at normal load for 30 minutes and
   check the plug and jack for heat (`Preorder_Review.md` 9.1).

## Checks the script runs

- The web is inside the jack's 1.5–4.5 mm panel range.
- The sleeve passes the hole: thread major 22.3 under Ø22.70, flats 21.0 under 21.2.
- The bezel does not touch the panel, with the hole modelled with its flats.
- The jack hole measures Ø10.9 + 0.2 across the round sides and 9.8 + 0.2 across the flats.
- The ring nut, placed at the panel's inside face and turned in 10° steps, has zero overlap
  with the bezel at some rotation and a real overlap at others. That proves the two threads
  mate and both exist: an early version cut the nut's groove wider than the pitch, which left
  a plain bore and passed a weaker test.

```
pip install build123d bd_warehouse
python3 Documents/Drawings/source/KC-01-1015/dc_input_bezel.py
```

No drawing package yet: the STEP files are the definition. A KC-frame drawing can be made
from them with the drawing tools when the part is released.
