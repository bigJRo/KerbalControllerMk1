# KCMk1 Power Budget

**Organization:** Jeb's Controller Works  
**Author:** J. Rostoker  
**Version:** 1.6  
**Date:** 2026-12-05  
**Location:** `Documents/Developer/Power_Budget.md`

*12V supply: 10A rated · MPM3610 converter efficiency: ~88% · All currents in mA*

---

## Revision History

| Version | Date | Description |
|---------|------|-------------|
| 1.0 | — | Initial release — per-module and per-panel power budget, system rollup, supply headroom. |
| 1.1 | 2026-06-06 | Main display carriers updated from Teensy 4.0 + RA8875 5" 800×480 to Teensy 4.1 + LT7683 7" 1024×600 (ER-TFT070A2-6-5633): 450/500 mA → 480/520 mA @ 5V (227/246 mA @ 12V input). Recomputed A1, B1, A+B subtotal/total, A+B+C total, and supply headroom. Added per-carrier MPM3610 headroom note. Panel C displays left at the 5" assumption pending decision. |
| 1.2 | 2026-06-27 | Enclosure panel redesign reconciliation. GPWS Module relocated A1→A2; Abort Button relocated B1→A2; Status Indicator Display (XIAO RA4M1, B2) removed from design; mode select switch added to B2 (passive, negligible). Sys Info Display re-spec'd from XIAO RA4M1 + 1.9" 320×170 to XIAO RP2350 + 2.0" 240×320 (ER-TFTM020-2) + microSD — **power not yet measured**; A2 row and all dependent system totals/headroom flagged TBD with interim placeholder figures. Recomputed A1, B1, B2 panel totals. |
| 1.3 | 2026-11-09 | Throttle motor supply corrected: the L293D runs from the Throttle Module's own 9V MPM3610, fed from 12V, not from 12V directly. Figures unchanged; the 12V-direct entry is now noted as a conservative upper bound (~470 / 940 mA at the 12V input through the converter). |
| 1.4 | 2026-11-29 | Pre-order review 2 (`Preorder_Review.md` 7.4.10, 7.3.1). **7" drivers** counted at their full 5V load, 660/760 mA (panel + Teensy 4.1 + 3.3V logic, as §4 already gave), not the panel's 480/520 mA: 313/360 mA @ 12V input each (was 227/246). **Annunciator audio** added: PAM8302A (5V) and DFPlayer (3.3V from the AP2112K), as a capped-volume line (in the totals) and a full-volume worst case (not in the totals); bench measurement needed. **New "Central" group:** Control Module 150/250 mA @ 5V (71/118 mA @ 12V input; replaces the fixed 50 mA "control overhead"), the two 120 mm fans (150/300 mA each on V_12, estimated) and the POWER button lamp (about 20 mA on switched 12V through F1). **Ctrl Mode selector** moved from UI Ctrl (A2) and the B2 Stage Button note to Time Ctrl (B2, CN2), where it is wired. Panel Hub R5 bleeders (0.33 mA each) listed; review-1 converter changes noted (no load change). Estimates marked *est.* Interim totals: A+B 3.99 A typ / 7.08 A peak (was 3.30 / 5.82); peak headroom 2.92 A (A+B) and 1.61 A (A+B+C). Fully populated case (every module slot filled, about 10.7 A peak) noted as an I2C sizing case only (§3). |
| 1.5 | 2026-12-05 | Firmware caps (owner decisions 2026-12-04, `Preorder_Review.md` 7.3.1, §5). **§3:** two capped-peak lines: with the RGB brightness cap (96 of 255 on every NeoPixel channel, 94 pixels: −1,554 mA @ 12V), the DFPlayer volume cap (8 of 30, about +17 mA over the capped audio line) and the fader at stall, A+B peaks at about **5.54 A**; with the stall limited to 0.5 s by the Throttle firmware and the motor counted running, the sustained worst case is about **4.99 A**, under the about 5 A class of the barrel input. The per-panel rows and the uncapped totals are unchanged. **§1 §, §4:** the caps noted; firmware current caution 4.5 A, warning 5 A. |
| 1.6 | 2026-12-05 | §3 supply input contacts: the rear input is now a Tensility 10-06256 (5.5 × 2.5 mm, 10 A) in the printed bezel KC-01-1015, with a 5.5 × 2.5 mm supply plug; the 7.1 A A+B peak, and about 8.0 A with the expansion, are inside it. Load figures unchanged. |

