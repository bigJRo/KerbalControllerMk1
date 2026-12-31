# Space Shuttle Orbiter — cockpit display and indicator catalog (verified against primary sources)

Companion to `Display_Heritage_Review.md` (2026-12-31): a research catalogue of the real cockpit's documented display and indicator elements, with sources and a confidence tag on every fact.

## Verification status

All of the [S] and [M] items from the first draft were checked against primary NASA documents downloaded from www.ibiblio.org/apollo/Shuttle. The documents were read with `pdftotext -layout`. Pages 30–31 of the ODRG were also rendered as images and read directly, because their colour callouts are graphics.

**Tags used below**

- **[C: doc p.]** confirmed in a primary document. The key is in the Sources table at the end. "p." is the printed page or section where one was readable; otherwise it is "PDF p." (the page index in the PDF file).
- **[C→fixed]** the draft was wrong. The corrected fact is given here and is now confirmed.
- **[S]** secondary source only (forum or wiki).
- **[M]** from memory and still not found in the documents read.

**Tally of the draft's [S]/[M] items**

| Outcome | Count |
|---|---|
| Confirmed as written | 35 |
| Corrected | 19 |
| Still unconfirmed | 6 |

The items still unconfirmed are:

1. Reading of the ASCENT TRAJ line (above = lofted, below = shallow) [S]
2. A drawn "droop line" on ASCENT TRAJ 2 [M]
3. HUD declutter at about 4,000 ft [S]
4. Red failure dot on the mission-timer digits [S]
5. Abort rotary-switch positions other than RTLS, TAL and ATO [M]
6. The claim that the CAU colour palette never flew [M]

About 25 new, documented elements were also added. They are marked ★.

---

## 1. Cockpit architecture and colour rules

| Element | Detail | Tag |
|---|---|---|
| **MEDS hardware** | 4 IDPs (integrated display processors), **11 MDUs** (multifunction display units) and 4 ADCs (analog-to-digital converters). The MDUs are: CDR 1/2 on F6; CRT 1/2/3 and MFD 1/2 on F7; PLT 1/2 on F8; CRT 4 on R12; AFD 1 aft. Each MDU is a "full color, flat panel, **6.7-inch-square** active matrix LCD … readable in the sunlight", with **six edgekeys** below the screen and a brightness knob. The ADCs convert the analog MPS, OMS and SPI meter signals (1A/1B) and the APU and HYD meter signals (2A/2B) for display. | [C: SCOM29 p.2.6-14] |
| Design intent | The formats were kept backward compatible with the old instruments to limit retraining. The MDU "simulates" the mechanical ADI, AMI, AVVI, HSI and SPI. | [C: D&C-GNC §3 p.9] |
| **CRT text grid** | **26 lines × 51 characters** for small characters (22 × 43 for large). Line 25 is the **fault message line**. Line 26 is the **scratch pad**. | [C: D&C-GNC §3, PDF p.116; CSI p.3-2] |
| **DPS page colours: CRT vs MEDS** ★ | The original MCDS CRTs were **monochrome green**. Overbright meant 2× intensity ("bright green"); double overbright meant 4× ("brightest green"). **On MEDS the same DPS pages are not pure green.** Normal text is green, but the **fault message line, POLL FAIL and the "Big X" failure cross are ORANGE**, and **overbright text is YELLOW**. Status characters are always drawn double overbright, so they show yellow on MEDS. | [C→fixed: D&C-GNC §3 p.9 table "MCDS item / MEDS replacement"; CSI p.3-2] |
| **MEDS generic screen** ★ | The upper part of the screen holds the selected display. A **horizontal cyan line** separates it from the lower configuration area. Six **edgekey legend boxes** sit at the bottom; they are **cyan normally and white when they match the current display**. Above the boxes is the MEDS menu title, and above that the **MEDS fault message line**, with messages in **white**. A **red "X"** marks a disabled edgekey. Port and IDP indicators ("P3*", "S1") appear at left and right. | [C: SCOM29 p.2.6-26, PDF p.272] |
| **Keyboard-ownership bars** ★ | A **red bar left of** a DPS display box shows that the **CDR's** keyboard drives that IDP. A **yellow bar right of** it shows the **PLT's** keyboard. These colours were chosen because "the crew already associates the CDR with red and the PLT with yellow" (flight data file, food, and so on). | [C: SCOM29 p.2.6-31/32, PDF p.277] |
| **Colour palette of the flight-instrument formats** | See the ADI and HSI entries below for the actual per-element colours: yellow pointers, magenta airplane, blue rate scales, OFF flag in black text on a red rectangle, cyan lubber line, and so on. | [C→fixed: ODRG pp.30–31] |
| **CAU colour rules** (Cockpit Avionics Upgrade design guideline, 2001) ★ | Black = background. Dark grey = separators and "off" elements. Light grey = static labels, scales, ticks and thermometer outlines. **White = "on" elements, nominal data and bugs.** **Red = warning or emergency off-nominal data and failure flags.** **Yellow = caution.** **Cyan = undetermined state: missing data and dilemma.** **Magenta = targets and action alerts.** Light green = display title, selected item and entry box. Orange = BFS disagree or BFS engaged. Sunlight measurements: red at RGB 15,0,0 gives only **65 nit against 232 nit for white**, so red is hard to see in glare, and "color discriminability is severely degraded" under a sunlamp. This is a **proposed** upgrade palette; the [M] item is that CAU never flew. | [C: CAU NASA/CR-2003-212258 Table 4 and Key Findings]; never flown [M] |
| **Instrument-marking rule** ★ | On the MEDS subsystem meters, the normal range is shown **GREEN** and the high and low limits **RED**. "Caution and warning alarms/tones will normally sound at the points marked in red"; an SM alert may sound earlier. | [C: SCOM29 §4.1 p.4.1-1, PDF p.804] |
| **Electromechanical failure flags** | AMI and AVVI: spring-loaded failure warning flags for each of the four scales; all four show on power loss. ADI: an OFF flag. The draft's "barber-pole" pattern is not supported, so it was dropped. On MEDS the flag is **black text on a red rectangle** ("OFF", "GS", "CDI", "BRG"), and an invalid tape becomes a **black rectangle with a red border**. | [C→fixed: D&C-GNC §3.12.3–3.12.4; ODRG pp.30–31; FPH-ALR p.2-28] |

