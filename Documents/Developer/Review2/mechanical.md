# KCMk1 pre-order review 2: mechanical fit, panel production files, fasteners, drawings

Reviewer area: mechanical. Date 2026-11-28. No repository files were changed.

## Sources and method

- **Model:** the Fusion assembly STEP `Documents/Drawings/source/KC-01-1000/1000 STP.zip`. The zip holds a single
  entry dated 2026-11-27 10:30, the same file as the extracted copy, so the cached instance tree and prototypes
  from review 1 (`scratchpad/cache`) were reused. New OCP scripts are in `scratchpad/review2/tools`:
  - `thru.py`: the part's section inside each panel's thickness, its gap to the panel and the overlap volume.
  - `slice.py`, `bore.py`, `bush.py`, `probex.py`, `core.py`: sections, bore depths and point probes.
  - `baseholes.py`: the model panel holes, compared with the production files.

  Each panel has a local frame. Its origin is the lower-left corner of the panel's top face, with X to the
  right, Y up the panel and Z out of the panel; it is the same datum as the production files. Z = 0 is the
  panel's top face, so the underside is at Z = −3.
- **Production files:** `Panel_*_Production_2026-11-26.ai` were read as PDF. `review2/work/aiparse.py` decodes
  the raw content stream, which has no scaling. The 0.99952 factor that pdftocairo/kc_holes shows comes from
  the converter and is not in the artwork.
- **Datasheets read:**
  - `KC-01-1900/Datasheet_ER-TFTM020-2.pdf`, p. 2 and the p. 6 outline. The vectors were measured.
  - `KC-01-1910/Datasheet_ER-TFT070A2-6-5633.pdf`, p. 6 and the p. 9 outline (capacitive touch, pin header).
  - Bourns, Alps, Ponoko help and LA38 pages could not be fetched (the hosts are not allowed in this session).
    Values from those parts are marked **recalled** or **model**.
- **Manual:** `Technical_Information_Manual.docx` through `pandoc -t plain`, Tables 18-1, 19-1 and 21-1.

---

## (a) Findings

### X-1: 7" displays: the capacitive touch glass is taller than the 4 mm spacers (A1, B1; four displays)

**Severity:** MUST-FIX before ordering (spacers, screws). **Confidence:** high on the datasheet numbers, medium on
the consequence.

**Evidence:**
- KC-01-1910 parts list and Table 19-1:
  - The display is ER-TFT070A2-6-5633, "Capacitive Touch".
  - It is held off the panel by 4 × 93657A205 nylon spacers, 4 mm long.
  - The 7" spacers sit at the display's corner holes (174 × 98), outside the glass. They therefore set the
    distance from the panel underside to the display PCB's top face.
- Datasheet p. 9 (CTP plus pin header outline), side view, **read**:
  - PCB 1.60 ±0.15 mm.
  - "Including the TP 5.2 ±0.3": the CTP top is 5.2 mm above the PCB top face.
  - "NO TP 3.6 ±0.3": the bare LCD top is 3.6 mm above the PCB top face.
  - The CTP glass is 164.5 × 99.6 mm, much larger than the 154.3 × 86.0 window, so it cannot enter the window.
- **Model** (A1, driver 001, section through the screen centre, panel frame):
  - The spacers run from Z −3.0 to −7.0.
  - The display PCB runs from −7.10 to −8.70.
  - The display stack runs from −7.10 to −3.60, so it is 3.5 mm tall. The model is the "NO TP" display, and
    its glass sits 0.6 mm below the panel.
- With the CTP the glass top would be at about −1.9, which is 1.1 mm (0.8–1.4) into the 3 mm panel. In
  practice, the glass bears on the panel underside, and the PCB stays about 1.2 mm short of the spacers.
  Tightening the 4 × M3 × 14 then bends the display PCB or loads the touch glass.

**Proposed fix:**
1. Use 6 mm spacers instead of 4 mm. That leaves 0.8 ±0.3 mm between the glass and the panel.
2. Re-check the screw: M3 × 14 then engages 14 − 3 − 6 − 1.6 = 3.4 mm in the 11 mm standoff. **M3 × 16** gives
   5.4 mm, and 5.4 + 3.4 (board side) = 8.8 mm < 11, so it does not bottom out.
