#pragma once
#include <Arduino.h>
#include "hardware_config.h"

// Non-blocking TTP223 single-point capacitive touch recognizer.
// Supports configurable active-HIGH / active-LOW polarity, debounce,
// single tap, double tap, and long press, plus live Touch Test telemetry.
class TouchController {
public:
  void begin(uint8_t pin, bool activeHigh = true);
  void setPolarity(bool activeHigh);
  bool isActiveHigh() const { return _activeHigh; }

  // Must be called every loop() iteration; returns recognized gesture.
  TouchGesture update();

  // Live diagnostic getters for Touch Test Mode
  bool isRawHigh() const { return _lastRawHigh; }
  bool isPressed() const { return _debouncedPressed; }
  uint32_t getCurrentHoldMs() const;
  uint32_t getTotalTaps() const { return _totalTaps; }
  uint32_t getTotalDoubleTaps() const { return _totalDoubles; }
  uint32_t getTotalLongPresses() const { return _totalLongs; }
  const char* getLastGestureName() const { return _lastGestureName; }
  uint32_t getLastGestureMs() const { return _lastGestureMs; }
  void resetStats();

private:
  uint8_t  _pin             = PIN_TTP223;
  bool     _activeHigh      = true;

  bool     _lastRawHigh     = false;
  bool     _lastSample      = false;
  bool     _debouncedPressed = false;
  uint32_t _lastChangeMs    = 0;

  uint32_t _pressStartMs    = 0;
  bool     _longFired       = false;
  uint8_t  _pendingTaps     = 0;
  uint32_t _lastReleaseMs   = 0;

  uint32_t _totalTaps       = 0;
  uint32_t _totalDoubles    = 0;
  uint32_t _totalLongs      = 0;
  const char* _lastGestureName = "NONE";
  uint32_t _lastGestureMs   = 0;
};

extern TouchController touchCtrl;
