/**
 * @file        KerbalModuleCommon.h
 * @version     1.10.0
 * @date        2026-12-05
 * @project     Kerbal Controller Mk1
 * @author      J. Rostoker
 * @organization Jeb's Controller Works
 *
 * @brief       Shared color types, system palette, and LED utilities
 *              for all Kerbal Controller Mk1 target modules.
 *
 *              Single source of truth for the KMC_* color palette.
 *              All module libraries and sketches include this file.
 *
 *              Most modules use NEO_GRB 3-byte pixels; the joystick
 *              module (WS2811) uses NEO_RGB.
 *              Colors are stored as plain RGBColor and passed directly
 *              to setPixelColor(i, r, g, b) — no format conversion needed.
 *
 * @license     Licensed under the GNU General Public License v3.0 (GPL-3.0)
 *              https://www.gnu.org/licenses/gpl-3.0.html
 */

#pragma once
#include <stdint.h>

// ============================================================
//  Color struct
// ============================================================

struct RGBColor {
    uint8_t r;  ///< Red   (0-255)
    uint8_t g;  ///< Green (0-255)
    uint8_t b;  ///< Blue  (0-255)
};

/**
 * @brief Scale a colour by a brightness factor (0 = off, 255 = unchanged).
 *        Used for the ENABLED backlight level (CMD_SET_BRIGHTNESS) by
 *        KerbalButtonCore (KBC_scaleColor) and KerbalJoystickCore
 *        (kjcScaleColor), which call it by this name.
 */
inline RGBColor scaleColor(RGBColor c, uint8_t brightness) {
    return { (uint8_t)((uint16_t)c.r * brightness / 255),
             (uint8_t)((uint16_t)c.g * brightness / 255),
             (uint8_t)((uint16_t)c.b * brightness / 255) };
}

// ============================================================
//  RGB brightness cap (KMC 1.10.0; Preorder_Review 7.3.1, §5)
//
//  No NeoPixel channel is ever driven above KMC_RGB_MAX_BRIGHTNESS.
//  kmcCapColor() is applied where each library writes a pixel
//  (KerbalButtonCore render, KerbalJoystickCore buttonsRender,
//  Kerbal7SegmentCore buttonSetPixel), bulb test included. A colour
//  whose brightest channel is over the cap is scaled down so that
//  channel sits at the cap, keeping its hue; dimmer colours (the
//  ENABLED backlight, KMC_BACKLIT) pass unchanged. The worst case is
//  then white at (cap, cap, cap): the LTG TEST bulb test.
//
//  Arithmetic (Power_Budget v1.4: 56 mA per pixel at full white,
//  5 V rail through each module's MPM3610 at 88 %, so 1 mA at 5 V
//  is 5/12/0.88 = 0.473 mA at the 12 V input):
//    Pixels in the build: 7 button modules x 12 + GPWS and Pre-Warp
//    x 3 + the two joysticks x 2 = 94.
//    Full white: 94 x 56 = 5,264 mA at 5 V = 2,492 mA at 12 V.
//    At 96/255: 94 x 56 x 96/255 = 1,982 mA at 5 V = 938 mA at 12 V,
//    a saving of 1,554 mA at 12 V (16.5 mA per pixel).
//    A+B peak, Power Budget v1.4: 7,077 mA. Capped: 5,523 mA, of which
//    the Throttle's fader motor at stall is 1,100 mA; the stall is
//    time-limited to 0.5 s (Throttle 2.6.0, THR_STALL_MS), so the
//    sustained worst case counts the motor running (550 mA):
//    5,523 - 550 = 4,973 mA, under the about 5 A of the 5.5 x 2.1 mm
//    barrel input. The DFPlayer at its cap (KerbalDisplayAudio 1.4.0)
//    adds about 17 mA over the budget's capped audio line: 4,990 mA.
//  Per button module the bulb test drops from 882 to 463 mA at 5 V.
// ============================================================

