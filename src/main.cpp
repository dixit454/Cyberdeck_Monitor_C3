#include <Arduino.h>
#include <SPI.h>
#include "hardware_config.h"
#include "settings_mgr.h"
#include "touch_ctrl.h"
#include "net_mgr.h"
#include "ble_mgr.h"
#include "pc_mon.h"
#include "ui_mgr.h"

static bool     s_serialWasConnected = false;
static bool     s_lastRawTouch       = false;
static uint32_t s_lastDiagMs         = 0;

static const char* gestureName(TouchGesture g) {
  switch (g) {
    case GESTURE_SINGLE_TAP: return "SINGLE_TAP";
    case GESTURE_DOUBLE_TAP: return "DOUBLE_TAP";
    case GESTURE_LONG_PRESS: return "LONG_PRESS";
    default:                 return "NONE";
  }
}

void setup() {
  Serial.begin(115200);
  delay(120);
  Serial.println("\n=== CYBERDECK MONITOR V1.0 (ESP32-C3) ===");

  // De-assert TFT SPI chip select before initializing SPI bus
  pinMode(PIN_TFT_CS, OUTPUT);
  digitalWrite(PIN_TFT_CS, HIGH);

  // Initialize SPI bus (FSPI on ESP32-C3 via GPIO matrix)
  SPI.begin(PIN_TFT_SCK, PIN_TFT_MISO, PIN_TFT_MOSI, -1);

  // Load persistent configuration from NVS (Preferences)
  settingsMgr.begin();

  // Initialize TTP223 single-point capacitive touch sensor on GPIO1
  touchCtrl.begin(PIN_TTP223, settingsMgr.data().touchActiveHigh);
  s_lastRawTouch = touchCtrl.isRawHigh();

  // Initialize display, probe SPI ID, apply rotation & backlight PWM
  uiMgr.begin(&SPI);

  // Animated boot screen + sequential subsystem initialization
  uiMgr.runBootSequence();

  // Start background non-blocking PC telemetry poller task (active on PC MONITOR screen)
  pcMon.begin();

  // Emit complete boot diagnostics over Serial
  uiMgr.printDiagnostics();
  s_lastDiagMs = millis();
}

void loop() {
  // Detect USB-CDC host attach/open so diagnostics are visible even after reset
  bool serialNow = (bool)Serial;
  if (serialNow && !s_serialWasConnected) {
    s_serialWasConnected = true;
    delay(150);
    uiMgr.printDiagnostics();
    s_lastDiagMs = millis();
  } else if (!serialNow) {
    s_serialWasConnected = false;
  }

  // Allow on-demand diagnostics via Serial 'd'
  while (Serial.available() > 0) {
    int c = Serial.read();
    if (c == 'd' || c == 'D') {
      uiMgr.printDiagnostics();
    }
  }

  TouchGesture gesture = touchCtrl.update();

  // Log raw GPIO1 edge transitions for hardware verification
  bool rawNow = touchCtrl.isRawHigh();
  if (rawNow != s_lastRawTouch) {
    s_lastRawTouch = rawNow;
    Serial.printf("[TTP223] GPIO%u raw=%s\n", PIN_TTP223, rawNow ? "HIGH" : "LOW");
  }

  if (gesture != GESTURE_NONE) {
    Serial.printf("[TOUCH] gesture=%s screen=%u\n", gestureName(gesture), (unsigned)uiMgr.getCurrentScreen());
    uiMgr.handleGesture(gesture);
  }

  // Periodic heartbeat every 5s for the first 30s after boot
  if (millis() < 30000UL && (millis() - s_lastDiagMs) >= 5000UL) {
    s_lastDiagMs = millis();
    uiMgr.printDiagnostics();
  }

  netMgr.update();
  bleMgr.update();
  uiMgr.update();

  delay(5);
}