---

## 1. Per-Module Power Budget

Rows carried from v1.3 are as derived there, from measured data and component datasheets. Figures added or changed in v1.4 are estimates, marked *est.* in the notes, until they are bench-measured (§4 gives the basis of each). Panel C is a potential growth scenario and is not part of the current build.

\* 12V input = (5V load ÷ 0.88) × (5/12) + (3.3V load ÷ 0.88) × (3.3/12) + 12V direct load. Exception: a 3.3V load fed by an AP2112K LDO from the board's 5V rail draws its full current from 5V, so it is counted as 5V current (the 7" drivers' 3.3V logic and the DFPlayer).

### Panel A1

| Module | 5V typ | 5V peak | 3.3V typ | 3.3V peak | 12V direct typ | 12V direct peak | 12V input typ | 12V input peak | Notes |
|--------|--------|---------|----------|-----------|----------------|-----------------|--------------|---------------|-------|
| Annunciator | 660 | 760 | — | — | — | — | 313 | 360 | Teensy 4.1 + LT7683 7" 1024×600 TFT. Full driver load: panel 480/520 + Teensy 100/120 + 3.3V logic 80/120 via AP2112K (§4) |
| Annunciator audio, capped volume ⁂ | — | 140 | 20 | 100 | — | — | 9 | 114 | PAM8302A (5V) + DFPlayer (3.3V, AP2112K from 5V). Peak = capped-volume target, *est.*; **bench measurement needed** (§4) |
| *Annunciator audio, full volume (worst case, not in totals)* ⁂ | *—* | *550* | *20* | *450* | *—* | *—* | *9* | *473* | *PAM8302A and DFPlayer at full volume into the 4 Ω speakers, est. (recalled); exceeds the driver's MPM3610 rating (§4)* |
| Info 1 Display | 660 | 760 | — | — | — | — | 313 | 360 | Teensy 4.1 + LT7683 7" 1024×600 TFT; panel hub (A1). Full driver load (§4) |
| **A1 Total** | **1,320** | **1,660** | **20** | **100** | **—** | **—** | **635** | **834** | 0.64A / 7.6W typ — 0.83A / 10.0W peak, with capped-volume audio. The POWER button lamp is counted under Central |

### Panel A2

| Module | 5V typ | 5V peak | 3.3V typ | 3.3V peak | 12V direct typ | 12V direct peak | 12V input typ | 12V input peak | Notes |
|--------|--------|---------|----------|-----------|----------------|-----------------|--------------|---------------|-------|
| UI Ctrl | 405 | 882 | — | — | — | — | 192 | 419 | ATtiny816 + 12× PB26-13M |
| Action Ctrl | 405 | 882 | — | — | — | — | 192 | 419 | ATtiny816 + 12× PB26-13M |
| Func. Ctrl | 415 | 892 | — | — | — | — | 197 | 424 | ATtiny816 + 12× PB26-13M + 8× switch inputs |
| Throttle | 115 | 165 | 5 | 10 | 550 | 1,100 | 608 | 1,147 | ATtiny816 + 5× LED + L293D + motorized pot |
| Translation | 50 | 112 | 10 | 20 | — | — | 27 | 57 | ATtiny816 + joystick |
| GPWS Module | 229 | 465 | 6 | 12 | — | — | 112 | 228 | ATtiny816 + 7-seg + 3× NeoPixel (relocated from A1) |
| Abort Button | 15 | 25 | — | — | — | — | 7 | 12 | Single LED button (relocated from B1) |
| Sys Info Display | TBD | TBD | TBD | TBD | — | — | TBD | TBD | XIAO RP2350 + ST7789 2.0" 240×320 (ER-TFTM020-2) + microSD — **measured figures needed** |
| Panel Hub (A2) | — | — | 0.33 | 0.33 | — | — | <1 | <1 | R5 10 kΩ bleeder on V_3P3 (review 1, item 1.8): 3.3V ÷ 10 kΩ = 0.33 mA. Negligible; not carried in the totals |
| **A2 Total** | **TBD** | **TBD** | **TBD** | **TBD** | **550** | **1,100** | **TBD** | **TBD** | Recompute once Sys Info Display (RP2350) measured. Sum of itemized non-display rows: 1,634 typ / 3,423 peak @ 5V; 1,335 typ / 2,706 peak @ 12V input |