#ifndef KMC_RGB_MAX_BRIGHTNESS
#define KMC_RGB_MAX_BRIGHTNESS  96
#endif

/** @brief Limit a colour to KMC_RGB_MAX_BRIGHTNESS on its brightest channel. */
inline RGBColor kmcCapColor(RGBColor c) {
    uint8_t m = c.r > c.g ? c.r : c.g;
    if (c.b > m) m = c.b;
    if (m <= KMC_RGB_MAX_BRIGHTNESS) return c;
    return { (uint8_t)((uint16_t)c.r * KMC_RGB_MAX_BRIGHTNESS / m),
             (uint8_t)((uint16_t)c.g * KMC_RGB_MAX_BRIGHTNESS / m),
             (uint8_t)((uint16_t)c.b * KMC_RGB_MAX_BRIGHTNESS / m) };
}

// ============================================================
//  System palette — canonical RGB values
//
//  Hardware-validated on SK6812MINI-EA (KC-01-1841 v2.0, NEO_GRB).
//
//  Semantic colors carry fixed meaning across ALL modules:
//    KMC_GREEN    : active / go / nominal state
//    KMC_RED      : irreversible action (cut, release, jettison)
//    KMC_AMBER    : caution / awareness / WARNING flash state
//    KMC_BACKLIT  : button powered and available — ENABLED backlight
// ============================================================

// --- Utility ---
/** @brief Fully unlit. */
static const RGBColor KMC_OFF           = {   0,   0,   0 };

/** @brief Discrete indicator ON. Non-zero but no implied colour.
 *         Do not use for NeoPixel positions. */
static const RGBColor KMC_DISCRETE_ON   = {   1,   1,   1 };

/** @brief Full white. All channels maximum.
 *         On SK6812MINI-EA reads green-tinged due to LED efficiency.
 *         Use for bulb test and diagnostics only — not for UI colours. */
static const RGBColor KMC_WHITE         = { 255, 255, 255 };

// --- Semantic — fixed meaning across all modules ---
/** @brief Active / go / nominal. */
static const RGBColor KMC_GREEN         = {   0, 255,   0 };

/** @brief Irreversible action. Cut, release, jettison. */
static const RGBColor KMC_RED           = { 255,   0,   0 };

/** @brief Caution / awareness. WARNING flash state. */
static const RGBColor KMC_AMBER         = { 255,  80,   0 };

/** @brief ENABLED backlight — button is powered and its function
 *         is available. Dim warm white, visible in normal lighting,
 *         not jarring in a dark cockpit. */
static const RGBColor KMC_BACKLIT       = {  15,   8,   2 };

// --- Whites ---
/** @brief Cool white. */
static const RGBColor KMC_WHITE_COOL    = { 255, 180, 255 };

/** @brief Neutral white. Slight warmth. */
static const RGBColor KMC_WHITE_NEUTRAL = { 255, 160, 180 };

/** @brief Warm white. Amber-tinted incandescent feel. */
static const RGBColor KMC_WHITE_WARM    = { 255, 140, 100 };

/** @brief Soft white. Warm dim amber — night vision safe. */
static const RGBColor KMC_WHITE_SOFT    = { 120,  70,  20 };

// --- Warm family ---
/** @brief Orange. Engine Alt Mode, Radiator. */
static const RGBColor KMC_ORANGE        = { 255,  60,   0 };

/** @brief Yellow. Warp targets, Lights. */
static const RGBColor KMC_YELLOW        = { 234, 179,   8 };

/** @brief Gold. Solar Array, power generation. */
static const RGBColor KMC_GOLD          = { 255, 160,   0 };

// --- Green family ---
/** @brief Chartreuse. Physics warp. */
static const RGBColor KMC_CHARTREUSE    = { 163, 230,  53 };

/** @brief Lime. Terrain, Quicksave. */
static const RGBColor KMC_LIME          = { 132, 204,  22 };