---

## 2. Flight instruments (MEDS A/E PFD and the earlier dedicated displays)

The A/E PFD (ascent/entry primary flight display) holds the ADI, HSI, AMI, AVVI and a g-meter, plus FCS-configuration and major-mode boxes. Variants are ADI/AMI, HSI/AVVI and a composite ADI/HSI. On orbit, an ADI-only display is used. [C: FPH-ALR §2.11 p.2-13; SCOM29 p.2.6-26]

### 2.1 ADI — Attitude Director Indicator

| Feature | Detail | Tag |
|---|---|---|
| Ball and colours | MEDS: **upper half white, lower half grey**. **Magenta airplane symbol**, **yellow cross hairs**, numerals every 30° (03, 06, 33, 30 …). Digital **R / P / Y** readouts sit at top right: white letter, yellow digits. | [C: ODRG p.30 legend; D&C-GNC Fig 3.12.1-2] |
| **Rate pointers** | Yellow pointers on **blue scales with white markings**: **roll above the ball, pitch to the right, yaw below**. Full scale by ADI RATE switch: **HIGH 10°/s, MED 5°/s, LOW 1°/s** in ascent, on orbit and entry. **From TAEM onward, HIGH and LOW are both 5°/s.** | [C: FPH-ALR Table 2.11.1-I p.2-17; ODRG p.30] |
| ★ Rate pointers repurposed in TAEM | With RATE in MED during TAEM the pointers stop showing rates. **Roll → time to HAC intercept (10 s scale)**. **Pitch → altitude error (±5k ft, then ±1k ft in prefinal)**. **Yaw → heading, radial or cross-track error (±5°, then ±2.5k ft)**. The scale labels gain suffixes such as "5K" or "10s". The pointers stow before landing and return as rates. | [C: FPH-ALR Table 2.11.1-I and p.2-18; ETA-WB p.3-9] |
| **Error needles** | Yellow needles on yellow scales, fly-to. **Ascent and orbit: ±10/5/1° (HIGH/MED/LOW).** **Entry MM304:** roll ±25/25/10°, pitch ±5/2/1°, **yaw needle = sideslip β, ±2.5 "jets"** (the yaw produced by 2.5 yaw jets). **TAEM:** roll ±25/25/10°, **pitch = Nz error ±1.25/1.25/0.5 g**, yaw = β. The draft's "pitch = alpha error, yaw = yaw error" was wrong. | [C→fixed: FPH-ALR Table 2.11.1-I and p.2-18] |
| Needle and pointer polarity | Positive signal moves the roll needle left, pitch needle down and yaw needle left; roll rate right, pitch rate up and yaw rate right. Rate pointers show the true body-axis direction. Needles and pointers **stow out of view when data is invalid**. | [C: D&C-GNC §3.12.1 p.67] |
| Reference frame | ADI ATTITUDE switch **INRTL / LVLH / REF**. In MM304/305 this is overridden to topodetic pitch and roll with yaw = 0, a "wings-level" display. | [C: FPH-ALR p.2-15] |
| ★ **Theta-limits bracket** | A bracket on the ball showing dynamic nose-high and nose-low pitch limits. It appears below Mach 2 when air data (ADTA, air data transducer assembly) is not in guidance or is in dilemma. | [C: FPH-ALR Fig 2.11.1-1; ETA-WB p.3-9] |

### 2.2 HSI — Horizontal Situation Indicator (MEDS colours from ODRG p.31)

| Feature | Detail | Tag |
|---|---|---|
| Compass card | **Dark blue card with white markings**. **Cyan** fixed lubber line, reciprocal lubber line and fixed indices. **Magenta** fixed shuttle symbol in the centre. | [C: ODRG p.31] |
| Course pointer and deviation | **Yellow** course pointer and course deviation bar, with white deviation dots. Full-scale CDI deflection is **±10° in TAEM and ±2.5° in approach/landing (A/L)**. The CDI is driven to zero in entry. Its flag is black "CDI" on a red rectangle. | [C: ODRG p.31; FPH-ALR p.2-22 and Table 2.11.2-I] |
| **Bearing pointers** | **Primary: magenta with a black "P".** **Secondary: green with a black "S".** In the later software (FPH-ALR) these became the **HAC bearing pointer "H"** (to the HAC tangency point WP1, then to WP2 in A/L) and the **HAC-centre pointer "C"** (TAEM only). | [C: ODRG p.31; FPH-ALR pp.2-23–2-25] |
| Range readouts | Primary range is white digits in a **magenta** box; secondary range is white digits in a **green** box. Either box turns **solid red when invalid**. The HSI also shows **ΔAZ** (delta azimuth, white label with yellow digits), which becomes **HTA** (HAC turn angle remaining) on the HAC, and **HAC-C** range. | [C: ODRG p.31; FPH-ALR p.2-23] |
| **Glide-slope indicator** | Yellow fly-to pointer: when above the slope, the pointer goes down. **±5,000 ft in TAEM** (against a circular HAC of radius 15,500 ft); **±1,000 ft in A/L**. Below 1,500 ft it is driven to zero and the **GS** flag appears. It replaces the AVVI altitude-acceleration tape in MM305. | [C: FPH-ALR p.2-22; ODRG p.31] |
| Mode switch | **ENTRY / TAEM / A/L**. It moves automatically from ENTRY to TAEM at MM305, and from TAEM to A/L below 18,000 ft with course error under 2.5°, or at 12,000 ft regardless. | [C→fixed: the draft said "APPROACH"; FPH-ALR p.2-21] |

### 2.3 AMI — Alpha / Mach Indicator

