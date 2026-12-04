/**
 * @file        KCMk1_Joystick_Rotation.ino
 * @version     2.1.0
 * @date        2026-11-26
 * @project     Kerbal Controller Mk1
 * @author      J. Rostoker
 * @organization Jeb's Controller Works
 *
 * @brief       Joystick Rotation module for the Kerbal Controller Mk1.
 *
 *              Provides three-axis rotational input (pitch, roll, yaw)
 *              for Kerbal Space Program vessel control. Reports axis
 *              data as signed INT16 values and button state to the
 *              system controller via I2C.
 *
 *              I2C Address:    0x28
 *              Module Type ID: 0x09 (Joystick Rotation)
 *              Capability:     0x08 (KJC_CAP_JOYSTICK)
 *
 *              Axes:
 *                AXIS1 (PA5) — X axis
 *                AXIS2 (PA6) — Y axis
 *                AXIS3 (PA7) — Z rotation
 *
 *              Buttons:
 *                BTN01 (PC2) — Reset Trim    — GREEN  — NeoPixel
 *                BTN02 (PB3) — Trim Set      — AMBER  — NeoPixel
 *                BTN_JOY(PB5)— Airbrake toggle / Run hold (EVA) — no LED — GPIO
 *
 *              Do not touch the joystick during the first ~80ms
 *              after power-on. Startup calibration reads the center
 *              position on all three axes at boot.
 *
 * @license     Licensed under the GNU General Public License v3.0 (GPL-3.0)
 *              https://www.gnu.org/licenses/gpl-3.0.html
 *
 * @note        Hardware:  KC-01-1831/1832 board V2.1 (ATtiny816)
 *              Library:   KerbalJoystickCore v2.4.0 or later (the identity carries this sketch's version)
 *              IDE settings:
 *                Board:             ATtiny816 (megaTinyCore)
 *                Clock:             10 MHz or higher
 *                tinyNeoPixel Port: Port C
 */

#include <Wire.h>
#include <KerbalJoystickCore.h>

// ============================================================
//  Module identity
// ============================================================

/** @brief I2C address for the Joystick Rotation module. */
#define I2C_ADDRESS     0x28

/** @brief Module type identifier. */
#define MODULE_TYPE_ID  0x09

/** @brief This sketch's own version, MAJOR.MINOR.PATCH: the single source of
 *         the sketch version reported at identity bytes 5..7 (I2C spec §6),
 *         next to the KerbalJoystickCore version at bytes 1/2/4. Keep @version
 *         and the README in step with it. */
#define SKETCH_VERSION_MAJOR  2
#define SKETCH_VERSION_MINOR  1
#define SKETCH_VERSION_PATCH  0

// ============================================================
//  NeoPixel button active colors
//
//  Index 0 = BTN01, Index 1 = BTN02
//  BTN_JOY has no LED — not represented here.
// ============================================================

const RGBColor activeColors[KJC_NEO_COUNT] = {
    KJC_GREEN,   // BTN01 — Reset Trim
    KJC_AMBER,   // BTN02 — Trim Set
};

// ============================================================
//  setup()
// ============================================================

void setup() {
    // Report this sketch's version in the identity, next to the library's.
    kjcSetSketchVersion(SKETCH_VERSION_MAJOR, SKETCH_VERSION_MINOR, SKETCH_VERSION_PATCH);

    // Wire.begin() must be called before kjcBegin()
    Wire.begin(I2C_ADDRESS);

    // Initialise all subsystems.
    // Startup calibration runs here (~80ms).
    // Keep joystick at rest during power-on.
    kjcBegin(MODULE_TYPE_ID, KJC_CAP_JOYSTICK, activeColors);
}

// ============================================================
//  loop()
// ============================================================

void loop() {
    // kjcUpdate() handles all library tasks each iteration:
    //   - Button polling and debounce (immediate INT on change)
    //   - ADC polling with deadzone and change threshold filtering
    //   - Render pending LED changes from I2C commands
    //   - INT pin sync (Option E hybrid strategy)
    kjcUpdate();
}
