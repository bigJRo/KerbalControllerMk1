/**
 * @file        KBC_Config.h
 * @version     2.6.0
 * @date        2026-11-27
 * @project     Kerbal Controller Mk1
 * @author      J. Rostoker
 * @organization Jeb's Controller Works
 *
 * @brief       Hardware pin definitions, timing constants, and default
 *              configuration values for the KerbalButtonCore library.
 *
 *              All values defined here reflect the common KBC PCB hardware
 *              design (KC-01-1801/1802 and KC-01-1811/1812) based on the ATtiny816-MNR
 *              microcontroller with megaTinyCore pin mapping, featuring:
 *                - 16 button inputs via two daisy-chained 74HC165 shift
 *                  registers read via the ShiftIn<2> library.
 *                  Switch-group modules (Function Control, Vehicle Control)
 *                  add a third register for 24 inputs — selected per
 *                  sketch via KBC_INPUT_COUNT / KBC_SHIFTREG_COUNT (see below).
 *                - 12 RGB NeoPixel buttons driven by WS2811 ICs
 *                  (tinyNeoPixel_Static, PIN_PA4, NEO_RGB order)
 *                  (KBC indices 12-15 are switch INPUTS, no LED outputs)
 *                - I2C target interface (Wire library, PIN_PB1/PIN_PB0)
 *                - Active-low interrupt output (PIN_PA1)
 *
 *              Button index convention (canonical throughout all library code):
 *                KBC index 0-11  : NeoPixel RGB buttons (BUTTON00-11 on PCB)
 *                KBC index 12-15 : Panel switch inputs (BUTTON12-15 on PCB), no LED
 *              All protocol packets, LED state arrays, and ShiftIn remapping
 *              use this 0-15 index exclusively.
 *
 *              ATtiny816 no-connect pins (do not use):
 *                PA2 (pin 1), EXTCLK/PA3 (pin 2), PB4 (pin 10),
 *                PB2/TOSC2 (pin 12), PC3 (pin 18)
 *
 *              To override a default value for a specific module or board,
 *              define the constant before including KerbalButtonCore.h in
 *              the sketch:
 *
 *                #define KBC_ENABLED_BRIGHTNESS 64
 *                #include <KerbalButtonCore.h>
 *
 *              The board pins (INT, shift register, NeoPixel), the NeoPixel
 *              colour order, the input width, the brightness and the flash
 *              timings can be overridden this way (2.5.1: the pins and the
 *              colour order gained their #ifndef guards). The I2C pins, the
 *              NeoPixel count, the timing constants and the version are fixed.
 *
 * @license     Licensed under the GNU General Public License v3.0 (GPL-3.0)
 *              https://www.gnu.org/licenses/gpl-3.0.html
 *
 * @note        Part of the KerbalButtonCore (KBC) library.
 *              Protocol defined in I2C_Protocol_Specification.md v2.10
 *              Schematic reference: KC-01-1801 (Button) / KC-01-1811 (Wide Button)
 */

#ifndef KBC_CONFIG_H
#define KBC_CONFIG_H

// ============================================================
//  ATtiny816 clock speed assertion
//
//  NeoPixel timing requires a minimum of 7.37 MHz.
//  10 MHz or above strongly recommended for timing margin.
//  tinyNeoPixel_Static port must match PIN_PA4 (Port A).
//  Verify: Tools → tinyNeoPixel Port → Port A in the IDE.
// ============================================================

#if F_CPU < 7372800UL
  #error "KBC: CPU clock too slow for NeoPixel timing. Minimum 7.37 MHz required."
#endif

// ============================================================
//  I2C pins (hardware fixed — ATtiny816 with megaTinyCore)
//
//  These are the hardware I2C pins on the ATtiny816. They are
//  managed by the Wire library and must not be used for other
//  purposes. Defined here for reference and documentation only.
//
//  Each module sketch defines its own I2C address via:
//    Wire.begin(KBC_I2C_ADDRESS)
//  before calling KerbalButtonCore::begin().
//  See KBC_Protocol.h for the address range (0x20-0x2E).
// ============================================================