| Tape | Detail | Tag |
|---|---|---|
| **ALPHA** | Electromechanical and early MEDS: **−15° to +50°**. Later MEDS (2005): a **−180° to +180°** tape, black-on-white for positive values and inverse for negative. It adds a **green band** of allowable alpha (initially ±4° in MM304, Mach-scheduled) and a **Max L/D diamond** from Mach 3: magenta in FPH-ALR, black in SCOM29, fixed at 10.5° below Mach 0.95. The draft's −18/+60 was wrong. | [C→fixed: D&C-GNC §3.12.3 p.74; FPH-ALR p.2-27/28; SCOM29 §4.1] |
| **ACCEL** | **−50 to +100 ft/s²** (MM103, 304, 305, 601, 603); **−5 to +10 g** in MM602. The MEDS figure labels this in g (6g … 9g). Initialised to +32 ft/s² at MM101. | [C→fixed: D&C-GNC §3.12.3] |
| **M/VI** | **Mach 0–4, then ft/s from 4,000 to 27,000**. MEDS label "4.0K". | [C: D&C-GNC §3.12.3; FPH-ALR p.2-27] |
| **KEAS** | **0–500 kt**, 1 inch of tape = 10 KEAS. In later MEDS this tape replaces M/VR below Mach 0.9. The outer-glideslope target is **300 KEAS**; the crew's dynamic-pressure limit is 321 KEAS (350 psf). | [C: D&C-GNC §3.12.3; FPH-ALR pp.2-27, 2-6] |

### 2.4 AVVI — Altitude / Vertical Velocity Indicator

| Tape | Detail | Tag |
|---|---|---|
| **ALT ACCEL** | **−13.3 to +13.3 ft/s²**, a moving pointer on a fixed scale. The MEDS figure shows ±10. | [C: D&C-GNC §3.12.4; ODRG p.31] |
| **ALT RATE** | **−3,000 to +3,000 ft/s**, with scale changes at ±1,000 ft/s. Negative values are white on grey; positive values black on white. | [C: D&C-GNC §3.12.4; FPH-ALR p.2-30] |
| **ALT** | **−1,000 ft to 165 NM**. In feet up to 400 kft, then NM from 40 NM (later 65 NM) to 165 NM. Scale changes at 400k, 100k, 30k, 2,000, 200, 0 and −100 ft. The digital readout carries a suffix: **M** = miles, **K** = kft, **R** = radar. The draft's "ft below about 100 kft" was wrong. | [C→fixed: D&C-GNC §3.12.4; FPH-ALR p.2-30] |
| **RADAR ALT** | Electromechanical tape **0–9,000 ft**. On MEDS it is a **green triangle** beside the altitude tape below 5,000 ft. | [C: D&C-GNC §3.12.4; FPH-ALR p.2-30] |

### 2.5 SPI — Surface Position Indicator

Elevons: **+20° = full down to −35° = full up**, two vertical tapes (LOB/LIB, RIB/ROB) marked TE UP / TE DN. Body flap **0–100 %**, vertical tape with a TRAIL MARK. Rudder **L30–R30°**. Aileron **L5–R5°**. Speedbrake **0–100 %**, with the **actual** pointer above the scale and the **command** pointer below, plus digital ACTUAL and COMMAND boxes. Before TAEM the command is the DAP Mach schedule; after TAEM it is the guidance command. [C: D&C-GNC §3.12.5 p.80; ODRG p.31; FPH-ALR p.2-31]

### 2.6 ★ Other PFD elements

| Element | Detail | Tag |
|---|---|---|
| **G-meter** | A dial at lower left of the A/E PFD showing **Nz from −1 to +4 g**, with a digital readout and a **target-Nz bug**. After main-gear touchdown it shows braking deceleration. | [C: FPH-ALR p.2-32] |
| **FCS config / major mode boxes** | Upper corners: Pitch AUTO/CSS, R/Y AUTO/CSS, SB AUTO/MAN and "MM: 305". A **yellow box is drawn around CSS** (before Mach 1) or **MAN SB**. An **abort indicator** shows R (RTLS), T (TAL), AOA, ATO or CA (contingency abort). | [C: FPH-ALR p.2-33] |
| **RCS command lights** | Panel F6 lights PITCH U/D, ROLL L/R and YAW L/R. With dynamic pressure above 50 psf, **both PITCH lights on** means elevon drive rate is over 20°/s. | [C: FPH-ALR p.2-32; FPH-AA p.4.1-1] |

### 2.7 HUD (CDR and PLT; green stroke symbols on a combiner focused at infinity)

| Symbol | Detail | Tag |
|---|---|---|
| Boresight | Body-X axis marker, 5° above the centre of the field of view. | [C: FPH-ALR p.2-35] |
| **Flight director → velocity vector** | A **square** flight-director symbol is fixed until TAEM prefinal, then **uncages** in pitch. When uncaged in both axes it becomes a **circular VV** (velocity vector), showing the actual flight path. | [C→fixed: the draft had a VV only; FPH-ALR p.2-36; also p.5-31 "square airplane", "round airplane"] |
| **Guidance diamond** | "Depicts the direction the orbiter must be flown". It is limited to the field of view and **flashes when limited**. | [C: FPH-ALR p.2-37] |
| **Runway** | A 1:1 four-sided outline, 300 ft × ≤15,000 ft, with a centreline from the steep-glideslope aim point to the shallow-glideslope aim point. **Aim-point circles** at each end. It is placed from the nav state, so nav error shows as offset from the real runway. | [C: FPH-ALR p.2-35] |
| **OGS references / flare indices** | **Two pairs of opposed triangles**. They give the outer-glideslope (OGS) flight-path reference, then the pitch-up from preflare to final flare. The OGS pair blanks when the flare pair crosses it. **OGS = 20° (light) or 18° (heavy)** at **300 KEAS**. **Preflare starts at 2,000 ft**: a 1.3 g pull-up circle onto the **1.5° inner glideslope**, sink rate about 185 → 12 ft/s. Final flare follows. The draft's "about 1,800 ft" was wrong; declutter at 4,000 ft is still unconfirmed [S]. | [C→fixed: FPH-ALR pp.2-37, 2-21 (IGS 1.5°), 5-24 (FSGS preflare); OGS 18°/20° and 300 KEAS p.4-24 table] |
| **Speedbrake scale** | Fixed scale with 5 ticks. **Actual = triangle above, command = arrow below.** The actual marker **flashes when it differs from the command by more than 20°**. | [C: FPH-ALR p.2-36] |
| Tapes and digits | **Airspeed tape (EAS) 0–500 kt on the left**, mirroring the **altitude tape on the right**. Digital speed and altitude ride alongside the VV ("R" suffix when radar altitude is used). Nz readout from **+9.9 to −5.1 g**. | [C: FPH-ALR pp.2-35–2-37] |
| ★ Text windows | Lower-left **guidance-phase word**: S-TRN, ACQ, HDG, PRFNL, CAPT, OGS, FLARE, FNLFL. Upper-right 5-character **cue windows**: CSS, MLSNV, B/F. A 29-character **situation line**. Upper-left **GEAR** flashes if the gear is up below 300 ft and 300 kt; **GR-DN** shows for 5 s. After touchdown: a **deceleration scale** with actual (triangle) and commanded (arrow) braking. | [C: FPH-ALR pp.2-35–2-38] |