3. The display and driver move 2 mm deeper into the box. Re-run the clearance check for the A1/B1 drivers
   (review 1's closest enclosure clearance was over 1 mm).
4. Update KC-01-1910 item 5, the KC-01-1020/1040 screw lines and Table 19-1 / 21-1.

If the owner's built unit already uses these exact displays with 4 mm spacers, measure the CTP height on one
before deciding.

### X-2: Throttle fader slot too narrow and too short for the fader's slider (A2)

**Severity:** MUST-FIX before ordering the panel. A motorized fader rubbing or stalling against the acrylic
costs a re-cut. **Confidence:** medium. This is from the vendor model in the STEP; the Alps drawing was not
read.

**Evidence:**
- **Production file** A2: the slot is 2.000 × 110.000 mm, centred at (52.0, 89.0), running Y 34.0–144.0. The
  model panel has the same slot.
- **Model** RSA0N11M9A0J, A2 frame:
  - The fader frame top is at Z −3.00, flush with the panel underside. The fader's own frame slot is
    2.78 mm wide (X 50.62–53.40) and runs Y 33.75–about 144.4.
  - The lever blade is 1.20 × 7.98 mm (Y 135.0–143.0, Z −2.4 up to +5.2): fine in a 2.0 slot.
  - Below the blade, the slider's top part is **1.98 × 11.15 mm** (X 51.01–52.99, Y 133.42–144.57). It rises
    about 0.45 mm above the frame top (Z −2.95 to about −2.5), so it rides inside the panel slot.
  - Side clearance is 0.01 mm per side.
  - At the travel end where the model's lever sits, it runs 0.57 mm past the slot end (144.57 against 144.0).
    The STEP shows an overlap of 0.197 mm³ between the fader and the A2 base, which review 1's 0.5 mm³ filter
    hid.
  - At the other end it runs about 0.33 mm past (33.42 against 34.0, assuming symmetric travel).
- Result: the slider is likely to rub the slot walls along the whole travel, given the laser and screw-hole
  position tolerances. It also hits the slot ends before the fader's own end stops, so the motor drives the
  slider into the panel.

**Proposed fix:**
- Cut the slot **3.0 × 112.0 mm, centred at (52.0, 89.0)**: Y 33.0–145.0, covering 33.42–144.57 with
  0.4 mm to spare.
- The handle (8 mm wide at the panel, Z ≥ 1.45) still hides most of it.
- Alternatively, match the fader frame slot plus margin (≥ 2.9 × ≥ 111.5). Check against the Alps drawing if
  available.

### X-3: Joystick M2 × 12 (review 1 item 3.2.2) gives 1–2 mm of thread; screws are countersunk

**Severity:** SHOULD-FIX before the screws are bought. **Confidence:** medium. The model's own joystick
placement is inconsistent; the numbers below are its geometry.

**Evidence (model, A2 and B2):**
- The ring ("Mount Ring", 54 × 54 × 4) sits at Z −1..+3 on A2, 1 mm into the panel, but at 0..+4 on B2.
- The seal ("Seal", 48.75 square, 4 mm) is at −4..0 on A2 and −3..+1 on B2, inside the panel either way.
- These parts overlap the bases by 1020 / 1056 mm³ (A2) and 1743 mm³ (B2) in review 1's clash list, which
  was not reported.
- The joystick body's tapped flange:
  - It starts at Z −7.0 on A2 and −6.0 on B2.
  - The bore is Ø1.6 (M2 tap drill) from −7.0 to −12.5, so it is 5.5 mm deep. There is air between the panel
    underside and the flange.
- The M2 screws:
  - The screws are flat (countersunk) heads: Ø4.0 at the top, Ø2.38 about 0.9 mm lower.
  - The head is flush with the ring top, and the tip is at −9 (A2) / −8 (B2).
  - That gives **2 mm of engagement in the model**.
- The physical stack:
  - The ring is 4 mm on the panel and the panel is 3 mm.
  - With the 4 mm seal on either face, the head-to-flange grip is 11 mm, so M2 × 12 engages **1 mm**
    (2.5 threads).
  - Without the seal, the grip is 7 mm and M2 × 12 engages 5 mm (bore 5.5): fine.

**Proposed fix:**
- Decide whether the seal is fitted.
- If it is, use **M2 × 16 flat head** (5 mm engagement, 0.5 mm short of the bore bottom), or M2 × 14 (3 mm).
- Write "flat (countersunk) head" in the KC-01-1030/1050 lines and Table 21-1.

The Ø3.0 holes on a 32.5 mm square against the stick's 33.0 mm pattern (2.4) are confirmed: the model screws
are at 33.0 mm, and there is 0.146 mm of play per screw.

### X-4: 2" Sys Info Display window is off the active area and shorter than it (A2)

**Severity:** SHOULD-FIX (cosmetic and usability: about 9 pixel rows hidden). **Confidence:** medium. The
datasheet drawing was measured from its vectors; the module's own tolerance is about ±0.2.

**Evidence:**
- **Production:** the window is 30.6 × 40.0 at (143.5, 141.0), Y 121.0–161.0.
- **Datasheet** (p. 6 outline, vectors scaled by the 63.2 mm PCB, read):
  - The active area is **30.60 × 40.80**. The spec table on p. 2 says 30.00 × 40.80; the drawing says 30.60.
  - The active area is centred across the module. Along the module, it runs 8.31–49.06 mm from the
    pin-header end, so its centre is **2.91 mm from the PCB centre toward the header**. The LCM starts at
    5.85 mm, which matches the drawing's 5.85 dimension.
- **Model:**
  - The display PCB runs Y 105.8–169.0 (centre 137.40), with the header at the high-Y end (Y 165.7–168.2).
  - The active area is therefore at Y 119.91–160.71 (centre 140.31).
- The window hides **1.09 mm (about 8–9 rows at 0.1275 mm)** of the active area at the low-Y end. It shows a
  0.29 mm sliver of black border at the header end, and it has zero margin across the width.

**Proposed fix:** cut the window **31.0 × 41.2, centred at (143.5, 140.3)**. That is 0.2 mm over the active
area per side, inside the 31.0 × 41.8 visual area.

### X-5: Production files: three colours, and the outline is not the cut colour (all panels)

**Severity:** SHOULD-FIX before uploading. **Confidence:** medium. Ponoko's current rules could not be fetched;
a search result from Ponoko's help centre says that laser functions are assigned per line and fill colour at
upload.

**Evidence (raw content stream):**
- The colour space is ICC-based **CMYK**.
- Cuts: stroke C0 M100 Y100 K0, 1 pt (0.353 mm). pdftocairo renders this as RGB 237/28/36, not 255/0/0.
- Outline: stroke **K100, 0.5 pt (0.176 mm)**. The README calls it "dark grey, cut as it stands".
- Engraving: **filled** areas C100 M100 Y0 K0 (area engrave, no strokes).
- If the black outline is not explicitly mapped to "cut" at upload, the panels are not cut free.

**Proposed fix:**
- Put the outline in the same stroke colour as the other cuts. Ideally convert the document to RGB with pure
  cut and engrave colours as Ponoko's current guide specifies.
- Keep the hairline stroke width the guide asks for.
- At upload, check that the preview shows the outline as a cut.

**Other file checks, all correct:**
- Every path is closed: A1 16/16, A2 415/415, B1 34/34 and B2 435/435 subpaths.
- There is no live text (0 BT operators), so all lettering is outlined.
- There are no duplicate cut paths.
- The smallest webs are 2.36 mm (keycap cut-out to screw hole) and 2.48 mm (joystick screw hole to the Ø38).
- The smallest engraved feature is 0.6 mm.
- All engraving is at least 1.5 mm inside the outline.
- Outline corners are R1.0. The artboard is 900 × 500 mm.
- Some 0.7 mm engraved connector lines run from hole centre to hole centre. The part inside each hole is cut
  away; this is harmless.
- **Kerf (recalled):** the files have no kerf offset. Holes come out a little larger and outlines a little
  smaller than drawn, which helps 2.1–2.3 slightly and does not cure X-2.

### X-6: 2" display panel screws M3 × 10 engage 2.8 mm (A2)

**Severity:** SHOULD-FIX (low; same reasoning as review 1 item 3.2.9). **Confidence:** high (model plus the parts
lists).

**Evidence:** panel 3 + spacer 3 + display PCB about 1.2–1.5 leaves the M3 × 10 tip 2.8 mm into the 11 mm standoff
(model: standoff top −7.2, tip −10.0). The board-side M3 × 5 engages 3.4 mm.

**Proposed fix:** M3 × 12 gives 4.8 mm, and 4.8 + 3.4 = 8.2 < 11.

### X-7: ABORT LA38-11DS: the model cannot confirm the fit; review 1 item 2.1 is incomplete for this part

**Severity:** SHOULD-FIX (check on the sample). **Confidence:** medium.

**Evidence (model, A2):**
- The LA38 body is a 26.0 × 26.0 square section all through the panel thickness, from Z ≈ 0 to −6. It
  overlaps the base by **452 mm³**.
- The 28 × 28 head starts at Z +2.0, sitting on the 22 mm button cover's 2 mm base ring (cover Z 0..19).
- The 2.1 evidence ("Ø22.23 section") is the B2 selector (overlap 18.5 mm³, section 22.22 measured). The
  ABORT model is simply placed about 3 mm low.
- In the real part, the M22 thread has to pass the cover ring (2) plus the panel (3) = 5 mm, plus the nut.

**Proposed fix:** on the sample, confirm that the LA38-11DS thread clamps 5 mm with the nut on. LA38 panel range
1–6 mm is **recalled**, not read. Cut Ø22.4 as 2.1 proposes.

### X-8: The STEP still has the Control Module Rev C

**Severity:** DOC-ONLY. **Confidence:** high.

**Evidence:**
- The STEP's Control Module has DC1 = DC-042C-Z-2.5 (barrel jack) and USB7–USB12 names.
- H1 is at model X −360.6. Rev D's pick-and-place puts it at board X 32.0, which is model −354.0: 6.6 mm right.
- KC-01-1000 Rev B steps 5–6 were re-exported with Rev D, but `1000 STP.zip` is the 2026-11-27 export. So
  every STEP clearance check (review 1's and this one) is against Rev C around DC1 and H1.

**Check done:**
- Rev D DC1 (DB127S-5.08-2P, pick-and-place board (38.86, −7.62), rotation 180) lands at model about
  (−347.1, 113.4).
- Nothing but the back panel occupies X −356..−338, Y 100..200, Z 9.6..35. The terminal, its screwdriver
  access from above and the wire run to the back panel are clear (the fan is above Z 40).

**Proposed fix:** re-export the STEP with Rev D when convenient, and note in the KC-01-1000 README that the zip is
the Rev C board.

### X-9: Speaker lead lengths not given

**Severity:** DOC-ONLY. **Confidence:** high on the distances, low on which driver is the Annunciator.

**Evidence:**
- Table 21-1 has "Speaker lead, 2-pin, qty 2, Custom Cable Assembly" with no length. Review 1's cable table
  3.1 omits the speaker leads.
- The model has the speakers under the top plate at X −82 and +82, Y 158–188, Z 180–200.
- The 7" driver SPKR1/SPKR2 (JST-PH S2B) are at X −241 / −271 (driver 001, left) or −58 / −88 (driver 002,
  right), at Y about 143 and Z about 182.
- If the Annunciator is the left driver, the straight-line runs are about 160–190 mm and about 325–355 mm.
  Routed, that is about 25 and 45 cm.

**Proposed fix:**
- State which driver is the Annunciator and the two lead lengths in 3.1 / Table 23-1.
- Check whether the XIITIA's own JST-PH lead (not read) reaches, or an extension is needed.

### X-10: 7" windows equal the active area, with no margin

**Severity:** NOTE (cosmetic). **Confidence:** high.

**Evidence:**
- **Production:** the window is 154.295 × 86.000.
- **Datasheet:** the active area is 154.21 × 85.92 (read), so there is 0.04 mm per side.
- The window's offset from the display hole pattern, (+1.607, −2.27), matches the datasheet's active-area
  offset (14.50 mm from the PCB edge → +1.6; −2.27 vertically). The alignment is correct.
- The M3 screws float in the Ø3.6 holes by up to ±0.3 mm. That shows as a black sliver or about 2 hidden
  pixels.

**Proposed fix:** optional: 155.0 × 86.6 (still inside the 156.56 × 88.51 visual area).

### X-11: 2" display's own mounting holes are Ø3.0

**Severity:** NOTE. **Confidence:** high.

**Evidence:** the datasheet p. 6 gives the holes as R1.50, on a 30.00 × 57.20 pattern. The parts list uses M3
screws, with a major diameter of 2.87–2.98 mm (recalled).

**Proposed fix:** the owner has checked the fit. If a screw binds, ream the display's holes to Ø3.2.

### X-12: Toggle guards and review 1 item 2.2

**Severity:** NOTE (adds to 2.2). **Confidence:** medium.

**Evidence (model):**
- The PDM-005 guard's bushing hole is Ø11.95 (X 274.55–286.50 at Z 0.5–1.0).
- Each guard overlaps its toggle by 2.03 mm³ (8 on A2, and the same on B2).
- The toggle washers are modelled inside the panel (20.7 mm³ each). This is a model artefact, not a fit issue.

**Proposed fix:** include the guards in the 2.2 test-fit on the 12 mm bushings.

### X-13: A1 has no engraving

**Severity:** DOC-ONLY. **Confidence:** high.

**Evidence:** manual Table 18-1 says panels A1–B2 are "laser cut and etched". A1's production file has no
engraving, and KC-01-1021 says "laser cut".

**Proposed fix:** reword Table 18-1.

---

## Review 1 items re-checked

| Item | Result |
|---|---|
| 2.1 | Confirmed: the selector section is Ø22.22 in Ø22.00 (B2, overlap 18.5 mm³). The STAGE metal button's thread is 22.00 in 22.00 in the model, gap 0. The A1 POWER thread is 21.44 (gap 0.058 to the hole edge). Incomplete for ABORT: see X-7. The 16 mm metal buttons (A2) model at 15.3–15.4 in Ø16.0: OK in the model, test-fit with the 22 mm ones. |
| 2.2 | Confirmed: each toggle body overlaps 5.95 mm³; the abort arming toggle 2.70 mm³. Guards: see X-12. |
| 2.3 | Confirmed: the keycap gaps are 0.103 and 0.275 mm; the caps are 0.72 mm proud. |
| 2.4 | Confirmed: 0.146 mm play per screw. The Ø38 hole passes only the Ø5 stick (16.5 mm clear); the ring and seal sit on the faces. |
| 3.2.2 | M2 × 12 is too short if the seal is fitted, and the head type is missing: see X-3. |
| 3.2.9 | Correct. 7-Segment M3 × 6: 3.0 + 3.4 (board side) = 6.4 < 7 (0.6 spare). Fan screws: the model's 2" ends 11.2 mm past the nut; 1-3/4" leaves 4.9 mm (grip, head to nut face, 39.6 mm). "About 14 mm longer than needed" is a little high, but the conclusion holds. |
| Section 4 (5607) | Confirmed: the rear holes are Ø22.7 with flats 21.2 apart (model edges at X ±10.6 from each centre), five of them, at X −195, −155, 115, 155, 195, Z 30. |

## (b) Checked and found correct

**Production files against the model.** Every round hole on all four panels matches the model panel base in
position and size, to 0.02 mm, apart from the documented A2 changes:
- The four 2" display holes are Ø2.5 in the model and Ø3.2 in the file. One of them is at Y 108.7 in the model
  and 108.8 in the file. The model's M3 × 10 overlaps 3.3 mm³ there, which the production file resolves.
- The two throttle holes are Ø3.6 in the model and Ø3.2 in the file.

The model bases are 425.00 × 270.00 / 115.20 × 3.00, the same as the files.

**Hole and cut-out counts against the parts.**

| Panel | Counts | Result |
|---|---|---|
| A2 | 26 × 15.3 sq (12 + 12 + 2), 12 × 26.3 × 15.3, 9 toggle D-holes, 4 × Ø16, 1 × Ø22, 1 × Ø38 + 4 × Ø3.0, 1 × Ø7.6, 3 keycap, 1 × 41.4 × 17, 1 × 30.6 × 40, 1 slot, 7 × Ø3.8 | Matches the parts list |
| A2 screws | 32 × Ø3.2 = 22 M3 × 8 + 4 M3 × 5 + 4 M3 × 10 + 2 M3 × 6 ULP | Matches |
| B2 | 38 × 15.3 (36 + 2), 12 wide, 9 toggles, 2 × Ø22, 32 × Ø3.2 = 28 + 4 | Matches |
| A1/B1 | 8 × Ø3.6 (4 per driver), 2 windows, 4 × Ø3.8 (27 mm-up hole as owner); B1 has 2 × Ø7.6 at X 406.0, Y 40.925 / 70.925 | Encoder centres match the model, gap 0.55 to the Ø6.5 model bushing |

**Board mounting patterns** (current Gerber drill files against the panel holes):

| Board | Pattern (mm) |
|---|---|
| Button | 134 × 64 (pitch 67) |
| Wide | 74 × 146 (pitch 72), with the Panel Hub's 74 × 72 |
| Joystick | 42 × 64 |
| 7-Segment | 66 × 64 |
| 2" | 57.2 × 30.0 |
| 7" | 174 × 98, matching the display's 174 × 98 |
| Control Module, Extension | 320 × 80, matching the bottom plate |

**Cap and part clearances in the cut-outs** (model):

| Part | Gap per side (mm) |
|---|---|
| PB26 square | 0.143 |
| PB26 wide | 0.133–0.15 |
| Joystick module screws | 0.10 |
| 7" screws | 0.30 (M3 in Ø3.6) |
| 7-Segment window graphic (40.4 × 16 in 41.4 × 17) | 0.50 |
| 7-Segment encoder bushing | 0.55 |

All PB26 caps are centred in their cut-outs.

**Stack heights** (model, Z from the panel top):
- PB26 tops +1.5; 16 mm metal button heads +1.5; 7-Segment keycaps +0.72.
- 7-Segment encoder body top −3.25, 0.25 below the panel. The model bushing ends at +0.75, the EasyEDA error
  noted in 1.13.
- 2" display: LCD top −3.5 (0.5 clear); with the datasheet's 2.2 mm above the PCB, 0.8 clear.
- Throttle handle bottom +1.45. The handle is 3 mm clear of the 16 mm button bezels laterally over its whole
  sweep, and clear of the A2 corner screw.

**Screw engagement** (model; the parts lists give the lengths):

| Joint | Engagement | Remaining length / gap |
|---|---|---|
| Button / Joystick / Wide panel M3 × 8 into the 14 mm standoff | 5.0 mm | — |
| Board side M3 × 8 | 6.4 mm | Sum 11.4 < 14 |
| Wide / Panel Hub M3 × 35 through spacer 25 and two PCBs | 6.83 mm | Sum with panel side 11.8 < 14 |
| 7" M3 × 14 | 5.2 mm, board side 3.4 | 2.4 mm gap |
| Control Module bottom M3 × 10 through 0.6 mm washer and 6 mm plate | 3.4 mm | — |
| Control Module top M3 × 5 | 3.4 mm | 1.2 mm gap in the 8 mm standoff |
| Throttle ULP M3 × 6 into the fader frame sheet (−3 to −4) | — | Tip 1.25 mm clear of the next fader part at −7.25 |
| Speakers M3 × 14 + nut (plate 6 + flange 2.7 + nut 2.4) | — | 2.9 mm past the nut |
| Internal brace 6-32 × 1-1/4" | — | 1.0 mm past the nut |
| Fan screw stack | Washer, filter 3, panel 6, fan, guard, nut | Matches the drawing |

**Parts lists, model and Table 19-1:**
- The KC-01-1000 quantities match the model's top-level instances exactly:

  | Part | Qty |
  |---|---|
  | Washers | 62 = 54 + 8 fan |
  | 1/2" screws | 54 |
  | 4334 brackets | 20 |
  | Feet | 4 |
  | 2" screws / nuts | 8 / 8 |
  | M3 standoffs / washers / M3 × 10 | 16 / 16 / 16 |
  | M3 × 5 | 8 |
  | Panel braces | 2 |
  | Fans | 2 |

- KC-01-1070: 14 × 617, 7 × screw / nut / washer.
- KC-01-1060: 2 speakers, 8 screws, 8 nuts.
- Module hardware in the model matches the module drawings:
  - A2: 22 × 14 mm standoffs and 18 board-side M3 × 8. B2: 28 and 24.
  - Wide: 4 × 25 mm spacers and 4 × M3 × 35.
  - 7-Segment: 4 × 7 mm standoffs. 2": 4 × 11 mm standoffs + 4 × 3 mm spacers. 7": 4 × 11 mm + 4 × 4 mm.
- Table 19-1 (manual) matches every assembly drawing's parts list and quantity (A2 M3 × 8 = 22, B2 = 28,
  Keystone 617 = 14). The only gaps are the known 3.2.2 (M2 screws) and the X-1/X-3 changes.

**Enclosure:**
- The back panel has 2 × Ø116 fan openings and the 105 mm fan screw pattern (Ø4.76).
- There are 5 × Ø22.7 connector holes. The GX16 is in the drilled hole plug.
- The rubber feet are 6.7 mm tall, and the M3 heads under the bottom plate are 3.65 mm clear of the table.
- The panel brace and internal brace are as review 1 found.
- The A1/B1 top edges are 0.08 mm from the top plate in the model. With kerf, the panels come out slightly
  undersize, so they will not bind.