/** @brief Mint. RCS, Quickload. */
static const RGBColor KMC_MINT          = { 100, 255, 160 };

/** @brief Seafoam. Mid warm green. AUX CTRL Grab / Plant Flag. */
static const RGBColor KMC_SEAFOAM       = {  80, 200, 160 };

// --- Blue / cyan family ---
/** @brief Blue. Science data. */
static const RGBColor KMC_BLUE          = {   0,   0, 255 };

/** @brief Sky blue. Navigation, map. */
static const RGBColor KMC_SKY           = {  14, 165, 233 };

/** @brief Teal. Ship navigation, atmosphere. */
static const RGBColor KMC_TEAL          = {  20, 184, 166 };

/** @brief Cyan. Atmosphere, ARMED state. */
static const RGBColor KMC_CYAN          = {   6, 182, 212 };

// --- Purple family ---
/** @brief Purple. Science discovery. */
static const RGBColor KMC_PURPLE        = { 120,   0, 220 };

/** @brief Indigo. Science group. */
static const RGBColor KMC_INDIGO        = {  60,   0, 200 };

/** @brief Violet. Mechanical access, Cargo Door. */
static const RGBColor KMC_VIOLET        = { 160,   0, 255 };

// --- Pink / red family ---
/** @brief Coral. Mode shift, IVA. */
static const RGBColor KMC_CORAL         = { 255, 100,  54 };

/** @brief Rose. Vessel configuration, Control Points. */
static const RGBColor KMC_ROSE          = { 255,  80, 120 };

/** @brief Pink. Communications, Antenna. */
static const RGBColor KMC_PINK          = { 236,  72, 153 };

/** @brief Magenta. Debug / development. */
static const RGBColor KMC_MAGENTA       = { 255,   0, 255 };

// ============================================================
//  LED state nibble values
// ============================================================

#define KMC_LED_OFF             0x0
#define KMC_LED_ENABLED         0x1
#define KMC_LED_ACTIVE          0x2   // full per-button active color
#define KMC_LED_WARNING         0x3   // flashing amber (500ms)
#define KMC_LED_ALERT           0x4   // flashing red (150ms)
#define KMC_LED_ARMED           0x5   // static cyan
#define KMC_LED_PARTIAL_DEPLOY  0x6   // static amber
#define KMC_LED_CUT             0x7   // static red — state-machine terminal
                                      // (parachute cut / heat-shield release)
#define KMC_LED_ACTIVE_ALT      0x8   // second per-button active colour
                                      // (e.g. CP Toggle Alternate = CORAL)

// ============================================================
//  Module Type IDs
// ============================================================

#define KMC_TYPE_UI_CONTROL         0x01
#define KMC_TYPE_FUNCTION_CONTROL   0x02
#define KMC_TYPE_ACTION_CONTROL     0x03
#define KMC_TYPE_STABILITY_CONTROL  0x04
#define KMC_TYPE_VEHICLE_CONTROL    0x05
#define KMC_TYPE_TIME_CONTROL       0x06
#define KMC_TYPE_AUX_CTRL           0x07   // Auxiliary Control (was EVA Module)
#define KMC_TYPE_JOYSTICK_ROTATION  0x09
#define KMC_TYPE_JOYSTICK_TRANS     0x0A
#define KMC_TYPE_GPWS_INPUT         0x0B
#define KMC_TYPE_PRE_WARP_TIME      0x0C
#define KMC_TYPE_THROTTLE           0x0D
#define KMC_TYPE_DUAL_ENCODER       0x0E
// 0x0F retired — was KMC_TYPE_SWITCH_PANEL; the single Switch Panel module
// design was superseded by Switch Groups 1/2 on Function/Vehicle Control.
// 0x10 retired — was KMC_TYPE_INDICATOR; the Indicator module is no longer a
// physical design and its firmware has been removed.

// ============================================================
//  Capability flags
// ============================================================