---

## 3. DPS formats by flight phase

### 3.1 Ascent

| Format | Detail | Tag |
|---|---|---|
| **ASCENT TRAJ 1 (BFS)** | Liftoff to SRB sep. The title is dynamic: LAUNCH / ASCENT / RTLS / ATO TRAJ 1. **Altitude vs launch-site-relative velocity curve; "No scale appears on the CRT."** A horizontal line marks the highest ejection altitude. **Tick marks on the curve at LVLH ADI-ball pitch of 70, 60, 50 and 40°.** The vehicle is a **large overbright up-pointing triangle**, updated every 1.92 s, with a **20-second predictor circle**. A **KEAS scale** on the left has a triangle pointer and a "safe staging EAS" tick; the pointer flashes over limit. Also shows throttle "T %", flashing **"PC < 50"** (SRB tail-off) and flashing **"SEP INH"**. The draft's "0–170 kft / 0–5,000 fps scales" (from a search snippet) and "30/60 s" were wrong for this page. | [C→fixed: D&C-GNC §4.2.16 pp.595–596] |
| **ASCENT TRAJ 2 (BFS)** | SRB sep to MECO. **Inertial velocity vs altitude**, no scale. **Abort regions are labelled along the line ("RTLS", "GO" …).** The vehicle is a right-pointing triangle with **30 s and 60 s predictor circles**. Across the top is an **inertial-velocity scale 1,000 ft/s wide with a "CO" (cutoff) mark** and a down-pointing triangle for current V; in a TAL it becomes Δv-to-go. Also: **g scale** (left-pointing triangle, flashes over limit), **ΔḢ scale** (actual minus nominal radius rate), digital ḢDOT, **TMECO**, throttle T and "SEP INH". Crew technique: "keep the current vehicle state bug and the two predictor bugs on the TRAJ line." A drawn "droop line" is still unconfirmed [M]. | [C: D&C-GNC §4.2.17 p.608; FPH-AA p.4.3.1-14]; droop line [M] |
| ★ **Two-engine-out colour region** | PASS ASCENT TRAJ shows the **contingency-abort mode as a colour region**. Non-RTLS: blank / **BLUE** / **GREEN**. RTLS: blank / **BLUE / YELLOW / ORANGE / GREEN / RED**. The region depends on ḣ and V<sub>I</sub>; for example CONT BLUE means ḣ > 1,330 ft/s and V<sub>I</sub> ≤ 16.5k. It blanks once V<sub>I</sub> > 22k ft/s. | [C: FPH-AA Table 2.7.1-I/II p.2.7.1-1] |
| Title cue | On abort selection the title changes (for example ASCENT TRAJ → **TAL TRAJ** or RTLS TRAJ) as confirmation that the software has moded. | [C: FPH-AA p.2.5-1; SCOM29 p.6.4-1] |

### 3.2 Entry — ENTRY TRAJ 1–5 (OPS 3, MM304)

| Feature | Detail | Tag |
|---|---|---|
| **Axes** | **X = range to WP2 (via WP1) in n.mi., on a quadratic scale**. Range decreases toward the **left**, so the vehicle moves down and to the left. **Y = Earth-relative velocity (TRAJ 1–3)** or **E/W, energy over weight in ft (TRAJ 4–5)**, on a linear scale. The draft's axes were vague or wrong. | [C→fixed: FPH-E p.5-9; ETA-WB p.2-47] |
| Page limits | **TRAJ 1**: 3,800–1,000 nm, Mach 25–17. **TRAJ 2**: 1,500–500 nm, Mach 17–14. **TRAJ 3**: 700–350 nm, Mach 14–10. **TRAJ 4**: 400–180 nm, E/W 1.8 M–750 kft (Mach 10–6.5). **TRAJ 5**: 200–50 nm, E/W 750–200 kft (Mach 6.5–2.5). The next page comes up automatically when the vehicle drops below the bottom edge. | [C: ETA-WB Table 2-2 p.2-47; FPH-E p.5-10] |
| **Orbiter "bug" and trailers** | A shuttle symbol. It **flashes during a roll reversal**. Every **28.8 s (TRAJ 1–2) or 15.36 s (TRAJ 3–5)** it leaves a **triangle trailer**, with a **limit of six**; the oldest is deleted. The 2006 workbook says five trailers every 29 s. | [C: FPH-E p.5-9/10; ETA-WB p.2-47] |
| **Guidance box** | Plotted at the same height as the bug, at the **reference range = R − dR/dD·(D − D<sub>REF</sub>)**. **Box ahead (left) of the bug = need more drag** (heading high energy). **Box behind = need less drag.** **Box on the bug = no drag error.** The box drops **dot trailers**. | [C: FPH-E p.5-10; ETA-WB p.2-48] |
| **Side scales** | **Alpha scale** (25° span): a ">" triangle shows actual alpha and an arrow shows the scheduled alpha. The triangle **flashes if it differs by more than 2°**. **Drag scale 0–50 ft/s²**: a "<" triangle shows actual drag and an arrow shows reference drag. Symbols **flash when off-scale**. The workbook's rule: **"the arrow points to where you need to be."** | [C: FPH-E p.5-6; ETA-WB p.2-42/43] |
| **Background lines** | **Solid lines (TRAJ 1, left to right):** <br>1. **Thermal boundary**: forward chine 2,700 °F, elevons 2,600 °F, at α 40°. <br>2. A guided line halfway between the thermal line and nominal. <br>3. **Nominal** (33 ft/s² constant-drag target). <br>4. **"φ = 37°"** line. <br>5. **Wings-level equilibrium-glide boundary**: below it, "no absolute means of verifying that the target can be reached". <br>**Dashed lines** are constant drag. The outermost lines are drag limits; the middle lines are "guided" lines that guidance will fly the bug down. | [C→fixed: FPH-E p.5-11; ETA-WB p.2-43] |
| **Digital fields** | Phugoid-damper bank scale (a "V" symbol, upper left). Item 1 BIAS and D REF. q̄ (dynamic pressure). **DELAZ** (heading error to the HAC). NY, NY TRIM, AIL and RUD trims. **Ḣ REF**, **ROLL REF** (with a **↓ status character and class 3 alert** when below 37° / 20° limits) and **ROLL CMD** (limited to 70° below 8,000 ft/s). Item 3 enables low-energy guidance (used after TAL). | [C: FPH-E pp.5-7–5-9] |

