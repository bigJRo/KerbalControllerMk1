/**
 * @file        Config.h
 * @version     2.6.0
 * @date        2026-12-05
 * @project     Kerbal Controller Mk1 — Throttle Module
 * @author      J. Rostoker
 * @organization Jeb's Controller Works
 *
 * @brief       Pin definitions, constants, and tunable thresholds
 *              for the Throttle Module standalone sketch.
 *
 * @license     Licensed under the GNU General Public License v3.0 (GPL-3.0)
 *              https://www.gnu.org/licenses/gpl-3.0.html
 */

#pragma once
#include <stdint.h>
#include <limits.h>
#include <KerbalModuleCommon.h>

// ============================================================
//  Module identity
//
//  THR_FIRMWARE_* is the sketch version, MAJOR.MINOR.PATCH: the single
//  source of the version reported in the identity response (I2C spec §6).
//  A standalone sketch has no library, so it reports this version in both
//  places: bytes 1/2/4 (the library version of a library-based module)
//  and bytes 5..7 (the sketch version). Keep the @version headers and
//  README in step with it.
// ============================================================

#define THR_I2C_ADDRESS         0x2C
#define THR_MODULE_TYPE_ID      KMC_TYPE_THROTTLE
#define THR_FIRMWARE_MAJOR      2
#define THR_FIRMWARE_MINOR      6
#define THR_FIRMWARE_PATCH      0

/** @brief Capability flag — motorized position control. */
#define THR_CAP_MOTORIZED       KMC_CAP_MOTORIZED

// ============================================================
//  I2C command bytes — aliases for KMC_CMD_* from KerbalModuleCommon
// ============================================================

#define CMD_GET_IDENTITY        KMC_CMD_GET_IDENTITY
#define CMD_SET_LED_STATE       KMC_CMD_SET_LED_STATE
#define CMD_SET_BRIGHTNESS      KMC_CMD_SET_BRIGHTNESS
#define CMD_BULB_TEST           KMC_CMD_BULB_TEST
#define CMD_SLEEP               KMC_CMD_SLEEP
#define CMD_WAKE                KMC_CMD_WAKE
#define CMD_RESET               KMC_CMD_RESET
#define CMD_ACK_FAULT           KMC_CMD_ACK_FAULT
#define CMD_ENABLE              KMC_CMD_ENABLE
#define CMD_DISABLE             KMC_CMD_DISABLE
#define CMD_SET_THROTTLE        KMC_CMD_SET_THROTTLE
#define CMD_SET_PRECISION       KMC_CMD_SET_PRECISION
#define CMD_SET_LEVER_HOLD      KMC_CMD_SET_LEVER_HOLD

// ============================================================
//  Packet
// ============================================================

/** @brief Universal data-packet header size (status, type ID, tx counter). */
#define THR_HEADER_SIZE         KMC_HEADER_SIZE

/**
 * @brief Data packet size (module → controller), 7 bytes (spec §9.4):
 *   Byte 0:   Status byte   (lifecycle bits 1:0, fault bit 2, data-changed bit 3)
 *   Byte 1:   Module Type ID
 *   Byte 2:   Transaction counter
 *   Byte 3:   Status flags  (bit0=enabled, bit1=precision,
 *                            bit2=pilot touching, bit3=motor moving)
 *   Byte 4:   Button events (bit0=THRTL_100, bit1=THRTL_UP,
 *                            bit2=THRTL_DOWN, bit3=THRTL_00)
 *   Byte 5-6: Throttle value (uint16, big-endian, 0 to INT16_MAX)
 */
#define THR_PACKET_SIZE         7
#define THR_IDENTITY_SIZE       KMC_IDENTITY_SIZE   // 8: type, major, minor, caps, patch, sketch major, minor, patch

// ============================================================
//  Status flag bits
// ============================================================

#define THR_FLAG_ENABLED        (1 << 0)
#define THR_FLAG_PRECISION      (1 << 1)
#define THR_FLAG_TOUCH          (1 << 2)
#define THR_FLAG_MOTOR_MOVING   (1 << 3)

// ============================================================
//  Button bit assignments
// ============================================================

#define THR_BIT_100             0
#define THR_BIT_UP              1
#define THR_BIT_DOWN            2
#define THR_BIT_00              3

// ============================================================
//  Pin assignments — ATtiny816 (U4), KC-01-1871 schematic / KC-01-1872 board (V2.1)
//
//  Verified against the KC-01-1872 Rev E netlist. Note that the
//  five illuminated panel switches share a SINGLE backlight-enable line
//  (LED_ENA, PC3) driven through one 2N3904 per switch (Q1-Q5) — there are no
//  per-button LED outputs. The throttle-enable switch (THRTL_ENA, terminal
//  U5) reaches PB5 with a pull-down on the board but is NOT wired up in the
//  final build, so it has no pin here; the local enable is held active in
//  firmware (see _localEnable in I2C.cpp).
// ============================================================

