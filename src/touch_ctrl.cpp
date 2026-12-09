#include "touch_ctrl.h"

TouchController touchCtrl;

void TouchController::begin(uint8_t pin, bool activeHigh) {
  _pin = pin;
  setPolarity(activeHigh);
  _lastRawHigh      = (digitalRead(_pin) == HIGH);
  _lastSample       = _activeHigh ? _lastRawHigh : !_lastRawHigh;
  _debouncedPressed = false;
  _lastChangeMs     = millis();
  _pressStartMs     = 0;
  _longFired        = false;
  _pendingTaps      = 0;
  _lastReleaseMs    = 0;
}

void TouchController::setPolarity(bool activeHigh) {
  _activeHigh = activeHigh;
  // TTP223 has push-pull CMOS output, but gentle pull avoids floating if disconnected
  pinMode(_pin, activeHigh ? INPUT_PULLDOWN : INPUT_PULLUP);
}

uint32_t TouchController::getCurrentHoldMs() const {
  if (!_debouncedPressed) return 0;
  return millis() - _pressStartMs;
}

void TouchController::resetStats() {
  _totalTaps       = 0;
  _totalDoubles    = 0;
  _totalLongs      = 0;
  _lastGestureName = "NONE";
  _lastGestureMs   = 0;
}

TouchGesture TouchController::update() {
  const uint32_t now = millis();
  _lastRawHigh = (digitalRead(_pin) == HIGH);
  const bool activeSample = _activeHigh ? _lastRawHigh : !_lastRawHigh;

  if (activeSample != _lastSample) {
    _lastSample   = activeSample;
    _lastChangeMs = now;
  }

  TouchGesture result = GESTURE_NONE;

  if ((now - _lastChangeMs) >= TOUCH_DEBOUNCE_MS) {
    if (activeSample != _debouncedPressed) {
      _debouncedPressed = activeSample;
      if (_debouncedPressed) {
        // Rising edge (touch started)
        _pressStartMs = now;
        _longFired    = false;
      } else {
        // Falling edge (touch released)
        if (!_longFired) {
          _pendingTaps++;
          _lastReleaseMs = now;
          if (_pendingTaps >= 2) {
            _pendingTaps     = 0;
            _totalDoubles++;
            _lastGestureName = "DOUBLE TAP";
            _lastGestureMs   = now;
            result           = GESTURE_DOUBLE_TAP;
          }
        }
      }
    }
  }

  // Long press detection while held
  if (_debouncedPressed && !_longFired && (now - _pressStartMs) >= TOUCH_LONG_PRESS_MS) {
    _longFired       = true;
    _pendingTaps     = 0;
    _totalLongs++;
    _lastGestureName = "LONG PRESS";
    _lastGestureMs   = now;
    return GESTURE_LONG_PRESS;
  }

  // Single tap timeout window after release.
  // Defer timeout while a new raw press is actively debouncing (!_lastSample == false)
  // so natural double-tap cadence never splits into two single taps.
  if (!_debouncedPressed && !_lastSample && _pendingTaps == 1 && (now - _lastReleaseMs) >= TOUCH_TAP_WINDOW_MS) {
    _pendingTaps     = 0;
    _totalTaps++;
    _lastGestureName = "SINGLE TAP";
    _lastGestureMs   = now;
    return GESTURE_SINGLE_TAP;
  }

  return result;
}