### 3.3 TAEM and landing

| Format | Detail | Tag |
|---|---|---|
| **VERT SIT 1/2** (MM305) | **Altitude vs range to the runway.** The **upper line is maximum dynamic pressure, the centre line nominal, the lower line max L/D**, each labelled with max, nominal or min KEAS. The **bug's pitch angle shows Ḣ**. On the right: a **θ-limits scale** and an **E/W scale** with three overbright ticks. **NOM** is the centre tick; the ticks above and below are +8,000 / −4,000 ft E/W. Further ticks: **STN** (S-turn) above, **MEP** below, and a hollow arrow for straight-in downmode. The draft had the S-turn as a line; it is an energy tick. | [C→fixed: ETA-WB pp.3-4–3-6] |
| **HORIZ SIT (SPEC 50)** | A "God's-eye" groundtrack view. **Shuttle fixed at the bottom pointing up; the world rotates.** **20, 40 and 60 s double-overbright predictors**, with winds included. Extended runway centreline and **HAC circle** on an auto-expanding scale. At the top, a **time-to-HAC bar** where a triangle appears, flashing, 20 s out and slides to 0. It then becomes a **HAC radial-error scale (±5,000 ft, then ±2,500 ft)**. A GSI scale. **Item 6 OVHD/STRT, item 7 NEP/MEP**, item 41 landing site. HAC size 2.3–4.5 NM; the draft's "14,000 ft" [S] was replaced. | [C: D&C-GNC §4.2.11 p.506; ETA-WB pp.3-7–3-9; FPH-ALR p.2-26] |

### 3.4 Orbit

| Format | Detail | Tag |
|---|---|---|
| **ORBIT MNVR EXEC** (MM104/105/202/302; titles OMS 1 / OMS 2 / ORBIT / DEORB MNVR EXEC) | **Left side:** OMS BOTH/L/R/RCS SEL (items 1–4), TV ROLL (180° = heads down), TRIM LOAD P/LY/RY, WT, **TIG** (day/hh:mm:ss MET), TGT PEG 4 (items 14–18), TGT PEG 7 **ΔVX/ΔVY/ΔVZ** (19–21), LOAD 22 / TIMER 23. <br>**Right side:** **BURN ATT R/P/Y** (24–26), MNVR 27, **ΔVTOT**, **TGO** (burn duration), **VGO X/Y/Z** (body axes), **REI** (range to entry interface) and **TFF** (time of free fall), GMBL L/R pitch and yaw with PRI/SEC/OFF and GMBL CK 34, **HA / HP TGT and CUR** (apogee and perigee, n.mi.), ABORT TGT 35. <br>TIMER counts down to TIG on line 2. **EXEC flashes 15 s before TIG** until pressed. | [C: SCOM29 pp.2.19-1–2.19-2, PDF p.646] |
| **REL NAV (SPEC 33)** | RNDZ NAV ENA, KU ANT ENA, MEAS ENA. SV SEL. **RNG, Ṙ, θ, Y, NODE** time. Radar (RR) RNG, Ṙ, **EL, AZ, ωP, ωR**. Sensor items S TRK 12 / RR 13 / COAS 14. **RESID, RATIO, ACPT, REJ** per measurement, with AUT/INH/FOR edit override. GPS block. | [C: SCOM29 p.2.13-57, PDF p.533] |
| **GNC SYS SUMM 2** | OMS AFT QTY oxidiser and fuel (%) L/R. OMS He, N2 and tank pressures. RCS FWD/L/R He P, TK P and **QTY %**, manifold pressures and valve status (OP/CL), JET ISOL and FAIL columns. (SYS SUMM is already used in our project.) | [C: SCOM29 PDF p.291] |

### 3.5 Fault message line and parameter status characters

| Element | Detail | Tag |
|---|---|---|
| **Fault message line** | Second line from the bottom (line 25). Fields, left to right: <br>• **CRT ID**: for example **S88** = "see SM SPEC 88", or G for GNC. <br>• FAULT text, 14-character major field, for example "EVAP OUT T". <br>• 4-character minor field, for example "1". <br>• **C/W "\*"** for a class 2 alarm. <br>• **GPC** numbers that detected it. <br>• **MET HH:MM:SS**. <br>• **Buffer indicator "(nn)"** = unseen queued messages. <br>It **flashes until ACK**. The first ACK makes it static and kills the SM ALERT light and tone; further ACKs scroll the queue. **MSG RESET** clears it. **FAULT SUMM** holds 15 lines, newest on top. An identical message within **4.8 s** is suppressed. FAULT SUMM is cleared about 2 min before launch "to start with a clean slate". | [C: CSI pp.2-7, 3-2, 4-13–4-15; CW p.5-7] |
| **Status characters** (double overbright, one character right of a value) | **M** = missing data. The value is blanked on GNC pages; the last value is kept on SM pages. <br>**H / L** = **off-scale high or low (transducer limit)**, shown after about two consecutive readings. <br>**↑ / ↓** = **operational (FDA) limit exceeded**. **↓ also marks a discrete in a non-nominal state** (for example a valve closed that is normally open) and **hardware declared failed by a GPC**. H/L take precedence over ↑/↓. <br>**?** = **redundancy-management dilemma**: two units disagree and software cannot tell which one failed. <br>**\*** = active or selected item. | [C: CSI pp.3-2–3-5; D&C-GNC §3.4; CW p.2-7] |

