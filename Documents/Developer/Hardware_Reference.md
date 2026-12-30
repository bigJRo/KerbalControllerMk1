# Kerbal Controller Mk1 — Hardware Reference

**Organization:** Jeb's Controller Works  
**Author:** J. Rostoker  
**Version:** 2.28  
**Date:** 2026-12-28  
**Document type:** Developer — Hardware

---

## Revision History

| Version | Date | Description |
|---------|------|-------------|
| 1.0 | 2026-05-19 | Initial release — system architecture, board topology, power distribution, USB hub, interboard connector pinout, PCB design list |
| 1.1 | 2026-05-19 | Corrected interrupt architecture (push-pull output + passive voltage divider, not open-drain + pull-up). Corrected I2C device map — removed LTC4311 (not a device), corrected EMC2101 address to 0x4C, removed MCP9808 (not in design). Split device map into fixed silicon and programmable modules. Added complete verified I2C address map for all display carriers and ATtiny816 modules. Updated related documents table. |
| 1.2 | 2026-05-19 | Added Section 12 — Module Conformance Requirements. Defines hardware (connector, power, interrupt line, I2C) and firmware (identity response, universal header, lifecycle state machine, base command set, INT assertion) requirements for any conformant KCMk1 module. PCB Design List renumbered to Section 13, Related Documents to Section 14. |
| 1.3 | 2026-05-23 | Added Section 9.4 — External Expansion Interface (GX16-10 signal connector + USB-C panel mount). Added §8.4 — External Interface Signal Architecture. Updated §8.1, §8.3, §9.3, §5.1, §13. |
| 1.4 | 2026-05-23 | Corrected §8.4 signal architecture throughout. LTC4311 relocated to Ctrl Module only. Physical pull-up resistors added. EXT_INT_2 receiving-end clarified. Full signal path documented. Ctrl Ext Module role clarified. §8.3 corrected — expansion keypad modules removed (direct GPIO matrix). §9.4 promoted to standalone Section 10 (External Expansion Interface) with new §10.4 Internal Wiring. Sections 10–14 renumbered to 11–15. §13.4 conformance table cross-references updated. |
| 1.5 | 2026-05-24 | Corrected all board designators throughout to match schematic/board numbering convention (odd = schematic, even = board PCB). §5.1: Ctrl Module KC-01-1702, Ctrl Ext Module KC-01-1712. §5.2: Panel Routing Boards consolidated to Display Hub KC-01-1722 and Panel Hub KC-01-1732 (replacing four TBD entries). §5.3: 5" TFT Display Carrier KC-01-1912, 1.9" IPS Display Carrier KC-01-1902. §5.4: Button Module KC-01-1802, Wide Button Module KC-01-1812, Joystick Module KC-01-1832, Dual Encoder KC-01-1862, Throttle Module KC-01-1822, 7-Segment Display Module KC-01-1842. §5.5 renamed to Encoder Carrier Board (KC-01-1852). §5.6 added: Module Tester KC-01-9002 (replacing Universal Test Fixture TBD). §14 PCB Design List updated with all correct designators; Encoder KC-01-1852 and Module Tester KC-01-9002 added; USB Hub Board TBD entry removed (hub is integrated on Ctrl Module KC-01-1702); Expansion board entries removed (covered in Expansion Module Spec). Throttle Module notes updated to reflect MPM3610 9V buck replacing CJ7809 LDO. |
| 1.6 | 2026-05-25 | Cleaned up references and reorganized. |
| 1.7 | 2026-06-06 | Main display carriers (KC-01-1912) changed from Teensy 4.0 + RA8875 800×480 SPI to Teensy 4.1 + LT7683 (RA8876-register-compatible) 1024×600 7" IPS, 8080 16-bit parallel (ER-TFT070A2-6-5633 module). All four carriers (Annunciator, Info 1, Info 2, Resource) standardized on this combo. Display VDD on 5V rail, VDDIO 3.3V (bench-confirmed) — Teensy 4.1 interfaces directly, no level shifters; the former SPI RA8875 MISO buffer (SN74LVC1G125) is not required on the parallel bus. On-module 128 Mbit display RAM (W9812G6JH) enables 1024×600 double-buffering. Per-carrier local MPM3610 confirmed adequate (~760 mA peak vs 1.2 A). §13.1 interrupt conformance generalized to cover 5V (ATtiny816, push-pull + 10k/20k divider) and 3.3V (Teensy carrier, push-pull direct, no divider) module classes; INT remains active-low push-pull, driven low to assert, no pull-up. Updated §3.1, §3.3, §5.3, §6.3, §7.2, §7.5, §7.6, §8.3, §13.1, §13.4, §14. |
| 1.8 | 2026-06-27 | Enclosure panel redesign. A1 reduced to power button + two 7" displays (Annunciator + configurable Info Display); GPWS Input Panel (0x2A) relocated A1→A2; Abort button relocated B1→A2; staging button and control mode select switch confirmed on B2. Small display carrier (KC-01-1902) migrated from XIAO RA4M1 + 1.9" 320×170 to XIAO RP2350 + 2.0" 240×320 (ER-TFTM020-2) with shared-SPI microSD socket; Sys Info Display (0x14) now on this carrier, Panel A2. Status Indicator Display (0x15, XIAO RA4M1, B2) removed from design — 0x15 folded into the expansion reserved block (0x15–0x1F), and the previously overlapping 0x16–0x1F / 0x18–0x1F rows consolidated into a single range. Updated §3.1, §3.4, §4, §5.3, §8.3. |
| 1.9 | 2026-08-03 | Documentation audit reconciliation. §6.1 system-load figures pointed to Power Budget as authoritative (interim placeholders retained) since the RP2350 Sys Info Display draw is not yet measured. §8.3 device map: clarified 0x2E (Switch Panel — hardware TBD) and 0x2F (was Indicator Module — removed) to match the Module UI Reference. §14 Related Documents: corrected cross-referenced versions (I2C Protocol v2.4→v2.6, Module UI v5.3→v5.4, Power Budget v1.1→v1.2), added the Ascent Autopilot Interface row, and corrected the `docs/developer/` paths to `Documents/Developer/`. Chip naming standardized to LT7683 (RA8876-compatible) in §14. |
| 1.10 | 2026-08-08 | §5.4: corrected the Throttle Module board designator from KC-01-1822 to KC-01-1872, matching the released drawing set (KC-01-1870 assembly / KC-01-1871 schematic / KC-01-1872 board / KC-01-1873 BOM / KC-01-1874 placement). Throttle row note updated: the five illuminated panel switches share a single backlight-enable output (not per-switch LEDs). §14 Related Documents: bumped the I2C Protocol Specification cross-reference to v2.10 (the two parallel v2.6/v2.9 spec lineages were reconciled into a single v2.10 document). |
| 2.0 | 2026-10-26 | Rebuilt from `Hardware_Inventory.md` (the V2.0 schematics, confirmed panel by panel) and `Master_Firmware_Design.md`; every difference in Inventory §6 resolved. **Boards:** Display Hub (KC-01-1721/1722) retired — on A1 and B1 one 7" TFT Display Driver (KC-01-1911/1912) is the panel hub (Info Display 1 → Ctrl Module CN4; Resource Display → Extension CN5); Panel Hub (KC-01-1731/1732) on A2 (Ctrl CN3) and B2 (Extension CN4). Schematic and PCB numbers both listed. "Carrier" boards renamed to "Display Driver"; Ctrl Ext Module renamed Ctrl Module Extension. Removed the Ctrl Module ST7789 status display (not fitted; SPI pins unconnected). 2" display driver has no safe-switch terminal. Dual Encoder safe-switch terminal cannot reach the master. Throttle THRTL_ENA terminal unwired. **§3:** new §3.6 board interconnection. **§4:** rewritten per panel (slots, INT lines, safe switches, mode selector, Switch Groups 1 / 2 wiring). **§6:** power button has no Teensy pin; INA228 data shown on the Sys Info Display; new §6.6 fan and temperature (EMC2101 internal sensor only, nothing fitted on H4; fan header pin order). **§8:** I2C level shifter (not a divider) on ATtiny modules; safe lines documented as active-high; device map gains board / slot / INT columns, 0x2E marked retired; EXT_INT protection corrected (47 Ω + 4.7 kΩ both on EXT_INT_1 at the Ctrl Module, nothing on EXT_INT_2); new §8.5 master pin map from `KCMk1_Master/config.h`. **§9:** 50-pin pinout corrected to the V2.0 schematics. **§10:** Extension CN2 expansion terminal pinout added. **§11:** renamed Panel 34-Pin IDC Connector; line mapping and display-driver use of the four lines added. **§12 / §13:** slot pin 16 not connected on any hub; safe switches use the hub's own terminal; RST not connected on the 2" driver. **§14:** added Hardware Inventory and Master Firmware Design; I2C Protocol v2.17; Module UI Reference v6.0 (rewritten alongside this revision); master firmware is now `Software/KCMk1_Master` (the old `Software/Controller_Main` is deleted). New §15 Open Items. |
| 2.1 | 2026-11-15 | Brought in line with the Technical Information Manual and the firmware. **§2:** Alternate Resource Panel added to the required mods. **§3.6:** wiring diagram (`assets/KCMk1_Wiring_Diagram.svg`) and its three print figures referenced. **§4.3, §5.4:** throttle buttons named as engraved: FULL, THRTL +, THRTL −, IDLE (firmware names THRTL_100, THRTL_UP, THRTL_DOWN, THRTL_00 kept). **§6.1:** interim system-load figures updated to Power Budget v1.3. **§6.3:** V_12 feeds the converters and the fans; new 9V row for the Throttle Module's own MPM3610 motor supply (Power Budget v1.3). **§10:** the GX16-10 and the expansion USB-C are fitted on the enclosure but reserved (unused). **§4, §14, §15:** cross-references updated to I2C Protocol v2.21, Module UI Reference v6.3 and Power Budget v1.3. |
| 2.2 | 2026-11-23 | **§8.4, §10:** the TUSB212 USB signal conditioner is dropped from the expansion path. The link starts at a Ctrl Module hub port, and the ≈ 2 m run to the expansion's Teensy is well inside USB 2.0's 5 m; the internal leads are shielded twisted-pair USB cable, with a bench check and a Full Speed firmware fallback. Expansion Module Spec referenced at v0.9. **§10.4:** expansion-side terminal is CN1 on the Expansion Main Board (KC-01-2702); its pinout is added. |
| 2.3 | 2026-11-24 | **§5.2:** Panel Hub is now V2.1. The V2.0 board left safe-switch terminal pin 1 unconnected (its "5V" symbol was not the +5V net); V2.1 puts it on +5V. The terminal wiring (SW, LED and BTN pairs, V_EN as the switched +5V node) is recorded. **§15:** open item 2 rewritten: the V_EN use is now known; the hub display drivers and the Dual Encoder, which use the same circuit, still need the pin 1 check. |
| 2.4 | 2026-11-24 | **§5.4:** Button and Wide Button Modules are now V2.1 (Wide Button: also U19 /QH no longer grounded). **§8:** the PCA9306 I2C level shifter needs VREF2 and EN pulled up to 5 V through 200 kΩ (TI datasheet SCPS113O §8.1.2, §10); the V2.0 ATtiny modules tie them straight to +5V. Button Module V2.1 adds the resistor. **§15:** new open item 10 tracks the other modules. |
| 2.5 | 2026-11-25 | **§5.4:** Joystick Module is now V2.1: PCA9306 pull-up, and R13 (10 kΩ) pulls BUTTON_JOY low, so the stick button is wired from U6 pin 6 (+5 V) to pin 2. BUTTON01 is on PC2 (KerbalJoystickCore 2.3.1; earlier versions read PC0). 7-Segment Display Module is now V2.1 (PCA9306 pull-up). **§15:** open item 10 updated. |
| 2.6 | 2026-11-25 | **§4.4, §5.4, §5.5, §12:** Dual Encoder is now V2.1: both encoders on the module (RC-filtered A / B, push pull-downs), no Encoder boards, no safe-switch terminal, PCA9306 pull-up. The Encoder board remains in use on the expansion. **§15:** open item 6 closed; items 2 and 10 updated. |
| 2.7 | 2026-11-25 | **§5.3:** 7" TFT Display Driver drawings released at Rev B for board V2.1 (schematic and PCB). Its safe-switch terminal U3 checked: pin 1 on 5V, wired as on the Panel Hub V2.1. **§15:** open items 2 and 9 closed. |
| 2.8 | 2026-11-25 | **§5.4:** Throttle Module drawings released at Rev B for board V2.1 (200 kΩ PCA9306 VREF2/EN pull-up R23, 100 pF C2). **§8:** every ATtiny816 module now has the pull-up. **§15:** open item 10 closed. |
| 2.9 | 2026-11-25 | **§9.2:** 50-pin pinout confirmed pin for pin against both board netlists (Ctrl Module CN2, Extension CN1, V2.0). **§15:** open item 3 closed. |
| 2.10 | 2026-11-25 | **§6.1:** no fuse on the 12V input, by decision: the supply's own overcurrent protection covers short circuits; every ATtiny module and display driver has its own reverse diode and 1.5 A polyfuse. **§6.5:** VIN (yellow) indicator added to the status LED table. **§6.6:** fan headers checked against the board artwork: a standard 4-pin PC fan plug mates correctly; only the pin numbering is reversed. **§15:** open item 1 closed. |
| 2.11 | 2026-11-25 | **§5.1:** Ctrl Module is now V2.1 (drawings Rev C): vertical USB-A downstream ports, 1×5 test port TP1, a blue +5V status LED, all status LEDs dimmed to about 0.5 mA, USB connector shells on GND; resistors renumbered (RST series now R14, EXT_INT_1 pull-up R15 and series R16). **§5.4:** Throttle drawings Rev C: motor-direction LED resistors R15 / R16 are 10 kΩ (were 1 kΩ). **§6.5:** status LED table and test port. **§7.3, §7.5, §7.6:** USB-A ports and shell grounding. **§8.4:** designators updated. |
| 2.12 | 2026-11-25 | **§5.4:** the panel joystick is the JH-DX400B-R4 (4-axis), as fitted on panels A2 and B2; three axes are wired to terminal U6 and the fourth is not used (was given as JH-D202X-R4, 3-axis). |
| 2.13 | 2026-11-26 | **§13.2:** the identity response is 8 bytes (I2C spec v2.22 §6): the library patch appended at byte 4, so every module reports X.Y.Z, and the module sketch's own X.Y.Z at bytes 5–7 (a standalone sketch reports its version in both places); a controller accepts the 5-byte form (sketch version unknown) and the old 4-byte form (patch unknown too, shown as X.Y). |
| 2.14 | 2026-11-26 | **§2:** KSP 1.12.5 and the tested mod versions (Kerbal Simpit Revamped 2.4.0, AGX 2.4.1.4, Hullcam VDS Continued 0.2.2.6, ARP 2.11.0.0), replacing "Current". The 12 V input on the rear panel is a 5.5 × 2.1 mm barrel jack, Adafruit 5607 (the wiring and power figures said 2.5 mm). **§5.4:** the panel joystick is the SaiDian JH-D400X-R4 (owner; JH-DX400B-R4 in 2.12 came from the Fusion part name). |
| 2.15 | 2026-11-27 | **§2:** the optional mods and their tested versions, TAC Life Support 0.18.0.0 and Community Resource Pack 112.01 (owner). |
| 2.16 | 2026-11-28 | Ctrl Module drawings Rev D (pre-order review, `Preorder_Review.md` 1.1–1.6 and 1.11): **§5.1, §6.1:** 12 V input on a 2-way 5.08 mm screw terminal DC1 (DORABO DB127S, C2997519), wired from the rear-panel jack; the DC-042Z 2.5 mm jack did not take the 5.5 × 2.1 mm plug. **§6.2:** load switch Q1 IRF4905S (was IRF9540NS), latch transistor Q2 2N7002 (was AO3400A), hold resistor R12 150 kΩ (was 300 kΩ): hold to turn off about 3.6 s. MPM3610 EN pulled up from 12 V through 100 kΩ R2 (was tied to 12 V), input capacitor 10 µF, output 22 µF. Power-button lamp feed fused: PTC F1 (C269108) between VCC and H1-2. Resistors renumbered: the new R2 moves R2–R26 up by one. **§6.5, §8.4:** designators updated (LED resistors R8–R11; RST series R15; EXT_INT_1 pull-up R16, series R17). |
| 2.17 | 2026-11-28 | Pre-order review converter fix released on three more boards: 7" TFT Display Driver drawings Rev C, 2" TFT Display Driver Rev C, Panel Hub Rev B. MPM3610 EN pulled up from 12 V through 100 kΩ (was tied to 12 V), 10 µF input and 22 µF output capacitors. **§5.2:** the Panel Hub also gets a 10 kΩ V_3P3 bleeder (R5), since the AP2112K cannot sink leakage back from the modules. |
| 2.18 | 2026-11-28 | Pre-order review changes released on the ATtiny modules: Button and Wide Button Modules Rev C, Joystick Module Rev E, 7-Segment Display Module Rev C, Dual Encoder Module Rev C (no mounting holes needed: the 7 mm PEC11R bushings carry the board, each with its own nut), Throttle Module Rev D (both converters, 5 V U3 and 9 V motor U1; the fader VR1 is fitted after delivery and is not in the JLCPCB BOM). MPM3610 EN pulled up through 100 kΩ, 10 µF in, 22 µF out (Button, Wide Button, Joystick: the converter is now a reusable sub-sheet, `$CBB15`, and the level shifter `$CBB14`). **§8:** the modules' I²C pull-ups on the 5 V side of the PCA9306 are 47 kΩ (were 4.7 kΩ): the PCA9306 is a pass switch, so every module's pull-up loads SDA_BUS when it is pulled low; with 22 module positions filled the total sink is about 3.0 mA (4.7 kΩ: about 24 mA). **§5.4:** the Joystick and Throttle Modules have no BAT54C (D2): the ATtiny runs from +5V, the same supply as the stick pots and the fader, so they read their full range; a programmer's 5 V powers the board's 5 V rail (a few mA). The 7-Segment Display Module's MAX7219 bulk capacitor C10 is 10 µF 0805 25 V. |
| 2.19 | 2026-11-29 | Throttle Module drawings Rev E (design review 2, `Preorder_Review.md` 7.1.1, 7.1.5). **§5.4:** the motor-direction LEDs are KENTO KT-0805R (LED1, red) and KT-0805G (LED2, green), anti-parallel across the motor through R21 / R20 (10 kΩ): green when MTR_A is driven high (forward), red in reverse. Up to Rev D the red LED's symbol numbered its anode pin 1, so both LEDs were fitted facing the same way. New R22, 10 kΩ from the L293DD enable (SPEED) to GND, holds the bridge off while the ATtiny is in reset or being programmed. |
| 2.20 | 2026-11-29 | Documentation corrections from design review 2 (`Preorder_Review.md` 7.4.1, 7.4.2, 7.4.7, 7.4.12; 3.2.6), checked against the released netlists and BOMs. **§1, §14:** the Hardware Inventory no longer overrides this document; the released netlists and BOMs decide. **§4.2, §4.4, §5.2:** the Annunciator's and Info Display 2's own slots P2–P4 have no working INT (their CN1 is not connected) and are not usable. **§5.4:** Button Module CN1 is 1 B14, 2 B15, 3–4 +5 V (was given swapped); the D2 (BAT54C) supply of the ATtiny, the 47 kΩ I²C pull-ups, and the 2.18 / 2.19 Throttle and 7-Segment changes (LEDs, R22, C10) entered in the board table. **§5.5:** Encoder board header pin 1 is VCC, 3.3 V on the expansion (was +5 V). **§6.2:** hold to turn off expected about 2.2–2.6 s (C9 at its working voltage), to be measured. **§6.3:** EN pull-up and 10 / 22 µF on every MPM3610. **§7.3:** CH334F V5 is pin 19 (was 15); VBUS isolation holds through the USB-C port only: do not cut a Teensy's VIN–VUSB pad, and a Teensy connected straight to a PC feeds its board's 5 V rail. **§7.4:** upstream D+ (A6, B6) is DPU on hub 1 pin 15 and D− (A7, B7) DMU on pin 14 (were swapped, pins off by one); VBUS pads A4B9 / B4A9; CC resistors R27 / R26; the host socket is an Adafruit 4218. **§8.1, §8.4:** the master is I²C master on the EXT bus and the expansion a target at 0x15 (were reversed); the retired Expansion Routing Board replaced by the Expansion Main Board (KC-01-2702). **§8.2, §13.1, §13.4:** INT pin and divider per module (PA1; PC0 on the 7-Segment, PA5 on the Throttle; R29 / R30, R9 / R10, R5 / R10, R6 / R7, R10 / R11, not R5 / R6); idle INT_BUS about 3.1 V where D2 remains, 3.3 V on the Joystick and Throttle. **§13.1:** the 7" driver's 37 % MPM3610 headroom holds only on the drivers without speakers; the Annunciator's audio must be capped (Power Budget v1.4 §4). **§13.1, §13.4:** no pull-ups on the 3.3 V bus side; module-side pull-ups behind a level shifter 47 kΩ or more (was "no pull-ups"); module addresses 0x20–0x2D (was 0x20–0x2E). **§10.1, §10.3, §10.4:** the main enclosure's USB-C is the Adafruit 4218 (socket on the panel, plug on its own lead into USBC2), not a feedthrough and separate cable. **§4.1, §6.1, §6.3, §8.4, §14, §15:** I2C Protocol Specification v2.23, Module UI Reference v6.8, Expansion Module Specification v0.11, Power Budget v1.4 (§6.1 interim load 3.99 A typical / 7.08 A peak, was 3.30 / 5.82 A); open item 4 restated against the current spec. **§15:** bench checks added as items 11–18: hold time, Q1 gate at turn-off, SDA_BUS low level, 4218 plug orientation, input polarity, Throttle programmer back-feed, Annunciator audio rails, turn-on inrush. |
| 2.26 | 2026-12-24 | **§5:** the Encoder board KC-01-1851 / 1852 is no longer used: the expansion's encoder moves to its keyboard PCB (KC-01-2712 Rev A; Expansion Main Board KC-01-2702 Rev B drops header H4). The link circuits of §10 are unchanged in Rev B |
| 2.27 | 2026-12-26 | **§8.4, §10.4:** the expansion enclosure's RJ45 is the Adafruit 4215 round panel mount, whose own 30 cm lead plugs into the Expansion Main Board's CN1; the PL173 coupler and patch cord there are gone (owner, 2026-12-25; `Expansion_Module_Spec.md` 0.19). The expansion's USB-C is the Adafruit 4218 with the KUXIYAN 757818460778 adapter at the Teensy. The main enclosure is unchanged (PL173 and patch cord) |
| 2.28 | 2026-12-28 | **§5.6:** Module Tester drawings KC-01-9001 to 9004 Rev A (board V2.0) released; the entry now follows them (12 V input, display on the 2×20 header H1 rather than a 1.9" TFT). **§15:** open item 8 closed. **§3.2, §4.6, §8.5, §13.1:** switch names as engraved on panel A2 (owner, 2026-12-28): MSTR OPER / RST (was RESET) and DISPL (was DISP). **§15:** items 14 (rear USB-C) and 15 (input polarity) are now in the manual's Table 25-1 as rows 23 and 24; item 12 (Q1 gate at turn-off) stays open as a bench check, as row 15 has it (owner, 2026-12-28). |
| 2.25 | 2026-12-21 | Expansion Main Board Rev A (board V2.0, KC-01-2701 to 2704; `Expansion_Module_Spec.md` 0.13): **§8.4, §10:** the expansion end of the link is designed: RJ45 jack CN1 (the Extension's part), shell to GND, ESD clamps D2, D3 on the five signals, R19 47 Ω on EXT_INT_1, R16 4.7 kΩ on EXT_INT_2, RST pull-up R17 and filter R18 / C12; the expansion's 10-way terminal block is gone; a PL173 coupler and patch cord in the expansion enclosure, as the main one. Not built. |
| 2.24 | 2026-12-06 | Expansion link over Cat6 (`Preorder_Review.md` 13.4, 13.6): **§10:** the GX16-10 and its harness give way to an RJ45 link: PENGLIN PL173 coupler in the back panel, patch cord to the Extension's new RJ45 jack CN2 (KC-01-1712 Rev B, board V2.1) with fuse F1 and ESD clamps D1, D2; pinout and pairs in §10.2. **§8.4:** signal paths. **§9:** Extension CN2. **§15:** #5 closed. |
| 2.23 | 2026-12-06 | Ctrl Module drawings Rev E (`Preorder_Review.md` 13.1–13.3, 13.5): **§6.2:** R28, 1 kΩ in series with C10, keeps Q1's gate within rating at turn-off (§15 #12 closed). **§6.6:** C24, 2.2 nF across the EMC2101 remote-diode inputs. **§8.4, §10.2:** R29, 47 Ω source resistor on EXT_INT_2 (§15 #4 closed). PWB fab notes: ENIG and filled, capped vias (12.1). |
| 2.22 | 2026-12-05 | **§6.1:** the rear 12 V input is a Tensility 10-06256 (5.5 × 2.5 mm, 10 A, 18 AWG leads) in the printed bezel KC-01-1015, replacing the Adafruit 5607 (5.5 × 2.1 mm, about 5 A class); KC-01-1014 Rev C, KC-01-1000 Rev D (`Preorder_Review.md` 9.1). The supply plug is 5.5 × 2.5 mm. |
| 2.21 | 2026-12-05 | Firmware follow-ups from the pre-order reviews (`Preorder_Review.md` §5, 7.3.1–7.3.3; owner decisions of 2026-12-04). **§3.2, §8.4, §8.5, §9.3, §12.3, §13.1:** RST is used: the master (v0.11.0) drives pin 2 open drain, low for 10 ms at start-up and on MSTR RESET, then released, never high; the 7" drivers read pin 1 with `INPUT_PULLUP` and on the pulse restart their I2C target and redraw, without rebooting (was described as a full reboot, which no firmware did). Pin 35 on the master is B_INT_SAFE, not RST (7.3.2 named it; RST is pin 2; pin 35 on the 7" driver is the LT7683 /RESET). **§8.2:** the safe lines take the Teensy's 100 kΩ pull-down (were plain inputs). **§8.1, §15:** a 100 kHz BUS fallback in firmware (`KCM_I2C_100KHZ`). **§6.1, §6.4:** current caution 4.5 A and warning 5 A on the Sys Info Display (were 7 / 8 A); capped sustained peak about 4.99 A (Power Budget v1.5). **§6.6:** EMC2101 FAN pin kept in open-drain PWM mode. **§13.2:** the bulb test's white is at the RGB cap. **§15:** item 17 notes the DFPlayer volume cap (8 of 30). **§6.1, §14, §15:** Power Budget v1.5; §14: I2C Protocol Specification v2.24, Module UI Reference v6.9. |

---

## Table of Contents

1. [Overview](#1-overview)
2. [Required KSP Mods](#2-required-ksp-mods)
3. [System Architecture](#3-system-architecture)
4. [Panel Layout](#4-panel-layout)
5. [Board Topology](#5-board-topology)
6. [Power Distribution](#6-power-distribution)
7. [USB Architecture](#7-usb-architecture)
8. [I2C Bus Architecture](#8-i2c-bus-architecture)
9. [Interboard Connector Pinout](#9-interboard-connector-pinout)
10. [External Expansion Interface](#10-external-expansion-interface)
11. [Panel 34-Pin IDC Connector](#11-panel-34-pin-idc-connector)
12. [Module 16-Pin IDC Connector](#12-module-16-pin-idc-connector)
13. [Module Conformance Requirements](#13-module-conformance-requirements)
14. [Related Documents](#14-related-documents)
15. [Open Items](#15-open-items)

---

## 1. Overview

The Kerbal Controller Mk1 (KCMk1) is a custom multi-panel hardware controller for Kerbal Space Program (KSP), communicating with the game via the KerbalSimpit v2.4.0 plugin. The controller consists of four physical panels (A1, A2, B1, B2) plus a planned C extension, each containing multiple input and display modules interconnected via I2C and distributed power.

This document is the primary hardware reference for developers designing, building, or modifying the controller. It covers system architecture, board topology, power distribution, USB architecture, interboard connectors, and PCB inventory.

Version 2.0 was rebuilt from `Documents/Developer/Hardware_Inventory.md`, the working source made from the V2.0 schematics and confirmed panel by panel by the owner. Both documents now follow the released drawings: where either disagrees with the released netlists and BOMs in `Documents/Drawings/source/`, those files are correct and the document is to be fixed. The master firmware's view of the same hardware is in `Documents/Developer/Master_Firmware_Design.md` and `Software/KCMk1_Master/config.h`.

**Drawing numbers.** Each board has a drawing set KC-01-xxx0 (assembly), xxx1 (schematic), xxx2 (PCB), xxx3 (BOM), xxx4 (placement): odd = schematic, even = PCB. The drawings are in `Documents/Drawings/`. Tables in this document give both the schematic and the PCB number.

---

## 2. Required KSP Mods

The controller is built and tested with Kerbal Space Program 1.12.5 and these mod versions (owner, 2026-11-26):

| Mod | Version | Purpose |
|-----|---------|---------|
| Kerbal Simpit Revamped | 2.4.0 | Serial communication between KSP and the master controller |
| AGX (Action Groups Extended) | 2.4.1.4 | Expands custom action groups to 256 (required for full button mapping) |
| Hullcam VDS Continued | 0.2.2.6 | Camera cycling support for ENC2 encoder |
| Alternate Resource Panel (ARP) | 2.11.0.0 | Most Resource Display resources and the BUS VOLTAGE warning |
| TAC Life Support (optional) | 0.18.0.0 | Resource Display life-support meters and the Annunciator's LIFE SUPPORT tile |
| Community Resource Pack (optional) | 112.01 | Resource Display CRP meters (also needs two `CustomResourceMessages` blocks in KerbalSimpit's `Settings.cfg`) |

---

## 3. System Architecture

### 3.1 Top-Level Signal Flow

A single USB cable connects the controller to the host PC. Inside the controller, a two-chip USB hub (2× CH334F cascaded) distributes USB to all Teensy-based microcontrollers. A single I2C bus connects the master Teensy 4.1 to all ATtiny816 input/output modules, Teensy 4.1 based display modules, and the XIAO RP2350 based system display. A 12V main bus provides power throughout, with local DC-DC conversion on each board.

Each panel has one hub board that gives its modules power, the I2C bus and one interrupt line per slot. The input panels (A2, B2) use the Panel Hub; on each display panel (A1, B1) one of the 7" TFT Display Drivers is the hub (§3.6, §5.2).

### 3.2 Master Controller

The master controller is a Teensy 4.1 mounted on the Ctrl Module PCB. Its firmware is `Software/KCMk1_Master` (pins, addresses and timings in `config.h`; design in `Master_Firmware_Design.md`). It is responsible for:

- Polling all I2C module targets on the main SDA/SCL bus based on individual module interrupts. Each module's interrupt line is learned at boot; the default map is in §8.5
- Interpreting button/axis data and translating to KSP commands via KerbalSimpit over USB (Teensy USB type Dual Serial: Simpit on `SerialUSB1`, the debug console on `Serial`)
- Driving fan speed control via the EMC2101, using its internal temperature sensor (§6.6)
- Monitoring system power via INA228 current/power sensor
- Providing I2C bus acceleration via two independent LTC4311 ICs — one for SDA_BUS (internal module bus) and one for SDA_EXT (external expansion bus)
- Reading the two used safe-switch lines (ABORT on A2, STAGE on B2; §8.2)
- Feeding the displays, including boot progress and controller status (12 V, current, power, board temperature, fan) to the Sys Info Display (0x14)
- Pulsing the global RST line (Teensy pin 2), open drain, so the four 7" display drivers restart their I2C targets (at start-up and on MSTR RST)

The master cannot see the power button and cannot switch the controller off: the soft latch is analog and has no Teensy pin (§6.2).

### 3.3 Display Subsystem

Four Teensy 4.1 microcontrollers each drive a 7" 1024×600 IPS TFT display via an 8080 16-bit parallel interface to an LT7683 graphics controller (register-compatible with the RA8876; module ER-TFT070A2-6-5633). Each Teensy 4.1 connects to the host PC via the USB hub as an independent USB device running KerbalSimpit. The four display roles are: Annunciator (Caution & Warning panel), Resource Display, Info Display 1, and Info Display 2. All four use the same board, the 7" TFT Display Driver (KC-01-1911 / 1912). On each display panel one of them is also the panel hub: Info Display 1 on A1 and the Resource Display on B1. The other display on that panel plugs into a slot on the hub display.

The LT7683 carries 128 Mbit on-module display RAM (Winbond W9812G6JH) and a hardware geometry/BTE engine, supporting hardware-accelerated fills and full 1024×600 double-buffering — removing the SPI-bound full-frame redraw limit of the previous RA8875/SPI carriers. The display module VDD is supplied from the 5V rail; the LT7683 host-interface logic (VDDIO) operates at 3.3V regardless of VDD (bench-confirmed on this module), so the Teensy 4.1's 3.3V GPIO interfaces directly with no level shifting. The panel must be powered from 5V VDD (≤520 mA) through the driver's local MPM3610 — never jumpered to 3.3V VDD (730 mA on 3.3V exceeds the driver's AP2112K). Because the interface is 8080 parallel (no MISO line), the SN74LVC1G125 MISO buffer required by the former SPI RA8875 design is not needed.

### 3.4 System Display

One XIAO RP2350 microcontroller drives an ST7789 240×320 IPS display (2.0", ER-TFTM020-2) via SPI, on the 2" TFT Display Driver (KC-01-1901 / 1902). It connects only to the master controller and does not have a direct USB connection to Simpit. Its role is the Sys Info Display (0x14): boot progress, then controller status (12 V voltage, current and power, board temperature, fan speed, each board's KSP link state) and a window naming any switch in SWITCH ERR. It sits in Panel A2 slot P2 (INT_2). Its RST pin is not connected, so the master's RST line cannot reboot it. It is the only ST7789 in the system. The former Status Indicator Display (XIAO RA4M1, Panel B2) has been removed from the design.

### 3.5 IO Module Architecture

ATtiny816-based I2C target modules provide button input, display output, joystick, and encoder functions. Each module communicates over the shared I2C bus using the KCMk1 I2C Protocol Specification. Modules assert an active-low interrupt line when state changes, allowing the master to poll only when needed rather than continuously scanning.

The modules have no address pins. The I2C address and role are set by the firmware flashed through the UPDI header (H1), so one board type can serve several roles: UI Control and Action Control, for example, are both the Button Module (KC-01-1801 / 1802) with different firmware.

### 3.6 Board Interconnection

```
Ctrl Module (KC-01-1701 / 1702)
 ├─ CN3  34-pin ── A2 ── Panel Hub ............ INT_1–INT_8,  INT_SAFE
 ├─ CN4  34-pin ── A1 ── 7" Display Driver .... INT_9–INT_12, INT_SAFE2   (Info Display 1)
 ├─ CN1  fan (PWM + tach)
 ├─ H1   power switch header (soft latch)
 └─ CN2  50-pin ── Ctrl Module Extension (KC-01-1711 / 1712)
                    ├─ CN4  34-pin ── B2 ── Panel Hub ........... B_INT_1–B_INT_8,  B_INT_SAFE
                    ├─ CN5  34-pin ── B1 ── 7" Display Driver ... B_INT_9–B_INT_12, B_INT_SAFE2   (Resource Display)
                    ├─ CN3  fan (PWM only)
                    └─ CN2  RJ45 (Cat6) ── expansion unit (§10)
```

The A and B sides are wired the same way: an 8-line connector for the input panel's Panel Hub, and a 4-line connector for the display panel's hub driver. Modules plug into the hubs' 16-pin slots (§12).

Every internal cable (panels, slots, USB, power, speakers, fans, expansion and the panel switch wiring) is drawn on one sheet for viewing on screen: `assets/KCMk1_Wiring_Diagram.svg` (PNG alongside). For print, the Technical Information Manual's Wiring Diagram chapter uses the same content split into three portrait figures: `KCMk1_Wiring_Overview` (Figure 23‑1, with the legend), `KCMk1_Wiring_SideA` (23‑2: A1, A2, Control Module) and `KCMk1_Wiring_SideB` (23‑3: B1, B2, Extension). After a wiring change, regenerate both with `python3 assets/gen_wiring_diagram.py --png` and `python3 assets/gen_wiring_figures.py --png`, keeping the two in step.

---

## 4. Panel Layout

### 4.1 Summary

| Panel | Location | Primary Function | Hub Board | Connects to | Lines |
|-------|----------|------------------|-----------|-------------|-------|
| A1 | Left Display Panel | Caution & Warning display, configurable info display, power button | Info Display 1 (7" TFT Display Driver) | Ctrl Module CN4 | INT_9–INT_12, INT_SAFE2 |
| A2 | Left Input Panel | Action controls, function controls (Switch Group 1), throttle, UI controls, translation input, GPWS, system info display, Abort button | Panel Hub | Ctrl Module CN3 | INT_1–INT_8, INT_SAFE |
| B1 | Right Display Panel | Resource display, Info Display 2, dual encoder inputs | Resource Display (7" TFT Display Driver) | Ctrl Module Extension CN5 | B_INT_9–B_INT_12, B_INT_SAFE2 |
| B2 | Right Input Panel | Vehicle controls (Switch Group 2), stability controls, staging button, control mode selector, auxiliary controls, time controls, pre-warp time, rotation input | Panel Hub | Ctrl Module Extension CN4 | B_INT_1–B_INT_8, B_INT_SAFE |
| C (planned) | Extension unit | Additional displays and button panels — future expansion | TBD | Expansion interface (§10) | EXT_INT_1 / EXT_INT_2 |

Button maps, labels and functions are in `Documents/Developer/Module_UI_Reference.md` (v6.8) and `Hardware_Inventory.md` §10. This section covers what is plugged in where and how it is wired.

### 4.2 Panel A1 — Left Display Panel

| Item | Board | Connects to | Master sees it on |
|------|-------|-------------|-------------------|
| Info Display 1 (0x12) — **panel hub** | 7" TFT Display Driver | Its CN1 (34-pin) → Ctrl Module CN4 | INT_12 (its own line) |
| Annunciator (0x10) | 7" TFT Display Driver | Its P1 (16-pin) → Info Display 1 slot P2 | INT_9 |
| Power button | — | Ctrl Module H1 (power switch header, soft latch) | Nothing — the latch is analog and has no Teensy pin |

- **Free:** Info Display 1 slots P3 (INT_10) and P4 (INT_11).
- **Not usable:** the Annunciator's own slots P2–P4. They carry 12 V, I2C, V_3P3 and RST, but their INT lines go only to the Annunciator's CN1, which is not connected, so a module plugged there can never be learned (§5.2).
- **Safe switch:** Info Display 1's safe-switch terminal is empty, so INT_SAFE2 is unused.
- **The Annunciator's own safe-switch terminal** goes nowhere: a driver plugged in through its 16-pin P1 has no safe-switch path, because slot pin 16 is not connected (§12).

### 4.3 Panel A2 — Left Input Panel (Panel Hub on Ctrl Module CN3)

| Slot | Line | Module | Board | Address |
|------|------|--------|-------|---------|
| P1 | INT_1 | Action Control | Button Module | 0x22 |
| P2 | INT_2 | Sys Info Display | 2" TFT Display Driver | 0x14 |
| P3 | INT_3 | Throttle | Throttle Module | 0x2C |
| P4 | INT_4 | UI Control | Button Module | 0x20 |
| P5 | INT_5 | — empty — | | |
| P6 | INT_6 | GPWS Input Panel | 7-Segment Display Module | 0x2A |
| P7 | INT_7 | Joystick Translation | Joystick Module | 0x29 |
| P8 | INT_8 | Function Control | Wide Button Module | 0x21 |

| Panel item | Wired to | Master sees it on |
|------------|----------|-------------------|
| Abort button + arming switch | Panel Hub safe-switch terminal, arming switch in series | INT_SAFE (Teensy 31), active-high; a press only reaches the master while armed |
| Switch Group 1 (8 switches) | Function Control terminals U16 / U17 → B16–B23 (§4.6) | Function Control's packet |
| Throttle buttons FULL, THRTL +, THRTL −, IDLE | Throttle terminals U7, U8, U10, U11 | Throttle's packet |
| Translation stick | Joystick terminal U6 | Translation's packet |

**Unused:** slot P5; Action Control and UI Control terminals (B12–B15); Throttle THRTL_ENA (terminal U5).

### 4.4 Panel B1 — Right Display Panel

| Item | Board | Connects to | Master sees it on |
|------|-------|-------------|-------------------|
| Resource Display (0x11) — **panel hub** | 7" TFT Display Driver | Its CN1 (34-pin) → Ctrl Module Extension CN5 | B_INT_12 (its own line) |
| Info Display 2 (0x13) | 7" TFT Display Driver | Its P1 → Resource Display slot P2 | B_INT_9 |
| Dual Encoder (0x2D) | Dual Encoder (encoders on board) | Its P1 → Resource Display slot P4 | B_INT_11 |

- **Free:** Resource Display slot P3 (B_INT_10).
- **Not usable:** Info Display 2's own slots P2–P4, for the same reason as the Annunciator's (§4.2, §5.2).
- **Safe switches:** none wired, so B_INT_SAFE2 is unused.

### 4.5 Panel B2 — Right Input Panel (Panel Hub on Ctrl Module Extension CN4)

| Slot | Line | Module | Board | Address |
|------|------|--------|-------|---------|
| P1 | B_INT_1 | — empty — | | |
| P2 | B_INT_2 | Pre-Warp Time | 7-Segment Display Module | 0x2B |
| P3 | B_INT_3 | Time Control | Button Module | 0x25 |
| P4 | B_INT_4 | Vehicle Control | Wide Button Module | 0x24 |
| P5 | B_INT_5 | — empty — | | |
| P6 | B_INT_6 | Stability Control | Button Module | 0x23 |
| P7 | B_INT_7 | Auxiliary Control (AUX CTRL) | Button Module | 0x26 |
| P8 | B_INT_8 | Joystick Rotation | Joystick Module | 0x28 |

| Panel item | Wired to | Master sees it on |
|------------|----------|-------------------|
| Stage button (momentary) + arming switch | Panel Hub safe-switch terminal, arming switch in series (as Abort) | B_INT_SAFE (Teensy 35), active-high; a press only reaches the master while armed |
| Control mode selector SPC / PLN / RVR (3-position, PLN in the centre) | Time Control terminal CN2: B12 (pin 3), B13 (pin 4), +5 V (pins 1–2) | Time Control's packet: B12 = SPC, B13 = RVR, neither = PLN |
| Switch Group 2 (8 switches) | Vehicle Control terminals U16 / U17 → B16–B23 (§4.6) | Vehicle Control's packet |
| Rotation stick | Joystick terminal U6 | Rotation's packet |

**Unused:** slots P1 and P5; Stability Control terminals (B12–B15) — staging is the stage button above, not Stability B14 / B15; Time Control B14 / B15; AUX CTRL terminals.

### 4.6 Switch Group Wiring

Both switch groups are on Wide Button Modules. Each switch closes from a +5 V terminal pin (U16-1/2, U17-5/6) to its input. Behaviour is in `Master_Firmware_Design.md` §8.2–§8.3.

**Switch Group 1** (Function Control 0x21, Panel A2):

| Input | Terminal pin | Switch | Positions (off / on) | Type |
|-------|--------------|--------|----------------------|------|
| B16 | U16-6 | MSTR | OPER / RST | Momentary |
| B17 | U16-5 | DISPL | OPER / CLR | Momentary |
| B18 | U16-4 | SCE | NORM / AUX | Latching |
| B19 | U16-3 | UPTLM | INHIB / XMIT | Latching |
| B20 | U17-4 | LTG | NORM / TEST | Momentary |
| B21 | U17-3 | A/P | INHIB / ENAB | Latching |
| B22 | U17-2 | ENGINE | SAFE / ARM | Latching |
| B23 | U17-1 | THRTL | STD / FINE | Latching |

**Switch Group 2** (Vehicle Control 0x24, Panel B2):

| Input | Terminal pin | Switch | Positions (off / on) | Type |
|-------|--------------|--------|----------------------|------|
| B16 | U16-6 | CHUTE | SAFE / ARM | Latching |
| B17 | U16-5 | GEAR | UP / DOWN | Latching |
| B18 | U16-4 | BRAKE | REL / LOCK | Latching |
| B19 | U16-3 | EXT LT | OFF / ILLUM | Latching |
| B20 | U17-4 | SAS | OFF / ENAB | Latching |
| B21 | U17-3 | RCS | OFF / ENAB | Latching |
| B22 | U17-2 | THC/RHC | NORM / PREC | Latching |
| B23 | U17-1 | AUDIO | MUTE / LIVE | Latching |

---

## 5. Board Topology

### 5.1 Central Boards

| Board | Schematic | PCB | Rev | Microcontroller | Function |
|-------|-----------|-----|-----|-----------------|----------|
| Ctrl Module | KC-01-1701 | KC-01-1702 | V2.1 | Teensy 4.1 | Master controller, soft latch power, INA228 power monitor, EMC2101 fan controller, 2× LTC4311 (one for SDA_BUS, one for SDA_EXT, each with 4.7kΩ pull-ups to 3.3V), USB Hub [2× CH334F cascaded, single upstream USB-C, 6 downstream vertical USB-A + 1 expansion USB-C]. 47Ω series (R15) on the RST output; 47Ω series (R17) and 4.7kΩ pull-up to 3.3V (R16) on EXT_INT_1; EXT_INT_2 has no series resistor or pull-up. No status display is fitted (the Teensy SPI pins are not connected). Four power LEDs and a 1×5 test port TP1 (§6.5) |
| Ctrl Module Extension | KC-01-1711 | KC-01-1712 | V2.0 | N/A | Passive: splits the 50-pin interboard cable to the B side (B1, B2 panel connectors), a second fan header, and the expansion terminal. No active components or protection; every signal passes straight through |

**Ctrl Module connectors:**

| Connector | What | Notes |
|-----------|------|-------|
| DC1 | 12 V input, 2-way 5.08 mm screw terminal (DB127S) | 1 +12 V (VIN), 2 GND; from the rear-panel jack (§6.1) |
| CN1 | Fan, 4-pin | PWM + tach; the only fan that reports RPM (§6.6) |
| CN2 | 50-pin interboard, to the Extension | §9 |
| CN3 | A2 panel connection (34-pin, 8 lines) | INT_1–INT_8, INT_SAFE (§11) |
| CN4 | A1 panel connection (34-pin, 4 lines) | INT_9–INT_12, INT_SAFE2 (§11) |
| H1 | Power switch header | Soft-latch power button (§6.2); lamp + on pin 2 through PTC F1 |
| H4 | EMC2101 external temperature sensor | Nothing fitted (§6.6) |
| USBC1 | Upstream USB-C | §7.4 |
| USB1–USB6, USBC2 | Downstream USB | §7.6, §7.7 |

**Ctrl Module Extension connectors:**

| Connector | What | Notes |
|-----------|------|-------|
| CN1 | 50-pin interboard, to the Ctrl Module | Same pinout as Ctrl Module CN2 (§9) |
| CN4 | B2 panel connection (34-pin, 8 lines) | Silkscreen "B2 PANEL CONNECTION" |
| CN5 | B1 panel connection (34-pin, 4 lines) | Silkscreen "B1 PANEL CONNECTION" |
| CN3 | Fan, 4-pin | PWM only, no tach (§6.6) |
| CN2 | Expansion RJ45 jack (R-RJ45R08P-C000), fused 12 V (F1), ESD clamps (D1, D2); test header H1 not fitted | §10.2 |

### 5.2 Panel Hubs

| Board | Schematic | PCB | Rev | Used on | Function |
|-------|-----------|-----|-----|---------|----------|
| Panel Hub | KC-01-1731 | KC-01-1732 | V2.1 | A2, B2 | Input-panel hub: CN1 34-pin panel connector (8 lines), 8 module slots P1–P8 (16-pin), one safe-switch terminal (U4). Local MPM3610 (5V) + AP2112K (3.3V) for the slots' V_3P3 pin and the safe-switch circuit; 10 kΩ bleeder R5 on V_3P3 (drawings Rev B) |
| 7" TFT Display Driver (as hub) | KC-01-1911 | KC-01-1912 | V2.1 | A1 (Info Display 1), B1 (Resource Display) | A 7" display (§5.3) that also acts as its panel's hub: CN1 34-pin panel connector (4 lines), 3 module slots P2–P4 (16-pin), one safe-switch terminal |

**Retired:** Display Hub (KC-01-1721 / 1722). Its job is done by the 7" TFT Display Driver.

On a display driver acting as hub, the four lines of its panel connector are used like this: pins 21–23 go to its slots P2, P3 and P4; pin 24 is the driver's own interrupt (§11.4). Its own P1 is a 16-pin module connector, used when the driver sits in another driver's slot (the Annunciator and Info Display 2).

A driver that sits in another driver's slot has no usable slots of its own. Its P2–P4 still carry V_IN, I2C, V_3P3 and RST, but their INT pins (pin 13: INT_1–INT_3) go only to its CN1 pins 21–23, and its CN1 is not connected. A module plugged there is powered and answers on the bus, but the master never sees its interrupt and cannot learn it. This applies to six slots: Annunciator P2–P4 and Info Display 2 P2–P4.

The safe-switch terminal on each hub feeds that panel connector's safe line (INT_SAFE, INT_SAFE2, B_INT_SAFE or B_INT_SAFE2) through a 10kΩ / 20kΩ divider (§8.2).

**Panel Hub safe-switch terminal U4 (V2.1):**

| Pin | Silkscreen | Net | Wire to |
|:---:|------------|-----|---------|
| 1 | SW_P | +5V | Arming switch |
| 2 | SW_N | V_EN | Arming switch |
| 3 | LED_P | V_EN | Armed lamp + |
| 4 | LED_N | GND | Armed lamp − |
| 5 | BTN_P | V_EN | Push-button |
| 6 | BTN_N | Safe line, through the 10kΩ / 20kΩ divider | Push-button |

V_EN joins pins 2, 3 and 5 on the board only: the arming switch connects it to +5V, which lights the lamp and powers the push-button. The V2.0 Panel Hub left pin 1 unconnected, so the switch had no supply; V2.1 corrects this. The hub display drivers use the same terminal (§15).

### 5.3 Display Driver Boards

| Board | Schematic | PCB | Rev | Microcontroller | Display | Role |
|-------|-----------|-----|-----|-----------------|---------|------|
| 7" TFT Display Driver | KC-01-1911 | KC-01-1912 | V2.1 | Teensy 4.1 | LT7683 (RA8876-compatible) 1024×600 7" IPS TFT, 8080 16-bit parallel (ER-TFT070A2-6-5633) | Large Format Graphic Touch Display — Annunciator, Info Display 1, Info Display 2, Resource Display. VDD 5V / VDDIO 3.3V (no level shifters). On-module 128 Mbit display RAM. Local MPM3610 (5V) + AP2112K (3.3V logic). FT5316 capacitive touch via software I2C. On A1 and B1 one driver is also the panel hub (§5.2) |
| 2" TFT Display Driver | KC-01-1901 | KC-01-1902 | V2.0 | XIAO RP2350 | ST7789 240×320 IPS TFT (2.0", ER-TFTM020-2), SPI, backlight control | Small Format Graphic Display — Sys Info Display (0x14), A2 slot P2. microSD on the same SPI bus. Own 12V → 5V → 3.3V regulators. I2C and INT go to the XIAO directly at 3.3V (no divider or level shifter). Slot pins 9 (V_3P3), 14 (RST) and 16 not connected. No safe-switch terminal |

The 7" driver's Teensy uses Wire2 (SCL2 = 24, SDA2 = 25) for the module bus, pin 0 for INT and pin 1 for RST (I2C Protocol Specification §15.1; pin map in `KCMk1_SystemConfig.h`, §14).

| Display | Address | Panel | Position |
|---------|---------|-------|----------|
| Annunciator | 0x10 | A1 | Info Display 1 slot P2 |
| Resource Display | 0x11 | B1 | Panel hub |
| Info Display 1 | 0x12 | A1 | Panel hub |
| Info Display 2 | 0x13 | B1 | Resource Display slot P2 |
| Sys Info Display | 0x14 | A2 | Panel Hub slot P2 |

### 5.4 IO Module Boards

| Board | Schematic | PCB | Rev | Microcontroller | Button Inputs | Panel Inputs | Notes |
|-------|-----------|-----|-----|-----------------|---------------|--------------|-------|
| Button Module | KC-01-1801 | KC-01-1802 | V2.1 | ATtiny816 | 12 | 4 | B0–B11 on-board RGB buttons (one NeoPixel chain). B12, B13 on terminal CN2 (1–2 +5 V, 3 B12, 4 B13); B14, B15 on terminal CN1 (1 B14, 2 B15, 3–4 +5 V). Used for UI, Action, Stability, Time and AUX Control |
| Wide Button Module | KC-01-1811 | KC-01-1812 | V2.1 | ATtiny816 | 12 | 8 | B0–B11 on-board RGB buttons; B12–B15 not connected. B16–B19 on terminal U16 (1–2 +5 V, 3 B19, 4 B18, 5 B17, 6 B16); B20–B23 on terminal U17 (1 B23, 2 B22, 3 B21, 4 B20, 5–6 +5 V); DB127S-5.08-6P terminals. Used for Function and Vehicle Control (Switch Groups 1 / 2) |
| Throttle Module | KC-01-1871 | KC-01-1872 | V2.1 | ATtiny816 | N/A | 5 (4 used) | RSA0N11M9A0J 10k motorized slide potentiometer (wiper to the ATtiny), L293DD H-bridge (U9) on its own 9V supply (MPM3610 U1, set to 8.8 V), AT42QT1010 touch sensor on the fader track. Motor-direction LEDs anti-parallel across the motor: LED2 KT-0805G (green, forward) through R20 and LED1 KT-0805R (red, reverse) through R21, 10 kΩ each, about 0.4 mA. R22 (10 kΩ) pulls the L293DD enable (SPEED) low, so the bridge stays off while the ATtiny is in reset or being programmed. The fader is fitted after delivery (not in the JLCPCB BOM). Five 4-pin illuminated-switch terminals (pin 1 +5 V, 2 input, 3 +5 V lamp, 4 lamp return): U5 THRTL_ENA, U7 THRTL_100 (FULL), U8 THRTL_UP (THRTL +), U10 THRTL_DOWN (THRTL −), U11 THRTL_00 (IDLE). All five lamps share one enable (LED_ENA). THRTL_ENA is not wired in the final build and is unused by the firmware |
| Joystick Module | KC-01-1831 | KC-01-1832 | V2.1 | ATtiny816 | 2 + stick button | N/A | 2× NeoPixel RGB buttons (BTN01, BTN02). SaiDian JH-D400X-R4 4-axis stick (three axes used; the fourth is not wired) on 6-pin terminal U6: 6 +5 V, 5 AXIS1, 4 AXIS2, 3 AXIS3, 2 BUTTON_JOY, 1 GND. Stick button from pin 6 (+5 V) to pin 2; R13 10 kΩ pull-down. BTN01 on PC2, BTN02 on PB3 |
| 7-Segment Display Module | KC-01-1841 | KC-01-1842 | V2.1 | ATtiny816 | 3 + encoder push | N/A | MAX7219 + FJ4401AG 4-digit display (MAX7219 bulk capacitor C10, 10 µF 0805 25 V); rotary encoder with push button; three buttons, each with an SK6812 LED. Used for GPWS and Pre-Warp Time |
| Dual Encoder | KC-01-1861 | KC-01-1862 | V2.1 | ATtiny816 | 2 encoder pushes | N/A | Two PEC11R-4220F-S0024 encoders on the board (SW1 ENC1, SW2 ENC2): A / B RC-filtered (10 kΩ pull-ups, 10 nF), pushes active-high with 10 kΩ pull-downs. No LEDs, no safe-switch terminal. V2.0 used two Encoder boards (§5.5) on 5-pin headers and had a terminal driving slot pin 16 |

**Common to every ATtiny816 module:**

- **Slot connector P1 (16-pin, §12):** pin 13 is INT, driven from the ATtiny through a 10 kΩ / 20 kΩ divider (pin and designators per board in §8.2); pin 14 (RST) and pin 16 are not connected.
- **Power and I2C:** each board makes its own 5 V from the 12 V slot supply (MPM3610, §6.3). A PCA9306 I2C level shifter sits between the 3.3 V bus and the 5 V ATtiny, with 47 kΩ pull-ups on its 5 V side (§8.1).
- **ATtiny supply:** on the Button, Wide Button, 7-Segment Display and Dual Encoder Modules the ATtiny's VDD comes from +5V through D2 (BAT54C), which keeps a programmer's supply on H1-3 (V_PROG) off the board's 5 V loads; VDD is then about 4.7 V. The Joystick and Throttle Modules have no D2: the ATtiny runs from +5V, the same supply as the stick pots and the fader, so the ADC reads their full range. On these two, H1-3 is +5V itself, so on a module powered in its slot connect only UPDI and GND.
- **No address pins:** the address and role are set by the firmware flashed through the UPDI header H1 (§3.5).
- **Panel inputs** (screw terminals) are active-high. Each terminal has a +5 V pin, and each input a 10 kΩ pull-down: a switch from +5 V to the input reads 1 when closed.

### 5.5 Encoder Board

| Board | Schematic | PCB | Rev | Function |
|-------|-----------|-----|-----|----------|
| Encoder | KC-01-1851 | KC-01-1852 | V2.0 | Passive carrier for one PEC11R-4220F-S0024 rotary encoder with push. A / B RC-filtered (10 kΩ pull-ups, 10 nF); push button active-high with a 10 kΩ pull-down. 5-pin header H1: 1 VCC (the supply for the pull-ups and the push, from the host board: 3.3 V on the expansion), 2 A, 3 B, 4 Button, 5 GND. Not used in this build: the expansion's encoder is now on its keyboard PCB (KC-01-2712 Rev A, SW26, with this circuit and 3.3 V pull-ups; `Expansion_Module_Spec.md` §7.5), and the V2.1 Dual Encoder mounts its encoders directly |

### 5.6 Test & Programming Fixtures

| Board | Designator | Function |
|-------|------------|---------|
| Module Tester | KC-01-9002 | XIAO RA4M1 master, 12 V input with soft latch power, INA228 power monitor, display on a 2×20 header (H1), 16-pin module connector, for module bring-up & bench testing |

> Drawings KC-01-9001 to 9004 Rev A (board V2.0, 2026-12-28), sources in `Documents/Drawings/source/KC-01-9000`. Released as drawn (owner, 2026-12-28): unlike the controller's boards, its MPM3610 has no EN pull-up and a 4.7 µF input, its soft latch has no gate resistor, and it has no I2C pull-ups of its own (`Preorder_Review.md` 17).

---

## 6. Power Distribution

### 6.1 Main Power Supply

| Parameter | Value |
|-----------|-------|
| Input voltage | 12V DC |
| Rated current | 10A |
| Input connector | Rear panel: 5.5 × 2.5 mm jack, Tensility 10-06256 (5.5 × 2.5 mm, rated 10 A at 48 V; jack 54-00402 with 305 mm 18 AWG leads, red centre), in the printed bezel KC-01-1015, which holds it in a Ø22.70 hole of the 6 mm back panel (the jack takes panels 1.5–4.5 mm). Its leads, fitted with 0.75 mm² ferrules, go to the Ctrl Module's screw terminal DC1: pin 1 +12 V (red, centre), pin 2 GND (black). The supply's plug must be 5.5 × 2.5 mm (the owner's ALITOVE 12 V 10 A is). No reverse-polarity protection: check the polarity with a meter before connecting. Until 2026-12-05 the jack was an Adafruit 5607 (5.5 × 2.1 mm, about 5 A class) |
| Typical system load | see Power Budget (interim ~3.99A / 47.9W @ 12V) |
| Peak system load | see Power Budget (interim ~7.08A / 84.9W @ 12V uncapped; ~4.99A / 59.9W sustained with the firmware RGB and DFPlayer caps, Power Budget v1.5 §3) |
| Input protection | None on the Ctrl Module: no fuse between DC1 and the power latch, by decision. The supply's own overcurrent protection limits a short. Each ATtiny module and display driver has an SS34 reverse diode and a 1.5 A polyfuse on its input; the Panel Hubs, Ctrl Module and Extension do not. Use a supply with short-circuit protection |

> System-load figures are maintained authoritatively in `Documents/Developer/Power_Budget.md` (v1.5). As of that revision the A2 / System Info Display (XIAO RP2350) draw is **not yet measured**, so the system totals and headroom are flagged TBD with interim placeholders; the values above are the A+B interim figures from Power Budget §3, which use the previous Sys Info Display draw as a placeholder, and will be reconciled once the RP2350 row is measured. The 12V / 10A supply rating is fixed hardware.

### 6.2 Power On/Off

A soft-latching power circuit on the Ctrl Module controls the 12V main bus. A single momentary pushbutton on Panel A1, wired to the Ctrl Module power switch header H1, turns power on with a short press and turns power off with a hold of a few seconds: about 3.6 s from the nominal values (2.7–5 s over part tolerances), but C9 loses part of its capacitance at the 6–10 V it times at, so about 2.2–2.6 s is expected. The value is to be set from a measurement on the first board (§15). The circuit uses a P-channel MOSFET (Q1, IRF4905S, D2PAK, 20 mΩ) as the load switch and a 2N7002 (Q2) as the latch transistor, with an RC network (R12 150 kΩ, C9 10 µF) for hold-to-off timing. From Rev E (board V2.1, 2026-12-06) R28, 1 kΩ, sits in series with the button's coupling capacitor C10 on the way to Q1's gate, so pressing the button with the controller on no longer kicks the gate past Q1's ±20 V rating, and Q2's discharge pulse is limited (`Preorder_Review.md` 13.1). The button lamp's feed, H1-2, comes from the switched 12 V (VCC) through F1, a 1206 PTC (100 mA hold, 270 mA trip, 30 V, C269108), so a short in the button lead trips F1 instead of drawing on the full supply. No microcontroller is required for power on/off — the circuit is fully analog. It has no Teensy pin: the master can neither see the button nor switch the controller off.

### 6.3 Power Rails

| Rail | Voltage | Source | Consumers |
|------|---------|--------|-----------|
| V_12 | 12V | Main input bus | MPM3610 converters on each board; the fans (direct) |
| V_5 | 5V | MPM3610 DC-DC (per board) | ATtiny816 modules, Teensy VIN, display panel VDD, logic supply |
| V_3P3 | 3.3V | AP2112K LDO (per board, as required) | Teensy 4.1 logic, display VDDIO / touch / glue logic, XIAO modules. Display panel VDD is NOT on this rail — it is supplied from V_5 |
| 9V (Throttle) | 9V | MPM3610 DC-DC on the Throttle Module, fed from V_12 | L293D throttle motor drive only (Power Budget v1.4) |
| VDD33_HUBn | 3.3V | CH334F internal LDO (per hub IC) | CH334F internal logic only — isolated net, not shared |

Every MPM3610 on the boards of this build (each board's 5 V converter and the Throttle Module's 9 V converter, eleven in all) has EN pulled up from its 12 V input through 100 kΩ (the EN pin's internal 6.5 V clamp needs at least 55 kΩ at 12 V), a 10 µF input capacitor and a 22 µF output capacitor (`Preorder_Review.md` 1.1–1.2a). The expansion board KC-01-2702 has them from Rev A (board V2.0).

### 6.4 Power Monitoring

An INA228 high-side current/power monitor on the Ctrl Module measures the 12V rail. It sits in series with a 15mΩ 2512 shunt resistor between the soft latch output and the 12V distribution bus. Results are reported to the master Teensy 4.1 via I2C (address 0x40), read at 4 Hz, and shown on the Sys Info Display's controller status screen (voltage, current, power). The master warns below 11 V (`Master_Firmware_Design.md` §12.1). The Sys Info Display shows the current yellow above 4.5 A and red above 5 A (`KCMk1_SysInfo` v1.2.0; owner, 2026-12-04), at or below the about 5 A class of the 5.5 × 2.1 mm barrel input (§6.1).

### 6.5 Status LEDs and Test Port

| LED | Color | LCSC Part | Rail Monitored | Series Resistor |
|-----|-------|-----------|----------------|----------------|
| LED1 | Green | KT-0805G (C2297) | V_12 (after the power latch) | 20kΩ (R8, C4184) |
| LED2 | Blue | KT-0805B (C2293) | +5V | 4.7kΩ (R9, C23162) |
| LED3 | Red | KT-0805R (C2295) | V_3P3 | 2.7kΩ (R10, C13167) |
| LED4 | Yellow | KT-0805Y (C2296) | VIN (input terminal DC1, before the power latch) | 20kΩ (R11, C4184) |

All four are 0805 and run at about 0.5 mA, as dim indicators (V2.0 ran three of them at about 5 mA). They are power indicators only; the master has no status LED outputs.

**Test port TP1** (1×5 male header, 2.54 mm, C492404): pin 1 V_12, 2 GND, 3 +5V, 4 GND, 5 V_3P3, so no two rails are adjacent and each has a ground beside it. The rails are labelled on the silkscreen, with LED1, LED2 and LED3 below their pins. The pins connect straight to the rails, with no series resistors.

### 6.6 Fan and Temperature

| Item | Detail |
|------|--------|
| Controller | EMC2101 on the Ctrl Module, I2C 0x4C. Drives FAN_PWM to both fan headers. The FAN pin is open drain in PWM mode (5 V tolerant, 8 mA sink), pulled up by R25 (10 kΩ to 3.3 V) and the fans; the firmware clears CONFIG bit 4 (DAC output) at setup so it stays in that mode (master v0.11.0) |
| Temperature | The EMC2101's **internal** sensor, read as the board temperature. Nothing is fitted on H4 (external sensor header), so the remote channel is not used and its open-diode fault is ignored. From Rev E, C24 (2.2 nF) sits across the remote-diode inputs DP / DN, as Microchip recommends, ready for a sensor on H4 |
| Ctrl Module fan, CN1 | 4-pin: 1 FAN_PWM, 2 tach, 3 V_12, 4 GND. The only fan that reports RPM |
| Extension fan, CN3 | 4-pin: 1 FAN_PWM (via 50-pin pin 1), 2 not connected, 3 V_12, 4 GND. No tach |
| Control (firmware) | 1 Hz, duty 30 / 40 / 50 / 70 / 100 % at 25 / 30 / 40 / 50 °C, 2 °C hysteresis (`Master_Firmware_Design.md` §12.1) |

> **Note:** The fan headers are numbered 1 PWM, 2 tach, 3 12 V, 4 GND, the reverse of the usual PC fan numbering (1 GND, 2 12 V, 3 tach, 4 PWM). The pins themselves are where a PC fan expects them: the key ramp covers pins 2–4 and PWM is outside it, so a standard 4-pin (or 3-pin) fan plug mates correctly. Only the numbering differs (checked on the CN1 and CN3 artwork, 2026-11-25).

---

## 7. USB Architecture

### 7.1 Overview

A single USB-C cable connects the controller to the host PC. All USB traffic is carried over this connection. Inside the controller, the USB hub on the Ctrl Module distributes USB to six downstream devices. VBUS from the PC is completely isolated — no power flows from the host through the USB connection in either direction. All devices are powered from the controller's internal 12V bus.

### 7.2 Hub IC

| Parameter | Value |
|-----------|-------|
| Hub IC | CH334F (WCH) × 2 cascaded |
| Package | QFN24 4×4mm |
| LCSC Part Number | C5187527 |
| USB standard | USB 2.0 High Speed (480Mbps) |
| TT mode | MTT (Multi-Transaction Translator) |
| Total downstream ports | 7 (3 on Hub 1 + 4 on Hub 2) |
| Downstream ports used | 6 (Teensy 4.1 × 5 [master + 4 displays], expansion × 1) |
| Power mode | Self-powered (PSELF pin floating, internal pull-up = HIGH) |
| Crystal | 12MHz, SMD3225-4P, LCSC C9002 (basic part) |

### 7.3 VBUS Isolation

VBUS on the upstream USB-C connector is left completely unconnected at the PCB level. The CH334F V5 pin (pin 19) is powered from the internal +5V rail, not from USB VBUS. So no current path exists between the host PC power rail and the controller power supply through the controller's USB-C port. A Teensy connected straight to a PC is the exception (below).

> **Note:** The downstream USB-A connector VBUS pins are also left unconnected. Downstream devices (Teensys) are powered from the controller's 5V rail via their own board regulators. The connector shells (USB1–USB6, USBC1, USBC2) are on GND; GND already joins the PC through the cable's ground wire, so the shield adds no new ground path.

> **Note:** Each Teensy 4.1 (the master on Ctrl Module H3, and the four 7" display drivers on their H2) takes VIN from its board's +5V. With VBUS not connected on every hub port, the Teensy's USB side (VUSB) is powered only through the Teensy's VIN–VUSB pad: **do not cut that pad.** The reverse also holds: a Teensy connected straight to a PC, not through the hub, ties the PC's VBUS to its board's 5 V rail, and with the controller off the PC then tries to power that board (a 7" panel alone draws about 0.5 A). In the enclosure, program the Teensys through the controller's USB-C and hub.

### 7.4 Upstream Connector (USB-C)

| Pin / Group | Connection | Notes |
|-------------|-----------|-------|
| D+ (A6, B6) | DPU — Hub 1 pin 15 | USB 2.0 data |
| D- (A7, B7) | DMU — Hub 1 pin 14 | USB 2.0 data |
| CC1 (A5) | 5.1kΩ → GND (R27) | Device identification resistor |
| CC2 (B5) | 5.1kΩ → GND (R26) | Device identification resistor |
| VBUS (A4B9, B4A9) | No connect | Completely isolated |
| SBU1, SBU2 | No connect | Not used |
| GND | GND | Signal return |

USBC1 is not on the enclosure wall. The host cable plugs into the rear-panel socket of an Adafruit 4218 (USB-C round panel-mount extension, KC-01-1000 item 13), whose own lead ends inside in a USB-C plug that goes into USBC1; no separate internal cable is needed. Adafruit's wire list for the 4218 does not show the socket's second USB 2 data pair, so check the link with the host plug both ways round (§15).

### 7.5 Hub Cascade

| Hub | IC | Upstream Source | Downstream Ports |
|-----|----|----------------|-----------------|
| Hub 1 | CH334F | Upstream USB-C connector | Port 1 → Teensy 4.1 (master), Port 2 → Teensy 4.1 display 1, Port 3 → Teensy 4.1 display 2, Port 4 → Hub 2 upstream |
| Hub 2 | CH334F | Hub 1 Port 4 (DP4/DM4) | Port 1 → Teensy 4.1 display 3, Port 2 → Teensy 4.1 display 4, Port 3 → Spare (USB6), Port 4 → Expansion USB-C |

### 7.6 Downstream Connectors

| Connector | Type | Hub port | Device | VBUS Pin |
|-----------|------|----------|--------|---------|
| USB1 | USB-A, vertical (C456015) | Hub 1 Port 1 | Teensy 4.1 (master controller) | No connect |
| USB2 | USB-A, vertical (C456015) | Hub 1 Port 2 | Teensy 4.1 — Annunciator display | No connect |
| USB3 | USB-A, vertical (C456015) | Hub 1 Port 3 | Teensy 4.1 — Info Display 1 | No connect |
| USB4 | USB-A, vertical (C456015) | Hub 2 Port 1 | Teensy 4.1 — Info Display 2 | No connect |
| USB5 | USB-A, vertical (C456015) | Hub 2 Port 2 | Teensy 4.1 — Resource display | No connect |
| USB6 | USB-A, vertical (C456015) | Hub 2 Port 3 | Spare | No connect |
| USBC2 | USB-C (TYPE-C-31-M-12) | Hub 2 Port 4 | Expansion port — panel USB-C or future extension module | No connect |

USB1–USB6 run left to right along the top edge, under the silkscreen labels "USB 1" to "USB 6". Any Teensy works on any port; the assignment above is the cabling convention. Each display Teensy connects with a standard USB-A to micro-B cable.

### 7.7 Expansion USB-C (USBC2)

| Pin / Group | Connection | Notes |
|-------------|-----------|-------|
| D+ (A6, B6) | DP4 — Hub 2 pin 6 | USB 2.0 data |
| D- (A7, B7) | DM4 — Hub 2 pin 5 | USB 2.0 data |
| CC1, CC2 | No connect | Downstream-facing port — no CC resistors needed |
| VBUS | No connect | Power isolated |
| SBU1, SBU2 | No connect | Not used |
| GND | GND | Signal return |

### 7.8 PCB Stackup and Routing

| Layer | Function |
|-------|---------|
| Layer 1 (Top) | USB signal routing |
| Layer 2 | Ground plane |
| Layer 3 | 3.3V power |
| Layer 4 | Ground plane |
| Layer 5 | 12V routing |
| Layer 6 (Bottom) | Signal |

Differential pair routing: 6.5mil traces, 8mil separation, 90Ω differential impedance (verified with JLCPCB impedance calculator). All D+/D− pairs routed on the same layer as matched-length differential pairs. Vias used at the Hub 1 to Hub 2 cascade connection to reverse pin order — both D+ and D− use the same number of vias at the same location.

---

## 8. I2C Bus Architecture

### 8.1 Bus Configuration

| Parameter | Value |
|-----------|-------|
| Bus speed | 400kHz (Fast Mode). Firmware fallback: `KCM_I2C_100KHZ` = 1 in the master's `config.h` drops the BUS to 100 kHz if the bench rise times are poor (§15 item 13; master v0.11.0) |
| Bus accelerator | LTC4311 on Ctrl Module |
| Pull-up voltage | 3.3V (master side) |
| Module voltage | 5V (ATtiny816 modules); 3.3V (Teensy 4.1 and XIAO RP2350 display drivers) |
| Level shifting | I2C: a PCA9306 level shifter on each ATtiny816 module between the 3.3V bus (VREF1 = slot V_3P3) and the 5V ATtiny. VREF2 and EN are joined and pulled up to +5V through 200 kΩ, with 100 pF on VREF2 (TI SCPS113O §10); the module-side SDA / SCL pull-ups to +5V are 47 kΩ, so that with every module position filled the bus-side sink stays near 3 mA; fitted on every V2.1 ATtiny816 module (Button, Wide Button, Throttle, Joystick, 7-Segment Display, Dual Encoder). INT: passive resistor divider on each ATtiny816 module — see §8.2. Display drivers connect directly at 3.3V |
| Master pins | `Wire` SDA 18 / SCL 19 (BUS); `Wire1` SDA 17 / SCL 16 (EXT) |

The main controller provides two I2C buses:

- **SDA_BUS / SCL_BUS** — primary internal bus. Master is Teensy 4.1. All ATtiny816 modules and display drivers are targets on this bus. One LTC4311 bus accelerator fitted on Ctrl Module with pull-up resistors to 3.3V.
- **SDA_EXT / SCL_EXT** — external bus routed to the 50-pin IDC connector (§9) and thence to the expansion interface (§10). The main controller Teensy 4.1 is I2C master on this bus (`Wire1`, pins 17 / 16). The expansion unit Teensy 4.1 is a target, at 0x15 (proposed), and pulls EXT_INT_1 low to ask for a poll (`Expansion_Module_Spec.md` D2, §4.2, §9). One LTC4311 bus accelerator fitted on Ctrl Module with pull-up resistors to 3.3V. No pull-ups or LTC4311 on the expansion unit side — see §8.4. The current master firmware reserves this bus and leaves it idle.

### 8.2 Interrupt Architecture

Each module drives its interrupt line as an active-low push-pull digital output — there is no pull-up resistor at the module or the controller. INT idles HIGH and is driven LOW to assert. Each module's INT line is dedicated to its own controller GPIO; there is no wired-OR bus interrupt. Level handling depends on the module's logic-voltage domain (see §13.1):

- **5V modules (ATtiny816):** drive the INT output (`INT_MOD`) push-pull through a passive divider — 10kΩ in series from the ATtiny pin to the `INT_BUS` node (slot pin 13), 20kΩ from `INT_BUS` to GND — producing a 3.3V-compatible signal the master reads directly. The pin and the designators differ per board:

  | Board | ATtiny pin | 10kΩ series | 20kΩ to GND | ATtiny VDD | INT_BUS idle |
  |-------|------------|-------------|-------------|------------|--------------|
  | Button Module (1802) | PA1 (U15 pin 20) | R29 | R30 | ≈ 4.7 V (through D2) | ≈ 3.1 V |
  | Wide Button Module (1812) | PA1 (U15 pin 20) | R29 | R30 | ≈ 4.7 V (through D2) | ≈ 3.1 V |
  | Joystick Module (1832) | PA1 (U5 pin 20) | R9 | R10 | +5V (no D2) | ≈ 3.3 V |
  | 7-Segment Display Module (1842) | **PC0** (U3 pin 15) | R5 | R10 | ≈ 4.7 V (through D2) | ≈ 3.1 V |
  | Dual Encoder (1862) | PA1 (U3 pin 20) | R6 | R7 | ≈ 4.7 V (through D2) | ≈ 3.1 V |
  | Throttle Module (1872) | **PA5** (U4 pin 6) | R10 | R11 | +5V (no D2) | ≈ 3.3 V |

  The idle level is two thirds of the ATtiny's VDD. Where the BAT54C (D2) remains, VDD is one Schottky drop below +5V (§5.4).
- **3.3V display drivers (Teensy 4.1 7" drivers, XIAO RP2350 2" driver):** drive `INT_BUS` directly at 3.3V push-pull, no divider.

| Module class | Output state | INT_BUS | Meaning |
|--------------|--------------|---------|---------|
| ATtiny816 (5V) | INT output HIGH (VDD) | ≈ 3.1V (VDD through D2) or ≈ 3.3V (Joystick, Throttle) | Idle — no interrupt pending |
| ATtiny816 (5V) | INT output LOW (0V) | 0V | Asserted — module has data ready |
| Display driver (3.3V) | GPIO HIGH (3.3V) | 3.3V | Idle — no interrupt pending |
| Display driver (3.3V) | GPIO LOW (0V) | 0V | Asserted — module has data ready |

The master detects INT_BUS going low on the dedicated interrupt line for each module and initiates an I2C read transaction. The module deasserts (returns the output HIGH) when the master completes the read. At power-on every module holds INT low until first read, which the master uses to learn which line belongs to which module; the default map is in §8.5.

**Safe-switch lines** (INT_SAFE, INT_SAFE2, B_INT_SAFE, B_INT_SAFE2) work the other way: they are **active-high**. The switch on a hub's safe-switch terminal closes +5V into a 10kΩ / 20kΩ divider, which gives about 3.3V at the master when closed and 0V when open. The master reads them with the Teensy's internal 100 kΩ pull-down (master v0.11.0), so an unplugged panel cable reads open rather than floating; closed, 20 kΩ ∥ 100 kΩ gives about 3.1 V. Only two are used: INT_SAFE (A2, ABORT) and B_INT_SAFE (B2, STAGE). Each has an arming switch in series on the panel, so a press only reaches the master while armed, and the master cannot see the arming switch itself.

### 8.3 I2C Device Map

#### Fixed Silicon Devices

| Address | Device | Location | Function |
|---------|--------|----------|---------|
| 0x40 | INA228 | Ctrl Module | 12V rail current and power monitor |
| 0x4C | EMC2101 | Ctrl Module | Fan speed controller; internal temperature sensor |

#### Programmable Modules

| Address | Device | Type | Board (PCB) | Panel | Slot | INT line |
|---------|--------|------|-------------|-------|------|----------|
| 0x10 | Annunciator | Teensy 4.1 | 7" TFT Display Driver (1912) | A1 | Info Display 1 P2 | INT_9 |
| 0x11 | Resource Display | Teensy 4.1 | 7" TFT Display Driver (1912) | B1 | Panel hub | B_INT_12 |
| 0x12 | Info Display 1 | Teensy 4.1 | 7" TFT Display Driver (1912) | A1 | Panel hub | INT_12 |
| 0x13 | Info Display 2 | Teensy 4.1 | 7" TFT Display Driver (1912) | B1 | Resource Display P2 | B_INT_9 |
| 0x14 | Sys Info Display | XIAO RP2350 | 2" TFT Display Driver (1902) | A2 | Panel Hub P2 | INT_2 |
| 0x15–0x1F | Reserved — expansion unit / growth | — | — | — | — | — |
| 0x20 | UI Control | ATtiny816 | Button Module (1802) | A2 | P4 | INT_4 |
| 0x21 | Function Control | ATtiny816 | Wide Button Module (1812) | A2 | P8 | INT_8 |
| 0x22 | Action Control | ATtiny816 | Button Module (1802) | A2 | P1 | INT_1 |
| 0x23 | Stability Control | ATtiny816 | Button Module (1802) | B2 | P6 | B_INT_6 |
| 0x24 | Vehicle Control | ATtiny816 | Wide Button Module (1812) | B2 | P4 | B_INT_4 |
| 0x25 | Time Control | ATtiny816 | Button Module (1802) | B2 | P3 | B_INT_3 |
| 0x26 | Auxiliary Control | ATtiny816 | Button Module (1802) | B2 | P7 | B_INT_7 |
| 0x27 | Reserved | — | — | — | — | — |
| 0x28 | Joystick Rotation | ATtiny816 | Joystick Module (1832) | B2 | P8 | B_INT_8 |
| 0x29 | Joystick Translation | ATtiny816 | Joystick Module (1832) | A2 | P7 | INT_7 |
| 0x2A | GPWS Input Panel | ATtiny816 | 7-Segment Display Module (1842) | A2 | P6 | INT_6 |
| 0x2B | Pre-Warp Time | ATtiny816 | 7-Segment Display Module (1842) | B2 | P2 | B_INT_2 |
| 0x2C | Throttle | ATtiny816 | Throttle Module (1872) | A2 | P3 | INT_3 |
| 0x2D | Dual Encoder | ATtiny816 | Dual Encoder (1862) | B1 | Resource Display P4 | B_INT_11 |
| 0x2E | Unused (was Switch Panel — retired; superseded by Switch Groups 1 / 2) | — | — | — | — | — |
| 0x2F | Reserved (was Indicator Module — removed from design) | — | — | — | — | — |

### 8.4 External Interface Signal Architecture

Signals routed over the external expansion cable (§10) require additional protection and conditioning not needed for internal IDC runs. The following requirements apply to all signals crossing the RJ45 external link (§10.2). The main-controller side below is as built (Ctrl Module V2.1 Rev E, Extension V2.1 Rev B). The expansion-unit side is the design in `Expansion_Module_Spec.md` (v0.13, draft) and its Expansion Main Board (KC-01-2701 / 2702 Rev A, board V2.0); no expansion hardware has been built.

**Full Signal Path**

All external interface signals travel the following path in each direction. Protection components are placed at the source and receiver ends as specified per signal below:

```
Ctrl Module PCB
  → 50-pin IDC connector on Ctrl Module (CN2)
  → IDC cable
  → 50-pin IDC connector on Ctrl Module Extension (CN1)
  → PCB routing on Ctrl Module Extension (passive)
  → RJ45 CN2 on Ctrl Module Extension (ESD clamps D1, D2)
  → shielded Cat6 patch cord (main enclosure)
  → PENGLIN PL173 RJ45 coupler (main enclosure)
  → Cat6 cable (1m)
  → Adafruit 4215 RJ45 round panel mount (expansion enclosure), its own 30 cm lead
  → RJ45 CN1 on the Expansion Main Board (KC-01-2702 Rev A; ESD clamps D2, D3)
  → PCB routing on the Expansion Main Board
  → Expansion Teensy 4.1
```

From board V2.1 (KC-01-1712 Rev B) the Ctrl Module Extension adds ESD clamps on the five expansion signals (D1, D2, TPD4E05U06DQAR) and a resettable fuse on the expansion 12 V (F1); otherwise it routes the signals straight through.

**I2C — SDA_EXT / SCL_EXT**

One LTC4311 I2C bus accelerator is fitted on the **Ctrl Module PCB** on the SDA_EXT/SCL_EXT lines, between the master Teensy 4.1's `Wire1` port (bus master, §8.1) and the 50-pin IDC connector. Pull-up resistors to 3.3V are co-located with the LTC4311 on the Ctrl Module. No pull-ups or LTC4311 on the Expansion Main Board — the expansion unit side is passive for I2C.

The LTC4311 actively drives rising edges, compensating for the total capacitive load of the IDC cable, the Cat6 patch cord, cable and the 4215's lead, and the RJ45 connectors.

**EXT_INT_1 (Expansion → Main Controller)**

| Segment | Component | Location |
|---------|-----------|----------|
| Source protection (designed, Rev A) | 47Ω series resistor (R19) | Expansion Main Board, between Teensy 4.1 pin 0 and the RJ45 |
| Receiver series (as built) | 47Ω series resistor (R17) | Ctrl Module PCB, between 50-pin IDC pin and Teensy 4.1 GPIO input (pin 33) |
| Receiver pull-up (as built) | 4.7kΩ to 3.3V (R16) | Ctrl Module PCB, on the same line |

Signal path: Expansion Teensy 4.1 → 47Ω → RJ45 → Cat6 cable → RJ45 → 50-pin IDC → 4.7kΩ pull-up + 47Ω series → Ctrl Module Teensy 4.1 GPIO input.

**EXT_INT_2 (Main Controller → Expansion)**

| Segment | Component | Location |
|---------|-----------|----------|
| Source protection (as built, Rev E) | 47Ω series resistor (R29) | Ctrl Module PCB, between Teensy 4.1 pin 32 (H2 pin 24) and the IDC connectors |
| Receiver pull-up (designed, Rev A) | 4.7kΩ to 3.3V (R16) | Expansion Main Board, on the line from the RJ45 to Teensy 4.1 pin 11 |

Signal path: Ctrl Module Teensy 4.1 → 47Ω (R29) → 50-pin IDC → RJ45 → Cat6 cable → RJ45 → 4.7kΩ pull-up → Expansion Teensy 4.1 GPIO input.

The v1.x design called for a 47Ω source resistor on EXT_INT_2 at the Ctrl Module; the V2.0 boards and V2.1 up to Rev D did not have one, and Rev E adds it as R29 (§15 #4 closed). No RC filter is required at the expansion receiver — a spurious interrupt is recoverable in firmware. The 4.7kΩ physical pull-up is sufficient receiving-end protection.

**RST (Main Controller → Expansion)**

| Segment | Component | Location |
|---------|-----------|----------|
| Source protection (as built) | 47Ω series resistor (R15) | Ctrl Module PCB, between Teensy 4.1 pin 2 and the IDC connectors |
| Receiver pull-up (designed, Rev A) | 10kΩ to 3.3V (R17) | Expansion Main Board, between the RJ45 and the RC filter input |
| Receiver RC filter (designed, Rev A) | 100Ω series (R18) + 100nF to GND (C12) | Expansion Main Board, between pull-up node and Teensy 4.1 RST pin |

Signal path: Ctrl Module RST source → 47Ω → 50-pin IDC → RJ45 → Cat6 cable → RJ45 → 10kΩ pull-up → 100Ω → Teensy 4.1 RST pin (100nF to GND at RST pin).

The RC filter (τ = 10µs) rejects transients shorter than ~50µs while passing legitimate reset pulses. A 10kΩ pull-up (rather than 4.7kΩ) is used on RST to keep the RST pin firmly high during normal operation while still allowing the source to drive it low cleanly through the 47Ω source resistor. RST is the same global line that restarts the 7" display drivers (§9.3), so the master's 10 ms reset pulse also reaches the expansion unit. The master drives it open drain (low, then released, never high), so the line idles high on the receivers' pull-ups.

**Signal Protection Summary**

| Signal | Direction | Ctrl Module (as built) | Expansion Main Board (Rev A, designed) |
|--------|-----------|------------------------|-----------------------------------|
| SDA_EXT / SCL_EXT | Bidirectional | LTC4311 + pull-ups to 3.3V | ESD clamp only (D2) |
| EXT_INT_1 | Expansion → Main | 47Ω series + 4.7kΩ pull-up to 3.3V (receiver) | 47Ω series R19 (source), ESD clamp D3 |
| EXT_INT_2 | Main → Expansion | 47Ω series (R29, source) | 4.7kΩ pull-up R16 (receiver), ESD clamp D3 |
| RST | Main → Expansion | 47Ω series (source) | 10kΩ pull-up R17 + 100Ω R18 + 100nF C12 RC filter (receiver), ESD clamp D3 |

**USB Signal Path**

The expansion USB-C port (§7.7) is a downstream port of the Ctrl Module's Hub 2, and a hub port starts a fresh USB 2.0 cable budget (5 m to the device). The run from Hub 2 Port 4 to the expansion's Teensy is about 2 m: the lead of the rear-panel Adafruit 4218 from USBC2 to its socket (§10.3), the external cable (1 m maximum) and the expansion's internal lead. No signal conditioner is fitted. The leads inside the enclosures are kept short, and the expansion's is to be shielded USB cable with the D+ / D− pair twisted and the shield grounded at the panel mount, because the connector junctions, not the length, are the risk. The link is bench-checked at High Speed with the real cables; if it is marginal, the expansion Teensy can be forced to Full Speed (12 Mbit/s) in firmware, which is ample for its Simpit link (Expansion Module Spec E-26).

### 8.5 Master Pin Map

The master's Teensy 4.1 pins, from `Software/KCMk1_Master/config.h` and `Master_Firmware_Design.md` Appendix A. The module column is the default INT map the firmware uses on a first boot; the master then learns the actual line of each module (§8.2).

| Line | Teensy pin | Panel | Slot / source | Default module |
|------|-----------|-------|---------------|----------------|
| INT_1 | 9 | A2 | Panel Hub P1 | Action Control 0x22 |
| INT_2 | 10 | A2 | Panel Hub P2 | Sys Info Display 0x14 |
| INT_3 | 25 | A2 | Panel Hub P3 | Throttle 0x2C |
| INT_4 | 26 | A2 | Panel Hub P4 | UI Control 0x20 |
| INT_5 | 27 | A2 | Panel Hub P5 | — |
| INT_6 | 28 | A2 | Panel Hub P6 | GPWS 0x2A |
| INT_7 | 29 | A2 | Panel Hub P7 | Translation 0x29 |
| INT_8 | 30 | A2 | Panel Hub P8 | Function Control 0x21 |
| INT_SAFE | 31 | A2 | Panel Hub safe-switch terminal | ABORT |
| INT_9 | 4 | A1 | Info Display 1 P2 | Annunciator 0x10 |
| INT_10 | 5 | A1 | Info Display 1 P3 | — |
| INT_11 | 6 | A1 | Info Display 1 P4 | — |
| INT_12 | 7 | A1 | Info Display 1 itself | Info Display 1 0x12 |
| INT_SAFE2 | 8 | A1 | Info Display 1 safe-switch terminal | Unused |
| B_INT_1 | 23 | B2 | Panel Hub P1 | — |
| B_INT_2 | 22 | B2 | Panel Hub P2 | Pre-Warp 0x2B |
| B_INT_3 | 21 | B2 | Panel Hub P3 | Time Control 0x25 |
| B_INT_4 | 20 | B2 | Panel Hub P4 | Vehicle Control 0x24 |
| B_INT_5 | 15 | B2 | Panel Hub P5 | — |
| B_INT_6 | 14 | B2 | Panel Hub P6 | Stability Control 0x23 |
| B_INT_7 | 41 | B2 | Panel Hub P7 | AUX CTRL 0x26 |
| B_INT_8 | 40 | B2 | Panel Hub P8 | Rotation 0x28 |
| B_INT_SAFE | 35 | B2 | Panel Hub safe-switch terminal | STAGE |
| B_INT_9 | 39 | B1 | Resource Display P2 | Info Display 2 0x13 |
| B_INT_10 | 38 | B1 | Resource Display P3 | — |
| B_INT_11 | 37 | B1 | Resource Display P4 | Dual Encoder 0x2D |
| B_INT_12 | 36 | B1 | Resource Display itself | Resource Display 0x11 |
| B_INT_SAFE2 | 34 | B1 | Resource Display safe-switch terminal | Unused |

| Teensy pin | Signal |
|-----------|--------|
| 2 | RST out to the 7" display drivers: open drain: the master pulls it low for 10 ms at start-up and on MSTR RST and releases it (pin to input), never driving it high; the 7" drivers hold it high with `INPUT_PULLUP` and, on the pulse, restart their I2C target and redraw without rebooting (master v0.11.0) |
| 18 / 19 | `Wire` SDA / SCL (BUS) |
| 17 / 16 | `Wire1` SDA / SCL (EXT) — reserved |
| 33 / 32 | EXT_INT_1 in / EXT_INT_2 out — reserved (the firmware leaves both as inputs) |
| 0, 1, 3, 11, 12, 13, 24 | Not connected |

---

## 9. Interboard Connector Pinout

### 9.1 Overview

A 50-pin 2×25 IDC connector bridges between the Ctrl Module (CN2) and the Ctrl Module Extension (CN1); both ends have the same pinout. It carries 12V power for the B1, B2, and C panel groups; the internal I2C bus; a separate external I2C bus; 12 individual interrupt lines for B-panel modules; two special safe-switch interrupts; two external interrupts; a global reset signal; and the fan PWM signal.

### 9.2 Pinout Table

Pinout from the V2.0 schematics (KC-01-1701 CN2 and KC-01-1711 CN1, which agree). It replaces the v1.x table, which had pins 5–24 in a different order.

| Pin (Left) | Signal (Left) | Signal (Right) | Pin (Right) |
|:----------:|:-------------:|:--------------:|:-----------:|
| 1  | FAN_PWM      | GND          | 2  |
| 3  | GND          | GND          | 4  |
| 5  | EXT_INT_1    | EXT_INT_2    | 6  |
| 7  | B_INT_SAFE   | B_INT_SAFE2  | 8  |
| 9  | B_INT_11     | B_INT_12     | 10 |
| 11 | B_INT_9      | B_INT_10     | 12 |
| 13 | B_INT_7      | B_INT_8      | 14 |
| 15 | B_INT_5      | B_INT_6      | 16 |
| 17 | B_INT_3      | B_INT_4      | 18 |
| 19 | B_INT_1      | B_INT_2      | 20 |
| 21 | GND          | GND          | 22 |
| 23 | SDA_EXT      | SCL_EXT      | 24 |
| 25 | RST          | GND          | 26 |
| 27 | SDA_BUS      | SCL_BUS      | 28 |
| 29 | GND          | GND          | 30 |
| 31 | GND          | GND          | 32 |
| 33 | GND          | GND          | 34 |
| 35 | GND          | GND          | 36 |
| 37 | GND          | GND          | 38 |
| 39 | V_12         | V_12         | 40 |
| 41 | V_12         | V_12         | 42 |
| 43 | V_12         | V_12         | 44 |
| 45 | V_12         | V_12         | 46 |
| 47 | V_12         | V_12         | 48 |
| 49 | V_12         | V_12         | 50 |

### 9.3 Signal Descriptions

| Signal | Type | Description |
|--------|------|-------------|
| V_12 | Power | 12V main bus — 12 pins (39–50), supports full system load |
| GND | Power | Ground return — 16 pins total distributed throughout connector |
| SDA_BUS / SCL_BUS | I2C | Main internal I2C bus — connects to LTC4311 accelerated bus on Ctrl Module |
| SDA_EXT / SCL_EXT | I2C | Separate external I2C bus — routed by the Extension to the expansion terminal (§10) |
| RST | Signal | Global reset — active low, open drain from the master. Restarts the I2C targets of the 7" display drivers on B1 (through Extension CN5) and goes to the expansion terminal. Not used by ATtiny816 modules or the 2" display driver |
| B_INT_1 to B_INT_12 | Interrupt | Individual active-low interrupt lines: B_INT_1–8 to the B2 Panel Hub (Extension CN4), B_INT_9–12 to the B1 hub display (Extension CN5) |
| B_INT_SAFE / B_INT_SAFE2 | Interrupt | Active-high safe-switch lines (§8.2) — B_INT_SAFE to B2 (STAGE), B_INT_SAFE2 to B1 (unused) |
| EXT_INT_1 / EXT_INT_2 | Interrupt | External interrupt lines — used by the expansion unit interface (§10). Signal protection architecture defined in §8.4 |
| FAN_PWM | PWM | Fan speed control PWM signal — driven by EMC2101 on Ctrl Module, to the Extension fan header CN3 |

> **Note:** RST on pin 25 has a dedicated GND return on pin 26 — keep these routed together to minimize noise on the reset line. RST signal protection architecture defined in §8.4.

> **Note:** GND on pin 2 adjacent to FAN_PWM on pin 1 provides a clean local return for the PWM signal.

---

## 10. External Expansion Interface

The expansion unit connects to the main controller through two panel-mounted connectors on each enclosure: an RJ45 for power and signals over a Cat6 cable, and a USB-C panel mount for USB 2.0 data (owner, 2026-12-06; `Preorder_Review.md` 13). Signal protection and conditioning for every signal crossing this interface is in §8.4. The expansion unit is a planned design (`Expansion_Module_Spec.md`); its Expansion Main Board (KC-01-2702 Rev A) has the matching RJ45 jack CN1 but is not built. On the main controller the RJ45 coupler and the expansion USB-C are fitted on the enclosure but unused until the expansion is built; the Ctrl Module Extension's RJ45 jack CN2 (board V2.1, KC-01-1712 Rev B) is built.

### 10.1 Overview

| Connector | Purpose | Cable |
|-----------|---------|-------|
| RJ45 panel coupler (main enclosure: PENGLIN PL173, in the back panel's former GX16 hole) | 12 V power, I2C, interrupts, reset | Shielded Cat6 patch cord, 1 m, straight through |
| USB-C panel mount (main enclosure: Adafruit 4218) | USB 2.0 High Speed data | USB-C to USB-C, 3ft (1m) |

Both connectors are fitted on the main enclosure's back panel and stay unused until the expansion unit is built. Inside, a short shielded Cat6 patch cord runs from the PL173 to the Extension's CN2; the 4218 has its own lead and plug into USBC2 (§10.3). No harness is hand-wired.

### 10.2 RJ45 Link (replaces the GX16-10)

| Parameter | Value |
|-----------|-------|
| Panel connector, main enclosure | PENGLIN PL173: round Cat6A jack-to-jack coupler with a Ø28 mm front flange, in a Ø22.7 mm back-panel hole (thread not stated by the maker; if it does not pass, file the hole's flats from 21.2 to about 22.3–22.4 mm apart; the flange hides it) |
| Board connector, main side | CN2 on the Ctrl Module Extension: Ckmtw R-RJ45R08P-C000 (C386757), 8P8C right-angle, shielded, no magnetics, 1.5 A / 125 V AC per contact |
| Fuse | F1 on the Extension, MF-MSMF150/24X-2 (1.5 A hold, 3 A trip), V_12 to the jack's 12 V pin (V_12_EXP) |
| ESD | D1, D2 on the Extension, TPD4E05U06DQAR clamps on the five signals |
| Cable | Shielded Cat6, straight through (T568A or T568B, the same at both ends), pure copper (not copper-clad aluminium) |
| Shield | Jack shell to GND at both ends (expansion: CN1 shell pins 13, 14 to GND, KC-01-2702 Rev A) |
| Expansion side | CN1 on the Expansion Main Board (KC-01-2702 Rev A): the same jack and pinout, shell to GND, ESD clamps D2, D3, input fuse F1 and reverse diode D1 (`Expansion_Module_Spec.md` §3.1) |

**Pin Assignment (both ends, straight through):**

| Pin | Pair | Signal | Direction | Notes |
|-----|------|--------|-----------|-------|
| 1 | 1/2 | SDA_EXT | Bidirectional | I2C data — LTC4311 + pull-ups on Ctrl Module only (§8.4); twisted with GND |
| 2 | 1/2 | GND | — | SDA return; also power return |
| 3 | 3/6 | SCL_EXT | Bidirectional | I2C clock — LTC4311 + pull-ups on Ctrl Module only (§8.4); twisted with RST, a driven, mostly static line |
| 4 | 4/5 | V_12_EXP | Main → Expansion | 12 V through F1 (1.5 A hold); one 24 AWG conductor, about 0.1 V drop at 0.55 A over 1.6 m |
| 5 | 4/5 | GND | — | Power return, twisted with the 12 V |
| 6 | 3/6 | RST | Main → Expansion | Active-low — 47Ω series (R15) at Ctrl Module; 10kΩ pull-up + RC filter at expansion end (§8.4) |
| 7 | 7/8 | EXT_INT_1 | Expansion → Main | Active-low — 47Ω series at expansion end; 47Ω series + 4.7kΩ pull-up at Ctrl Module (§8.4) |
| 8 | 7/8 | EXT_INT_2 | Main → Expansion | Active-low — 47Ω series (R29) at Ctrl Module; 4.7kΩ pull-up at expansion end (§8.4) |

> **Note:** The expansion's load is about 0.38 A typical, 0.55 A peak with its key lights capped and 0.88 A uncapped at 12 V (Power Budget v1.6), against 1.5 A per RJ45 contact. 12 V and its ground share a pair, so if the cable is plugged into a network port by mistake the port's transformer shorts them and F1 trips; with 12 V on separate pairs it could reach a signal line instead. Label the port.

> **Note:** All signal protection components are on the board PCBs, not in the cable. The Extension's unfitted test header H1 brings out the link: 1 GND, 2 SCL_EXT, 3 SDA_EXT, 4 EXT_INT_2, 5 EXT_INT_1, 6 RST, 7 GND, 8 V_12_EXP.

### 10.3 USB-C Panel Mount Connector

A USB-C panel mount on each enclosure panel carries USB 2.0 High Speed data from Hub 2 Port 4 on the main controller to the expansion unit's Teensy 4.1. A standard USB-C cable connects the two panel mounts.

On the main enclosure the panel mount is an Adafruit 4218, a USB-C round panel-mount extension (KC-01-1000 item 13): the USB-C socket is on the back panel, and the 4218's own lead ends inside in a USB-C plug that goes into the Ctrl Module's USBC2 (§7.7). There is no separate internal cable. The second 4218 on the back panel is the host connection, into USBC1 (§7.4). The expansion enclosure's panel mount is not chosen yet (`Expansion_Module_Spec.md` §3.2, E-27).

| Parameter | Value |
|-----------|-------|
| Connector, main enclosure | Adafruit 4218: socket on the panel, plug on its own lead into USBC2 |
| Connector, expansion enclosure | Not chosen yet: a USB-C socket whose lead ends in a Micro-USB plug for the expansion Teensy (Expansion Module Spec E-27) |
| Cable | Standard USB-C to USB-C, 3ft (1m) maximum |
| Signal conditioning | None: about 2 m from the hub port, well inside USB 2.0's 5 m (§8.4) |
| VBUS | Carries no power: not connected at USBC2 (§7.7); the expansion is powered by the RJ45 link's V_12_EXP (§10.2) |

> **Note:** Adafruit's wire list for the 4218 does not show the socket's second USB 2 data pair. Check the link with the external cable's plug both ways round (§15; Expansion Module Spec E-26). Neither side has a signal conditioner (§8.4).

### 10.4 Internal Wiring

No hand-wired harness remains on the main side: the link and USB both run in standard cables.

| Segment | From | To | Cable |
|---------|------|----|-------|
| Main controller link | PENGLIN PL173 coupler (back panel) | RJ45 CN2 on the Ctrl Module Extension | Short shielded Cat6 patch cord, straight through |
| Main USB-C | Adafruit 4218 socket (main enclosure) | USBC2 on Ctrl Module (§7.7) | The 4218's own lead and USB-C plug; no separate cable |
| Expansion link | Adafruit 4215 RJ45 round panel mount (expansion enclosure's Back, hole C) | RJ45 CN1 on the Expansion Main Board (KC-01-2702 Rev A) | The 4215's own 30 cm lead and RJ45 plug; no patch cord (owner, 2026-12-25) |
| Expansion USB-C | Adafruit 4218 USB-C panel mount (expansion enclosure's Back, hole D) | Expansion Teensy 4.1 Micro-USB (Expansion Main Board) | The 4218's own lead and USB-C plug, through a USB-C socket to Micro-USB plug adapter (KUXIYAN 757818460778, Amazon B07VBV1PY5) |

> **Note:** The GX16-10 link and its two 10-way terminal blocks (Extension CN2 V2.0; Expansion Main Board CN1 up to KC-01-2702 Rev -) are superseded by the RJ45 at both ends (Extension Rev B, Expansion Main Board Rev A).

---

## 11. Panel 34-Pin IDC Connector

### 11.1 Overview

A 34-pin 2×17 IDC connector bridges between the Ctrl Module / Ctrl Module Extension and each panel's hub: the Panel Hub on A2 and B2, and the hub 7" TFT Display Driver on A1 and B1. It carries 12V power for the individual modules; the internal I2C bus; individual interrupt lines; one special safe-switch line; and a global reset signal. All four panel connectors share one pinout; a display-panel connector carries only four of the eight interrupt lines.

| Connector | Panel | Hub |
|-----------|-------|-----|
| Ctrl Module CN3 | A2 | Panel Hub CN1 |
| Ctrl Module CN4 | A1 | Info Display 1 (7" driver) CN1 |
| Extension CN4 | B2 | Panel Hub CN1 |
| Extension CN5 | B1 | Resource Display (7" driver) CN1 |

### 11.2 Pinout Table

| Pin (Left) | Signal (Left) | Signal (Right) | Pin (Right) |
|:----------:|:-------------:|:--------------:|:-----------:|
| 1  | V_12         | V_12         | 2  |
| 3  | V_12         | V_12         | 4  |
| 5  | V_12         | V_12         | 6  |
| 7  | V_12         | V_12         | 8  |
| 9  | GND          | GND          | 10 |
| 11 | GND          | GND          | 12 |
| 13 | GND          | GND          | 14 |
| 15 | GND          | GND          | 16 |
| 17 | SDA_BUS      | SCL_BUS      | 18 |
| 19 | RST          | GND          | 20 |
| 21 | INT_1        | INT_2        | 22 |
| 23 | INT_3        | INT_4        | 24 |
| 25 | INT_5        | INT_6        | 26 |
| 27 | INT_7        | INT_8        | 28 |
| 29 | INT_SAFE     | GND          | 30 |
| 31 | GND          | GND          | 32 |
| 33 | GND          | GND          | 34 |

### 11.3 Signal Descriptions

| Signal | Type | Description |
|--------|------|-------------|
| V_12 | Power | 12V main bus — 8 pins (1–8), supports full panel load |
| GND | Power | Ground return — 14 pins total distributed throughout connector |
| SDA_BUS / SCL_BUS | I2C | Main internal I2C bus — connects to Ctrl Module |
| RST | Signal | Global reset — active low (ATtiny816 modules: no-connect — RST used for the 7" display drivers only) |
| INT_1 to INT_8 | Interrupt | Individual active-low interrupt lines for each panel module (display connector: pins 21–24 only; 25–28 not connected) |
| INT_SAFE | Interrupt | Active-high safe-switch line from the hub's safe-switch terminal (§8.2) — separate from general INT group |

### 11.4 Line Mapping

| Panel connector | Pins 21–24 | Pins 25–28 | Pin 29 |
|-----------------|------------|------------|--------|
| A2 (Ctrl CN3) | INT_1–4 | INT_5–8 | INT_SAFE |
| A1 (Ctrl CN4) | INT_9–12 | — | INT_SAFE2 |
| B2 (Ext CN4) | B_INT_1–4 | B_INT_5–8 | B_INT_SAFE |
| B1 (Ext CN5) | B_INT_9–12 | — | B_INT_SAFE2 |

On a Panel Hub, pins 21–28 go to slots P1–P8 in order. On a hub display driver, pins 21–23 go to its slots P2, P3 and P4, and pin 24 is the driver's own interrupt. So on A1, INT_12 is Info Display 1 itself and INT_9–INT_11 are its slots; on B1, B_INT_12 is the Resource Display and B_INT_9–B_INT_11 its slots.

---

## 12. Module 16-Pin IDC Connector

### 12.1 Overview

Each IO or Display module connects to a slot on its panel's hub via a 16-pin 2×8 IDC connector (P1 on the module). It carries 12V power for the modules; the internal I2C bus; module interrupt; a global reset signal; and a 3.3V input from the hub board to support level shifting (to allow modules to not have a 3.3V line if not otherwise required). Pin 16 is not connected on any hub.

### 12.2 Pinout Table

| Pin (Left) | Signal (Left) | Signal (Right) | Pin (Right) |
|:----------:|:-------------:|:--------------:|:-----------:|
| 1  | V_IN (12V)   | V_IN (12V)   | 2  |
| 3  | V_IN (12V)   | V_IN (12V)   | 4  |
| 5  | GND          | GND          | 6  |
| 7  | GND          | GND          | 8  |
| 9  | V_3P3        | GND          | 10 |
| 11 | SDA_BUS      | SCL_BUS      | 12 |
| 13 | INT          | RST          | 14 |
| 15 | GND          | NC           | 16 |

### 12.3 Signal Descriptions

| Signal | Type | Description |
|--------|------|-------------|
| V_IN | Power | 12V main bus |
| GND | Power | Ground return |
| V_3P3 | Power | 3.3V input from hub board — supports level shifting on modules that require it. Not connected on the 2" display driver |
| SDA_BUS / SCL_BUS | I2C | Main internal I2C bus — connects to Ctrl Module |
| RST | Signal | Global reset — active low, open drain from the master. Used by the 7" display drivers (pin 1, `INPUT_PULLUP`; on a low pulse the driver firmware restarts its I2C target and redraws, without rebooting); no-connect on ATtiny816 modules (reset via CMD_RESET over I2C) and on the 2" display driver. Optional per module class — see §13.1 |
| INT | Interrupt | Individual active-low interrupt line for this module |
| NC (pin 16) | — | Not connected on any hub (Panel Hub or hub display driver). The v1.x design put INT_SAFE here; safe switches now wire to the hub's own safe-switch terminal (§5.2, §8.2). The V2.0 Dual Encoder drove this pin from a safe-switch terminal; V2.1 has no terminal |

> **Note:** The "*Safe Switch Connection" notes beside slot P1 on the Panel Hub schematic and slot P2 on the 7" display driver schematic are left over from the v1.x design. No slot carries a safe-switch signal.

---

## 13. Module Conformance Requirements

This section defines the minimum hardware and firmware requirements for any module board to be a conformant member of the KCMk1 system. A conformant module can be connected to any panel hub slot, addressed by the master controller, and commanded via the KCMk1 I2C Protocol Specification without special-casing.

### 13.1 Hardware Requirements

**Connector**
The module must implement the 16-pin 2×8 IDC connector with the pinout defined in Section 12. All power, ground, I2C, interrupt, and reset signals must be connected as specified. Pin 16 is not connected on any hub, so a module must not rely on it: a module that needs a safe switch cannot get one through its slot, and a panel safe switch is wired to the hub's safe-switch terminal instead. RST is required on the 7" display drivers and no-connect on ATtiny816 modules and the 2" display driver (see "Hardware Reset" below).

**Power**
The module must accept 12V on V_IN and provide its own local regulation. The standard power architecture is:
- MPM3610 DC-DC converter: 12V → 5V (module logic and NeoPixel supply; on display drivers, also the display panel VDD)
- AP2112K LDO: 5V → 3.3V (if 3.3V logic is required locally)

Modules must not draw power from the V_3P3 pin on the IDC connector for primary logic supply — that pin is provided for level shifting support only.

On the 7" display drivers (KC-01-1911 / 1912), each driver sources its full 5V load (display panel ~480/520 mA + Teensy 4.1 ~100/120 mA + local 3.3V logic, about 660 mA typical / 760 mA peak) from one MPM3610 (1.2 A rated). Without audio that leaves about 440 mA (37%) peak headroom, which holds on Info Display 1, Info Display 2 and the Resource Display (no speakers). The Annunciator also drives its two speakers from the same rail (PAM8302A on 5V, DFPlayer on the 3.3V AP2112K): at full volume about 1.76 A against the 1.2 A rating (estimate), so its audio volume must be capped, to about 1.0 A on 5V (Power Budget v1.4 §4; bench check §15). The display panel VDD is on the 5V rail; VDDIO operates at 3.3V. Do not power the panel from 3.3V.

**Interrupt Line**
The INT signal is an active-low, push-pull digital output driven by the module microcontroller. INT idles HIGH and is driven LOW to assert. Each module's INT line is dedicated to its own controller GPIO — there is no wired-OR bus interrupt. No pull-up resistor is fitted at the controller or the module; the push-pull output defines both levels.

Level handling depends on the module's logic-voltage domain:

- **5V modules (ATtiny816):** the 5V push-pull output is level-shifted to a 3.3V-compatible signal on INT_BUS by a passive divider on the module board:
  - 10kΩ in series from the microcontroller output to the INT_BUS node
  - 20kΩ from INT_BUS to GND
  - The divider gives two thirds of the microcontroller's VDD on INT_BUS when the output is HIGH (idle) and 0V when LOW (asserted): about 3.3V from a 5V VDD, about 3.1V where VDD comes through a Schottky diode (about 4.7V).
  - On the current boards INT is PA1, except PC0 on the 7-Segment Display Module and PA5 on the Throttle Module; the divider designators per board are in §8.2.
- **3.3V display drivers (Teensy 4.1 7" driver KC-01-1912; XIAO RP2350 2" driver KC-01-1902):** the microcontroller drives INT_BUS directly at 3.3V push-pull. No divider is fitted — the output is already in the 3.3V domain.

In both cases INT_BUS connects to the IDC INT pin (§12, pin 13). The signaling polarity (active-low, driven low to assert) is identical across module classes; only the level-conversion hardware differs.

**Hardware Reset (RST)**
RST (§12, pin 14; §11, pin 19; §9, pin 25) is an active-low global reset line, optional and module-class-specific:

- **7" display drivers (KC-01-1912):** RST is connected, to Teensy pin 1, read with `INPUT_PULLUP`. The master pulls RST low for 10 ms on its pin 2 at start-up and on MSTR RST, then releases it by making the pin an input: the line is open drain and the master never drives it high, so the drivers' pull-ups hold it high. A driver that sees a low pulse of 2 ms or more restarts its I2C target as at power-on and resets its display state as for DISPLAY_RESET; it does not reboot, so its Simpit link stays up (Annunciator 3.11.0, Info Display 1.20.0, Resource Display 3.16.0, KerbalDisplayCommon 3.12.0; master v0.11.0). The drivers' AUDIO_BUSY input (pin 11) also has `INPUT_PULLUP`. For boards fed RST over the external interface, receiving-end protection (10kΩ pull-up + 100Ω series + 100nF to GND) applies per §8.4.
- **2" display driver (KC-01-1902):** RST is not connected; the master cannot hard-reset the Sys Info Display.
- **ATtiny816 modules:** RST is no-connect. Reset for these modules is via CMD_RESET over I2C only.

A module is conformant whether or not it implements RST.

**I2C**
The module must operate as an I2C target at 400kHz (Fast Mode). The I2C address must be assigned from the range 0x20–0x2D (0x2E is retired; I2C Protocol Specification §2) and must not conflict with any address in the device map (Section 8.3). The module must not put pull-up resistors on the 3.3V bus side (SDA_BUS / SCL_BUS) — those pull-ups, and the LTC4311, are on the Ctrl Module. A module with a level shifter may have pull-ups on its own side of the shifter, to its logic supply, at 47kΩ or more: the PCA9306 is a pass switch, so whatever pulls SDA_BUS low also sinks every module's pull-up. The ATtiny816 modules have 47kΩ on the PCA9306's 5V side, sized so that with every module position filled (22) the sink stays near 3 mA (§8.1). (Note: display drivers may carry local pull-ups on a separate software-I2C touch bus to their on-board touch controller; that bus is independent of the KBC SDA_BUS/SCL_BUS and is not subject to this rule.)

### 13.2 Firmware Requirements

All conformant modules must implement the following regardless of module type.

**Identity Response**
The module must respond to `CMD_GET_IDENTITY` (0x01) with an 8-byte identity packet (I2C spec §6, v2.22):

```
Byte 0:  Module Type ID  — unique value from the KCMk1 module registry
Byte 1:  Library version major
Byte 2:  Library version minor
Byte 3:  Capability flags  — KMC_CAP_* bitmask (0x00 if no optional capabilities)
Byte 4:  Library version patch
Byte 5:  Sketch version major
Byte 6:  Sketch version minor
Byte 7:  Sketch version patch
```

Each version is a full X.Y.Z from its firmware's version constants. A library-based module reports its library's version at bytes 1, 2 and 4 and the module sketch's own version (`SKETCH_VERSION_*`, passed to the library in `setup()`) at bytes 5–7, so a change to the sketch alone can be seen from the bus. A standalone sketch with no library reports its own version in both places. Firmware before spec v2.22 sent bytes 0–3 only, and a 5-byte form had no sketch version; a controller accepts both and treats what is missing (or reads 0xFF) as unknown.

**Universal Packet Header**
Every response packet sent by the module must begin with the 3-byte universal header:

```
Byte 0:  Status byte  — lifecycle state (bits 1:0), fault flag (bit 2), data changed (bit 3)
Byte 1:  Module Type ID
Byte 2:  Transaction counter — uint8, increments on every INT assertion, wraps 255→0
```

Module-specific payload follows immediately after the header. The controller always reads header + payload as a single transaction.

**Lifecycle State Machine**
The module must implement the full four-state lifecycle:

| State | Value | Entry Condition | Behavior |
|-------|-------|----------------|---------|
| BOOT_READY | 0x03 | Power-on | Assert INT immediately. Hold until master reads and sends CMD_DISABLE |
| DISABLED | 0x02 | CMD_DISABLE received | All outputs off. Inputs suppressed. State reset to defaults |
| ACTIVE | 0x00 | CMD_ENABLE received | Normal operation. Inputs processed. Outputs driven |
| SLEEPING | 0x01 | CMD_SLEEP received | State frozen exactly as-is. No visual change. INT suppressed |

**Base Command Set**
The module must handle all base commands:

| Command | Value | Required Behavior |
|---------|-------|------------------|
| `CMD_GET_IDENTITY` | 0x01 | Return 8-byte identity packet |
| `CMD_SET_LED_STATE` | 0x02 | Apply nibble-packed LED state to outputs |
| `CMD_SET_BRIGHTNESS` | 0x03 | Set ENABLED state backlight brightness |
| `CMD_BULB_TEST` | 0x04 | 0x01: all outputs white/on (RGB pixels at the firmware cap, `KMC_RGB_MAX_BRIGHTNESS` 96/255, from KerbalModuleCommon 1.10.0). 0x00: stop. Fires in any lifecycle state |
| `CMD_SLEEP` | 0x05 | Transition to SLEEPING — freeze state, suppress INT |
| `CMD_WAKE` | 0x06 | Transition to ACTIVE — resume, send current state packet |
| `CMD_RESET` | 0x07 | Reset outputs and state to defaults, remain ACTIVE |
| `CMD_ACK_FAULT` | 0x08 | Clear fault flag in status byte |
| `CMD_ENABLE` | 0x09 | Transition to ACTIVE |
| `CMD_DISABLE` | 0x0A | Transition to DISABLED |

Unrecognised command bytes must be silently ignored — no error response, no state change.

**INT Assertion**
The module must assert INT (drive the output LOW) when it has a state change ready for the master to read. INT must be deasserted (output HIGH) when the master completes the read transaction. The transaction counter must increment on every INT assertion.

INT must not be asserted while the module is in SLEEPING or DISABLED state, except for the initial BOOT_READY assertion at power-on.

### 13.3 Optional Capabilities

Optional capabilities are declared in the capability flags byte of the identity response. The master uses these flags to determine what additional data is present in the response payload.

| Flag | Value | Capability | Additional Payload |
|------|-------|------------|-------------------|
| `KMC_CAP_EXTENDED_STATES` | 0x01 | Supports WARNING/ALERT/ARMED/PARTIAL_DEPLOY LED states | None — affects CMD_SET_LED_STATE interpretation |
| `KMC_CAP_FAULT` | 0x02 | Can report hardware faults | Fault flag set in status byte; cleared by CMD_ACK_FAULT |
| `KMC_CAP_ENCODERS` | 0x04 | Encoder delta present in response | Encoder delta bytes in payload |
| `KMC_CAP_JOYSTICK` | 0x08 | Analog joystick axes present | Axis value bytes in payload |
| `KMC_CAP_DISPLAY` | 0x10 | 7-segment display and encoder present | Value bytes in payload; accepts CMD_SET_VALUE (0x0D) |
| `KMC_CAP_MOTORIZED` | 0x20 | Motorized position control | Accepts CMD_SET_THROTTLE (0x0B), CMD_SET_PRECISION (0x0C) |

Capability flags not listed above are reserved and must be set to 0.

### 13.4 Conformance Summary

| Requirement | Mandatory | Reference |
|-------------|-----------|---------|
| 16-pin IDC connector per Section 12 pinout; nothing on pin 16 | Yes | §12 |
| 12V input, local MPM3610 + AP2112K regulation | Yes | §6.3 |
| Active-low push-pull INT; 5V modules add a 10kΩ / 20kΩ divider, 3.3V display drivers drive direct | Yes | §8.2, §13.1 |
| Hardware RST line (7" display drivers) / no-connect (ATtiny816, 2" display driver) | If 7" driver | §13.1 |
| I2C target at 400kHz, address 0x20–0x2D; no pull-ups on SDA_BUS / SCL_BUS, module-side pull-ups behind a level shifter 47kΩ or more | Yes | §8.1, §8.3, §13.1 |
| CMD_GET_IDENTITY response | Yes | §13.2 |
| 3-byte universal header on all response packets | Yes | §13.2 |
| Full lifecycle state machine (BOOT_READY/DISABLED/ACTIVE/SLEEPING) | Yes | §13.2 |
| All base commands (CMD_ENABLE through CMD_DISABLE) | Yes | §13.2 |
| Transaction counter increment on INT assertion | Yes | §13.2 |
| Capability flags declared accurately in identity response | Yes | §13.3 |
| Optional capability payload per declared flags | If flag set | §13.3 |

---

## 14. Related Documents

| Document | Location | Contents |
|----------|----------|---------|
| Hardware Inventory | `Documents/Developer/Hardware_Inventory.md` | Working source for this document — every board, connector, slot, switch and button label, from the V2.0 schematics, confirmed panel by panel, and kept to the released drawings. Where either document disagrees with the released netlists and BOMs, those files are correct (§1) |
| Master Firmware Design | `Documents/Developer/Master_Firmware_Design.md` | Design of the master firmware `Software/KCMk1_Master`: module bus, INT learning, board services (INA228, EMC2101, display reset), Sys Info Display, pin map (Appendix A) |
| Master firmware configuration | `Software/KCMk1_Master/config.h` | The pins, I2C addresses, sync bytes and timings the master firmware uses |
| I2C Protocol Specification | `Documents/Developer/I2C_Protocol_Specification.md` | v2.24 — packet formats for all module types, addresses, command/response structure, lifecycle state machine, interrupt signalling, hardware reset, display-carrier protocol (including the Sys Info Display, §15.4) |
| Module UI Reference | `Documents/Developer/Module_UI_Reference.md` | v6.9 (v6.0 was rewritten from the inventory alongside revision 2.0) — per-module button assignments, switch groups, CAG table, axis mappings, firmware implementation detail |
| Power Budget | `Documents/Developer/Power_Budget.md` | v1.5 — per-module and per-panel power consumption, supply headroom analysis |
| Ascent Autopilot Interface | `Documents/Developer/Ascent_Autopilot_Interface.md` | Info Display ↔ master byte-level contract for the Simpit ascent autopilot command/status frames |
| Expansion Module Specification | `Documents/Developer/Expansion_Module_Spec.md` | v0.11 (draft) — expansion unit architecture, board topology, GX16 interface, keyboard subsystem, display subsystem, Information Display changes |
| Drawings | `Documents/Drawings/` | Assembly, schematic, PCB, BOM and placement drawings for each board (KC-01-xxx0 to xxx4) |
| KC-01-1912 Pin Assignment | `Software/Displays/libraries/KCMk1_SystemConfig/src/KCMk1_SystemConfig.h` | Authoritative Teensy 4.1 ↔ LT7683 (RA8876-compatible) 7" display-driver pin map (`KCM_TFT_*`, touch, audio, I2C bus defines) |
| Library READMEs | Per library in source tree | KerbalButtonCore, KerbalJoystickCore, Kerbal7SegmentCore, KerbalModuleCommon, KerbalDisplayCommon, KerbalDisplayAudio |

---

## 15. Open Items

Items the sources do not settle. Each needs the owner's decision or a bench check.

| # | Item | Source |
|---|------|--------|
| 1 | ~~**Fan header pin order.**~~ **Closed.** Both fan headers are numbered from the PWM end (1 PWM … 4 GND), the reverse of PC numbering, but the board artwork puts the pins where a PC fan plug expects them: ramp over pins 2–4, PWM outside. A standard fan plugs in correctly (§6.6) | KC-01-1702 CN1, KC-01-1712 CN3 artwork |
| 2 | ~~**Safe-switch terminal pin 1.**~~ **Closed.** The V2.0 Panel Hub left terminal pin 1 (SW_P) off +5V; V2.1 fixes it (§5.2). The 7" TFT Display Driver V2.1 terminal U3 is correct (pin 1 on 5V), and the V2.1 Dual Encoder has no terminal. V_EN (pins 2, 3, 5) is the arming switch's switched +5V node | Panel Hub KC-01-1731 V2.1; KC-01-1911 V2.1 |
| 3 | ~~**50-pin pinout.**~~ **Closed.** §9.2 matches the netlists of both boards pin for pin (Ctrl Module CN2 and Extension CN1, checked 2026-11-25); the v1.x table is superseded | KC-01-1702, KC-01-1712 IPC netlists |
| 4 | ~~**EXT_INT protection.**~~ **Closed.** Control Module Rev E (2026-12-06) adds R29, 47 Ω in series with EXT_INT_2 at the Teensy, matching R15 on RST and R17 on EXT_INT_1 (§8.4) | `Preorder_Review.md` 13.5 |
| 5 | ~~**Expansion harness.**~~ **Closed.** The GX16-10 and its hand-wired harness are replaced by an RJ45 link over Cat6: CN2 on the Extension is an RJ45 jack (KC-01-1712 Rev B) with the pinout of §10.2, so no pins are cross-mapped | `Preorder_Review.md` 13.4, 13.6 |
| 6 | ~~**Dual Encoder safe-switch terminal.** It drives slot pin 16, which no hub connects~~. **Closed:** the V2.1 Dual Encoder has no safe-switch terminal | Inventory §5.8, §6 #12; KC-01-1861 V2.1 |
| 7 | **Sys Info Display power draw** not yet measured, so the system load in §6.1 is still interim | Power Budget v1.5 |
| 8 | ~~**Module Tester (KC-01-9002)** has no drawings.~~ **Closed.** Drawings KC-01-9001 to 9004 Rev A from the owner's export of 2026-12-28; §5.6 updated from them | `Preorder_Review.md` 17 |
| 9 | ~~**7" TFT Display Driver revision.**~~ **Closed.** Schematic and PCB are both V2.1 (Rev B drawings, 2026-11-25); V2.1 wires the DFPlayer BUSY line to the Teensy (pin 11) | KC-01-1911 / 1912 V2.1 |
| 10 | ~~**PCA9306 VREF2/EN pull-up.**~~ **Closed.** The V2.0 ATtiny modules tie the level shifter's VREF2 and EN straight to +5V; TI requires a 200 kΩ pull-up, otherwise the reference FET can drive the slot's V_3P3 and the 3.3 V bus side toward 4.4 V (SCPS113O §8.1.2, §8.1.7, §10). Fixed in V2.1 of every ATtiny816 module: Button, Wide Button, Throttle, Joystick, 7-Segment Display and Dual Encoder (200 kΩ on VREF2/EN, 100 pF on VREF2) | TI PCA9306 datasheet; KC-01-1801 … 1871 V2.1 |
| 11 | **Bench: turn-off hold time.** Measure the hold needed to switch off on the first Ctrl Module. The nominal values give about 3.6 s, but C9 (10 µF X5R 0805) times at 6–10 V, where it keeps only part of its value, so about 2.2–2.6 s is expected. No board change (owner): set §6.2 and the manual to the measured value | `Preorder_Review.md` 1.5, 7.1.3 |
| 12 | **Bench: Q1 gate at turn-off.** Fixed by design, open as a bench check. Control Module Rev E (2026-12-06) adds R28, 1 kΩ in series with C10, so Q2 holds the gate when the button is pressed with the controller on, instead of the 1 µF kick driving VGS to about −21 to −23 V against the ±20 V rating (§6.2). Scope the gate at turn-off on the first board to confirm it (owner, 2026-12-28) | `Preorder_Review.md` 7.1.4, 13.1; manual Table 25-1 row 15 |
| 13 | **Bench: SDA_BUS low level and rise times.** With the modules fitted, check that SDA_BUS stays under 0.4 V low while the master polls. Whatever pulls SDA_BUS low also sinks the bus pull-ups, every module's 47 kΩ pull-up (through its PCA9306) and the internal pull-ups of the Teensys and the XIAO: about 2.9 mA as planned, 3.5 mA with every slot filled (estimate). Scope the far slots: about 5 m of ribbon on SDA_BUS, and the rising edges rely on the LTC4311. If the edges are poor, drop the bus to 100 kHz: build the master with `KCM_I2C_100KHZ` = 1 (`config.h`, master v0.11.0) | `Preorder_Review.md` 1.3, 7.3.4 |
| 14 | **Bench: rear USB-C (Adafruit 4218).** Check USB data with the plug both ways round, on the host socket (USBC1) and the expansion socket (USBC2): the 4218's wire list does not show the second USB 2 pair (§7.4, §10.3) | `Preorder_Review.md` 3.2.1, §4; manual Table 25-1 row 23 |
| 15 | **Bench: input polarity.** There is no reverse-polarity protection on the 12 V input. Before the input jack's leads (Tensility 10-06256) go into DC1, check with a meter that red is +12 V (§6.1) | `Preorder_Review.md` 1.6; manual Table 25-1 row 24 |
| 16 | **Bench: Throttle Module programmed unpowered.** With no D2, the programmer's 5 V back-feeds about 4.3 V onto the 12 V node through the 5 V converter, so the 9 V motor converter U1 may start. Check +12V and +9V with only the programmer connected; if +9V comes up, program the Throttle in its slot with UPDI and GND only | `Preorder_Review.md` 1.10, 7.3.6 |
| 17 | **Bench: Annunciator audio rails.** The Annunciator's 7" driver, the only one with speakers, runs the PAM8302A from 5V and the DFPlayer from 3V3 (the AP2112K, close to the DFPlayer's minimum supply). At full volume the estimate is about 1.76 A on the driver's 1.2 A MPM3610 and about 570 mA through the 600 mA AP2112K; Power Budget v1.4 §4 carries audio as estimates, with a capped-volume line (about 1.0 A on 5V) in the totals. Keep the amplifier trim R10 and the DFPlayer volume capped (the firmware caps the DFPlayer at 8 of 30, `KCM_DFP_VOLUME_MAX`, KerbalDisplayAudio 1.4.0). Measure 5V and 3V3 at full display brightness, with a tone and a DFPlayer clip together at the capped volume | `Preorder_Review.md` 7.3.1; Power Budget v1.4 |
| 18 | **Bench: turn-on inrush.** At turn-on, about 220 µF of converter input capacitance charges through Q1 and VIN dips to about 5–6 V. Check that the latch holds on the first press | `Preorder_Review.md` 7.3.5 |
