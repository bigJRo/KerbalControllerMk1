/**
 * @file        Motor.cpp
 * @version     2.6.0
 * @date        2026-12-05
 * @project     Kerbal Controller Mk1 — Throttle Module
 * @author      J. Rostoker
 * @organization Jeb's Controller Works
 *
 * @brief       L293DD H-bridge motor control implementation.
 *
 * @license     Licensed under the GNU General Public License v3.0 (GPL-3.0)
 *              https://www.gnu.org/licenses/gpl-3.0.html
 */

#include <Arduino.h>
#include "Motor.h"

// ============================================================
//  State
// ============================================================

static uint16_t _target     = 0;
static bool     _hardLimit  = true;
static bool     _moving     = false;
static bool     _seeking    = false;

// Stall limit (Config.h THR_STALL_MS / THR_STALL_PROGRESS). _bestError is the
// closest the lever has come to the target in this seek; _progressMs is when it
// last came THR_STALL_PROGRESS counts closer. After a stall, _stalledTarget is
// not driven again until the lever leaves _stalledAt or motorClearStall().
static uint16_t _bestError     = 0xFFFF;
static uint32_t _progressMs    = 0;
static bool     _stalled       = false;
static uint16_t _stalledTarget = 0;
static uint16_t _stalledAt     = 0;

static uint16_t _absDiff(uint16_t a, uint16_t b) { return a > b ? a - b : b - a; }

// ============================================================
//  motorBegin()
// ============================================================

void motorBegin() {
    pinMode(THR_PIN_MTR_FWD, OUTPUT);
    pinMode(THR_PIN_MTR_REV, OUTPUT);
    pinMode(THR_PIN_SPEED,   OUTPUT);

    digitalWrite(THR_PIN_MTR_FWD, LOW);
    digitalWrite(THR_PIN_MTR_REV, LOW);
    analogWrite(THR_PIN_SPEED, 0);

    _target    = 0;
    _hardLimit = true;
    _moving    = false;
    _seeking   = false;
    _stalled   = false;
    _bestError = 0xFFFF;
}

// ============================================================
//  motorSetTarget()
// ============================================================

void motorSetTarget(uint16_t targetADC, bool hardLimit) {
    if (targetADC > THR_ADC_MAX) targetADC = THR_ADC_MAX;
    // The target that just stalled: wait for a hand or a new target.
    if (_stalled && _absDiff(targetADC, _stalledTarget) <= THR_DEADZONE_SOFT) return;
    _stalled = false;
    // A new seek (or a target that moved) starts the stall timer afresh; the
    // same target set again every loop (the lever hold) does not.
    if (!_seeking || _absDiff(targetADC, _target) > THR_DEADZONE_SOFT) {
        _bestError  = 0xFFFF;
        _progressMs = millis();
    }
    _target    = targetADC;
    _hardLimit = hardLimit;
    _seeking   = true;
}

// ============================================================
//  motorUpdate()
// ============================================================

void motorUpdate(uint16_t currentADC) {
    // A stalled lever that has since been moved (by hand) may be driven again.
    if (_stalled && _absDiff(currentADC, _stalledAt) > THR_DEADZONE_SOFT) _stalled = false;

    if (!_seeking) {
        if (_moving) motorStop();
        return;
    }

    int16_t error = (int16_t)_target - (int16_t)currentADC;
    uint16_t absError = (uint16_t)(error < 0 ? -error : error);
    uint16_t deadzone = _hardLimit ? THR_DEADZONE_HARD : THR_DEADZONE_SOFT;

    // Within arrival deadzone — stop
    if (absError <= deadzone) {
        motorStop();
        _seeking = false;
        return;
    }

    // Stall limit: no THR_STALL_PROGRESS counts of progress in THR_STALL_MS.
    uint32_t now = millis();
    if (_bestError == 0xFFFF || absError + THR_STALL_PROGRESS <= _bestError) {
        _bestError  = absError;
        _progressMs = now;
    } else if (now - _progressMs >= THR_STALL_MS) {
        motorCancel();
        _stalled       = true;
        _stalledTarget = _target;
        _stalledAt     = currentADC;
        return;
    }

    // Determine speed — slow near target, full elsewhere
    uint8_t speed = (absError <= THR_SLOWDOWN_ZONE)
                  ? THR_MOTOR_SPEED_SLOW
                  : THR_MOTOR_SPEED_FULL;

    // Drive toward target
    bool forward = (error > 0);
    motorDrive(speed, forward);
    _moving = true;
}

// ============================================================
//  motorStop()
// ============================================================

void motorStop() {
    digitalWrite(THR_PIN_MTR_FWD, LOW);
    digitalWrite(THR_PIN_MTR_REV, LOW);
    analogWrite(THR_PIN_SPEED, 0);
    _moving = false;
}

// ============================================================
//  motorCancel()
// ============================================================

void motorCancel() {
    _seeking = false;
    motorStop();
}

// ============================================================
//  motorIsMoving()
// ============================================================

bool motorIsMoving() {
    return _moving;
}

// ============================================================
//  motorIsStalled() / motorClearStall()
// ============================================================

bool motorIsStalled() {
    return _stalled;
}

void motorClearStall() {
    _stalled = false;
}

// ============================================================
//  motorGetTarget()
// ============================================================

uint16_t motorGetTarget() {
    return _target;
}

// ============================================================
//  motorDrive()
// ============================================================

void motorDrive(uint8_t speed, bool forward) {
    if (forward) {
        digitalWrite(THR_PIN_MTR_FWD, HIGH);
        digitalWrite(THR_PIN_MTR_REV, LOW);
    } else {
        digitalWrite(THR_PIN_MTR_FWD, LOW);
        digitalWrite(THR_PIN_MTR_REV, HIGH);
    }
    analogWrite(THR_PIN_SPEED, speed);
    _moving = true;
}
