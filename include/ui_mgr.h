#pragma once
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "hardware_config.h"

class UiManager {
public:
  void begin(SPIClass* spiBus);
  void applyBrightness(uint8_t pct);
  void applyRotation(uint8_t rot);

  void runBootSequence();
  void switchScreen(ScreenId next);
  void handleGesture(TouchGesture g);
  void update();
  void printDiagnostics() const;

  ScreenId getCurrentScreen() const { return _screen; }
  uint16_t getProbedDisplayId() const { return _displayId; }
  const char* getDisplayDriverName() const { return _driverName; }

private:
  uint16_t readDisplayId();
  void drawBootStep(uint8_t step, uint8_t total, const char* label, const char* status, uint16_t col);
  void playTransitionWipe();

  void drawChrome(const char* title, const char* hint);
  void drawTopClockAndBadges();
  void drawStatusPill(int16_t x, int16_t y, const char* text, uint16_t bgCol, uint16_t fgCol);
  void drawSignalBars(int16_t x, int16_t y, int32_t rssi, int16_t maxH);
  void drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct, uint16_t fillCol);
  void drawPanel(int16_t x, int16_t y, int16_t w, int16_t h, const char* title, uint16_t borderCol = COL_BORDER);
  void drawHealthBadge(int16_t x, int16_t y);
  void drawHeroClock(int16_t x, int16_t y, const char* timeStr, uint16_t fg, uint16_t bg);

  // Full & partial screen renderers
  void renderScreenFull();
  void renderScreenContent();
  void renderHomeStatic();
  void renderHomeDynamic(bool forceDock = false);
  void drawHomeDockTile(uint8_t idx, bool selected);
  void renderLauncherContent();
  void drawLauncherTile(int16_t slot, int16_t cols, int16_t startX, int16_t startY, int16_t tileW, int16_t tileH, int16_t gapX, int16_t gapY, int16_t itemIdx, const uint8_t* catIcons, uint8_t catCount, bool selected);
  void renderAppViewStatic();
  void renderAppViewDynamic();
  void launchIconApp(uint8_t iconIdx);
  void renderWifiScanContent();
  void renderNetDiagContent();
  void renderBleScanContent();
  void renderSysMonStatic();
  void renderSysMonDynamic();
  void renderStorageStatic();
  void renderStorageDynamic();
  void renderPcMonStatic();
  void renderPcMonDynamic();
  void renderSettingsContent();
  void renderTouchTestStatic();
  void renderTouchTestDynamic();

  void recordHeapSample();

  SPIClass*         _spi        = nullptr;
  Adafruit_ILI9341* _tft        = nullptr;
  ScreenId          _screen     = SCREEN_BOOT;
  uint16_t          _w          = TFT_NATIVE_W;
  uint16_t          _h          = TFT_NATIVE_H;
  uint16_t          _displayId  = 0;
  uint8_t           _id4Bytes[3]   = {0, 0, 0};
  uint8_t           _rddidBytes[3] = {0, 0, 0};
  uint8_t           _rdMode     = 0;
  uint8_t           _rdSelfDiag = 0;
  uint8_t           _blDuty     = 0;
  uint8_t           _appliedBright = 85;
  const char*       _driverName = "ILI9341";

  uint8_t  _homeDockIdx     = 0; // 0..5
  uint8_t  _lastDrawnDock   = 255;
  int16_t  _cursor          = 0;
  int16_t  _scrollTop       = 0;
  bool     _dirtyFull       = true;
  bool     _dirtyContent    = false;
  uint32_t _lastDynMs       = 0;
  uint32_t _lastHeapMs      = 0;
  bool     _lastWifiScan    = false;
  bool     _lastWifiConn    = false;
  bool     _lastBleScan     = false;
  uint8_t  _lastBleCount    = 0;
  uint8_t  _spinStep        = 0;

  static constexpr uint8_t HEAP_HIST_LEN = 40;
  uint16_t _heapHistKb[HEAP_HIST_LEN] = {0};
  uint8_t  _heapHistHead = 0;

  uint8_t  _touchTestItem   = 0;
  uint8_t  _launchCat       = 0;
  int16_t  _launchPrevCur   = -1;
  int16_t  _launchPage      = -1;
  uint8_t  _activeAppIcon   = 0;
};

extern UiManager uiMgr;