/** @brief Motor forward direction — binary output to L293DD INPUT1/INPUT3. */
#define THR_PIN_MTR_FWD         PIN_PA7

/** @brief Motor reverse direction — binary output to L293DD INPUT2/INPUT4. */
#define THR_PIN_MTR_REV         PIN_PA6

/** @brief Motor speed — PWM output to L293DD ENABLE1/ENABLE2. */
#define THR_PIN_SPEED           PIN_PC0

/** @brief Throttle 100% button — active high. */
#define THR_PIN_THRTL_100       PIN_PB4

/** @brief Throttle UP button — active high. */
#define THR_PIN_THRTL_UP        PIN_PB3

/** @brief Throttle DOWN button — active high. */
#define THR_PIN_THRTL_DOWN      PIN_PC1

/** @brief Throttle 0% button — active high. */
#define THR_PIN_THRTL_00        PIN_PC2

/**
 * @brief Shared switch-backlight enable — single discrete output via one
 *        2N3904 per switch, all gated together. HIGH lights all five panel
 *        switch backlights; there are no independent per-button LEDs.
 */
#define THR_PIN_LED_ENA         PIN_PC3

/** @brief Capacitive touch sensor output — active high when touched. */
#define THR_PIN_TOUCH_IND       PIN_PA3

/** @brief Potentiometer wiper — analog input. */
#define THR_PIN_WIPER           PIN_PA2

/** @brief Interrupt output — active low. */
#define THR_PIN_INT             PIN_PA5

/** @brief I2C SCL. */
#define THR_PIN_SCL             PIN_PB0

/** @brief I2C SDA. */
#define THR_PIN_SDA             PIN_PB1

// ============================================================
//  ADC / position constants
// ============================================================

/** @brief ADC reading at full closed (0% throttle). */
#define THR_ADC_MIN             0

/** @brief ADC reading at full open (100% throttle). */
#define THR_ADC_MAX             1023

/** @brief Physical center for precision mode anchor. */
#define THR_ADC_CENTER          512

/**
 * @brief Tight arrival deadzone for 0% and 100% targets (ADC counts).
 *        Motor stops when within this range of THRTL_00 or THRTL_100.
 *        Small to ensure true 0 and true 100 are reached.
 */
#define THR_DEADZONE_HARD       8

/**
 * @brief Relaxed arrival deadzone for intermediate targets (ADC counts).
 *        Motor stops when within this range of any non-limit target.
 */
#define THR_DEADZONE_SOFT       20

/**
 * @brief Slowdown zone — motor reduces speed when within this many
 *        ADC counts of the target.
 */
#define THR_SLOWDOWN_ZONE       50

/**
 * @brief Precision mode output range as fraction of INT16_MAX.
 *        10% = ±1638 counts around anchor.
 */
#define THR_PRECISION_RANGE     (INT16_MAX / 10)

// ============================================================
//  Motor PWM speeds (0-255)
// ============================================================

/** @brief Full drive speed — used when outside slowdown zone. */
#define THR_MOTOR_SPEED_FULL    200

/** @brief Slow drive speed — used within slowdown zone. */
#define THR_MOTOR_SPEED_SLOW    80

// ============================================================
//  Timing
// ============================================================

/** @brief Button and wiper poll interval in milliseconds. */
#define THR_POLL_INTERVAL_MS    5

/** @brief Debounce count for button inputs. */
#define THR_DEBOUNCE_COUNT      4

/**
 * @brief Minimum wiper change (ADC counts) to report a new
 *        throttle value. Prevents noise from generating constant
 *        INT assertions when slider is held still.
 */
#define THR_WIPER_CHANGE_MIN    4

/**
 * @brief Longest the motor pushes against a hand, per touch (stall
 *        protection for the L293D and the fader motor). After this the
 *        motor lets go until the hand does, then drives back. Applies to
 *        the lever hold (CMD_SET_LEVER_HOLD) and to DISABLED's resist at 0.
 */
#define THR_PUSH_MAX_MS         500

/**
 * @brief Stall limit (2.6.0; Preorder_Review §5): the longest the motor
 *        drives without the lever getting THR_STALL_PROGRESS counts closer
 *        to its target. Then motorUpdate() stops it and drops the target,
 *        and the same target is not driven again until the lever is
 *        touched or moved, or a different target arrives, so a repeated
 *        command cannot pulse the motor against a stall. Covers what the
 *        touch limit above cannot see: a jammed or end-stopped fader, a
 *        reversed motor, no 9 V motor supply, or a hand the touch sensor
 *        missed. 500 ms matches THR_PUSH_MAX_MS: a free fader crosses its
 *        whole travel well inside it, and even at THR_MOTOR_SPEED_SLOW it
 *        moves many counts in that time.
 */
#define THR_STALL_MS            500

/** @brief Progress (ADC counts) that restarts the stall timer. */
#define THR_STALL_PROGRESS      8