#define KMC_CAP_EXTENDED_STATES  0x01
#define KMC_CAP_FAULT            0x02
#define KMC_CAP_ENCODERS         0x04
#define KMC_CAP_JOYSTICK         0x08
#define KMC_CAP_DISPLAY          0x10
#define KMC_CAP_MOTORIZED        0x20

// ============================================================
//  Packet header — status byte (byte 0 of every data packet)
// ============================================================

// Lifecycle state — bits 1:0
#define KMC_STATUS_ACTIVE       0x00  ///< Normal operation
#define KMC_STATUS_SLEEPING     0x01  ///< Suspended via CMD_SLEEP
#define KMC_STATUS_DISABLED     0x02  ///< No valid game context
#define KMC_STATUS_BOOT_READY   0x03  ///< Just powered on, awaiting master init

#define KMC_STATUS_LIFECYCLE_MASK  0x03  ///< Mask for lifecycle bits

// Status flags — individual bits
#define KMC_STATUS_FAULT        0x04  ///< Hardware fault (bit 2)
#define KMC_STATUS_DATA_CHANGED 0x08  ///< State changed since last read (bit 3)

// ============================================================
//  I2C Commands
// ============================================================

#define KMC_CMD_GET_IDENTITY     0x01
#define KMC_CMD_SET_LED_STATE    0x02
#define KMC_CMD_SET_BRIGHTNESS   0x03
#define KMC_CMD_BULB_TEST        0x04
#define KMC_CMD_SLEEP            0x05
#define KMC_CMD_WAKE             0x06
#define KMC_CMD_RESET            0x07
#define KMC_CMD_ACK_FAULT        0x08
#define KMC_CMD_ENABLE           0x09
#define KMC_CMD_DISABLE          0x0A
#define KMC_CMD_SET_THROTTLE     0x0B   // throttle: set target position (2-byte BE)
#define KMC_CMD_SET_PRECISION    0x0C   // throttle: precision mode (1 byte 0/1)
#define KMC_CMD_SET_VALUE        0x0D
#define KMC_CMD_SET_LEVER_HOLD   0x0E   // throttle: the master owns the lever (1 byte 0/1), I2C spec §9.4

// ============================================================
//  Canonical packet sizes
//
//  Single source of truth for the fixed-size protocol fields shared
//  by every module library. Device-specific data payload sizes are
//  defined per library; these are the universal constants.
// ============================================================

/** @brief Universal data-packet header: status byte, type ID, tx counter. */
#define KMC_HEADER_SIZE          3

/** @brief Identity response (I2C spec §6, v2.22), 8 bytes:
 *           0      type ID
 *           1, 2   library version major, minor
 *           3      capability flags
 *           4      library version patch
 *           5..7   sketch version major, minor, patch
 *         A library-based module reports its library's version at 1/2/4 and
 *         the module sketch's own version at 5..7 (the sketch passes it to its
 *         library: kbc.setSketchVersion(), kjcSetSketchVersion(),
 *         k7scSetSketchVersion()). A standalone sketch (Throttle, Dual
 *         Encoder) has no library and reports its sketch version in both
 *         places. New bytes are appended, so the capability flags stay at
 *         byte 3 and a reader of a shorter form still finds its bytes. */
#define KMC_IDENTITY_SIZE        8

/** @brief The 5-byte identity: type, major, minor, caps, patch, with no
 *         sketch version. A reader accepts it and treats the sketch version
 *         as unknown. */
#define KMC_IDENTITY_SIZE_V2     5

/** @brief The identity response before I2C spec v2.22: no patch byte and no
 *         sketch version. A reader accepts this many bytes and treats the
 *         patch and the sketch version as unknown. */
#define KMC_IDENTITY_SIZE_V1     4

/** @brief Identity byte offsets (I2C spec §6). FW_* is the library version
 *         (the sketch version for a standalone sketch), SKETCH_* the module
 *         sketch's own version. */