### Panel B1

| Module | 5V typ | 5V peak | 3.3V typ | 3.3V peak | 12V direct typ | 12V direct peak | 12V input typ | 12V input peak | Notes |
|--------|--------|---------|----------|-----------|----------------|-----------------|--------------|---------------|-------|
| Info 2 Display | 660 | 760 | — | — | — | — | 313 | 360 | Teensy 4.1 + LT7683 7" 1024×600 TFT. Full driver load (§4); no speakers |
| Resource Display | 660 | 760 | — | — | — | — | 313 | 360 | Teensy 4.1 + LT7683 7" 1024×600 TFT; panel hub (B1). Full driver load (§4); no speakers |
| Dual Encoder | 20 | 30 | — | — | — | — | 10 | 14 | ATtiny816 + 2× PEC11R encoder, both on the module (V2.1) |
| **B1 Total** | **1,340** | **1,550** | **—** | **—** | **—** | **—** | **636** | **734** | 0.64A / 7.6W typ — 0.73A / 8.8W peak |

### Panel B2

| Module | 5V typ | 5V peak | 3.3V typ | 3.3V peak | 12V direct typ | 12V direct peak | 12V input typ | 12V input peak | Notes |
|--------|--------|---------|----------|-----------|----------------|-----------------|--------------|---------------|-------|
| Stability Ctrl | 405 | 882 | — | — | — | — | 192 | 419 | ATtiny816 + 12× PB26-13M |
| Vehicle Ctrl | 415 | 892 | — | — | — | — | 197 | 424 | ATtiny816 + 12× PB26-13M + 8× switch inputs |
| Time Ctrl | 405 | 882 | — | — | — | — | 192 | 419 | ATtiny816 + 12× PB26-13M. Ctrl Mode selector (SPC / PLN / RVR) on terminal CN2 is passive — negligible |
| Time Ctrl Dial | 204 | 415 | 6 | 12 | — | — | 100 | 201 | ATtiny816 + 7-seg + encoder |
| Auxiliary Ctrl | 405 | 882 | — | — | — | — | 192 | 419 | ATtiny816 + 12× PB26-13M |
| Rotation | 50 | 112 | 10 | 20 | — | — | 27 | 57 | ATtiny816 + joystick |
| Stage Button | 15 | 25 | — | — | — | — | 7 | 12 | Single LED button |
| Panel Hub (B2) | — | — | 0.33 | 0.33 | — | — | <1 | <1 | R5 10 kΩ bleeder on V_3P3 (review 1, item 1.8). Negligible; not carried in the totals |
| **B2 Total** | **1,899** | **4,090** | **16** | **32** | **—** | **—** | **907** | **1,951** | 0.91A / 10.9W typ — 1.95A / 23.4W peak |

### Central — Control Module, Extension, Fans

