/**
 * @file        KBC_LEDControl.ipp
 * @version     2.6.0
 * @date        2026-04-07
 * @project     Kerbal Controller Mk1
 * @author      J. Rostoker
 * @organization Jeb's Controller Works
 *
 * @brief       Implementation of the KBCLEDControl LED state machine
 *              for the KerbalButtonCore library.
 *
 * @license     Licensed under the GNU General Public License v3.0 (GPL-3.0)
 *              https://www.gnu.org/licenses/gpl-3.0.html
 *
 * @note        Part of the KerbalButtonCore (KBC) library.
 *              Requires: tinyNeoPixel_Static library (megaTinyCore)
 *              Hardware: KC-01-1801/1802 and KC-01-1811/1812
 *              Protocol: I2C_Protocol_Specification.md v2.10
 */

#include "KBC_LEDControl.h"

// ============================================================
//  Constructor
// ============================================================

KBCLEDControl::KBCLEDControl()
    : _pixels(KBC_NEO_COUNT, KBC_PIN_NEO, KBC_NEO_COLOR_ORDER, _pixelBuffer)
    , _activeColors(nullptr)
    , _altColors(nullptr)
    , _brightness(KBC_ENABLED_BRIGHTNESS)
    , _flashOn(true)
    , _bulb(false)
    , _flashLastToggle(0)
{
    memset(_pixelBuffer, 0, sizeof(_pixelBuffer));
    memset(_state, KBC_LED_OFF, sizeof(_state));
}

// ============================================================
//  begin()
// ============================================================

void KBCLEDControl::begin(const RGBColor* activeColors,
                          const RGBColor* altColors,
                          uint8_t brightness) {
    _activeColors = activeColors;
    _altColors    = altColors;
    _brightness   = brightness;
    _flashOn      = true;
    _flashLastToggle = millis();

    // Initialise NeoPixel chain
    // Note: tinyNeoPixel_Static does not call begin() — pixel buffer
    // and pinMode are managed by the constructor and here directly.
    pinMode(KBC_PIN_NEO, OUTPUT);

    // Clear all button states and render
    clearAll();
    render();
}

// ============================================================
//  setLEDState()
// ============================================================

void KBCLEDControl::setLEDState(const uint8_t* payload) {
    for (uint8_t i = 0; i < KBC_BUTTON_COUNT; i++) {
        _state[i] = KBC_ledPackGet(payload, i);
    }
}

// ============================================================
//  setButtonState()
// ============================================================

void KBCLEDControl::setButtonState(uint8_t index, uint8_t state) {
    if (index >= KBC_BUTTON_COUNT) return;
    _state[index] = state;
}

// ============================================================
//  setBrightness()
// ============================================================

void KBCLEDControl::setBrightness(uint8_t brightness) {
    _brightness = brightness;
}

// ============================================================
//  clearAll()
// ============================================================

void KBCLEDControl::clearAll() {
    memset(_state, KBC_LED_OFF, sizeof(_state));
}

// ============================================================
//  update()
// ============================================================

bool KBCLEDControl::update() {
    uint32_t now = millis();
    uint32_t elapsed = now - _flashLastToggle;

    // Single scan — determines whether flash timing is needed at all
    // and which states are active in one pass. Replaces the previous
    // hasExtendedState() pre-check which scanned the array twice.
    bool hasWarning = false;
    bool hasAlert   = false;
    for (uint8_t i = 0; i < KBC_BUTTON_COUNT; i++) {
        if (_state[i] == KBC_LED_WARNING) hasWarning = true;
        if (_state[i] == KBC_LED_ALERT)   hasAlert   = true;
    }

    if (!hasAlert && !hasWarning) return false;

    // Select interval based on active states and current flash phase.
    // Alert takes priority — its shorter interval is used when both present.
    uint32_t interval;
    if (hasAlert) {
        interval = _flashOn ? KBC_ALERT_ON_MS : KBC_ALERT_OFF_MS;
    } else {
        interval = _flashOn ? KBC_WARNING_ON_MS : KBC_WARNING_OFF_MS;
    }

    if (elapsed >= interval) {
        _flashOn = !_flashOn;
        _flashLastToggle = now;
        render();
        return true;
    }

    return false;
}

