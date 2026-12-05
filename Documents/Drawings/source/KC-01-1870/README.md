![Kerbal Controller Mk1](../../../Graphics/Social/README_Banner_1280x320.png)

# KC-01-1870 Throttle Module: drawing sources

Source files for the Rev E drawings (released 2026-11-29, owner; supersedes Rev D) of the Throttle Module, board V2.1 (assembly KC-01-1870,
schematic KC-01-1871, PCB KC-01-1872, BOM KC-01-1873, placement KC-01-1874). The released
PDFs are in `Documents/Drawings`.

| File | What it is | Feeds |
|---|---|---|
| `KC-01-1870.json` | Drawing package config: titles, revisions, release status, notes, schematic blocks, assembly views and parts list, layer colours | all drawings |
| `Fusion_KC-01-1870_..._2026-11-24.pdf` | Fusion 360 assembly drawing (views and parts list); views as Rev A | 1870 ASSY |
| `SCH_KC-01-1871_..._2026-11-29.pdf` | EasyEDA Pro schematic export | 1871 SCH |
| `Gerber_KC-01-1872_..._2026-11-29.zip` | Fabrication zip as sent to JLCPCB: Gerbers, drill files, probe-test data | 1872 PWB, 1874 PLACE |
| `IPC-D-356A_KC-01-1872_..._2026-11-29.356a` | IPC-D-356A netlist (copper connectivity check) | reference |
| `BOM_KC-01-1872_..._2026-11-29.csv` | EasyEDA BOM export (UTF-16, tab separated) | 1873 BOM, 1874 PLACE |
| `PickAndPlace_KC-01-1872_..._2026-11-29.csv` | EasyEDA pick-and-place export (UTF-16, tab separated) | 1874 PLACE |
| `ProPrj_KC-01-1870_..._2026-11-29.epro2` | EasyEDA Pro project | reference |

The EasyEDA design rule check passes (reported by the owner; no report file in the export).
The assembly parts list is written in the config (`assy_parts`), from the Rev A Fusion list
with the board number corrected to KC-01-1872.

## Board V2.1

- The PCA9306 level converter has VREF2 and EN joined and pulled up to +5V through R4
  (200 kΩ; R23 before Rev D), with C3 (100 pF) on that node (TI SCPS113O §10).
- Every ATtiny816 pin the firmware uses matches `Software/Modules/Throttle/Config.h`.
  THRTL_ENA (terminal U5) reaches PB5 with a pull-down; the firmware does not read it.
- The motor runs from U1 (MPM3610, R1 / R3 set 8.8 V; U12 with R21 / R22 before Rev D) through
  U9 (L293DD, both halves paralleled). LED1 (red) and LED2 (green) sit across the motor, each
  through its own 10 kΩ resistor (R21, R20; R16, R15 before Rev D) for about 0.4 mA. Rev B had
  1 kΩ (about 4 mA). Up to Rev D the two LEDs faced the same way (see Rev E); from Rev E they
  are anti-parallel: green when MTR_A is higher, red when MTR_B is.
- The motorized fader VR1 is fitted after delivery (owner, 2026-11-25); from Rev D it is out of
  the EasyEDA BOM and listed on the drawing BOM from the config.
- No mounting holes. The Fusion list carries the board as "10-1872"; the drawing uses KC-01-1872.

Part descriptions, packages and JLCPCB part classes for the BOM come from
`Documents/Drawings/tools/parts.json`, keyed by LCSC number.

## Rev E (2026-11-29)

Review 2 (`Documents/Developer/Preorder_Review.md` 7.1.1, 7.1.5), from the owner's 2026-11-29 exports (DRC clean, owner):