/** @brief I2C SDA pin (ATtiny816 pin 13). Managed by Wire library. */
#define KBC_PIN_SDA             PIN_PB1

/** @brief I2C SCL pin (ATtiny816 pin 14). Managed by Wire library. */
#define KBC_PIN_SCL             PIN_PB0

/** @brief Recommended I2C bus speed in Hz. */
#define KBC_I2C_SPEED           400000UL

// ============================================================
//  Interrupt output pin
//
//  Active-low output. Driven low when the module has unread
//  button state changes. Driven high when the controller
//  completes a read transaction.
//
//  Connect to controller interrupt input with pull-up resistor.
// ============================================================

/** @brief Interrupt output pin, active low (ATtiny816 pin 20). */
#ifndef KBC_PIN_INT
  #define KBC_PIN_INT             PIN_PA1
#endif

// ============================================================
//  Shift register pins (two/three daisy-chained 74HC165)
//
//  The register NEAREST the MCU reads BUTTON00-07 and its QH feeds
//  DATA_IN; the next register (BUTTON08-15) feeds the near register's
//  SER input. 24-input modules add a third register (BUTTON16-23) at the
//  far end. (Schematic reference designators differ per board — KC-01-1801
//  labels them U16/U17 and KC-01-1811 uses U18/U19/U20 — so they are
//  referred to functionally here.)
//
//  Read using ShiftIn<N> library (InfectedBytes/ArduinoShiftIn).
//  Constructor: shift.begin(LOAD, CLK_EN, DATA, CLK)
//
//  Read sequence:
//    1. CLK_EN HIGH  — disable clock
//    2. LOAD LOW     — latch inputs in parallel
//    3. LOAD HIGH    — end latch pulse
//    4. CLK_EN LOW   — enable clock
//    5. Read bits    — ShiftIn library handles clocking
//
//  Bit-to-KBC-index mapping, 16-input (see KBC_ShiftReg.ipp). ShiftIn
//  places the first-clocked bit in the MSB, and the near register clocks
//  out first, so it occupies the HIGH byte:
//    shift.state(15..8) → near register BUTTON00-07 → KBC index 7..0
//    shift.state(7..0)  → far register  BUTTON08-15 → KBC index 15..8
//    Within each byte, H is first-out (MSB) and A is last (LSB).
//    Full remap handled by KBC_SR_BUTTON_MAP in KBC_ShiftReg.ipp.
// ============================================================

/** @brief Shift register parallel load pin, active low (ATtiny816 pin 8). */
#ifndef KBC_PIN_SR_LOAD
  #define KBC_PIN_SR_LOAD         PIN_PA7
#endif

/** @brief Shift register clock enable pin, active low (ATtiny816 pin 7). */
#ifndef KBC_PIN_SR_CLK_EN
  #define KBC_PIN_SR_CLK_EN       PIN_PA6
#endif

/** @brief Shift register clock input pin (ATtiny816 pin 9). */
#ifndef KBC_PIN_SR_CLK
  #define KBC_PIN_SR_CLK          PIN_PB5
#endif

/** @brief Shift register serial data output pin (ATtiny816 pin 6). */
#ifndef KBC_PIN_SR_DATA
  #define KBC_PIN_SR_DATA         PIN_PA5
#endif

// ============================================================
//  Shift register input width (16-input default, 24-input switch groups)
//
//  Most modules read 16 inputs from two daisy-chained 74HC165 ICs. The two
//  switch-group modules — Function Control (0x21) and Vehicle Control
//  (0x24) — fit a third register to read Switch Group 1/2 panel inputs at
//  KBC indices 16-23, for 24 inputs read as three shift-register bytes.
//
//  A sketch selects the 24-input variant by defining both constants
//  before including KerbalButtonCore.h:
//
//    #define KBC_INPUT_COUNT     24
//    #define KBC_SHIFTREG_COUNT  3
//    #include <KerbalButtonCore.h>
//
//  KBC_INPUT_COUNT widens the input data path (button state, change
//  mask, debounce, remap table) and the response packet payload.
//  It does NOT change the LED/colour path — modules drive 12 NeoPixel
//  LEDs (indices 0-11); the KBC_BUTTON_COUNT colour array stays 16 but
//  indices 12-15 (and 16-23 on 24-input modules) are switch inputs with
//  no LED hardware.
// ============================================================