// ============================================================
//  render()
// ============================================================

void KBCLEDControl::render() {
    // Render NeoPixel buttons (KBC indices 0-11). Indices 12-15 are panel
    // switch inputs with no LEDs on the KC-01-1801/1811 boards, so there is
    // nothing to drive for them. Every pixel goes through _setNeoPixel(), and
    // so through the RGB cap (2.6.0), the bulb test's white included.
    for (uint8_t i = 0; i < KBC_NEO_COUNT; i++) {
        _setNeoPixel(i, _bulb ? KMC_WHITE : _resolveColor(i, _flashOn));   // bulb test: white
    }
    _pixels.show();
}

// ============================================================
//  getButtonState()
// ============================================================

uint8_t KBCLEDControl::getButtonState(uint8_t index) const {
    if (index >= KBC_BUTTON_COUNT) return KBC_LED_OFF;
    return _state[index];
}

// ============================================================
//  hasExtendedState()
// ============================================================

bool KBCLEDControl::hasExtendedState() const {
    for (uint8_t i = 0; i < KBC_BUTTON_COUNT; i++) {
        if (_state[i] >= KBC_LED_WARNING && _state[i] <= KBC_LED_CUT) {
            return true;
        }
    }
    return false;
}

// ============================================================
//  setBulbTest()
// ============================================================

void KBCLEDControl::setBulbTest(bool on) {
    _bulb = on;
}

// ============================================================
//  _resolveColor() — internal
//
//  Returns the RGB color to display for a button at the given
//  flash phase. Encapsulates all state-to-color mapping logic.
// ============================================================

RGBColor KBCLEDControl::_resolveColor(uint8_t index, bool flashOn) const {
    uint8_t state = _state[index];

    switch (state) {

        case KBC_LED_OFF:
            return KBC_OFF;

        case KBC_LED_ENABLED:
            // Scale cool white by the brightness setting (all LEDs are
            // NeoPixels; indices 0-11).
            return KBC_scaleColor(KBC_WHITE_COOL, _brightness);

        case KBC_LED_ACTIVE:
            // Full brightness active color from per-button array
            if (_activeColors != nullptr) {
                return _activeColors[index];
            }
            return KBC_GREEN;  // safe fallback if no colors provided

        case KBC_LED_WARNING:
            // Flashing amber — honor flash phase
            return flashOn ? KBC_AMBER : KBC_OFF;

        case KBC_LED_ALERT:
            // Flashing red — honor flash phase
            return flashOn ? KBC_RED : KBC_OFF;

        case KBC_LED_ARMED:
            // Static cyan
            return KBC_STATE_ARMED;

        case KBC_LED_PARTIAL_DEPLOY:
            // Static amber
            return KBC_AMBER;

        case KBC_LED_CUT:
            // Static red — state-machine terminal (parachute cut /
            // heat-shield release). The button's deploy color is GREEN
            // via KBC_LED_ACTIVE; this is the second, static-red state.
            return KBC_RED;

        case KBC_LED_ACTIVE_ALT:
            // Second per-button active colour (e.g. CP Toggle Alternate).
            // Uses the alt-color array if the sketch supplied one; otherwise
            // falls back to the primary active colour.
            if (_altColors != nullptr)    return _altColors[index];
            if (_activeColors != nullptr) return _activeColors[index];
            return KBC_GREEN;

        default:
            // Reserved or unknown state — treat as off
            return KBC_OFF;
    }
}

// ============================================================
//  _setNeoPixel() — internal
//
//  The one place a pixel is written. kmcCapColor() holds every
//  channel at or under KMC_RGB_MAX_BRIGHTNESS (96 of 255), keeping the
//  hue; the ENABLED backlight (32) is under it and passes unchanged.
//  At the cap the bulb test draws about 21 mA a button, 253 mA for 12
//  (was 672 mA at full white): KerbalModuleCommon.h has the arithmetic.
// ============================================================

void KBCLEDControl::_setNeoPixel(uint8_t index, RGBColor color) {
    RGBColor c = kmcCapColor(color);
    _pixels.setPixelColor(index, c.r, c.g, c.b);
}