- **Motor-direction LEDs.** Up to Rev D the red LED's project symbol (`LED_R.1`) numbered its anode pin 1, while the LED0603-RD footprint and the KT-0603R have pin 1 = cathode: the schematic drew LED1 and LED2 anti-parallel, but both were fitted facing the same way (both lit in one motor direction, neither in the other). Both are now the Control Module's parts, KENTO KT-0805R (LED1, C2295) and KT-0805G (LED2, C2297), footprint LED0805-R-RD (pad 2 = cathode) with the matching symbol (pin 1 = anode). Netlist: LED2 anode via R20 to MTR_A, cathode MTR_B; LED1 anode via R21 to MTR_B, cathode MTR_A. MTR_FWD drives L293DD inputs 1 and 3, whose outputs are MTR_A, so the green LED2 (silkscreen FWD) lights in forward and the red LED1 (REV) in reverse.
- Checked against Rev D (IPC netlists by net and pin): only LED2's two pads swap nets (LED1's pad nets are unchanged, its footprint's pad 1 is now the anode); BOM differs only in the two LEDs; placement differs only in the two LEDs (LED1 turned 180°, both within 0.06 mm); inner planes (+5 V, GND) clear every plated hole of another net by at least 0.41 mm; every outer-layer pour carries one net. Schematic page order unchanged.
- **SPEED pull-down (7.1.5):** new R22, 10 kΩ 0402 (C25744, the board's existing 10 kΩ), from SPEED (U9 pins 1 / 11, ATtiny PC0) to GND, so the L293DD stays disabled while the ATtiny is in reset or being programmed. The export renumbered R22 → R23, R23 → R24, R24 → R25, R25 → R26 (the panel-input pull-downs and lamp-driver base resistors of Q4 / Q5); with that map the new R22 is the only netlist, BOM and placement difference from the first Rev E export.
- PWB drawing: the top-layer note copied from the Dual Encoder now names the fader (review 2, 7.4.5); LED1 and LED2 are marked polarised on the placement drawing.

## Rev D (2026-11-28)

The pre-order review changes (`Documents/Developer/Preorder_Review.md` 1.1, 1.2, 1.2a, 1.3, 1.7, 1.10), from the owner's 2026-11-28 export (DRC clean, owner):

- **D2 (BAT54C) removed (1.10):** +5V, V_PROG and the ATtiny VDD node (U4 pin 4, C7, C8) are one net, +5V. The fader is fed from +5V, the same as the ADC reference now, so its full travel reads. The UPDI pull-up (now R12) and H1-3 are on +5V. A programmer's 5 V powers the board's 5 V rail, including the L293D logic supply (about 16–24 mA). It also back-feeds about 4.3 V to the 12 V node through the 5 V converter, so the 9 V converter may start (review 2, `Preorder_Review.md` 7.3.6: bench-check +9V with only the programmer). On a powered module connect only UPDI and GND.
- Both MPM3610s: EN pulled up from +12V through 100 kΩ (C25741) instead of tied to it: R8 on the 5 V converter U3, R2 on the 9 V motor converter U1. Inputs C5 / C1 10 µF (C3039694), outputs C6 / C2 22 µF (C45783; 25 V, also fine on the 9 V rail).
- I²C pull-ups (now R5 / R6, SCL_MOD / SDA_MOD to +5 V) 47 kΩ (C25792; were 4.7 kΩ).
- **VR1 (1.7):** left out of the EasyEDA BOM, so JLCPCB does not place it; the drawing BOM lists it from the config (`bom_extra`) as fitted after delivery.
- The export renumbered most parts. Old → new, matched by footprint and position: C1 → C4, C10 → C11, C11 → C9, C13 → C14, C14 → C13, C15 → C1, C16 → C2, C2 → C3, C3 → C5, C4 → C6, C5 → C8, C6 → C7, C9 → C10, R1 → R5, R10 → R15, R11 → R16, R12 → R17, R13 → R18, R14 → R19, R15 → R20, R16 → R21, R17 → R22, R18 → R23, R19 → R24, R2 → R6, R20 → R25, R21 → R1, R22 → R3, R23 → R4, R3 → R7, R4 → R9, R5 → R10, R6 → R11, R7 → R12, R8 → R13, R9 → R14, U1 → U2, U12 → U1, U2 → U3, U3 → U4. D2 is gone; R2 and R8 are new.
- Checked against Rev C (IPC netlists by net and pin, with the renames above): only the D2 and EN changes; BOM matches; inner planes (+5 V, GND) clear every plated hole of another net by at least 0.41 mm; every outer-layer pour carries one net. The 5 V converter and its parts moved about 1–2 mm.
- The schematic export reorders its pages (input protection now page 2, 9 V converter 3, 5 V converter 4); the config follows. Assembly views at 0.35 line weight.

## Regenerating the drawings

Requirements: Python 3 with `gerbonara`, `numpy` and `pillow`; Node.js with `playwright`
and its Chromium; `pdftocairo` (Poppler).

```
python Documents/Drawings/tools/kc_package.py \
    Documents/Drawings/source/KC-01-1870/KC-01-1870.json --out <output folder>
```

`--docs 0,1,2,3,4` limits the run to the assembly, schematic, PWB, BOM or PLACE drawing.
Paths in the config are relative to the config file. The Gerber zip is unpacked
for each run.

## PWB KC-01-1872 Rev F (2026-12-05, released)

Fab notes only (owner, 2026-12-05; `Documents/Developer/Preorder_Review.md` 12.1); the other drawings keep their revisions
(`doc_rev`, `doc_revisions`, `doc_date`). ENIG for the 0.4 mm-pitch ATtiny816; vias tented or plugged (JLCPCB now plugs by default; no via is in a pad). Every board stays 1.6 mm FR-4 (standard Tg) with 1 oz outer and 0.5 oz
inner copper.