### 3.6 Caution and warning

| Element | Detail | Tag |
|---|---|---|
| **Alarm classes** ★ | **Class 1 Emergency**: fire/smoke → **siren**; cabin −dP/dt → **klaxon**. **Class 2 C&W**: primary (hardware) and backup (software) → **C&W tone**, MASTER ALARM lights, F7 lights. **Class 3 Alert**: **SM alert tone**, **blue SM ALERT light**, fault message, **no MASTER ALARM lights**. **Class 0 Limit sensing**: **↑ ↓ symbols only**. | [C: CW Fig 2-1 p.2-1] |
| **Tones** | **Siren**: 666 → 1,470 Hz and back over 5 s. **Klaxon**: 2,560 Hz chopped (2.1 ms on / 1.6 ms off) mixed with 256 Hz chopped (215 ms on / 70 ms off). **C&W tone**: alternating **400 Hz / 1,024 Hz at 2.5 Hz**. **Alert tone**: continuous **512 Hz**. | [C: CW Table 2-1 p.2-7] |
| **F7 annunciator matrix** | **40 lights.** A light stays lit until **all** parameters driving it are back in limits or inhibited; the exception is BACKUP C/W ALARM. Each lamp has two bulbs. Brightness is set on O6. **Layout: 5 columns × 8 rows**, with **BACKUP C/W ALARM at lower left**. The grid is read from the SCOM figure's OCR text; the draft's 4 × 10 was wrong. | [C: CW p.4-5, PDF p.63; CW p.4-19]; [C→fixed grid: SCOM28-1 §2.2 figure, PDF p.99] |
| **Legends and colours** (R = red warning, Y = yellow caution) | **Row 1:** O2 PRESS Y · H2 PRESS Y · FUEL CELL REAC R · FUEL CELL STACK TEMP Y · FUEL CELL PUMP Y <br>**Row 2:** CABIN ATM R · O2 HEATER TEMP Y · MAIN BUS UNDERVOLT R · AC VOLTAGE Y · AC OVERLOAD Y <br>**Row 3:** FREON LOOP R · AV BAY/CABIN AIR Y · IMU Y · FWD RCS R · RCS JET Y <br>**Row 4:** H2O LOOP Y · RGA/ACCEL Y · AIR DATA R · LEFT RCS R · RIGHT RCS R <br>**Row 5:** (spare) · LEFT RHC R · RIGHT/AFT RHC R · LEFT OMS R · RIGHT OMS R <br>**Row 6:** PAYLOAD WARNING R · GPC Y · FCS SATURATION Y · OMS KIT Y · OMS TVC R <br>**Row 7:** PAYLOAD CAUTION Y · PRIMARY C/W Y · FCS CHANNEL Y · MPS R · (spare, R) <br>**Row 8:** BACKUP C/W ALARM R · APU TEMP Y · APU OVERSPEED Y · APU UNDERSPEED Y · HYD PRESS Y <br>Totals: 38 named lights: 18 red and 20 yellow. 2 spares; "SPARE (R): available for future warning". Placing the two spares in the grid is an inference from OCR. | [C: SCOM28-1 §2.2 "F7 Light Summary", PDF pp.99–101; APU and HYD lights PDF p.73] |
| Thresholds (examples) | APU UNDERSPEED below 80 % (57,600 rpm). OVERSPEED above 129 % (92,880 rpm). APU TEMP: lube oil above 290 °F. HYD PRESS: below 2,400 psi. | [C: SCOM28-1 §2.1, PDF p.73] |
| Memory | The hardware C&W monitors 120 inputs and trips after 8 consecutive out-of-limit samples (about 100 ms). The trip is **stored in memory**. **C3 MEMORY READ lights the F7 matrix with "presently tripped + tripped since last clear"**; CLEAR empties it. R13U has a 120-light STATUS matrix. Memory is cleared at T−9 min. | [C: CW pp.4-2, 4-10, 4-11; FPH-AA p.4.2.14-1] |
| **MODE switch** | **NORM / ACK / ASCENT**. **ACK** removes power from the F7 lights: "the lights are illuminated by pressing and holding the MA pbi on F2 or F4". It was used for **night landings** to avoid sudden glare. ASCENT darkened the CDR MASTER ALARM bulb, which once sat next to the abort light on F2; the abort light later moved to F6. | [C: CW p.4-12, PDF p.70] |
| **MASTER ALARM** | Four red pushbutton lights on **F2, F4, A7 and M052J**. Pressing one silences the tone and resets the lights. | [C: CW p.2-4] |
| **SM ALERT** | **Blue**, on F7. Cleared by ACK or MSG RESET. | [C: CW p.5-7] |

### 3.7 Abort panel and calls

| Element | Detail | Tag |
|---|---|---|
| **ABORT MODE rotary switch + ABORT pushbutton** | Panel F6. Rotate to RTLS, TAL or ATO, then press ABORT; SPEC 51 is the backup. RTLS can also be selected by typing OPS 601 PRO. Positions other than RTLS, TAL and ATO are still unconfirmed [M]. | [C: FPH-AA pp.2.5-1 (TAL), 2.6.1-1 (RTLS), 2.3.2-1 (ATO); SCOM29 p.6.4-1] |
| **ABORT light** | Panel F6, red. **"Indication to abort. Only the control center can illuminate this light."** | [C: FPH-AA p.4.1-1 crew-interface table] |
| **Boundary calls** | Made by the FDO (flight dynamics officer) from the **ARD** (Abort Region Determinator); Single Engine OPS 3 is called by the GPO (guidance and procedures officer). In order: **two-engine TAL** → **Negative Return** (last RTLS) → **Press to ATO** (an engine-out can still reach the design underspeed with an OMS dump; sometimes "Press to ATO, select Zaragoza") → **Press to MECO** (same, without a dump) → **Single Engine OPS 3 109 %** (droop boundary: a 2-engine-out trajectory will not fall below 265,000 ft). RTLS for system failures is selected at 3:40 MET. Crew card: **NO COMM MODE BOUNDARIES**. | [C: FPH-AA §4.3.3.2, pp.4.3.3-4–4.3.3-8] |