#define KMC_IDENT_TYPE           0
#define KMC_IDENT_FW_MAJOR       1
#define KMC_IDENT_FW_MINOR       2
#define KMC_IDENT_CAPS           3
#define KMC_IDENT_FW_PATCH       4
#define KMC_IDENT_SKETCH_MAJOR   5
#define KMC_IDENT_SKETCH_MINOR   6
#define KMC_IDENT_SKETCH_PATCH   7

/** @brief Patch value meaning "not reported": the 4-byte form sent no patch
 *         byte, or the byte read 0xFF (an idle bus after a 4-byte reply).
 *         Show such a version as X.Y. A module never reports patch 255. */
#define KMC_FW_PATCH_UNKNOWN     0xFF

/** @brief Sketch version byte meaning "not reported": a 4- or 5-byte reply
 *         carries no sketch version, bytes 5..7 then read 0xFF on the idle
 *         bus, and a library sends 0xFF until the sketch sets its version.
 *         The sketch version is unknown when its major (byte 5) is 0xFF; show
 *         it as "-". A sketch never reports a version part of 255. */
#define KMC_SKETCH_VERSION_UNKNOWN 0xFF

/** @brief CMD_SET_LED_STATE payload: 16 positions × 4-bit nibble = 8 bytes. */
#define KMC_LED_PAYLOAD_SIZE     8

// --- Total data-packet sizes (header + device payload) ---
// Single source of truth for the controller's read lengths and each module
// library's response buffer. Total = KMC_HEADER_SIZE + payload (spec §9).

/** @brief Standard 16-input button module: 4-byte payload (events HI/LO,
 *         change HI/LO). UI/Action/Stability/Time/AUX CTRL/Dual Encoder. */
#define KMC_BUTTON_PAYLOAD_SIZE    4
#define KMC_BUTTON_PACKET_SIZE     (KMC_HEADER_SIZE + KMC_BUTTON_PAYLOAD_SIZE)   // 7

/** @brief 24-input switch-group button module: 6-byte payload (3 event +
 *         3 change bytes). Function Control (0x02), Vehicle Control (0x05). */
#define KMC_BUTTON24_PAYLOAD_SIZE  6
#define KMC_BUTTON24_PACKET_SIZE   (KMC_HEADER_SIZE + KMC_BUTTON24_PAYLOAD_SIZE) // 9

/** @brief Joystick module: 9-byte payload (events, change, state, 3× int16
 *         axes). Joystick Rotation (0x09), Joystick Translation (0x0A). */
#define KMC_JOYSTICK_PAYLOAD_SIZE  9
#define KMC_JOYSTICK_PACKET_SIZE   (KMC_HEADER_SIZE + KMC_JOYSTICK_PAYLOAD_SIZE) // 12

/** @brief Display module: 5-byte payload (events, change, state, value HI/LO).
 *         GPWS Input (0x0B), Pre-Warp Time (0x0C). */
#define KMC_DISPLAY_PAYLOAD_SIZE   5
#define KMC_DISPLAY_PACKET_SIZE    (KMC_HEADER_SIZE + KMC_DISPLAY_PAYLOAD_SIZE)  // 8

/** @brief Throttle module: 4-byte payload (flags, button events, value HI/LO). */
#define KMC_THROTTLE_PAYLOAD_SIZE  4
#define KMC_THROTTLE_PACKET_SIZE   (KMC_HEADER_SIZE + KMC_THROTTLE_PAYLOAD_SIZE) // 7

// ============================================================
//  LED nibble pack / unpack helpers
// ============================================================

inline uint8_t kmcLedPackGet(const uint8_t* payload, uint8_t button) {
    return (payload[button / 2] >> ((button % 2) ? 4 : 0)) & 0x0F;
}

inline void kmcLedPackSet(uint8_t* payload, uint8_t button, uint8_t state) {
    uint8_t shift = (button % 2) ? 4 : 0;
    payload[button / 2] = (payload[button / 2] & ~(0x0F << shift)) | ((state & 0x0F) << shift);
}
