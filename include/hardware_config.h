#pragma once
#include <Arduino.h>

// ============================================================================
// CYBERDECK MONITOR V1.0 — Verified Hardware Configuration
// ============================================================================
// Controller : ESP32-C3 SuperMini (PCB: HW-466AB, RISC-V single-core 160 MHz)
// Display    : 2.8" 240x320 TFT SPI (PCB: KMRTM28028-SPI, U2 touch unpopulated)
//              Driver IC: ILI9341 (verified at boot via 0xD3 ID4 = 0x9341)
// Touch Input: External TTP223 single-channel capacitive touch sensor
// Storage    : Internal 4 MB Flash + NVS (Preferences) — no microSD installed
//
// ELECTRICAL SAFETY & PIN NOTES:
// 1. Display VCC: KMRTM28028-SPI has U1 = "662K" (3.3V LDO) and J1 = OPEN.
//    - Power VCC from 5V (or 3.3V; bridge J1 ONLY if powering strictly 3.3V).
//    - ALL SPI/control lines are strictly 3.3V logic — NEVER apply 5V to GPIOs.
// 2. Display LED (Backlight): Driven through Q1 ("J3" NPN transistor) and
//    R6 (4.7 kOhm) on KMRTM28028-SPI. Safe for direct 3.3V LEDC PWM (<1 mA).
//    Connected to GPIO0 (NOT a strapping pin on ESP32-C3).
// 3. Strapping Pins Avoided:
//    - GPIO2 (strapping, must remain HIGH at boot) -> UNUSED
//    - GPIO8 (strapping + onboard blue LED, active LOW) -> UNUSED for peripherals
//    - GPIO9 (strapping + BOOT button) -> UNUSED for peripherals
// 4. Reclaimed / Free GPIOs:
//    - GPIO20 (U0RXD) and GPIO21 (U0TXD) are unassigned and available.
// ============================================================================

// --- TFT SPI Display (KMRTM28028-SPI / ILI9341) ---
constexpr uint8_t PIN_TFT_MOSI = 3;   // Display SDI(MOSI)
constexpr uint8_t PIN_TFT_SCK  = 4;   // Display SCK
constexpr uint8_t PIN_TFT_MISO = 5;   // Display SDO(MISO) (ID4 / diagnostics)
constexpr uint8_t PIN_TFT_DC   = 6;   // Display D/C
constexpr uint8_t PIN_TFT_RST  = 7;   // Display RESET
constexpr uint8_t PIN_TFT_CS   = 10;  // Display CS
constexpr uint8_t PIN_TFT_LED  = 0;   // Display LED (LEDC PWM -> Q1 base via R6)

// --- TTP223 Capacitive Touch Sensor ---
constexpr uint8_t PIN_TTP223   = 1;   // TTP223 I/O (avoids GPIO2 strapping pin)

// --- Onboard Indicator (HW-466AB) ---
constexpr uint8_t PIN_ONBOARD_LED = 8; // Active LOW blue LED on SuperMini

// --- Display Parameters ---
constexpr uint16_t TFT_NATIVE_W = 240;
constexpr uint16_t TFT_NATIVE_H = 320;
constexpr uint32_t TFT_SPI_HZ   = 27000000UL; // 27 MHz reliable breadboard SPI write clock

// --- Backlight LEDC PWM ---
constexpr uint8_t  BL_LEDC_CH   = 0;
constexpr uint32_t BL_PWM_FREQ  = 5000;
constexpr uint8_t  BL_PWM_RES   = 8;

// --- Touch Timing Constants (non-blocking millis) ---
constexpr uint32_t TOUCH_DEBOUNCE_MS   = 35;
constexpr uint32_t TOUCH_TAP_WINDOW_MS = 420; // Allows natural capacitive double-tap cadence
constexpr uint32_t TOUCH_LONG_PRESS_MS = 850;

// --- Cyberpunk Color Palette (RGB565) ---
constexpr uint16_t COL_BG         = 0x0000; // Pure Black
constexpr uint16_t COL_PANEL      = 0x0842; // Deep Cyber Slate
constexpr uint16_t COL_PANEL_ALT  = 0x10A3; // Elevated Card Fill
constexpr uint16_t COL_GRID       = 0x0228; // Subtle Cyan Grid
constexpr uint16_t COL_BORDER     = 0x0451; // Dim Cyan Border
constexpr uint16_t COL_CYAN       = 0x07FF; // Neon Cyan
constexpr uint16_t COL_CYAN_DIM   = 0x04D3; // Muted Cyan
constexpr uint16_t COL_GREEN      = 0x07E0; // Neon Green (OK)
constexpr uint16_t COL_GREEN_DIM  = 0x03A0; // Dark Green Fill
constexpr uint16_t COL_AMBER      = 0xFD20; // Amber Warning
constexpr uint16_t COL_RED        = 0xF800; // Critical / Error Red
constexpr uint16_t COL_WHITE      = 0xFFFF; // Primary Typography
constexpr uint16_t COL_MUTED      = 0x8C71; // Secondary Labels
constexpr uint16_t COL_DARK_GRAY  = 0x3186; // Track / Bar Background

// --- Screen Identifiers ---
enum ScreenId : uint8_t {
  SCREEN_BOOT = 0,
  SCREEN_HOME,
  SCREEN_LAUNCHER,
  SCREEN_APP_VIEW,
  SCREEN_WIFI_SCAN,
  SCREEN_NET_DIAG,
  SCREEN_BLE_SCAN,
  SCREEN_SYS_MON,
  SCREEN_STORAGE,
  SCREEN_PC_MON,
  SCREEN_SETTINGS,
  SCREEN_TOUCH_TEST
};

// --- Touch Gestures ---
enum TouchGesture : uint8_t {
  GESTURE_NONE = 0,
  GESTURE_SINGLE_TAP,
  GESTURE_DOUBLE_TAP,
  GESTURE_LONG_PRESS
};