### 3.8 Timers

| Element | Detail | Tag |
|---|---|---|
| **Mission time** | Panels **O3 and A4**, switch **GMT / MET**, format **DDD:HH:MM:SS**. GMT before launch, MET from SRB ignition. Also shown on line 1 of every CRT. | [C: SCOM28-1 §2.6 pp.2.6-15/16, PDF p.223; FPH-AA p.3.2-1] |
| **Event timer** | **F7** (forward) and A4 (aft), shows **MM:SS (to 59:59)**. Forward controls are on **panel C2** (the draft said O3, which was wrong): **MODE UP/DOWN/TEST**, **CONTROL START/STOP**, **TIMER SET** thumbwheels. Set to **count down to launch from T−9:00**; at SRB ignition it resets and shows MET. | [C→fixed: SCOM28-1 pp.2.6-15–2.6-17; FPH-AA p.4.2.14-1] |
| **CRT timer** | Line 2 of the CRT, DDD/HH:MM:SS. **Counts down to OMS TIG, then up** (set by the MNVR TIMER item or TIME SPEC). The draft said the F7 event timer was used for burns; it is the CRT timer. | [C→fixed: FPH-AA p.3.2-1; CSI p.3-2; SCOM29 p.2.19-1] |
| Mission-timer failure dot | A red dot above a digit marks a failed segment. Still unconfirmed [S]. | [S: space1.com] |

### 3.9 MEDS subsystem formats (replaced the F7/F8 meters)

| Format | Detail | Tag |
|---|---|---|
| **OMS/MPS** | 19 vertical meters with digital boxes. **OMS:** He TK P L/R, N2 TK P L/R, Pc L/R (%). **MPS:** PNEU He TK and REG, L/C/R ENG He TK P and He REG P, LO2/LH2 ENG MANF P, L/C/R ENG **Pc %**. Normal range is drawn **green**, limits **red**. The draft guessed yellow and red. OMS He operating range is 4,800 → 460 psia. | [C→fixed: SCOM29 §4.1 pp.4.1-1–4.1-3] |
| **HYD/APU** | APU 1/2/3: **FUEL QTY %, FUEL P, H2O QTY %, OIL IN TEMP °F**. Hydraulic 1/2/3: **QTY %, PRESS**. Same green/red marking. Hydraulic pressure is **2,900–3,100 psi** nominal (about 3,000 psi). | [C: SCOM29 §4.1 p.4.1-3; SCOM28-1 §2.1 PDF p.67] |

---

## 4. Ideas for our displays (KSP / Simpit data only)

| # | Idea | Shuttle element (verified) | Screen | Data needed |
|---|---|---|---|---|
| 1 | **Ascent bug with predictors and pitch ticks.** <br>• Vessel = triangle. <br>• **20 s predictor circle** low down, switching to **30 s + 60 s circles** above a set altitude. <br>• **Tick marks on the nominal line at the planned pitch** (70/60/50/40° equivalents). <br>• Plot without numeric scale, as on the real CRT. <br>• Flashing "PC<50"-style tag at SRB burnout. | ASCENT TRAJ 1/2 (BFS) | Info Display 2 – ASCENT | Altitude, orbital/surface speed, vertical speed, pitch; derived acceleration; solid-booster flameout (stage fuel) |
| 2 | **Cut-off scale.** A thin speed scale across the top of the ascent plot, 1,000 m/s wide, with a **"CO" tick at target orbital speed** and a triangle for current speed. Add a **g scale** and a **Δḣ scale** (actual minus planned vertical speed), each with a triangle that **flashes off-scale or over limit**. | ASCENT TRAJ 2 | Info Display 2 – ASCENT / CIRCULARIZATION | Orbital speed, target speed for the apoapsis, g, vertical speed |
| 3 | **Re-entry bug + guidance box + trailers.** Plot velocity vs altitude, or vs downrange if a target is set. The bug drops **triangle trailers every N s (max 6)** and **flashes on large bank changes**. A **□ box** sits at the reference position for the target deceleration: **box ahead = need more drag, box on bug = on profile**. Add side scales for g with a **triangle = actual, arrow = target** ("the arrow points to where you need to be"). | ENTRY TRAJ 1–5 | Info Display 2 – RE-ENTRY | Velocity, altitude, g, density; target g profile |
| 4 | **Rate pointers and error needles with a HIGH/MED/LOW chip.** Rate pointers in **yellow on blue scales** (roll top, pitch right, yaw bottom) at **10/5/1 °/s**. Yellow fly-to needles show error to the SAS or node direction. **In MED on a landing page, the pointers switch to guidance errors** (time to turn, altitude error, cross-track), with the scale suffix shown ("5K", "10s"). Magenta airplane symbol; white/grey ball. | ADI (ODRG p.30; FPH-ALR Table 2.11.1-I) | Info Display 1 – attitude | Angular rates (or derived), node and target bearings, altitude/heading error vs a chosen path |
| 5 | **Status characters + cyan for unknown.** A one-character suffix in yellow overbright: **↑/↓** limit exceeded, **H/L** off the sensor or gauge range, **M** stale (no Simpit packet in N s; blank the value on flight pages, keep the last value on resource pages), **?** two sources disagree. Draw unknown or missing values in **cyan**, targets in **magenta**, warnings red, cautions yellow. This follows the documented CAU palette, which uses colour and symbol together because red washes out in sunlight. | CSI status chars; CAU palette | All four screens | Per-field limits, packet timestamps |
| 6 | **Three-class alarm logic with distinct tones.** **Red/MASTER ALARM** (C&W tone: 400/1,024 Hz alternating at 2.5 Hz). **Blue SM-ALERT-style advisory** (steady 512 Hz) that **does not light MASTER ALARM**. **Limit-sensing only** (↑↓ marks, no sound). Reserve a siren-like sweep (666–1,470 Hz over 5 s) for one emergency such as IMPACT IMM. | C&W classes 0–3, tone table | Annunciator | Existing tile conditions |
| 7 | **Latching F7-style matrix.** <br>• A tile stays lit until its condition clears, even after MASTER ALARM is acknowledged. <br>• **MEMORY READ** chip shows "tripped now + tripped since CLEAR". <br>• **ACK (night) mode** keeps the tiles dark until MASTER ALARM is held. <br>• Lay the tiles out with **warning (red) and caution (yellow) legends mixed in one grid** and a fixed spot for a "BACKUP" or summary tile at lower left. | F7 matrix, C3 MEMORY, MODE switch | Annunciator | Existing tile conditions |
| 8 | **Fault message line.** A bottom line laid out as `CRT-ID  TEXT  minor  *  hh:mm:ss  (nn)`. CRT-ID names the screen and page with details, for example "R2" for Resource page 2. It flashes until ACK, ACK scrolls the queue, MSG RESET clears, and repeats within 4.8 s are suppressed. Tapping it opens a 15-line FAULT SUMM, newest on top. | Fault message line / FAULT SUMM | Annunciator text rows | Estimated MET, tile transitions |
| 9 | **MNVR EXEC burn block + CRT timer.** Fields: **TIG**, **ΔVTOT**, **TGO**, **VGO** (remaining), **BURN ATT** P/Y, **HA/HP TGT vs CUR**. A **timer counts down to TIG then up**. **"EXEC" flashes 15 s before TIG** until the crew presses it. Add **TFF** (time of free fall, i.e. time to impact) when suborbital. | ORBIT MNVR EXEC; CRT timer | Info Display 2 – MANEUVER / CIRCULARIZATION | Node ΔV, time to node, thrust and mass (for TGO), Ap/Pe now and after node, time to impact |
| 10 | **HUD-style landing cues and energy corridor.** A **square flight-director marker that becomes a circular velocity vector**, a **guidance diamond** (flashes when pinned at the edge), and **two pairs of flare triangles** that rise toward the VV below a set radar altitude. A **speedbrake scale** shows actual (triangle above) vs command (arrow below) and flashes if they differ. On the vertical plot, add a VERT SIT-style **E/W energy scale with NOM / +high / −low ticks** and an STN tick. | HUD (FPH-ALR §2.12); VERT SIT | Info Display 1 – AIRCRAFT; Info Display 2 – RE-ENTRY | Pitch, heading, vertical and surface speed (flight-path angle), radar altitude, brakes action-group state; target/runway distance for energy |