| Module | 5V typ | 5V peak | 3.3V typ | 3.3V peak | 12V direct typ | 12V direct peak | 12V input typ | 12V input peak | Notes |
|--------|--------|---------|----------|-----------|----------------|-----------------|--------------|---------------|-------|
| Control Module | 150 | 250 | — | — | — | — | 71 | 118 | Teensy 4.1 master, 2× CH334F, INA228, EMC2101, 2× LTC4311, AP2112K, status LEDs, on its own MPM3610. *est.* (§4) |
| POWER button lamp | — | — | — | — | 20 | 20 | 20 | 20 | 12V LED lamp (Panel A1) on switched 12V (VCC) through F1, Ctrl Module H1-2. *est.* (§4) |
| Fan 1 | — | — | — | — | 150 | 300 | 150 | 300 | 120 mm PWM fan on Ctrl Module CN1, V_12 direct. *est.* (§4) |
| Fan 2 | — | — | — | — | 150 | 300 | 150 | 300 | 120 mm PWM fan on Extension CN3, V_12 direct. *est.* (§4) |
| Ctrl Module Extension | — | — | — | — | — | — | — | — | Passive; no load of its own |
| **Central Total** | **150** | **250** | **—** | **—** | **320** | **620** | **391** | **738** | 0.39A / 4.7W typ — 0.74A / 8.9W peak |

### Panel C — Potential Growth

| Module | 5V typ | 5V peak | 3.3V typ | 3.3V peak | 12V direct typ | 12V direct peak | 12V input typ | 12V input peak | Notes |
|--------|--------|---------|----------|-----------|----------------|-----------------|--------------|---------------|-------|
| C Display 1 | 450 | 500 | — | — | — | — | 214 | 238 | 5" Teensy/RA8875 assumed — revisit if C moves to 7" LT7683 |
| C Display 2 | 450 | 500 | — | — | — | — | 214 | 238 | 5" Teensy/RA8875 assumed — revisit if C moves to 7" LT7683 |
| C Button 1 | 405 | 882 | — | — | — | — | 192 | 419 | ATtiny816 + 12× PB26-13M |
| C Button 2 | 405 | 882 | — | — | — | — | 192 | 419 | ATtiny816 + 12× PB26-13M |
| **C Total** | **1,710** | **2,764** | **—** | **—** | **—** | **—** | **813** | **1,314** | 0.81A / 9.8W typ — 1.31A / 15.7W peak |