/** @brief Number of button/switch inputs read from the shift chain (16 or 24). */
#ifndef KBC_INPUT_COUNT
  #define KBC_INPUT_COUNT       16
#endif

/** @brief Number of daisy-chained 74HC165 shift registers (2 for 16, 3 for 24). */
#ifndef KBC_SHIFTREG_COUNT
  #define KBC_SHIFTREG_COUNT    2
#endif

// ============================================================
//  NeoPixel configuration (WS2811-based RGB buttons, U1-U12)
//
//  The 12 RGB buttons use WS2811 LED driver ICs, NOT WS2812.
//  The WS2811 uses RGB data order (not GRB).
//  NEO_RGB must be used — NEO_GRB will produce incorrect colors.
//
//  Pin must remain on Port A for tinyNeoPixel_Static timing
//  at CPU speeds below 16 MHz.
//  Verify: Tools → tinyNeoPixel Port → Port A in Arduino IDE.
//
//  NeoPixel indices 0-11 map directly to KBC button indices 0-11.
// ============================================================

/** @brief NeoPixel data output pin, Port A required (ATtiny816 pin 5). */
#ifndef KBC_PIN_NEO
  #define KBC_PIN_NEO             PIN_PA4
#endif

/** @brief Number of NeoPixels in the chain (RGB buttons KBC index 0-11). */
#define KBC_NEO_COUNT           12

/**
 * @brief NeoPixel color order.
 *        WS2811 ICs use RGB data order. Do not change to NEO_GRB.
 */
#ifndef KBC_NEO_COLOR_ORDER
  #define KBC_NEO_COLOR_ORDER     NEO_RGB
#endif

// ============================================================
//  Discrete LEDs — removed
//
//  Earlier board revisions carried four transistor-switched single-colour
//  LEDs on KBC indices 12-15. The current boards (KC-01-1801/1802 and
//  KC-01-1811/1812) do not populate them — indices 12-15 are panel switch
//  INPUTS with no LED outputs. The discrete-LED driver has been removed;
//  only the 12 NeoPixels (indices 0-11) are driven. LED state for indices
//  12-15 is accepted (KBC_BUTTON_COUNT stays 16) but never rendered.
// ============================================================

// ============================================================
//  Shift register timing
//
//  Minimum pulse widths for reliable 74HC165 operation.
//  The ShiftIn library uses its own internal pulseWidth (default
//  5us). KBCShiftReg::begin() always applies KBC_SR_LOAD_PULSE_US
//  via _shift.setPulseWidth().
// ============================================================

/** @brief Minimum LOAD pulse width in microseconds. */
#define KBC_SR_LOAD_PULSE_US    5

/** @brief Minimum clock pulse width in microseconds. */
#define KBC_SR_CLK_PULSE_US     5

// ============================================================
//  Button polling and debounce
//
//  Buttons are polled on a software timer. A state change is
//  registered only after KBC_DEBOUNCE_COUNT consecutive polls
//  read the same new state, eliminating mechanical switch bounce.
//
//  Effective debounce window:
//    KBC_POLL_INTERVAL_MS × KBC_DEBOUNCE_COUNT
//    Default: 5ms × 4 = 20ms debounce window.
// ============================================================

/** @brief Button polling interval in milliseconds. */
#define KBC_POLL_INTERVAL_MS        5

/**
 * @brief Consecutive matching reads required to register a state change.
 *        Increase for noisier mechanical switches.
 */
#define KBC_DEBOUNCE_COUNT          4

// ============================================================
//  Sleep mode polling
//
//  When CMD_SLEEP is received, LEDs turn off and button state
//  changes do not assert INT. Polling continues at a reduced
//  rate so the module remains responsive to I2C commands
//  including CMD_WAKE.
// ============================================================

/** @brief Button polling interval in milliseconds during sleep mode. */
#define KBC_SLEEP_POLL_INTERVAL_MS  50