---

## Sources (primary, downloaded from www.ibiblio.org/apollo/Shuttle unless noted)

| Key | Document | URL |
|---|---|---|
| ODRG | Orbiter Displays Reference Guide, OI-27 (Oct 1998), pp.30–31 MEDS DDU displays | https://www.ibiblio.org/apollo/Shuttle/Orbiter%20Displays%20Reference%20Guide%20OI-27.pdf |
| D&C-GNC | STS 83-0020V1-34, FSSR Displays and Controls, Vol 1 GNC (21 Dec 2007) | https://www.ibiblio.org/apollo/Shuttle/sts83-0020v1-34%20-%20Displays%20and%20Controls%20-%20GNC.pdf |
| FPH-E | JSC-11542 Rev D, Flight Procedures Handbook – Entry, §5.1.4 | https://www.ibiblio.org/apollo/Shuttle/JSC-11542,%20Rev.D%20-%20Flight%20Procedures%20Handbook%20-%20Entry.pdf |
| FPH-ALR | JSC-23266 Rev B (May 2005), FPH – Approach, Landing and Rollout, §2.11 Dedicated Displays, §2.12 HUD | https://www.ibiblio.org/apollo/Shuttle/Crew%20Training/Flight%20Procedures%20App%20Land%20Roll.pdf |
| FPH-AA | JSC-10559 Rev F (Mar 2005), FPH – Ascent/Aborts (OI-30) | https://www.ibiblio.org/apollo/Shuttle/Crew%20Training/Flight%20Procedures%20Ascent-Aborts.pdf |
| ETA-WB | USA005512, Entry, TAEM and Approach/Landing Guidance Workbook (2006) | https://www.ibiblio.org/apollo/Shuttle/Crew%20Training/Entry,%20TAEM%20and%20Approach%20Workbook.pdf |
| CW | TD402B, Caution and Warning 21002 | https://www.ibiblio.org/apollo/Shuttle/TD0402B%20-%20C&W%2021002%20-%20Caution%20and%20Warning.pdf |
| CSI | USA006083 Rev B, Crew Software Interface | https://www.ibiblio.org/apollo/Shuttle/Crew%20Software%20Interface.pdf |
| SCOM28-1 | Shuttle Crew Operations Manual OI-28 Part 1 (SFOC-FL0884 Rev B) — §2.1 APU/HYD, §2.2 C/W, §2.6 DPS timers | https://www.ibiblio.org/apollo/Shuttle/Shuttle%20Crew%20Operations%20Manual%20OI-28%20Part%201.pdf |
| SCOM29 | Shuttle Crew Operations Manual OI-29 (SFOC-FL0884 Rev B CPN-1/2) — §2.6 MEDS, §2.13 REL NAV, §2.19 OMS, §4.1 instrument markings | https://www.ibiblio.org/apollo/Shuttle/Crew%20Training/Shuttle%20Crew%20Operations%20Manual%20OI-29.pdf |
| CAU | NASA/CR-2003-212258, McCandless, *Color and Luminance Analysis of the Space Shuttle MDUs* | https://www.ibiblio.org/apollo/Shuttle/Color%20and%20Luminescence%20Analysis%20of%20the%20Space%20Shuttle%20Multifunction%20Display%20Units.pdf |
| HUDWB | USA006082 Rev B, S TRK/HUD/COAS Workbook (HUD hardware and modes only) | https://www.ibiblio.org/apollo/Shuttle/Crew%20Training/S-TRK%20HUD%20COAS%20Workbook.pdf |
| (S) | collectSPACE HUD thread; space1.com mission timer | https://www.collectspace.com/ubb/Forum30/HTML/000679.html ; https://space1.com/Artifacts/Space_Shuttle_Artifacts/Controls_-_Displays/Mission_Timer/mission_timer.html |