> † The A2 Sys Info Display (XIAO RP2350 + 2.0" 240×320 ST7789, ER-TFTM020-2, + microSD) power figure is **not yet measured** — all A2 and system totals depending on it are flagged TBD. The former RA4M1 1.9" estimate (180/240 mA @ 5V, ±50%) is retained only as an interim placeholder for headroom.

> ‡ Throttle motor peak assumes L293D stall at 500 mA. Actual stall current depends on motorized pot specification. The motor is supplied at 9V by the Throttle Module's MPM3610 (from 12V); the 12V-direct figures are a conservative upper bound (see §4).

> § Peak assumes all PB26-13M NeoPixel buttons at full white simultaneously — a conservative worst case. From v1.5 the firmware caps every channel at 96 of 255 (§3 ‖), which brings each 12-button module's 5V peak from 882 to 463 mA (419 → 221 mA @ 12V input); the rows keep the uncapped figures so the hardware sizing stays visible.

> ⁂ Annunciator audio. Only the Annunciator has speakers (two 3 W 4 Ω, KC-01-1060): SPKR1 on the PAM8302A, SPKR2 on the DFPlayer. The totals carry the **capped-volume** line, which assumes firmware caps the DFPlayer volume and the R10 trim limits the tone level (Preorder_Review §5, 7.3.1). Typical is idle: PAM8302A shut down between tones, DFPlayer about 20 mA. Both lines are estimates until the bench measurement in §4.

> ¶ Panel C displays are still shown at the 5" Teensy/RA8875 figures (450/500 mA), which, like the v1.3 7" rows, may count the panel only (the former 5" carrier drew about 550 mA, §4). If C moves to the 7" LT7683 driver, each C display becomes 660/760 mA @ 5V (313/360 @ 12V input, full driver load), raising the C total to ~2,130/3,284 mA @ 5V and ~1,010/1,558 mA @ 12V input. Revise when the C-group decision is made.

---

## 2. System Rollup by Panel

| Panel | 5V typ (mA) | 5V peak (mA) | 12V direct typ (mA) | 12V direct peak (mA) | 12V input typ (mA) | 12V input peak (mA) |
|-------|-------------|--------------|--------------------|--------------------|-------------------|-------------------|
| A1 | 1,320 | 1,660 | — | — | 635 | 834 |
| A2 | TBD | TBD | 550 | 1,100 | TBD | TBD |
| B1 | 1,340 | 1,550 | — | — | 636 | 734 |
| B2 | 1,899 | 4,090 | — | — | 907 | 1,951 |
| **A+B subtotal** | **TBD** | **TBD** | **550** | **1,100** | **TBD** | **TBD** |
| Central (Ctrl Module, lamp, fans) | 150 | 250 | 320 | 620 | 391 | 738 |
| **A+B TOTAL** | **TBD** | **TBD** | **870** | **1,720** | **TBD** | **TBD** |
| C (growth) | 1,710 | 2,764 | — | — | 813 | 1,314 |
| **A+B+C TOTAL** | **TBD** | **TBD** | **870** | **1,720** | **TBD** | **TBD** |

> **Pending A2 Sys Info Display (XIAO RP2350 + 2.0" ST7789) measured power.** A+B and A+B+C totals cannot be finalized until this row is measured. For reference, the A2 non-display itemized sum is 1,634 typ / 3,423 peak @ 5V (1,335 / 2,706 @ 12V input); add the RP2350 display row and recompute A2, the A+B subtotal, both totals, and §3 headroom. The previous RA4M1/1.9" Sys Info Display drew 180/240 mA @ 5V (±50%); the RP2350 + 2.0" + microSD figure is expected in a similar range but must be confirmed. With the placeholder (85/114 mA @ 12V input), the interim 12V input figures are: A2 1,420 / 2,820; A+B subtotal 3,598 / 6,339; A+B TOTAL 3,989 / 7,077; A+B+C TOTAL 4,802 / 8,391.

---

## 3. Supply Headroom

| Scenario | Typical (A) | Typical power (W) | Peak (A) | Peak power (W) |
|----------|-------------|-------------------|---------|----------------|
| A+B only † | 3.99 | 47.9 | 7.08 | 84.9 |
| A+B+C growth † | 4.80 | 57.6 | 8.39 | 100.7 |
| 12V supply rated | 10.0 | 120 | 10.0 | 120 |
| **Headroom A+B** † | **6.01** | **72.1** | **2.92** | **35.1** |
| **Headroom A+B+C** † | **5.20** | **62.4** | **1.61** | **19.3** |
| A+B, Annunciator audio at full volume (worst case) † | 3.99 | 47.9 | 7.44 | 89.2 |
| **A+B, firmware caps, instantaneous** (RGB 96/255, DFPlayer 8/30, fader at stall) † ‖ | 3.99 | 47.9 | **5.54** | **66.5** |
| **A+B, firmware caps, sustained** (as above, fader stall limited to 0.5 s, motor counted running) † ‖ | 3.99 | 47.9 | **4.99** | **59.9** |

> † **Interim figures** — computed using the previous RA4M1 Sys Info Display draw (85/114 mA @ 12V input) as a placeholder for the not-yet-measured XIAO RP2350 + 2.0" display. Recompute when the RP2350 row is measured. v1.4 raised A+B by about 0.69 A typical and 1.26 A peak over v1.3 (3.30 / 5.82 A): the 7" drivers at full load (+0.34 / +0.46 A), the fans (+0.30 / +0.60 A), the Control Module over the former 50 mA (+0.02 / +0.07 A), the button lamp (+0.02 A) and the capped audio line (+0.01 / +0.11 A).

> ‖ **Capped peak (v1.5).** The owner's target (2026-12-04, `Preorder_Review.md` 7.3.1, §5) is a peak under about 5 A, the class of the barrel input. Three firmware limits carry it:
> - **RGB cap:** no NeoPixel channel above 96 of 255 (`KMC_RGB_MAX_BRIGHTNESS`, KerbalModuleCommon 1.10.0, applied by KerbalButtonCore 2.6.0, KerbalJoystickCore 2.5.0 and Kerbal7SegmentCore 2.2.0, bulb test included). The build has 94 pixels (7 button modules × 12, GPWS and Pre-Warp × 3, the two joysticks × 2): full white 94 × 56 = 5,264 mA @ 5V = 2,492 mA @ 12V input; at the cap 5,264 × 96/255 = 1,982 mA @ 5V = 938 mA @ 12V input; saving **1,554 mA** (16.5 mA a pixel). A+B peak 7,077 − 1,554 = 5,523 mA.
> - **DFPlayer volume cap:** 8 of 30 (`KCM_DFP_VOLUME_MAX`, KerbalDisplayAudio 1.4.0): with the volume steps taken as linear in amplitude (the worst case), 20 + 430 × 8/30 ≈ 135 mA, 35 mA over the capped audio line's 100 mA example: +17 mA @ 12V input, so 5,540 mA. The table rows keep the 100 mA example until the bench measurement (§4).
> - **Fader stall limit:** the Throttle stops its motor after 0.5 s without progress (`THR_STALL_MS`, Throttle 2.6.0), so the 1,100 mA stall figure is a transient of at most 0.5 s. Counting the motor running (550 mA) instead: 5,540 − 550 = **4,990 mA**, the sustained worst case (every pixel white at the cap, the displays at full backlight, both fans at 100 %, audio at its caps). In normal flight the load is about the 4.0 A typical.
> The 7" backlights are not capped: the rows count each panel at its datasheet maximum (520 mA, full backlight), and the firmware's default flight level is 70 %, which leaves further margin not counted here. The Sys Info Display shows the current yellow above 4.5 A and red above 5 A (`KCMk1_SysInfo` v1.2.0), so a bulb test with everything else at its peak may show yellow.

> Peak headroom with A+B only and with the C group is conservative — simultaneous full NeoPixel peak across all modules is an unlikely operating condition.

> **Supply input contacts (v1.6).** The rear input is a Tensility 10-06256, a 5.5 × 2.5 mm jack rated 10 A (maker's operating rating, 20 % below its maximum), in the printed bezel KC-01-1015; the owner's supply is an ALITOVE 12 V 10 A with a 5.5 × 2.5 mm plug (advertised 10 A; its listing suggests loads under 96 W, about 8 A). The A+B peak (about 7.1 A) and the A+B peak with the expansion on the same supply (about 8.0 A) are inside the jack's rating; the rear labels' 8 A MAX stands. The mated pair is not rated as a pair, so the first build gets a heat check at load. Until then the firmware current caution and warning stay at 4.5 A and 5 A (`KCMk1_SysInfo` v1.2.0). Until v1.5 the input was an Adafruit 5607 (5.5 × 2.1 mm, about 5 A class), and the firmware caps held the sustained worst case at about 4.99 A to stay under it.

> **Fully populated case — I2C sizing only, not a supported power configuration.** Every module position filled (the 16 Panel Hub slots and the 6 slots on the two hub 7" drivers: 22 modules, the case the module I2C pull-ups are sized for, Preorder_Review 1.3) draws, with each position at the Button Module figure (192 / 419 mA @ 12V input), the two hub drivers and Central: about 5.2 A typical and **about 10.7 A peak**, over the 10 A supply (review 2 estimated about 10.3 A with lower fan and driver figures). Adding modules beyond the planned build needs this budget redone and a firmware brightness limit.

---

## 4. Key Assumptions & Open Items

- All PB26-13M NeoPixel button modules: typical = mixed brightness ~25 mA/pixel; peak = full white ~56 mA/pixel.
- 7" TFT displays (Teensy 4.1 + LT7683 1024×600, ER-TFT070A2-6-5633): panel 480 mA typical / 520 mA peak @ 5V (datasheet §4.6 max 520 mA @ 5V; typical estimated with backlight below full). Panel VDD on the 5V rail only — never 3.3V (730 mA @ 3.3V exceeds the carrier AP2112K). VDDIO 3.3V; Teensy 4.1 interfaces directly, no level shifters.
- **7" driver rows (v1.4):** each of the four drivers is counted at its full 5V load, ~660 mA typ / ~760 mA peak (panel 480/520 + Teensy 4.1 ~100/120 + 3.3V logic via AP2112K ~80/120, reflected to the 5V input), 313 / 360 mA @ 12V input. v1.1–v1.3 counted the panel only (227/246 mA), leaving about 0.34 A typical / 0.46 A peak @ 12V out of the totals. The Teensy and 3.3V logic shares are estimates.
- **Per-carrier MPM3610 headroom (5V):** each display carrier sources its full 5V load from one local MPM3610 (1.2 A rated): ~660 mA typ / ~760 mA peak without audio. Peak headroom ~440 mA (37%) on Info Display 1, Info Display 2 and the Resource Display, which have no speakers (their PAM8302A is fitted but has no speaker to drive). One MPM3610 per carrier is adequate; do not share one MPM3610 across two displays. Continuous load is higher than the former 5" carriers (~760 mA vs ~550 mA) — size MPM3610 thermal copper accordingly.
- **Annunciator audio (Preorder_Review 7.3.1) — bench measurement needed.** The PAM8302A (U5, VDD on 5V) drives SPKR1 and the DFPlayer (P5, VCC on the 3.3V AP2112K output, itself fed from 5V) drives SPKR2, both 3 W 4 Ω. Estimates (recalled, not from datasheets in the repo): PAM8302A about 0.5–0.6 A @ 5V at full output, carried as 550 mA; DFPlayer amplifier about 0.4–0.5 A peaks at 3.3V, carried as 450 mA; DFPlayer idle about 20 mA.
  - *Full volume (worst case):* 760 + 550 + 450 ≈ 1.76 A on the Annunciator's 1.2 A MPM3610, and 120 + 450 ≈ 570 mA through the 600 mA AP2112K, which would dissipate (5 − 3.3) V × 0.57 A ≈ 1.0 W in its SOT-23-5 (thermal shutdown likely). The DFPlayer also runs close to its 3.2 V minimum supply (recalled), so a 3.3V dip can reset it mid-clip.
  - *Capped volume (in the totals):* audio limited to about 240 mA from 5V at peak (for example PAM8302A ≤ 140 mA, DFPlayer ≤ 100 mA), keeping the Annunciator's 5V at or under about 1.0 A and the AP2112K at or under about 0.25 A. Set by the DFPlayer volume cap in firmware and the R10 tone-level trim; do not start a DFPlayer clip and a tone at full level together.
  - *Firmware cap (v1.5):* the DFPlayer volume is capped at 8 of 30 (`KCM_DFP_VOLUME_MAX`, KerbalDisplayAudio 1.4.0; the GPWS ran at 24). Estimated with the steps linear in amplitude (the worst case): 20 + 430 × 8/30 ≈ 135 mA at 3.3V, so the AP2112K carries about 255 mA and dissipates about 0.43 W, and the Annunciator's 5V is about 760 + 140 + 135 ≈ 1,035 mA. If the DFPlayer's taper is in dB steps, the draw at 8 is lower. The tone path has no firmware level (a logic-level square wave into the R10 trim).
  - *Bench:* measure the Annunciator's 5V and 3.3V currents at full backlight with the master-alarm tone and a GPWS clip playing together, at full and at the capped volume; replace both audio lines with the measured figures.
- ST7789 2.0" Sys Info Display (XIAO RP2350, A2): **figure not yet measured** — interim placeholder 180 mA typ / 240 mA peak @ 5V carried from the former RA4M1 1.9" carrier; update when measured. Status Indicator Display (formerly B2) removed from design.
- L293D H-bridge (Throttle): 60 mA logic quiescent on 5V. From Throttle firmware 2.6.0 the motor stops after 0.5 s without progress toward its target (`THR_STALL_MS`), so the stall peak is a transient (§3 ‖). The motor runs from the Throttle Module's own 9V MPM3610, fed from the 12V input (Hardware Reference §5.4). Its 550 mA typical / 1,100 mA peak is carried in the "12V direct" columns as a conservative stand-in: the same load at 9V, through the converter at ~88%, draws about 470 / 940 mA from the 12V input. The totals keep the conservative figure until the motor is measured.
- GPWS and Time Ctrl Dial 7-segment displays assumed always-on.
- **Control Module (replaces the fixed 50 mA "control overhead" of v1.0–v1.3):** about 150 mA typical / 250 mA peak @ 5V from its own MPM3610 (U1, on V_12): Teensy 4.1 master (~100 mA), two CH334F hubs, and the INA228, EMC2101 and two LTC4311 on the AP2112K (U2) 3.3V rail; the four status LEDs run at about 0.5 mA each. At the 12V input: 150 × 5/12 ÷ 0.88 ≈ 71 mA, 250 × 5/12 ÷ 0.88 ≈ 118 mA. *Estimate* (review 2, recalled component currents); not measured. The USB ports carry no VBUS (Hardware Reference §7), so the hub supplies no USB power. The soft latch draws next to nothing.
- **Fans:** two 120 mm PWM fans (KC-01-1000 item 7: Antec Storm series, 2000 RPM, 0-761345-57007-7), on Ctrl Module CN1 and Extension CN3, taking V_12 directly (Hardware Reference §6.3, §6.6). The repo has no current rating for them; a 120 mm 2000 RPM fan draws about 0.2–0.3 A at 100 % duty (recalled). *Estimate:* peak 300 mA each (top of that range; the firmware runs 100 % at 50 °C and above); typical 150 mA each, at the 40–50 % duty the fan curve gives between 25 and 40 °C (Hardware Reference §6.6; fan current falls faster than speed, so this is on the high side). **Bench:** the INA228 measures V_12 after the shunt and so includes the fans; read it with the fans at 30 % and at 100 % duty, then with them unplugged, and replace both rows.
- **POWER button lamp:** 12V LED in the 22 mm metal button (KC-01-1020); no current is published. About 20 mA assumed (*estimate*), steady while the controller is on. It is fed from switched 12V (VCC) through the new F1 PTC on Ctrl Module H1-2 (review 1, item 1.11: 100 mA hold, about 1.5 Ω, so about 30 mV drop); VCC is ahead of the INA228 shunt (R4), so the INA228 does not see the lamp.
- **Review 1 changes (Preorder_Review §1) and the load:** none changes the budget beyond the rows above. The MPM3610 EN pull-ups (100 kΩ from 12V) draw about 55 µA each, about 1.2 mA for the 22 converters in the build: negligible. The converter capacitor changes (10 µF in, 22 µF out) change no steady load; they matter only for turn-on inrush (Preorder_Review 7.3.5). The Panel Hub R5 bleeders draw 0.33 mA each from 3.3V. F1 adds no load (above). The 47 kΩ module I2C pull-ups reduce, not add, current.
- Ctrl Mode selector (SPC / PLN / RVR): on Time Control terminal CN2, Panel B2 (Hardware Reference §4.5); passive, negligible. (v1.2–v1.3 placed it on UI Ctrl, A2, and in the B2 Stage Button note.)
- Switch groups (Switch Group 1 on A2 via Func. Ctrl, Switch Group 2 on B2 via Vehicle Ctrl): passive inputs only, negligible power addition.
- Panel C assumes 2× 5" Teensy/RA8875 displays (pending decision on whether C moves to 7" LT7683) and 2× standard 12-button PB26-13M modules — revise if hardware differs.

---

## Related Documents

- `Documents/Developer/Hardware_Reference.md` — power rail architecture, supply specification
- `Documents/Developer/Module_UI_Reference.md` — per-module button/switch assignments, CAG table, axis mappings
- `Documents/Developer/Preorder_Review.md` — pre-order review change queue (review 1 board changes, review 2 items 7.3.1 and 7.4.10)