// ============================================================
//  LED brightness defaults
//
//  KBC_ENABLED_BRIGHTNESS applies to the NeoPixel buttons (indices 0-11);
//  indices 12-15 are switch inputs with no LED.
//
//  Scaling is performed in software via KBC_scaleColor() in
//  KBC_LEDControl. The tinyNeoPixel setBrightness() API is
//  never called at runtime to avoid destructive scaling loss.
//
//  Flash timing defaults apply to extended LED states and
//  may be overridden per module sketch before including
//  KerbalButtonCore.h.
// ============================================================

/**
 * @brief Default ENABLED state brightness for NeoPixel buttons (0-255).
 *        32 ≈ 12.5% — visible but non-distracting in a dark cockpit.
 *        Override: #define KBC_ENABLED_BRIGHTNESS 64
 */
#ifndef KBC_ENABLED_BRIGHTNESS
  #define KBC_ENABLED_BRIGHTNESS      32
#endif

/** @brief WARNING state flash on-time in milliseconds. */
#ifndef KBC_WARNING_ON_MS
  #define KBC_WARNING_ON_MS           500
#endif

/** @brief WARNING state flash off-time in milliseconds. */
#ifndef KBC_WARNING_OFF_MS
  #define KBC_WARNING_OFF_MS          500
#endif

/** @brief ALERT state flash on-time in milliseconds. */
#ifndef KBC_ALERT_ON_MS
  #define KBC_ALERT_ON_MS             150
#endif

/** @brief ALERT state flash off-time in milliseconds. */
#ifndef KBC_ALERT_OFF_MS
  #define KBC_ALERT_OFF_MS            150
#endif


// ============================================================
//  Firmware version
//
//  The library version, MAJOR.MINOR.PATCH: the single source of the
//  firmware version every KerbalButtonCore module reports in its
//  identity response (CMD_GET_IDENTITY, I2C spec §6). Keep the @version
//  headers, library.properties and README in step with it.
//  Increment PATCH for fixes, MINOR (PATCH = 0) for backward-compatible
//  changes, MAJOR for breaking protocol changes.
// ============================================================

/** @brief Library firmware version — major. Bumped to 2 for protocol v2.4. */
#define KBC_FIRMWARE_MAJOR          2

/** @brief Library firmware version — minor (2.5: the identity reports X.Y.Z;
 *         2.6: every pixel limited to KMC_RGB_MAX_BRIGHTNESS). */
#define KBC_FIRMWARE_MINOR          6

/** @brief Library firmware version — patch, identity byte 4 (I2C spec v2.22).
 *         The module sketch's own version (bytes 5..7) is set by the sketch
 *         with KerbalButtonCore::setSketchVersion(). */
#define KBC_FIRMWARE_PATCH          0

// ============================================================
//  Compile-time validation
// ============================================================

#if KBC_DEBOUNCE_COUNT < 1
  #error "KBC: KBC_DEBOUNCE_COUNT must be at least 1."
#endif

#if KBC_POLL_INTERVAL_MS < 1
  #error "KBC: KBC_POLL_INTERVAL_MS must be at least 1."
#endif

#if KBC_ENABLED_BRIGHTNESS > 255
  #error "KBC: KBC_ENABLED_BRIGHTNESS must be in range 0-255."
#endif

#if KBC_NEO_COUNT > 12
  #error "KBC: KBC_NEO_COUNT exceeds hardware maximum of 12 RGB buttons per module."
#endif

#if (KBC_INPUT_COUNT != 16) && (KBC_INPUT_COUNT != 24)
  #error "KBC: KBC_INPUT_COUNT must be 16 (two registers) or 24 (three registers)."
#endif

#if (KBC_INPUT_COUNT == 16) && (KBC_SHIFTREG_COUNT != 2)
  #error "KBC: KBC_SHIFTREG_COUNT must be 2 when KBC_INPUT_COUNT is 16."
#endif

#if (KBC_INPUT_COUNT == 24) && (KBC_SHIFTREG_COUNT != 3)
  #error "KBC: KBC_SHIFTREG_COUNT must be 3 when KBC_INPUT_COUNT is 24."
#endif

#endif // KBC_CONFIG_H
