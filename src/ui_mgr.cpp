#include "ui_mgr.h"
#include "settings_mgr.h"
#include "touch_ctrl.h"
#include "net_mgr.h"
#include "ble_mgr.h"
#include "pc_mon.h"
#include "cyberdeck_icons.h"
#include "cyberdeck_nav_icons.h"
#include <Fonts/FreeMonoBold12pt7b.h>
#include <WiFi.h>
#include <esp_system.h>
#include <esp_chip_info.h>

UiManager uiMgr;

static constexpr uint8_t HOME_DOCK_COUNT = 8;
static const char* HOME_DOCK_LABELS[HOME_DOCK_COUNT] = {"APPS", "WIFI", "DIAG", "BLE", "SYS", "MEM", "PC", "CFG"};
static const ScreenId HOME_DOCK_SCREENS[HOME_DOCK_COUNT] = {
  SCREEN_LAUNCHER, SCREEN_WIFI_SCAN, SCREEN_NET_DIAG, SCREEN_BLE_SCAN,
  SCREEN_SYS_MON, SCREEN_STORAGE, SCREEN_PC_MON, SCREEN_SETTINGS
};

static uint8_t collectCatIcons(uint8_t cat, uint8_t* outIdx, uint8_t maxOut) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < ICON_TOTAL_COUNT && n < maxOut; ++i) {
    if (CYBER_ICONS[i].category == cat) {
      outIdx[n++] = i;
    }
  }
  return n;
}

static const char* getResetReasonStr() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:   return "POWERON";
    case ESP_RST_EXT:       return "EXT_PIN";
    case ESP_RST_SW:        return "SW_RESET";
    case ESP_RST_PANIC:     return "PANIC";
    case ESP_RST_INT_WDT:   return "INT_WDT";
    case ESP_RST_TASK_WDT:  return "TASK_WDT";
    case ESP_RST_WDT:       return "WDT";
    case ESP_RST_DEEPSLEEP: return "DEEPSLP";
    case ESP_RST_BROWNOUT:  return "BROWNOUT";
    case ESP_RST_SDIO:      return "SDIO";
    default:                return "OTHER";
  }
}

static void formatUptime(char* buf, size_t len) {
  uint32_t s = millis() / 1000UL;
  uint32_t d = s / 86400UL;
  uint32_t h = (s % 86400UL) / 3600UL;
  uint32_t m = (s % 3600UL) / 60UL;
  uint32_t sec = s % 60UL;
  if (d > 0) {
    snprintf(buf, len, "%lud %02lu:%02lu:%02lu", (unsigned long)d, (unsigned long)h, (unsigned long)m, (unsigned long)sec);
  } else {
    snprintf(buf, len, "%02lu:%02lu:%02lu", (unsigned long)h, (unsigned long)m, (unsigned long)sec);
  }
}

void UiManager::begin(SPIClass* spiBus) {
  _spi = spiBus;
  pinMode(PIN_TFT_CS, OUTPUT);
  digitalWrite(PIN_TFT_CS, HIGH);

#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcAttach(PIN_TFT_LED, BL_PWM_FREQ, BL_PWM_RES);
#else
  ledcSetup(BL_LEDC_CH, BL_PWM_FREQ, BL_PWM_RES);
  ledcAttachPin(PIN_TFT_LED, BL_LEDC_CH);
#endif
  applyBrightness(0);

  _tft = new Adafruit_ILI9341(_spi, PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_RST);
  _tft->begin(TFT_SPI_HZ);

  _displayId = readDisplayId();
  if (_displayId == 0x9341) {
    _driverName = "ILI9341";
  } else if (_displayId == 0x8552 || _displayId == 0x7789) {
    _driverName = "ST7789?";
  } else if (_displayId == 0x0000 || _displayId == 0xFFFF) {
    _driverName = "ILI9341(NO-RD)";
  } else {
    _driverName = "ILI9341*";
  }

  applyRotation(settingsMgr.data().rotation);
  applyBrightness(settingsMgr.data().brightness);
  recordHeapSample();
}

uint16_t UiManager::readDisplayId() {
  _tft->setSPISpeed(4000000);
  _id4Bytes[0] = _tft->readcommand8(0xD3, 1);
  _id4Bytes[1] = _tft->readcommand8(0xD3, 2);
  _id4Bytes[2] = _tft->readcommand8(0xD3, 3);

  _rddidBytes[0] = _tft->readcommand8(0x04, 1);
  _rddidBytes[1] = _tft->readcommand8(0x04, 2);
  _rddidBytes[2] = _tft->readcommand8(0x04, 3);

  _rdMode     = _tft->readcommand8(ILI9341_RDMODE);
  _rdSelfDiag = _tft->readcommand8(ILI9341_RDSELFDIAG);
  _tft->setSPISpeed(TFT_SPI_HZ);

  uint16_t id4 = ((uint16_t)_id4Bytes[1] << 8) | _id4Bytes[2];
  if (id4 == 0x0000 || id4 == 0xFFFF) {
    uint16_t rdd = ((uint16_t)_rddidBytes[1] << 8) | _rddidBytes[2];
    if (rdd != 0x0000 && rdd != 0xFFFF) return rdd;
  }
  return id4;
}

void UiManager::applyBrightness(uint8_t pct) {
  _appliedBright = pct;
  _blDuty = (uint8_t)map(constrain(pct, 0, 100), 0, 100, 0, 255);
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  ledcWrite(PIN_TFT_LED, _blDuty);
#else
  ledcWrite(BL_LEDC_CH, _blDuty);
#endif
}

void UiManager::applyRotation(uint8_t rot) {
  if (!_tft) return;
  _tft->setRotation(rot % 4);
  _w = _tft->width();
  _h = _tft->height();
  _dirtyFull = true;
}

void UiManager::printDiagnostics() const {
  NvsInfo nvs = settingsMgr.getNvsStats();
  Serial.println("\n--- [CYBERDECK HARDWARE DIAGNOSTICS] ---");
  Serial.printf("MCU: %s rev%d | CPU: %lu MHz | Flash: %lu MB | Sketch: %lu KB | Heap: %lu/%lu B (Min: %lu B)\n",
                ESP.getChipModel(), ESP.getChipRevision(),
                (unsigned long)ESP.getCpuFreqMHz(),
                (unsigned long)(ESP.getFlashChipSize() / (1024 * 1024)),
                (unsigned long)(ESP.getSketchSize() / 1024),
                (unsigned long)ESP.getFreeHeap(),
                (unsigned long)ESP.getHeapSize(),
                (unsigned long)ESP.getMinFreeHeap());
  Serial.printf("GPIO: MOSI=%u SCK=%u MISO=%u DC=%u RST=%u CS=%u LED=%u TTP223=%u (GPIO20=FREE)\n",
                PIN_TFT_MOSI, PIN_TFT_SCK, PIN_TFT_MISO, PIN_TFT_DC,
                PIN_TFT_RST, PIN_TFT_CS, PIN_TFT_LED, PIN_TTP223);
  Serial.printf("TFT: drv=%s id=0x%04X ID4=[%02X %02X %02X] RDDID=[%02X %02X %02X] RDMODE=0x%02X RDDIAG=0x%02X\n",
                _driverName, _displayId,
                _id4Bytes[0], _id4Bytes[1], _id4Bytes[2],
                _rddidBytes[0], _rddidBytes[1], _rddidBytes[2],
                _rdMode, _rdSelfDiag);
  Serial.printf("BACKLIGHT: pin=GPIO%u freq=%luHz pct=%u%% duty=%u/255\n",
                PIN_TFT_LED, (unsigned long)BL_PWM_FREQ,
                settingsMgr.data().brightness, _blDuty);
  Serial.printf("TTP223: pin=GPIO%u pol=%s raw=%s debounced=%s taps=%lu dbl=%lu hold=%lu last=%s\n",
                PIN_TTP223, touchCtrl.isActiveHigh() ? "ACT-HIGH" : "ACT-LOW",
                touchCtrl.isRawHigh() ? "HIGH" : "LOW",
                touchCtrl.isPressed() ? "PRESSED" : "RELEASED",
                (unsigned long)touchCtrl.getTotalTaps(),
                (unsigned long)touchCtrl.getTotalDoubleTaps(),
                (unsigned long)touchCtrl.getTotalLongPresses(),
                touchCtrl.getLastGestureName());
  Serial.printf("NVS: %s (%lu/%lu entries) | WIFI: %s | HTTP: %s | NTP: %s | BLE: init=%s devs=%u\n",
                settingsMgr.getNvsStatusText(),
                (unsigned long)nvs.usedEntries, (unsigned long)nvs.totalEntries,
                netMgr.getStatusSummary().c_str(),
                netMgr.isHttpServerRunning() ? "PORT 80 UP" : "OFF",
                netMgr.isNtpSynced() ? "SYNCED" : "LOCAL",
                bleMgr.isInitialized() ? "YES" : "NO",
                bleMgr.getDeviceCount());
  Serial.println("----------------------------------------");
}

void UiManager::drawBootStep(uint8_t step, uint8_t total, const char* label, const char* status, uint16_t col) {
  int16_t barW = _w - 32;
  int16_t barY = _h - 32;
  uint8_t pct = (uint8_t)((step * 100U) / total);
  drawProgressBar(16, barY, barW, 10, pct, COL_CYAN);

  int16_t y = 108 + (step - 1) * 18;
  if (y + 14 < barY - 6) {
    _tft->setTextSize(1);
    _tft->setTextColor(COL_MUTED, COL_BG);
    _tft->setCursor(16, y);
    _tft->print("> ");
    _tft->print(label);
    _tft->setTextColor(col, COL_BG);
    int16_t sx = _w - 16 - (int16_t)strlen(status) * 6;
    _tft->setCursor(max<int16_t>(110, sx), y);
    _tft->print(status);
  }
}

void UiManager::runBootSequence() {
  _screen = SCREEN_BOOT;
  _tft->fillScreen(COL_BG);

  _tft->drawRect(4, 4, _w - 8, _h - 8, COL_BORDER);
  _tft->drawLine(4, 20, 20, 4, COL_CYAN);
  _tft->drawLine(_w - 5, 20, _w - 21, 4, COL_CYAN);

  int16_t cx = _w / 2;
  _tft->drawTriangle(cx - 28, 22, cx + 28, 22, cx, 50, COL_CYAN);
  _tft->drawTriangle(cx - 20, 26, cx + 20, 26, cx, 45, COL_GREEN);
  _tft->fillCircle(cx, 33, 3, COL_CYAN);

  _tft->setTextSize(2);
  _tft->setTextColor(COL_CYAN, COL_BG);
  int16_t titleW = 9 * 12;
  _tft->setCursor((_w - titleW) / 2, 58);
  _tft->print("CYBERDECK");

  _tft->setTextSize(1);
  _tft->setTextColor(COL_WHITE, COL_BG);
  const char* sub = "ESP32-C3 SYS MONITOR v1.0";
  _tft->setCursor((_w - (int16_t)strlen(sub) * 6) / 2, 80);
  _tft->print(sub);
  _tft->drawFastHLine(16, 94, _w - 32, COL_BORDER);

  char idBuf[24];
  snprintf(idBuf, sizeof(idBuf), "%s [0x%04X]", _driverName, _displayId);
  drawBootStep(1, 6, "TFT DRIVER", idBuf, (_displayId == 0x9341) ? COL_GREEN : COL_AMBER);
  delay(150);

  drawBootStep(2, 6, "TTP223 GPIO1", settingsMgr.data().touchActiveHigh ? "ACT-HIGH" : "ACT-LOW", COL_GREEN);
  delay(130);

  drawBootStep(3, 6, "NVS PREFS", settingsMgr.isNvsReady() ? "MOUNTED OK" : "WARN",
               settingsMgr.isNvsReady() ? COL_GREEN : COL_AMBER);
  delay(130);

  char flashBuf[24];
  snprintf(flashBuf, sizeof(flashBuf), "%luMB / %luK",
           (unsigned long)(ESP.getFlashChipSize() / (1024 * 1024)),
           (unsigned long)(ESP.getSketchSize() / 1024));
  drawBootStep(4, 6, "FLASH / FW", flashBuf, COL_GREEN);
  delay(130);

  netMgr.begin();
  drawBootStep(5, 6, "WIFI RADIO",
               netMgr.isRadioEnabled() ? (settingsMgr.data().wifiSsid.length() ? "CONNECTING" : "READY") : "DISABLED",
               netMgr.isRadioEnabled() ? COL_CYAN : COL_AMBER);
  delay(140);

  bleMgr.begin();
  drawBootStep(6, 6, "BLE CORE", bleMgr.isInitialized() ? "ONLINE" : "ERR",
               bleMgr.isInitialized() ? COL_GREEN : COL_RED);
  delay(220);

  switchScreen(SCREEN_HOME);
}

void UiManager::playTransitionWipe() {
  // Smooth progressive dual-band cyber curtain sweep across the active viewport
  const int16_t yStart = 24;
  const int16_t yEnd   = _h - 18;
  const int16_t step   = 12;
  for (int16_t y = yStart; y < yEnd; y += step) {
    _tft->fillRect(0, y, _w, 2, COL_CYAN);
    if (y > yStart) {
      _tft->fillRect(0, y - step, _w, step, COL_BG);
    }
    delay(2);
  }
  _tft->fillRect(0, max<int16_t>(yStart, yEnd - step), _w, step, COL_BG);
}

void UiManager::switchScreen(ScreenId next) {
  if (_screen != SCREEN_BOOT) {
    playTransitionWipe();
  }
  _screen        = next;
  _cursor        = 0;
  _scrollTop     = 0;
  _dirtyFull     = true;
  _dirtyContent  = false;
  _lastDrawnDock = 255;
  _launchPrevCur = -1;
  _launchPage    = -1;
  pcMon.setActive(next == SCREEN_PC_MON ||
                  (next == SCREEN_APP_VIEW && CYBER_ICONS[_activeAppIcon].category == 1));
  if (next == SCREEN_TOUCH_TEST) {
    _touchTestItem = 0;
  }
}

void UiManager::drawStatusPill(int16_t x, int16_t y, const char* text, uint16_t bgCol, uint16_t fgCol) {
  int16_t tw = (int16_t)strlen(text) * 6;
  int16_t pw = tw + 8;
  _tft->fillRoundRect(x, y, pw, 12, 2, bgCol);
  _tft->setTextSize(1);
  _tft->setTextColor(fgCol, bgCol);
  _tft->setCursor(x + 4, y + 2);
  _tft->print(text);
}

void UiManager::drawHealthBadge(int16_t x, int16_t y) {
  uint32_t freeHeap = ESP.getFreeHeap();
  uint16_t col = COL_GREEN;
  if (freeHeap < 35000) {
    col = COL_RED;
  } else if (!netMgr.isConnected() && settingsMgr.data().wifiSsid.length() > 0) {
    col = COL_AMBER;
  }
  _tft->fillCircle(x, y + 5, 3, col);
}

void UiManager::drawChrome(const char* title, const char* hint) {
  _tft->fillScreen(COL_BG);

  // Top header bar (short titles prevent any collision with right-aligned pills)
  _tft->fillRect(0, 0, _w, 22, COL_PANEL);
  _tft->drawFastHLine(0, 22, _w, COL_CYAN);
  _tft->fillRect(0, 0, 4, 22, COL_CYAN);

  _tft->setTextSize(1);
  _tft->setTextColor(COL_CYAN, COL_PANEL);
  _tft->setCursor(8, 7);
  _tft->print(title);

  drawTopClockAndBadges();

  // Bottom touch hint bar
  _tft->fillRect(0, _h - 16, _w, 16, COL_PANEL);
  _tft->drawFastHLine(0, _h - 17, _w, COL_BORDER);
  _tft->setTextSize(1);
  _tft->setTextColor(COL_MUTED, COL_PANEL);
  _tft->setCursor(6, _h - 12);
  _tft->print(hint);
}

void UiManager::drawTopClockAndBadges() {
  if (_screen == SCREEN_BOOT) return;

  // Wi-Fi Pill
  const char* wfTxt = "WF";
  uint16_t wfBg = COL_DARK_GRAY;
  uint16_t wfFg = COL_MUTED;
  if (!netMgr.isRadioEnabled()) {
    wfTxt = "NO";
  } else if (netMgr.isConnected()) {
    wfTxt = "WF";
    wfBg = COL_GREEN;
    wfFg = COL_BG;
  } else if (netMgr.isPortalActive()) {
    wfTxt = "AP";
    wfBg = COL_CYAN;
    wfFg = COL_BG;
  } else {
    wfTxt = "WF";
    wfBg = COL_AMBER;
    wfFg = COL_BG;
  }
  drawStatusPill(_w - 114, 5, wfTxt, wfBg, wfFg);

  // BLE Pill
  uint16_t blBg = bleMgr.isScanning() ? COL_CYAN : (bleMgr.isInitialized() ? COL_PANEL_ALT : COL_DARK_GRAY);
  uint16_t blFg = bleMgr.isScanning() ? COL_BG : (bleMgr.isInitialized() ? COL_GREEN : COL_MUTED);
  drawStatusPill(_w - 90, 5, "BL", blBg, blFg);

  // Health indicator dot
  drawHealthBadge(_w - 64, 5);

  // Mini clock HH:MM (green when NTP synced, white when local uptime)
  char tBuf[20], dBuf[28];
  netMgr.getClockStrings(tBuf, sizeof(tBuf), dBuf, sizeof(dBuf));
  tBuf[5] = '\0';
  _tft->setTextSize(1);
  _tft->setTextColor(netMgr.isNtpSynced() ? COL_GREEN : COL_WHITE, COL_PANEL);
  _tft->setCursor(_w - 54, 7);
  _tft->print(tBuf);
  _tft->setTextColor(netMgr.isNtpSynced() ? COL_CYAN : COL_AMBER, COL_PANEL);
  _tft->print(netMgr.isNtpSynced() ? "N" : "L");
}

void UiManager::drawHeroClock(int16_t x, int16_t y, const char* timeStr, uint16_t fg, uint16_t bg) {
  // 140 x 24 RGB565 sprite (~6.7 KB) for crisp FreeMonoBold12pt7b rendering with zero flicker
  GFXcanvas16 canvas(140, 24);
  canvas.fillScreen(bg);
  canvas.setFont(&FreeMonoBold12pt7b);
  canvas.setTextColor(fg);
  canvas.setCursor(2, 19);
  canvas.print(timeStr);
  _tft->drawRGBBitmap(x, y, canvas.getBuffer(), 140, 24);
}

void UiManager::drawSignalBars(int16_t x, int16_t y, int32_t rssi, int16_t maxH) {
  int bars = 0;
  if (rssi > -55) bars = 4;
  else if (rssi > -68) bars = 3;
  else if (rssi > -80) bars = 2;
  else if (rssi > -92) bars = 1;

  uint16_t col = (bars >= 3) ? COL_GREEN : (bars == 2 ? COL_AMBER : COL_RED);
  for (int i = 0; i < 4; ++i) {
    int16_t bh = (maxH * (i + 1)) / 4;
    int16_t bx = x + i * 5;
    int16_t by = y + (maxH - bh);
    _tft->fillRect(bx, by, 3, bh, (i < bars) ? col : COL_DARK_GRAY);
  }
}

void UiManager::drawProgressBar(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t pct, uint16_t fillCol) {
  pct = constrain(pct, 0, 100);
  _tft->drawRect(x, y, w, h, COL_BORDER);
  int16_t innerW = w - 2;
  int16_t fillW  = (innerW * pct) / 100;
  if (fillW > 0) {
    _tft->fillRect(x + 1, y + 1, fillW, h - 2, fillCol);
  }
  if (fillW < innerW) {
    _tft->fillRect(x + 1 + fillW, y + 1, innerW - fillW, h - 2, COL_BG);
  }
}

void UiManager::drawPanel(int16_t x, int16_t y, int16_t w, int16_t h, const char* title, uint16_t borderCol) {
  _tft->fillRect(x, y, w, h, COL_PANEL);
  _tft->drawRect(x, y, w, h, borderCol);
  _tft->drawFastHLine(x, y, 10, COL_CYAN);
  _tft->drawFastVLine(x, y, 10, COL_CYAN);
  _tft->drawFastHLine(x + w - 10, y + h - 1, 10, COL_CYAN);
  _tft->fillRect(x + 8, y - 4, (int16_t)strlen(title) * 6 + 8, 9, COL_BG);
  _tft->setTextSize(1);
  _tft->setTextColor(COL_CYAN, COL_BG);
  _tft->setCursor(x + 12, y - 3);
  _tft->print(title);
}

// ============================================================================
// HOME DASHBOARD
// ============================================================================
void UiManager::drawHomeDockTile(uint8_t idx, bool selected) {
  if (idx >= HOME_DOCK_COUNT) return;
  int16_t bx = 0, by = 0, tileW = 0, tileH = 0;
  if (_w <= 240) {
    // Portrait 240x320: 4x2 grid of crisp 32x32 RGB565 icons above footer
    const int16_t cols  = 4;
    const int16_t startX = 6;
    const int16_t startY = 225;
    tileW = 54;
    tileH = 36;
    const int16_t gapX = 4;
    const int16_t gapY = 3;
    int16_t col = idx % cols;
    int16_t row = idx / cols;
    bx = startX + col * (tileW + gapX);
    by = startY + row * (tileH + gapY);
  } else {
    // Landscape 320x240: single 8x1 row of 32x32 RGB565 icons
    const int16_t startX = 9;
    tileW = 36;
    tileH = 36;
    const int16_t gapX = 2;
    bx = startX + idx * (tileW + gapX);
    by = 184;
  }

  _tft->fillRect(bx, by, tileW, tileH, COL_BG);
  const CyberNavIcon& nav = NAV_ICONS[idx];
  int16_t ix = bx + (tileW - NAV_ICON_W32) / 2;
  int16_t iy = by + (tileH - NAV_ICON_H32) / 2;
  _tft->drawRGBBitmap(ix, iy, nav.bmp32, NAV_ICON_W32, NAV_ICON_H32);

  if (selected) {
    _tft->drawRect(bx, by, tileW, tileH, COL_CYAN);
    _tft->drawRect(bx + 1, by + 1, tileW - 2, tileH - 2, COL_CYAN);
    // Corner pips + side glow bars (on wider portrait tiles) highlight selection clearly
    _tft->fillRect(bx, by, 5, 2, COL_WHITE);
    _tft->fillRect(bx + tileW - 5, by + tileH - 2, 5, 2, COL_WHITE);
    if (tileW >= 50) {
      _tft->fillRect(bx + 4, by + 10, 3, tileH - 20, COL_CYAN);
      _tft->fillRect(bx + tileW - 7, by + 10, 3, tileH - 20, COL_CYAN);
    }
  } else {
    _tft->drawRect(bx, by, tileW, tileH, COL_DARK_GRAY);
  }
}

void UiManager::renderHomeStatic() {
  drawChrome("CYBER // HOME", "1x:NEXT 2x:OPEN HOLD:HOME");
  int16_t pw = _w - 12;

  if (_w <= 240) {
    drawPanel(6, 28, pw, 56, "CHRONO // NTP", COL_BORDER);
    drawPanel(6, 89, pw, 58, "NET // WIRELESS", COL_BORDER);
    drawPanel(6, 152, pw, 68, "CORE // TELEMETRY", COL_BORDER);
  } else {
    int16_t half = (_w - 18) / 2;
    drawPanel(6, 30, half, 74, "CHRONO // NTP", COL_BORDER);
    drawPanel(12 + half, 30, half, 74, "NET // WIFI", COL_BORDER);
    drawPanel(6, 111, pw, 68, "CORE // TELEMETRY", COL_BORDER);
  }

  _lastDrawnDock = 255;
  renderHomeDynamic(true);
}

void UiManager::renderHomeDynamic(bool forceDock) {
  char tBuf[20], dBuf[28], upBuf[24], tzBuf[16];
  netMgr.getClockStrings(tBuf, sizeof(tBuf), dBuf, sizeof(dBuf));
  netMgr.getTzLabel(tzBuf, sizeof(tzBuf));
  formatUptime(upBuf, sizeof(upBuf));

  uint32_t freeHeap = ESP.getFreeHeap();
  uint32_t totalHeap = ESP.getHeapSize();
  uint8_t heapUsedPct = (totalHeap > 0) ? (uint8_t)(((totalHeap - freeHeap) * 100UL) / totalHeap) : 0;

  bool linked = netMgr.isConnected();

  if (_w <= 240) {
    // Clock panel: FreeMonoBold12pt7b hero clock + NTP badge + Date + Uptime
    drawHeroClock(12, 34, tBuf, COL_WHITE, COL_PANEL);
    drawStatusPill(_w - 76, 37, netMgr.isNtpSynced() ? "NTP SYNC" : "LOCAL",
                   netMgr.isNtpSynced() ? COL_GREEN : COL_AMBER, COL_BG);

    _tft->setTextSize(1);
    _tft->setTextColor(netMgr.isNtpSynced() ? COL_CYAN : COL_AMBER, COL_PANEL);
    _tft->setCursor(14, 60);
    _tft->printf("%-15s", dBuf);
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(_w - 76, 60);
    _tft->printf("%-10s", tzBuf);

    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(14, 72);
    _tft->print("UPTIME:");
    _tft->setTextColor(COL_CYAN, COL_PANEL);
    _tft->setCursor(60, 72);
    _tft->printf("%-24s", upBuf);

    // Network panel with clear Connected/Disconnected badge
    if (linked) {
      drawStatusPill(14, 97, "CONNECTED", COL_GREEN, COL_BG);
      drawSignalBars(_w - 36, 96, WiFi.RSSI(), 14);
      _tft->setTextSize(1);
      _tft->setTextColor(COL_WHITE, COL_PANEL);
      _tft->setCursor(82, 99);
      String ssid = WiFi.SSID();
      if (ssid.length() > 16) ssid = ssid.substring(0, 15) + "~";
      _tft->printf("%-16s", ssid.c_str());

      _tft->setTextColor(COL_CYAN, COL_PANEL);
      _tft->setCursor(14, 115);
      _tft->printf("IP: %-15s  %4ddBm", WiFi.localIP().toString().c_str(), WiFi.RSSI());

      _tft->setTextColor(COL_MUTED, COL_PANEL);
      _tft->setCursor(14, 131);
      _tft->print("INTERNET:");
      uint16_t wanBg = (netMgr.getWanStatus() == WAN_ONLINE) ? COL_GREEN :
                       (netMgr.getWanStatus() == WAN_TESTING ? COL_CYAN : COL_AMBER);
      char wanPill[20];
      if (netMgr.getWanStatus() == WAN_ONLINE) {
        snprintf(wanPill, sizeof(wanPill), "ONLINE %lums", (unsigned long)netMgr.getWanLatencyMs());
      } else {
        snprintf(wanPill, sizeof(wanPill), "%s", netMgr.getWanStatusText());
      }
      drawStatusPill(74, 129, wanPill, wanBg, COL_BG);
      _tft->fillRect(74 + (int16_t)strlen(wanPill) * 6 + 9, 129, _w - 92 - (int16_t)strlen(wanPill) * 6, 13, COL_PANEL);
    } else {
      const char* netBadge = !netMgr.isRadioEnabled() ? "RADIO OFF" :
                             (netMgr.isPortalActive() ? "PORTAL AP" : "DISCONNECTED");
      uint16_t netBg = !netMgr.isRadioEnabled() ? COL_DARK_GRAY :
                       (netMgr.isPortalActive() ? COL_CYAN : COL_RED);
      uint16_t netFg = !netMgr.isRadioEnabled() ? COL_MUTED :
                       (netMgr.isPortalActive() ? COL_BG : COL_WHITE);
      drawStatusPill(14, 97, netBadge, netBg, netFg);
      _tft->fillRect(100, 96, _w - 110, 16, COL_PANEL);

      _tft->setTextSize(1);
      _tft->setTextColor(COL_WHITE, COL_PANEL);
      _tft->setCursor(14, 115);
      _tft->printf("STATE: %-25s", netMgr.getWifiStateText());
      _tft->setTextColor(COL_MUTED, COL_PANEL);
      _tft->setCursor(14, 130);
      _tft->print(netMgr.isPortalActive() ? "AP: CYBERDECK-CFG 192.168.4.1  " : "Open DIAG/CFG to setup Wi-Fi   ");
    }

    // Core Telemetry panel
    _tft->setTextSize(1);
    _tft->setTextColor(COL_WHITE, COL_PANEL);
    _tft->setCursor(14, 161);
    _tft->printf("CPU: %3lu MHz   TEMP: %5.1fC   ", (unsigned long)ESP.getCpuFreqMHz(), (double)temperatureRead());

    _tft->setCursor(14, 173);
    _tft->printf("HEAP: %3lu/%3lu KB (%2u%% used)   ",
                 (unsigned long)(freeHeap / 1024),
                 (unsigned long)(totalHeap / 1024), heapUsedPct);
    drawProgressBar(14, 183, _w - 28, 7, heapUsedPct, (heapUsedPct > 80) ? COL_AMBER : COL_CYAN);

    _tft->setCursor(14, 195);
    _tft->setTextColor(bleMgr.isScanning() ? COL_CYAN : COL_GREEN, COL_PANEL);
    _tft->printf("BLE: %-4s (%2u)  ", bleMgr.isScanning() ? "SCAN" : "RDY", bleMgr.getDeviceCount());

    _tft->setTextColor(settingsMgr.isNvsReady() ? COL_GREEN : COL_AMBER, COL_PANEL);
    _tft->setCursor(124, 195);
    _tft->printf("NVS: %-10s", settingsMgr.isNvsReady() ? "OK" : "ERR");

    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(14, 207);
    _tft->printf("DRV:%-9s  MIN_HEAP:%3luKB", _driverName, (unsigned long)(ESP.getMinFreeHeap() / 1024));
  } else {
    int16_t half = (_w - 18) / 2;
    drawHeroClock(10, 39, tBuf, COL_WHITE, COL_PANEL);
    _tft->setTextSize(1);
    _tft->setTextColor(netMgr.isNtpSynced() ? COL_GREEN : COL_AMBER, COL_PANEL);
    _tft->setCursor(12, 68);
    _tft->printf("%-16s %-8s", dBuf, netMgr.isNtpSynced() ? "NTP" : "LOC");
    _tft->setTextColor(COL_CYAN, COL_PANEL);
    _tft->setCursor(12, 84);
    _tft->printf("UP %-18s", upBuf);

    int16_t rx = 18 + half;
    drawStatusPill(rx, 42, linked ? "CONNECTED" : (netMgr.isPortalActive() ? "PORTAL AP" : "OFFLINE"),
                   linked ? COL_GREEN : (netMgr.isPortalActive() ? COL_CYAN : COL_RED),
                   (linked || netMgr.isPortalActive()) ? COL_BG : COL_WHITE);
    if (linked) {
      drawSignalBars(_w - 34, 41, WiFi.RSSI(), 12);
      _tft->setTextColor(COL_WHITE, COL_PANEL);
      _tft->setCursor(rx, 60);
      _tft->printf("IP: %-15s", WiFi.localIP().toString().c_str());
      _tft->setTextColor(COL_CYAN, COL_PANEL);
      _tft->setCursor(rx, 76);
      _tft->printf("%ddBm | WAN: %-9s", WiFi.RSSI(), netMgr.getWanStatusText());
    } else {
      _tft->setTextColor(COL_MUTED, COL_PANEL);
      _tft->setCursor(rx, 60);
      _tft->printf("%-21s", netMgr.getWifiStateText());
      _tft->setCursor(rx, 76);
      _tft->print("AP: CYBERDECK-CFG    ");
    }

    _tft->setTextColor(COL_WHITE, COL_PANEL);
    _tft->setCursor(14, 124);
    _tft->printf("CPU:%3luMHz HEAP:%3lu/%3luK MIN:%3luK T:%.1fC ",
                 (unsigned long)ESP.getCpuFreqMHz(),
                 (unsigned long)(freeHeap / 1024),
                 (unsigned long)(totalHeap / 1024),
                 (unsigned long)(ESP.getMinFreeHeap() / 1024),
                 (double)temperatureRead());
    drawProgressBar(14, 138, _w - 28, 8, heapUsedPct, (heapUsedPct > 80) ? COL_AMBER : COL_CYAN);
    _tft->setCursor(14, 155);
    _tft->setTextColor(COL_GREEN, COL_PANEL);
    _tft->printf("BLE:%-4s(%2u)  NVS:%s  DRV:%-10s",
                 bleMgr.isScanning() ? "SCAN" : "RDY", bleMgr.getDeviceCount(),
                 settingsMgr.isNvsReady() ? "OK " : "ERR", _driverName);
  }

  if (forceDock || _lastDrawnDock != _homeDockIdx) {
    if (forceDock || _lastDrawnDock >= HOME_DOCK_COUNT) {
      for (uint8_t i = 0; i < HOME_DOCK_COUNT; ++i) {
        drawHomeDockTile(i, i == _homeDockIdx);
      }
    } else {
      drawHomeDockTile(_lastDrawnDock, false);
      drawHomeDockTile(_homeDockIdx, true);
    }
    _lastDrawnDock = _homeDockIdx;

    // Footer right-side active icon pill: clears old label and highlights current selection
    _tft->fillRect(_w - 50, _h - 14, 46, 12, COL_PANEL);
    char tag[10];
    snprintf(tag, sizeof(tag), "[%s]", HOME_DOCK_LABELS[_homeDockIdx]);
    int16_t tw = (int16_t)strlen(tag) * 6;
    drawStatusPill(_w - tw - 12, _h - 14, tag, COL_CYAN, COL_BG);
  }
}

// ============================================================================
// CYBERDECK APPLICATION LAUNCHER (6 Categories, 58 Colorful PROGMEM Icons)
// ============================================================================
void UiManager::drawLauncherTile(
    int16_t slot, int16_t cols, int16_t startX, int16_t startY,
    int16_t tileW, int16_t tileH, int16_t gapX, int16_t gapY,
    int16_t itemIdx, const uint8_t* catIcons, uint8_t catCount, bool selected) {
  int16_t col = slot % cols;
  int16_t row = slot / cols;
  int16_t tx  = startX + col * (tileW + gapX);
  int16_t ty  = startY + row * (tileH + gapY);

  uint16_t bgCol = selected ? COL_PANEL_ALT : COL_BG;
  _tft->fillRect(tx, ty, tileW, tileH, bgCol);

  if (itemIdx < catCount) {
    const CyberIconMeta& meta = CYBER_ICONS[catIcons[itemIdx]];
    int16_t ix = tx + (tileW - ICON_THUMB_W) / 2;
    int16_t iy = ty + 4;
    _tft->drawRGBBitmap(ix, iy, meta.bitmap, ICON_THUMB_W, ICON_THUMB_H);

    // Selected icon highlight frame + corner ticks
    if (selected) {
      _tft->drawRect(tx, ty, tileW, tileH, COL_CYAN);
      _tft->drawRect(tx + 1, ty + 1, tileW - 2, tileH - 2, COL_WHITE);
      _tft->fillRect(tx, ty, 8, 3, COL_CYAN);
      _tft->fillRect(tx + tileW - 8, ty + tileH - 3, 8, 3, COL_CYAN);
    } else {
      _tft->drawRect(tx, ty, tileW, tileH, COL_DARK_GRAY);
    }

    // Centered app name
    char lbl[12];
    strlcpy(lbl, meta.label, sizeof(lbl));
    int16_t lw = (int16_t)strlen(lbl) * 6;
    _tft->setTextSize(1);
    _tft->setTextColor(selected ? COL_CYAN : COL_WHITE, bgCol);
    _tft->setCursor(tx + max<int16_t>(2, (tileW - lw) / 2), ty + 5 + ICON_THUMB_H + 5);
    _tft->print(lbl);
  } else {
    // Dedicated NEXT CATEGORY tile at end of category
    _tft->fillRoundRect(tx + 13, ty + 6, 48, 48, 10, selected ? COL_CYAN : COL_PANEL);
    _tft->drawRoundRect(tx + 13, ty + 6, 48, 48, 10, COL_CYAN);
    _tft->setTextSize(2);
    _tft->setTextColor(selected ? COL_BG : COL_CYAN, selected ? COL_CYAN : COL_PANEL);
    _tft->setCursor(tx + 25, ty + 23);
    _tft->print(">>");
    _tft->setTextSize(1);
    _tft->setTextColor(selected ? COL_CYAN : COL_MUTED, bgCol);
    const char* nxt = "NEXT CAT";
    _tft->setCursor(tx + (tileW - (int16_t)strlen(nxt) * 6) / 2, ty + 58);
    _tft->print(nxt);
    if (selected) {
      _tft->drawRect(tx, ty, tileW, tileH, COL_CYAN);
    }
  }
}

void UiManager::renderLauncherContent() {
  uint8_t catIcons[12];
  uint8_t catCount = collectCatIcons(_launchCat, catIcons, 12);
  uint8_t totalItems = catCount + 1; // Icons + NEXT CAT tile

  bool landscape = (_h <= 240);
  int16_t cols   = landscape ? 4 : 3;
  int16_t rows   = landscape ? 2 : 3;
  int16_t perPage = cols * rows;

  int16_t page = _cursor / perPage;
  int16_t totalPages = (totalItems + perPage - 1) / perPage;

  int16_t tileW = 74;
  int16_t tileH = landscape ? 80 : 78;
  int16_t gapX  = landscape ? 4 : 3;
  int16_t gapY  = landscape ? 4 : 3;
  int16_t gridW = cols * tileW + (cols - 1) * gapX;
  int16_t startX = (_w - gridW) / 2;
  int16_t startY = 58;

  // Fast incremental update if still on same page (only redraw previous + new tile!)
  if (_launchPage == page && _launchPrevCur >= 0 && _launchPrevCur != _cursor) {
    int16_t prevSlot = _launchPrevCur - page * perPage;
    int16_t newSlot  = _cursor - page * perPage;
    if (prevSlot >= 0 && prevSlot < perPage) {
      drawLauncherTile(prevSlot, cols, startX, startY, tileW, tileH, gapX, gapY,
                       _launchPrevCur, catIcons, catCount, false);
    }
    if (newSlot >= 0 && newSlot < perPage) {
      drawLauncherTile(newSlot, cols, startX, startY, tileW, tileH, gapX, gapY,
                       _cursor, catIcons, catCount, true);
    }
    _launchPrevCur = _cursor;
    return;
  }

  _launchPage    = page;
  _launchPrevCur = _cursor;

  // Clear launcher viewport (keep top chrome and bottom hint intact)
  _tft->fillRect(0, 23, _w, _h - 40, COL_BG);

  // 6 Category Tabs bar
  int16_t tabW = (_w - 12) / ICON_CAT_COUNT;
  int16_t tabX0 = (_w - tabW * ICON_CAT_COUNT) / 2;
  for (uint8_t c = 0; c < ICON_CAT_COUNT; ++c) {
    int16_t bx = tabX0 + c * tabW;
    bool act = (c == _launchCat);
    _tft->fillRect(bx + 1, 25, tabW - 2, 16, act ? COL_CYAN : COL_PANEL);
    _tft->drawRect(bx + 1, 25, tabW - 2, 16, act ? COL_WHITE : COL_BORDER);
    _tft->setTextSize(1);
    _tft->setTextColor(act ? COL_BG : COL_MUTED, act ? COL_CYAN : COL_PANEL);
    int16_t lw = (int16_t)strlen(ICON_CAT_SHORT[c]) * 6;
    _tft->setCursor(bx + (tabW - lw) / 2, 29);
    _tft->print(ICON_CAT_SHORT[c]);
  }

  // Category full name + Page indicator
  _tft->setTextSize(1);
  _tft->setTextColor(COL_CYAN, COL_BG);
  _tft->setCursor(8, 45);
  _tft->print(ICON_CAT_NAMES[_launchCat]);
  _tft->setTextColor(COL_MUTED, COL_BG);
  char pgBuf[16];
  snprintf(pgBuf, sizeof(pgBuf), "PG %d/%d", (int)(page + 1), (int)totalPages);
  _tft->setCursor(_w - 8 - (int16_t)strlen(pgBuf) * 6, 45);
  _tft->print(pgBuf);

  int16_t pageStart = page * perPage;
  for (int16_t slot = 0; slot < perPage; ++slot) {
    int16_t idx = pageStart + slot;
    if (idx >= totalItems) break;
    drawLauncherTile(slot, cols, startX, startY, tileW, tileH, gapX, gapY,
                     idx, catIcons, catCount, (idx == _cursor));
  }
}

void UiManager::launchIconApp(uint8_t iconIdx) {
  if (iconIdx >= ICON_TOTAL_COUNT) return;
  const char* id = CYBER_ICONS[iconIdx].id;

  // Map integrated hardware/system icons directly to their live screens
  if (strcmp(id, "system_info") == 0 || strcmp(id, "device_manager") == 0 || strcmp(id, "hardware_info") == 0) {
    switchScreen(SCREEN_SYS_MON);
  } else if (strcmp(id, "settings") == 0 || strcmp(id, "battery") == 0) {
    switchScreen(SCREEN_SETTINGS);
  } else if (strcmp(id, "diagnostics") == 0) {
    switchScreen(SCREEN_TOUCH_TEST);
  } else if (strcmp(id, "file_manager") == 0 || strcmp(id, "firmware_update") == 0 || strcmp(id, "storage_monitor") == 0) {
    switchScreen(SCREEN_STORAGE);
  } else if (strcmp(id, "cpu_monitor") == 0 || strcmp(id, "ram_monitor") == 0 ||
             strcmp(id, "gpu_monitor") == 0 || strcmp(id, "temperature") == 0 ||
             strcmp(id, "fan_speed") == 0 || strcmp(id, "network_speed") == 0 ||
             strcmp(id, "pc_uptime") == 0 || strcmp(id, "performance") == 0) {
    switchScreen(SCREEN_PC_MON);
  } else if (strcmp(id, "wifi_scanner") == 0 || strcmp(id, "signal_strength") == 0) {
    switchScreen(SCREEN_WIFI_SCAN);
    if (netMgr.getNetworkCount() == 0) netMgr.startScan();
  } else if (strcmp(id, "wifi_connected") == 0 || strcmp(id, "wifi_ap") == 0 ||
             strcmp(id, "network_diagnostics") == 0 || strcmp(id, "internet_status") == 0) {
    switchScreen(SCREEN_NET_DIAG);
  } else if (strcmp(id, "bluetooth") == 0 || strcmp(id, "bluetooth_scanner") == 0) {
    switchScreen(SCREEN_BLE_SCAN);
  } else if (strcmp(id, "clock") == 0 || strcmp(id, "calendar") == 0) {
    switchScreen(SCREEN_HOME);
  } else {
    _activeAppIcon = iconIdx;
    switchScreen(SCREEN_APP_VIEW);
  }
}

void UiManager::renderAppViewStatic() {
  const CyberIconMeta& meta = CYBER_ICONS[_activeAppIcon];
  drawChrome("CYBER // APP", "1x:NEXT  2x:SELECT  HOLD:HOME");
  drawPanel(6, 28, _w - 12, _h - 78, ICON_CAT_NAMES[meta.category], COL_BORDER);
  _tft->drawRGBBitmap(16, 42, meta.bitmap, ICON_THUMB_W, ICON_THUMB_H);

  _tft->setTextSize(2);
  _tft->setTextColor(COL_CYAN, COL_PANEL);
  _tft->setCursor(74, 46);
  _tft->print(meta.label);

  _tft->setTextSize(1);
  _tft->setTextColor(COL_MUTED, COL_PANEL);
  _tft->setCursor(74, 68);
  _tft->printf("ID: %s", meta.id);
  _tft->setCursor(74, 80);
  _tft->print(netMgr.isConnected() ? "NET: LAN ONLINE" : "NET: STANDALONE");

  renderAppViewDynamic();
}

void UiManager::renderAppViewDynamic() {
  const CyberIconMeta& meta = CYBER_ICONS[_activeAppIcon];
  int16_t y = 104;
  _tft->setTextSize(1);
  _tft->setTextColor(COL_WHITE, COL_PANEL);
  _tft->setCursor(16, y);

  if (meta.category == 3) {
    // AI Assistants live context
    _tft->printf("LOCAL HOST: %s:%u", settingsMgr.data().pcHost.c_str(), (unsigned)settingsMgr.data().pcPort);
    _tft->setCursor(16, y + 16);
    _tft->setTextColor(netMgr.isConnected() ? COL_GREEN : COL_AMBER, COL_PANEL);
    _tft->printf("WIFI LINK : %s", netMgr.isConnected() ? WiFi.localIP().toString().c_str() : "OFFLINE");
    _tft->setCursor(16, y + 32);
    _tft->setTextColor(COL_CYAN, COL_PANEL);
    _tft->printf("HEAP FREE : %lu KB", (unsigned long)(ESP.getFreeHeap() / 1024UL));
  } else if (meta.category == 0) {
    // Terminal / Cmd / Logs live console lines
    _tft->printf("cyberdeck@esp32c3:~$ %s", meta.id);
    _tft->setCursor(16, y + 16);
    _tft->setTextColor(COL_GREEN, COL_PANEL);
    _tft->printf("CPU %luMHz | HEAP %luK | %s",
                 (unsigned long)ESP.getCpuFreqMHz(),
                 (unsigned long)(ESP.getFreeHeap() / 1024UL),
                 netMgr.getWifiStateText());
    _tft->setCursor(16, y + 32);
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->printf("HTTP PORT 80: %s", netMgr.isHttpServerRunning() ? "ACTIVE" : "IDLE");
  } else {
    _tft->printf("APP MODULE: %-18s", meta.label);
    _tft->setCursor(16, y + 16);
    _tft->setTextColor(COL_CYAN, COL_PANEL);
    _tft->printf("HTTP PORTAL: http://%s/", netMgr.isConnected() ? WiFi.localIP().toString().c_str() : "192.168.4.1");
    _tft->setCursor(16, y + 32);
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->printf("MCU: %s | FLASH: %luMB", ESP.getChipModel(), (unsigned long)(ESP.getFlashChipSize() / (1024 * 1024)));
  }

  const char* btns[2] = {"BACK APPS", "HOME"};
  int16_t bw = (_w - 18) / 2;
  int16_t by = _h - 44;
  for (int i = 0; i < 2; ++i) {
    int16_t bx = 6 + i * (bw + 6);
    bool sel = (_cursor == i);
    _tft->fillRect(bx, by, bw, 22, sel ? COL_CYAN : COL_PANEL);
    _tft->drawRect(bx, by, bw, 22, sel ? COL_WHITE : COL_BORDER);
    _tft->setTextColor(sel ? COL_BG : COL_CYAN, sel ? COL_CYAN : COL_PANEL);
    int16_t lw = (int16_t)strlen(btns[i]) * 6;
    _tft->setCursor(bx + (bw - lw) / 2, by + 7);
    _tft->print(btns[i]);
  }
}

// ============================================================================
// WIFI SCANNER (Partial content refresh — no full-screen flash)
// ============================================================================
void UiManager::renderWifiScanContent() {
  int16_t y = 26;
  _tft->fillRect(0, 24, _w, _h - 42, COL_BG);

  _tft->setTextSize(1);
  _tft->setTextColor(netMgr.isScanning() ? COL_CYAN : COL_GREEN, COL_BG);
  _tft->setCursor(8, y + 2);
  _tft->printf("APs: %-2u  %s", netMgr.getNetworkCount(),
               !netMgr.isRadioEnabled() ? "RADIO OFF" : (netMgr.isScanning() ? "SCANNING..." : "READY"));

  drawStatusPill(_w - 78, y, netMgr.isConnected() ? "LINKED" : "NO LINK",
                 netMgr.isConnected() ? COL_GREEN : COL_DARK_GRAY,
                 netMgr.isConnected() ? COL_BG : COL_MUTED);

  y += 16;
  bool selRescan = (_cursor == 0);
  bool selBack   = (_cursor == 1);
  _tft->fillRect(8, y, 76, 18, selRescan ? COL_CYAN : COL_PANEL);
  _tft->drawRect(8, y, 76, 18, COL_CYAN);
  _tft->setTextColor(selRescan ? COL_BG : COL_CYAN, selRescan ? COL_CYAN : COL_PANEL);
  _tft->setCursor(18, y + 5);
  _tft->print("RESCAN");

  _tft->fillRect(92, y, 64, 18, selBack ? COL_CYAN : COL_PANEL);
  _tft->drawRect(92, y, 64, 18, COL_BORDER);
  _tft->setTextColor(selBack ? COL_BG : COL_WHITE, selBack ? COL_CYAN : COL_PANEL);
  _tft->setCursor(108, y + 5);
  _tft->print("BACK");

  y += 24;
  int16_t listH = _h - 20 - y;
  int16_t rowH  = 25;
  uint8_t maxRows = max<int16_t>(1, listH / rowH);
  uint8_t total = netMgr.getNetworkCount();

  int16_t selNet = _cursor - 2;
  if (selNet >= 0) {
    if (selNet < _scrollTop) _scrollTop = selNet;
    if (selNet >= _scrollTop + maxRows) _scrollTop = selNet - maxRows + 1;
  } else {
    _scrollTop = 0;
  }

  if (total == 0) {
    _tft->setTextColor(COL_MUTED, COL_BG);
    _tft->setCursor(12, y + 14);
    _tft->print(netMgr.isScanning() ? "Scanning 2.4GHz channels..." : "No APs cached. Double-tap RESCAN.");
    return;
  }

  String curSsid = netMgr.isConnected() ? WiFi.SSID() : String("");
  for (uint8_t r = 0; r < maxRows && (_scrollTop + r) < total; ++r) {
    uint8_t idx = _scrollTop + r;
    const WifiNetInfo& ap = netMgr.getNetwork(idx);
    int16_t ry = y + r * rowH;
    bool sel = ((int16_t)idx == selNet);
    bool isCurrent = (curSsid.length() > 0 && ap.ssid == curSsid);

    _tft->fillRect(6, ry, _w - 12, rowH - 2, sel ? COL_PANEL_ALT : COL_PANEL);
    _tft->drawRect(6, ry, _w - 12, rowH - 2, sel ? COL_CYAN : (isCurrent ? COL_GREEN : COL_BORDER));
    _tft->fillRect(6, ry, 3, rowH - 2, isCurrent ? COL_GREEN : (sel ? COL_CYAN : COL_BORDER));

    _tft->setTextColor(sel ? COL_CYAN : COL_WHITE, sel ? COL_PANEL_ALT : COL_PANEL);
    _tft->setCursor(12, ry + 3);
    String s = ap.ssid;
    uint8_t maxCh = (_w <= 240) ? (isCurrent ? 14 : 20) : 28;
    if (s.length() > maxCh) s = s.substring(0, maxCh - 1) + "~";
    _tft->print(s);

    if (isCurrent) {
      _tft->setTextColor(COL_GREEN, sel ? COL_PANEL_ALT : COL_PANEL);
      _tft->print(" *LINK");
    }

    _tft->setTextColor(COL_MUTED, sel ? COL_PANEL_ALT : COL_PANEL);
    _tft->setCursor(12, ry + 13);
    _tft->printf("CH%-2u  %-5s  %ddBm", ap.channel, CyberNetManager::authModeName(ap.authMode), (int)ap.rssi);

    drawSignalBars(_w - 30, ry + 5, ap.rssi, 14);
  }
}

// ============================================================================
// NETWORK DIAGNOSTICS
// ============================================================================
void UiManager::renderNetDiagContent() {
  _tft->fillRect(0, 24, _w, _h - 42, COL_BG);

  int16_t pw = _w - 12;
  bool landscape = (_h <= 240);
  int16_t panelH = landscape ? 128 : 154;
  drawPanel(6, 28, pw, panelH, "LINK // WAN PROBE", COL_BORDER);

  bool linked = netMgr.isConnected();
  String ssidStr = linked ? WiFi.SSID() :
    (settingsMgr.data().wifiSsid.length() ? settingsMgr.data().wifiSsid : String("<NOT SET>"));
  if (ssidStr.length() > 21) ssidStr = ssidStr.substring(0, 20) + "~";

  char rssiBuf[24];
  if (linked) {
    int rssi = WiFi.RSSI();
    int qual = constrain(map(rssi, -100, -50, 0, 100), 0, 100);
    snprintf(rssiBuf, sizeof(rssiBuf), "%d dBm (%d%%)", rssi, qual);
  } else {
    snprintf(rssiBuf, sizeof(rssiBuf), "-- dBm");
  }

  char wanBuf[28];
  if (netMgr.getWanStatus() == WAN_ONLINE) {
    snprintf(wanBuf, sizeof(wanBuf), "ONLINE (%lums)", (unsigned long)netMgr.getWanLatencyMs());
  } else {
    snprintf(wanBuf, sizeof(wanBuf), "%s", netMgr.getWanStatusText());
  }
  uint16_t wanCol = (netMgr.getWanStatus() == WAN_ONLINE) ? COL_GREEN :
                    (netMgr.getWanStatus() == WAN_TESTING ? COL_CYAN : COL_AMBER);

  String portalStr = netMgr.isPortalActive() ? String("192.168.4.1 (CFG)") : String("INACTIVE");

  _tft->setTextSize(1);
  if (!landscape) {
    drawStatusPill(14, 40, linked ? "CONNECTED" : (netMgr.isPortalActive() ? "PORTAL AP" : "DISCONNECTED"),
                   linked ? COL_GREEN : (netMgr.isPortalActive() ? COL_CYAN : COL_RED),
                   (linked || netMgr.isPortalActive()) ? COL_BG : COL_WHITE);
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(104, 42);
    _tft->print(netMgr.getWifiStateText());

    int16_t y = 58;
    auto row = [&](const char* k, const String& v, uint16_t vCol) {
      _tft->setTextColor(COL_MUTED, COL_PANEL);
      _tft->setCursor(14, y);
      _tft->print(k);
      _tft->setTextColor(vCol, COL_PANEL);
      _tft->setCursor(82, y);
      _tft->print(v);
      y += 17;
    };
    row("SSID:", ssidStr, COL_WHITE);
    row("LOCAL IP:", linked ? WiFi.localIP().toString() : String("0.0.0.0"), COL_CYAN);
    row("GATEWAY:", linked ? WiFi.gatewayIP().toString() : String("0.0.0.0"), COL_WHITE);
    row("DNS:", linked ? WiFi.dnsIP().toString() : String("0.0.0.0"), COL_WHITE);
    row("SIGNAL:", rssiBuf, linked ? COL_GREEN : COL_MUTED);
    row("INTERNET:", wanBuf, wanCol);
    row("PORTAL:", portalStr, netMgr.isPortalActive() ? COL_CYAN : COL_MUTED);
  } else {
    int16_t col2 = 166;
    auto cell = [&](int16_t x, int16_t y, const char* k, const String& v, uint16_t vc) {
      _tft->setTextColor(COL_MUTED, COL_PANEL);
      _tft->setCursor(x, y);
      _tft->print(k);
      _tft->setTextColor(vc, COL_PANEL);
      _tft->setCursor(x + 48, y);
      _tft->print(v);
    };
    cell(12, 42,  "ASSOC:", linked ? "CONNECTED" : "OFFLINE", linked ? COL_GREEN : COL_RED);
    cell(col2, 42, "RSSI:", rssiBuf, linked ? COL_GREEN : COL_MUTED);
    cell(12, 64,  "SSID:", ssidStr.length() > 15 ? ssidStr.substring(0, 14) + "~" : ssidStr, COL_WHITE);
    cell(col2, 64, "WAN:", wanBuf, wanCol);
    cell(12, 86,  "IP:", linked ? WiFi.localIP().toString() : String("0.0.0.0"), COL_CYAN);
    cell(col2, 86, "GW:", linked ? WiFi.gatewayIP().toString() : String("0.0.0.0"), COL_WHITE);
    cell(12, 108, "DNS:", linked ? WiFi.dnsIP().toString() : String("0.0.0.0"), COL_WHITE);
    cell(col2, 108, "AP:", portalStr, netMgr.isPortalActive() ? COL_CYAN : COL_MUTED);
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(12, 132);
    _tft->print(netMgr.isPortalActive() ? "Portal SSID: CYBERDECK-CFG (pass: cyberdeck)" : "Double-tap CFG AP to configure Wi-Fi via browser");
  }

  const char* btns[4] = {"TEST WAN", "RECONN", netMgr.isPortalActive() ? "STOP AP" : "CFG AP", "BACK"};
  int16_t bw = (_w - 18) / 2;
  int16_t btnH = landscape ? 20 : 22;
  int16_t by0 = _h - (landscape ? 64 : 74);
  for (int i = 0; i < 4; ++i) {
    int16_t bx = 6 + (i % 2) * (bw + 6);
    int16_t by = by0 + (i / 2) * (btnH + 4);
    bool sel = (_cursor == i);
    _tft->fillRect(bx, by, bw, btnH, sel ? COL_CYAN : COL_PANEL);
    _tft->drawRect(bx, by, bw, btnH, sel ? COL_WHITE : COL_BORDER);
    _tft->setTextColor(sel ? COL_BG : COL_CYAN, sel ? COL_CYAN : COL_PANEL);
    int16_t lw = (int16_t)strlen(btns[i]) * 6;
    _tft->setCursor(bx + (bw - lw) / 2, by + (btnH - 8) / 2);
    _tft->print(btns[i]);
  }
}

// ============================================================================
// BLUETOOTH LE SCANNER (Enhanced device cards & live scan status)
// ============================================================================
void UiManager::renderBleScanContent() {
  static const char SPIN_CH[4] = {'|', '/', '-', '\\'};
  _tft->fillRect(0, 24, _w, _h - 42, COL_BG);

  uint8_t total = bleMgr.getDeviceCount();
  int16_t y = 27;
  _tft->setTextSize(1);
  _tft->setTextColor(COL_WHITE, COL_BG);
  _tft->setCursor(8, y + 2);
  _tft->printf("FOUND: %2u", total);

  if (bleMgr.isScanning()) {
    char spBuf[16];
    snprintf(spBuf, sizeof(spBuf), "SCANNING %c", SPIN_CH[_spinStep % 4]);
    drawStatusPill(_w - 88, y, spBuf, COL_CYAN, COL_BG);
  } else {
    drawStatusPill(_w - 54, y, "IDLE", COL_PANEL_ALT, COL_GREEN);
  }

  y += 16;
  const char* labels[3] = {bleMgr.isScanning() ? "STOP" : "SCAN", "CLEAR", "BACK"};
  int16_t bw = (_w - 24) / 3;
  for (int i = 0; i < 3; ++i) {
    int16_t bx = 6 + i * (bw + 6);
    bool sel = (_cursor == i);
    _tft->fillRect(bx, y, bw, 18, sel ? COL_CYAN : COL_PANEL);
    _tft->drawRect(bx, y, bw, 18, sel ? COL_WHITE : COL_BORDER);
    _tft->setTextColor(sel ? COL_BG : COL_CYAN, sel ? COL_CYAN : COL_PANEL);
    int16_t lw = (int16_t)strlen(labels[i]) * 6;
    _tft->setCursor(bx + (bw - lw) / 2, y + 5);
    _tft->print(labels[i]);
  }

  y += 24;
  int16_t listH = _h - 20 - y;
  int16_t rowH  = 27;
  uint8_t maxRows = max<int16_t>(1, listH / rowH);

  int16_t selDev = _cursor - 3;
  if (selDev >= 0) {
    if (selDev < _scrollTop) _scrollTop = selDev;
    if (selDev >= _scrollTop + maxRows) _scrollTop = selDev - maxRows + 1;
  } else {
    _scrollTop = 0;
  }

  if (total == 0) {
    _tft->setTextColor(COL_MUTED, COL_BG);
    _tft->setCursor(12, y + 14);
    _tft->print(bleMgr.isScanning() ? "Listening for BLE advertisements..." : "No BLE devices. Double-tap SCAN.");
    return;
  }

  BleDeviceInfo d;
  const uint32_t now = millis();
  for (uint8_t r = 0; r < maxRows && (_scrollTop + r) < total; ++r) {
    uint8_t idx = _scrollTop + r;
    if (!bleMgr.getDeviceCopy(idx, d)) break;
    int16_t ry = y + r * rowH;
    bool sel = ((int16_t)idx == selDev);
    uint16_t rowBg = sel ? COL_PANEL_ALT : COL_PANEL;

    _tft->fillRect(6, ry, _w - 12, rowH - 2, rowBg);
    _tft->drawRect(6, ry, _w - 12, rowH - 2, sel ? COL_CYAN : COL_BORDER);
    // Left color accent bar: cyan for named devices, dim for anonymous beacons
    _tft->fillRect(6, ry, 3, rowH - 2, d.hasName ? COL_CYAN : COL_BORDER);

    // Line 1: Tag + Device Name
    _tft->setTextColor(d.hasName ? COL_CYAN : COL_MUTED, rowBg);
    _tft->setCursor(12, ry + 3);
    _tft->print(d.hasName ? "[ID] " : "[--] ");

    _tft->setTextColor(d.hasName ? COL_WHITE : COL_MUTED, rowBg);
    char nm[32];
    strlcpy(nm, d.name, sizeof(nm));
    uint8_t maxCh = (_w <= 240) ? 16 : 26;
    if (strlen(nm) > maxCh) {
      nm[maxCh - 1] = '~';
      nm[maxCh] = '\0';
    }
    _tft->print(nm);

    // Line 2: MAC + Age + RSSI
    uint32_t ageSec = (now >= d.lastSeenMs) ? ((now - d.lastSeenMs) / 1000UL) : 0;
    uint16_t rssiCol = (d.rssi > -60) ? COL_GREEN : (d.rssi > -78 ? COL_AMBER : COL_RED);
    _tft->setTextColor(COL_MUTED, rowBg);
    _tft->setCursor(12, ry + 14);
    _tft->printf("%s %lus ", d.addr, (unsigned long)ageSec);
    _tft->setTextColor(rssiCol, rowBg);
    _tft->printf("%ddB", d.rssi);

    drawSignalBars(_w - 30, ry + 5, d.rssi, 14);
  }
}

// ============================================================================
// SYSTEM MONITOR
// ============================================================================
void UiManager::renderSysMonStatic() {
  drawChrome("CYBER // SYS MON", "1x:NEXT  2x:ACT  HOLD:HOME");
  drawPanel(6, 28, _w - 12, _h - 78, "ESP32-C3 HARDWARE & MEMORY", COL_BORDER);
  renderSysMonDynamic();
}

void UiManager::renderSysMonDynamic() {
  int16_t panelH = _h - 78;
  _tft->setTextSize(1);

  esp_chip_info_t ci;
  esp_chip_info(&ci);

  char upBuf[24];
  formatUptime(upBuf, sizeof(upBuf));

  int16_t y = 42;
  auto line = [&](const char* k, const String& v, uint16_t c) {
    if (y + 10 > 28 + panelH - 4) return;
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(14, y);
    _tft->print(k);
    _tft->setTextColor(c, COL_PANEL);
    _tft->setCursor(96, y);
    _tft->printf("%-21s", v.c_str());
    y += 14;
  };

  char chipBuf[28];
  snprintf(chipBuf, sizeof(chipBuf), "%s r%d (%dC)", ESP.getChipModel(), ci.revision, ci.cores);
  line("CHIP:", chipBuf, COL_CYAN);
  line("CPU FREQ:", String(ESP.getCpuFreqMHz()) + " MHz", COL_WHITE);
  line("FLASH:", String(ESP.getFlashChipSize() / (1024 * 1024)) + " MB (" + String(ESP.getFlashChipSpeed() / 1000000) + "MHz)", COL_WHITE);
  line("FREE HEAP:", String(ESP.getFreeHeap() / 1024) + " KB / " + String(ESP.getHeapSize() / 1024) + " KB", COL_GREEN);
  line("MIN HEAP:", String(ESP.getMinFreeHeap() / 1024) + " KB", COL_AMBER);

  if (ESP.getPsramSize() > 0) {
    line("PSRAM:", String(ESP.getFreePsram() / 1024) + "/" + String(ESP.getPsramSize() / 1024) + " KB", COL_CYAN);
  }

  line("FW VER:", CYBERDECK_FW_VERSION, COL_WHITE);
  line("UPTIME:", upBuf, COL_CYAN);
  line("RESET:", getResetReasonStr(), COL_AMBER);
  line("TEMP:", String(temperatureRead(), 1) + " C", COL_WHITE);
  line("DISPLAY:", String(_driverName) + " (0x" + String(_displayId, HEX) + ")", COL_GREEN);

  int16_t chartY = y + 4;
  int16_t chartH = (28 + panelH - 8) - chartY;
  if (chartH >= 24) {
    int16_t cw = _w - 28;
    _tft->fillRect(15, chartY + 1, cw - 2, chartH - 2, COL_PANEL);
    _tft->drawRect(14, chartY, cw, chartH, COL_BORDER);
    uint16_t maxK = max<uint16_t>(1, (uint16_t)(ESP.getHeapSize() / 1024));
    for (uint8_t i = 0; i < HEAP_HIST_LEN - 1; ++i) {
      uint8_t i0 = (_heapHistHead + i) % HEAP_HIST_LEN;
      uint8_t i1 = (_heapHistHead + i + 1) % HEAP_HIST_LEN;
      int16_t x0 = 15 + ((cw - 2) * i) / (HEAP_HIST_LEN - 1);
      int16_t x1 = 15 + ((cw - 2) * (i + 1)) / (HEAP_HIST_LEN - 1);
      int16_t y0 = chartY + chartH - 2 - (((chartH - 4) * min(_heapHistKb[i0], maxK)) / maxK);
      int16_t y1 = chartY + chartH - 2 - (((chartH - 4) * min(_heapHistKb[i1], maxK)) / maxK);
      _tft->drawLine(x0, y0, x1, y1, COL_GREEN);
    }
  }

  const char* btns[2] = {"STORAGE", "BACK"};
  int16_t bw = (_w - 18) / 2;
  int16_t by = _h - 44;
  for (int i = 0; i < 2; ++i) {
    int16_t bx = 6 + i * (bw + 6);
    bool sel = (_cursor == i);
    _tft->fillRect(bx, by, bw, 22, sel ? COL_CYAN : COL_PANEL);
    _tft->drawRect(bx, by, bw, 22, sel ? COL_WHITE : COL_BORDER);
    _tft->setTextColor(sel ? COL_BG : COL_CYAN, sel ? COL_CYAN : COL_PANEL);
    int16_t lw = (int16_t)strlen(btns[i]) * 6;
    _tft->setCursor(bx + (bw - lw) / 2, by + 7);
    _tft->print(btns[i]);
  }
}

// ============================================================================
// STORAGE & MEMORY SCREEN
// ============================================================================
void UiManager::renderStorageStatic() {
  drawChrome("CYBER // MEM + NVS", "1x:NEXT  2x:ACT  HOLD:HOME");
  int16_t pw = _w - 12;
  bool landscape = (_h <= 240);
  drawPanel(6, 28, pw, landscape ? 82 : 108, "FLASH & FIRMWARE", COL_BORDER);
  drawPanel(6, landscape ? 116 : 144, pw, landscape ? 70 : 120, "RAM HEAP & NVS PREFS", COL_BORDER);
  renderStorageDynamic();
}

void UiManager::renderStorageDynamic() {
  bool landscape = (_h <= 240);
  uint32_t flashKB   = ESP.getFlashChipSize() / 1024UL;
  uint32_t sketchKB  = ESP.getSketchSize() / 1024UL;
  uint32_t freePartKB = ESP.getFreeSketchSpace() / 1024UL;
  uint32_t appPartKB = sketchKB + freePartKB;
  uint8_t  fwPct     = (appPartKB > 0) ? (uint8_t)((sketchKB * 100UL) / appPartKB) : 0;

  uint32_t totalHeapKB = ESP.getHeapSize() / 1024UL;
  uint32_t freeHeapKB  = ESP.getFreeHeap() / 1024UL;
  uint32_t minHeapKB   = ESP.getMinFreeHeap() / 1024UL;
  uint32_t maxAllocKB  = ESP.getMaxAllocHeap() / 1024UL;
  uint8_t  heapUsedPct = (totalHeapKB > 0) ? (uint8_t)(((totalHeapKB - freeHeapKB) * 100UL) / totalHeapKB) : 0;

  NvsInfo nvs = settingsMgr.getNvsStats();

  _tft->setTextSize(1);
  _tft->setTextColor(COL_WHITE, COL_PANEL);
  _tft->setCursor(14, 40);
  _tft->printf("TOTAL FLASH: %lu MB (%lu KB) @ %luMHz",
               (unsigned long)(flashKB / 1024UL), (unsigned long)flashKB,
               (unsigned long)(ESP.getFlashChipSpeed() / 1000000UL));

  _tft->setTextColor(COL_CYAN, COL_PANEL);
  _tft->setCursor(14, 54);
  _tft->printf("FW SIZE: %lu KB / %lu KB (%u%%)  ",
               (unsigned long)sketchKB, (unsigned long)appPartKB, fwPct);
  drawProgressBar(14, 66, _w - 28, 8, fwPct, COL_CYAN);

  if (!landscape) {
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(14, 80);
    _tft->printf("APP FREE: %lu KB   FW: %s", (unsigned long)freePartKB, CYBERDECK_FW_VERSION);
    _tft->setCursor(14, 96);
    _tft->printf("MD5: %.16s", ESP.getSketchMD5().c_str());
  } else {
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(14, 82);
    _tft->printf("APP FREE:%luK  FW:%s  MD5:%.10s",
                 (unsigned long)freePartKB, CYBERDECK_FW_VERSION, ESP.getSketchMD5().c_str());
  }

  int16_t py = landscape ? 128 : 156;
  _tft->setTextColor(COL_GREEN, COL_PANEL);
  _tft->setCursor(14, py);
  _tft->printf("FREE HEAP: %lu / %lu KB (%u%% used) ",
               (unsigned long)freeHeapKB, (unsigned long)totalHeapKB, heapUsedPct);

  drawProgressBar(14, py + 12, _w - 28, 8, heapUsedPct, (heapUsedPct > 80) ? COL_AMBER : COL_GREEN);

  _tft->setTextColor(COL_AMBER, COL_PANEL);
  _tft->setCursor(14, py + 24);
  _tft->printf("MIN HEAP: %lu KB   MAX BLK: %lu KB ",
               (unsigned long)minHeapKB, (unsigned long)maxAllocKB);

  if (!landscape) {
    _tft->setTextColor(settingsMgr.isNvsReady() ? COL_GREEN : COL_RED, COL_PANEL);
    _tft->setCursor(14, py + 40);
    _tft->printf("NVS STATUS: %-16s", settingsMgr.getNvsStatusText());

    _tft->setTextColor(COL_WHITE, COL_PANEL);
    _tft->setCursor(14, py + 54);
    if (nvs.ok) {
      _tft->printf("NVS ENTRIES: %lu/%lu (FREE %lu) ",
                   (unsigned long)nvs.usedEntries,
                   (unsigned long)nvs.totalEntries,
                   (unsigned long)nvs.freeEntries);
    } else {
      _tft->print("NVS ENTRIES: N/A                ");
    }

    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(14, py + 68);
    _tft->printf("NVS NS: cyberdeck  NS_CNT: %lu   ", (unsigned long)nvs.namespaceCount);

    if (ESP.getPsramSize() > 0) {
      _tft->setTextColor(COL_CYAN, COL_PANEL);
      _tft->setCursor(14, py + 82);
      _tft->printf("PSRAM: %lu / %lu KB",
                   (unsigned long)(ESP.getFreePsram() / 1024UL),
                   (unsigned long)(ESP.getPsramSize() / 1024UL));
    }
  } else {
    _tft->setTextColor(settingsMgr.isNvsReady() ? COL_GREEN : COL_RED, COL_PANEL);
    _tft->setCursor(14, py + 38);
    _tft->printf("NVS:%-12s ENT:%lu/%lu (FREE %lu)",
                 settingsMgr.getNvsStatusText(),
                 (unsigned long)nvs.usedEntries,
                 (unsigned long)nvs.totalEntries,
                 (unsigned long)nvs.freeEntries);
  }

  const char* btns[3] = {"SAVE NVS", "RESET NVS", "BACK"};
  int16_t bw = (_w - 24) / 3;
  int16_t by = _h - 42;
  for (int i = 0; i < 3; ++i) {
    int16_t bx = 6 + i * (bw + 6);
    bool sel = (_cursor == i);
    _tft->fillRect(bx, by, bw, 20, sel ? COL_CYAN : COL_PANEL);
    _tft->drawRect(bx, by, bw, 20, sel ? COL_WHITE : COL_BORDER);
    _tft->setTextColor(sel ? COL_BG : COL_CYAN, sel ? COL_CYAN : COL_PANEL);
    int16_t lw = (int16_t)strlen(btns[i]) * 6;
    _tft->setCursor(bx + (bw - lw) / 2, by + 6);
    _tft->print(btns[i]);
  }
}

// ============================================================================
// PC MONITOR SCREEN (Windows 11 Telemetry via CyberdeckPC_Agent :8765)
// ============================================================================
void UiManager::renderPcMonStatic() {
  drawChrome("PC MON", "1x:NEXT  2x:ACT  HOLD:HOME");
  int16_t pw = _w - 12;
  bool landscape = (_h <= 240);
  drawPanel(6, 28, pw, landscape ? 160 : 242, "WINDOWS TELEMETRY // 3S POLL", COL_BORDER);
  renderPcMonDynamic();
}

void UiManager::renderPcMonDynamic() {
  PcTelemetry pc;
  pcMon.getSnapshot(pc);
  bool landscape = (_h <= 240);
  bool wifiUp = netMgr.isConnected();

  // Status pill + target endpoint
  const char* stTxt = "OFFLINE";
  uint16_t stBg = COL_RED;
  uint16_t stFg = COL_WHITE;
  if (!wifiUp) {
    stTxt = "NO WIFI";
    stBg = COL_AMBER;
    stFg = COL_BG;
  } else if (pc.online) {
    stTxt = "ONLINE";
    stBg = COL_GREEN;
    stFg = COL_BG;
  } else if (pc.httpCode == 401) {
    stTxt = "AUTH ERR";
    stBg = COL_RED;
  } else if (pc.fetching && pc.lastUpdateMs == 0) {
    stTxt = "SYNCING";
    stBg = COL_CYAN;
    stFg = COL_BG;
  }

  drawStatusPill(14, 40, stTxt, stBg, stFg);
  _tft->fillRect(76, 40, _w - 86, 13, COL_PANEL);
  _tft->setTextSize(1);
  _tft->setTextColor(pc.online ? COL_CYAN : COL_MUTED, COL_PANEL);
  _tft->setCursor(80, 42);
  if (pc.online) {
    _tft->printf("%s (%lums)", pc.hostname, (unsigned long)pc.latencyMs);
  } else {
    _tft->printf("%s:%u", settingsMgr.data().pcHost.c_str(), (unsigned)settingsMgr.data().pcPort);
  }

  auto pctCol = [](float pct) -> uint16_t {
    if (pct >= 85.0f) return COL_RED;
    if (pct >= 65.0f) return COL_AMBER;
    return COL_CYAN;
  };

  if (!landscape) {
    // Portrait 240x320 rich telemetry rows with bars
    // CPU
    _tft->setTextColor(COL_WHITE, COL_PANEL);
    _tft->setCursor(14, 58);
    _tft->printf("CPU:  %5.1f%%                  ", (double)pc.cpuPct);
    drawProgressBar(14, 69, _w - 28, 8, (uint8_t)constrain((int)pc.cpuPct, 0, 100), pctCol(pc.cpuPct));

    // RAM
    _tft->setTextColor(COL_WHITE, COL_PANEL);
    _tft->setCursor(14, 83);
    _tft->printf("RAM:  %5.1f%%  (%.1f/%.1f GB) ", (double)pc.ramPct, (double)pc.ramUsedGb, (double)pc.ramTotalGb);
    drawProgressBar(14, 94, _w - 28, 8, (uint8_t)constrain((int)pc.ramPct, 0, 100), pctCol(pc.ramPct));

    // GPU Util + Temp
    uint16_t tCol = (pc.gpuTempC >= 80) ? COL_RED : (pc.gpuTempC >= 68 ? COL_AMBER : COL_GREEN);
    _tft->setTextColor(COL_WHITE, COL_PANEL);
    _tft->setCursor(14, 108);
    if (pc.gpuOk || !pc.online) {
      _tft->printf("GPU:  %5.1f%%  TEMP: ", (double)pc.gpuPct);
      _tft->setTextColor((pc.gpuOk && pc.gpuTempOk) ? tCol : COL_MUTED, COL_PANEL);
      if (pc.gpuTempOk || !pc.online) _tft->printf("%3dC      ", pc.gpuTempC);
      else _tft->print("N/A       ");
    } else {
      _tft->print("GPU:  N/A                     ");
    }
    drawProgressBar(14, 119, _w - 28, 8, (uint8_t)constrain((int)pc.gpuPct, 0, 100), pctCol(pc.gpuPct));

    // GPU VRAM
    _tft->setTextColor(COL_CYAN, COL_PANEL);
    _tft->setCursor(14, 133);
    _tft->printf("VRAM: %4lu/%4luMB (%4.1f%%)   ",
                 (unsigned long)pc.vramUsedMb, (unsigned long)pc.vramTotalMb, (double)pc.vramPct);
    drawProgressBar(14, 144, _w - 28, 8, (uint8_t)constrain((int)pc.vramPct, 0, 100), pctCol(pc.vramPct));

    // GPU Power + Fan
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(14, 158);
    _tft->print("PWR:");
    _tft->setTextColor(pc.gpuPowerOk ? COL_AMBER : COL_MUTED, COL_PANEL);
    if (pc.gpuPowerOk) _tft->printf("%5.1fW  ", (double)pc.gpuPowerW);
    else _tft->print(" N/A    ");
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->print("FAN:");
    _tft->setTextColor(pc.gpuFanOk ? COL_CYAN : COL_MUTED, COL_PANEL);
    if (pc.gpuFanOk) _tft->printf("%3d%%     ", pc.gpuFanPct);
    else _tft->print(" N/A     ");

    // SSD Usage
    _tft->setTextColor(COL_WHITE, COL_PANEL);
    _tft->setCursor(14, 174);
    _tft->printf("SSD:  %5.1f%%  (%.0f/%.0f GB)  ", (double)pc.diskPct, (double)pc.diskUsedGb, (double)pc.diskTotalGb);
    drawProgressBar(14, 185, _w - 28, 8, (uint8_t)constrain((int)pc.diskPct, 0, 100), pctCol(pc.diskPct));

    // GPU Model, Uptime & Sync Info
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(14, 200);
    _tft->printf("GPU MODEL: %-20s", pc.gpuName);
    _tft->setTextColor(COL_GREEN, COL_PANEL);
    _tft->setCursor(14, 216);
    _tft->printf("PC UPTIME: %-20s", pc.uptimeStr);

    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(14, 232);
    if (pc.lastUpdateMs > 0) {
      uint32_t ageS = (millis() - pc.lastUpdateMs) / 1000UL;
      _tft->printf("SYNC: %lus ago  IP: %-14s", (unsigned long)ageS, pc.ip);
    } else {
      _tft->printf("TARGET: %s:%u         ", settingsMgr.data().pcHost.c_str(), (unsigned)settingsMgr.data().pcPort);
    }
    _tft->setCursor(14, 248);
    _tft->printf("CFG: http://%s/         ", netMgr.isConnected() ? WiFi.localIP().toString().c_str() : "192.168.4.1");
  } else {
    // Landscape 320x240 2-column telemetry layout
    int16_t hw = (_w - 28) / 2;
    int16_t col2 = 16 + hw + 8;

    _tft->setTextColor(COL_WHITE, COL_PANEL);
    _tft->setCursor(14, 58);
    _tft->printf("CPU: %5.1f%%", (double)pc.cpuPct);
    drawProgressBar(14, 69, hw, 8, (uint8_t)constrain((int)pc.cpuPct, 0, 100), pctCol(pc.cpuPct));

    _tft->setCursor(col2, 58);
    _tft->printf("RAM: %5.1f%% (%.1f/%.0fG)", (double)pc.ramPct, (double)pc.ramUsedGb, (double)pc.ramTotalGb);
    drawProgressBar(col2, 69, hw, 8, (uint8_t)constrain((int)pc.ramPct, 0, 100), pctCol(pc.ramPct));

    _tft->setCursor(14, 85);
    _tft->printf("GPU: %5.1f%%  %dC  ", (double)pc.gpuPct, pc.gpuTempOk ? pc.gpuTempC : 0);
    drawProgressBar(14, 96, hw, 8, (uint8_t)constrain((int)pc.gpuPct, 0, 100), pctCol(pc.gpuPct));

    _tft->setCursor(col2, 85);
    _tft->printf("VRAM: %lu/%luMB", (unsigned long)pc.vramUsedMb, (unsigned long)pc.vramTotalMb);
    drawProgressBar(col2, 96, hw, 8, (uint8_t)constrain((int)pc.vramPct, 0, 100), pctCol(pc.vramPct));

    _tft->setCursor(14, 113);
    _tft->printf("SSD: %5.1f%% (%.0f/%.0fG)", (double)pc.diskPct, (double)pc.diskUsedGb, (double)pc.diskTotalGb);
    drawProgressBar(14, 124, _w - 28, 8, (uint8_t)constrain((int)pc.diskPct, 0, 100), pctCol(pc.diskPct));

    _tft->setTextColor(COL_AMBER, COL_PANEL);
    _tft->setCursor(14, 139);
    _tft->printf("PWR:%4.1fW  FAN:%3d%% ",
                 pc.gpuPowerOk ? (double)pc.gpuPowerW : 0.0,
                 pc.gpuFanOk ? pc.gpuFanPct : 0);
    _tft->setTextColor(COL_GREEN, COL_PANEL);
    _tft->setCursor(col2, 139);
    _tft->printf("UP: %-14s", pc.uptimeStr);

    _tft->setTextColor(COL_CYAN, COL_PANEL);
    _tft->setCursor(14, 155);
    _tft->printf("GPU: %-20s", pc.gpuName);
    _tft->setTextColor(COL_MUTED, COL_PANEL);
    _tft->setCursor(col2, 155);
    if (pc.lastUpdateMs > 0) {
      _tft->printf("SYNC: %lus  %s", (unsigned long)((millis() - pc.lastUpdateMs) / 1000UL), pc.ip);
    } else {
      _tft->printf("TARGET: %s:%u", settingsMgr.data().pcHost.c_str(), (unsigned)settingsMgr.data().pcPort);
    }
  }

  const char* btns[2] = {"REFRESH", "BACK"};
  int16_t bw = (_w - 18) / 2;
  int16_t by = _h - 42;
  for (int i = 0; i < 2; ++i) {
    int16_t bx = 6 + i * (bw + 6);
    bool sel = (_cursor == i);
    _tft->fillRect(bx, by, bw, 20, sel ? COL_CYAN : COL_PANEL);
    _tft->drawRect(bx, by, bw, 20, sel ? COL_WHITE : COL_BORDER);
    _tft->setTextColor(sel ? COL_BG : COL_CYAN, sel ? COL_CYAN : COL_PANEL);
    int16_t lw = (int16_t)strlen(btns[i]) * 6;
    _tft->setCursor(bx + (bw - lw) / 2, by + 6);
    _tft->print(btns[i]);
  }
}

// ============================================================================
// SETTINGS (Partial row redraw — zero full-screen flicker)
// ============================================================================
static constexpr uint8_t SETTINGS_COUNT = 13;

void UiManager::renderSettingsContent() {
  const CyberdeckSettings& cfg = settingsMgr.data();
  int16_t y0 = 28;
  int16_t rowH = 20;
  uint8_t maxRows = max<int16_t>(1, (_h - 20 - y0) / rowH);

  if (_cursor < _scrollTop) _scrollTop = _cursor;
  if (_cursor >= _scrollTop + maxRows) _scrollTop = _cursor - maxRows + 1;

  for (uint8_t r = 0; r < maxRows && (_scrollTop + r) < SETTINGS_COUNT; ++r) {
    uint8_t idx = _scrollTop + r;
    int16_t ry = y0 + r * rowH;
    bool sel = (idx == _cursor);

    _tft->fillRect(6, ry, _w - 12, rowH - 2, sel ? COL_PANEL_ALT : COL_PANEL);
    _tft->drawRect(6, ry, _w - 12, rowH - 2, sel ? COL_CYAN : COL_BORDER);

    String k, v;
    uint16_t vCol = COL_CYAN;

    switch (idx) {
      case 0:  k = "BRIGHTNESS";   v = String(cfg.brightness) + "%"; break;
      case 1:  k = "ROTATION";     v = String(cfg.rotation * 90) + " DEG"; break;
      case 2:  k = "WIFI RADIO";   v = cfg.wifiEnabled ? "ON" : "OFF"; vCol = cfg.wifiEnabled ? COL_GREEN : COL_AMBER; break;
      case 3:  k = "WIFI CFG AP";  v = netMgr.isPortalActive() ? "192.168.4.1" : "START PORTAL"; vCol = netMgr.isPortalActive() ? COL_GREEN : COL_CYAN; break;
      case 4:  k = "BLE AUTO-SCN"; v = cfg.bleAutoScan ? "ON" : "OFF"; break;
      case 5:  k = "BLE SCAN DUR"; v = String(cfg.bleScanSec) + " SEC"; break;
      case 6: {
        k = "TIMEZONE";
        char tzBuf[16];
        netMgr.getTzLabel(tzBuf, sizeof(tzBuf));
        v = tzBuf;
        break;
      }
      case 7:  k = "CLOCK FORMAT"; v = cfg.clock24h ? "24-HOUR" : "12-HOUR"; break;
      case 8:  k = "TOUCH POL";    v = cfg.touchActiveHigh ? "ACT-HIGH" : "ACT-LOW"; break;
      case 9:  k = "TOUCH TEST";   v = "OPEN >"; vCol = COL_GREEN; break;
      case 10: k = "SYSTEM INFO";  v = "OPEN >"; break;
      case 11: k = "RESTART MCU";  v = "REBOOT"; vCol = COL_AMBER; break;
      case 12: k = "BACK TO HOME"; v = "EXIT >"; break;
    }

    _tft->setTextSize(1);
    _tft->setTextColor(sel ? COL_CYAN : COL_WHITE, sel ? COL_PANEL_ALT : COL_PANEL);
    _tft->setCursor(12, ry + 5);
    _tft->print(k);

    _tft->setTextColor(vCol, sel ? COL_PANEL_ALT : COL_PANEL);
    int16_t vw = (int16_t)v.length() * 6;
    _tft->setCursor(_w - 14 - vw, ry + 5);
    _tft->print(v);
  }
}

// ============================================================================
// TOUCH TEST MODE
// ============================================================================
void UiManager::renderTouchTestStatic() {
  drawChrome("CYBER // TOUCH TEST", "1x:CURSOR  2x:ACT (EXIT TO LEAVE)");
  drawPanel(6, 30, _w - 12, _h - 86, "TTP223 MONITOR (GPIO1)", COL_BORDER);
  renderTouchTestDynamic();
}

void UiManager::renderTouchTestDynamic() {
  _tft->setTextSize(1);

  bool pressed = touchCtrl.isPressed();
  uint32_t holdMs = touchCtrl.getCurrentHoldMs();
  uint8_t holdPct = (uint8_t)min<uint32_t>(100, (holdMs * 100UL) / TOUCH_LONG_PRESS_MS);

  _tft->setTextColor(COL_MUTED, COL_PANEL);
  _tft->setCursor(16, 46);
  _tft->printf("PIN: GPIO%u   POLARITY: %-11s", PIN_TTP223, touchCtrl.isActiveHigh() ? "ACTIVE-HIGH" : "ACTIVE-LOW");

  _tft->setCursor(16, 62);
  _tft->setTextColor(COL_WHITE, COL_PANEL);
  _tft->print("RAW LEVEL: ");
  _tft->setTextColor(touchCtrl.isRawHigh() ? COL_CYAN : COL_MUTED, COL_PANEL);
  _tft->printf("%-14s", touchCtrl.isRawHigh() ? "HIGH (3.3V)" : "LOW (0V)");

  _tft->setCursor(16, 78);
  _tft->setTextColor(COL_WHITE, COL_PANEL);
  _tft->print("DEBOUNCED: ");
  _tft->setTextColor(pressed ? COL_GREEN : COL_AMBER, COL_PANEL);
  _tft->printf("%-14s", pressed ? "TOUCH ACTIVE" : "RELEASED");

  _tft->setCursor(16, 96);
  _tft->setTextColor(COL_MUTED, COL_PANEL);
  _tft->printf("HOLD PROGRESS (%4lums / %lums): ", (unsigned long)holdMs, (unsigned long)TOUCH_LONG_PRESS_MS);
  drawProgressBar(16, 108, _w - 32, 10, holdPct, (holdPct >= 100) ? COL_GREEN : COL_CYAN);

  _tft->setCursor(16, 128);
  _tft->setTextColor(COL_CYAN, COL_PANEL);
  _tft->printf("LAST GESTURE: %-14s", touchCtrl.getLastGestureName());

  _tft->setCursor(16, 146);
  _tft->setTextColor(COL_WHITE, COL_PANEL);
  _tft->printf("1x:%-4lu  2x:%-4lu  HOLD:%-4lu ",
               (unsigned long)touchCtrl.getTotalTaps(),
               (unsigned long)touchCtrl.getTotalDoubleTaps(),
               (unsigned long)touchCtrl.getTotalLongPresses());

  const char* btns[2] = {"RESET STATS", "EXIT SETTINGS"};
  int16_t bw = (_w - 18) / 2;
  int16_t by = _h - 46;
  for (int i = 0; i < 2; ++i) {
    int16_t bx = 6 + i * (bw + 6);
    bool sel = (_touchTestItem == i);
    _tft->fillRect(bx, by, bw, 22, sel ? COL_CYAN : COL_PANEL);
    _tft->drawRect(bx, by, bw, 22, sel ? COL_WHITE : COL_BORDER);
    _tft->setTextColor(sel ? COL_BG : COL_CYAN, sel ? COL_CYAN : COL_PANEL);
    int16_t lw = (int16_t)strlen(btns[i]) * 6;
    _tft->setCursor(bx + (bw - lw) / 2, by + 7);
    _tft->print(btns[i]);
  }
}

void UiManager::renderScreenFull() {
  _dirtyFull    = false;
  _dirtyContent = false;
  switch (_screen) {
    case SCREEN_HOME:
      renderHomeStatic();
      break;
    case SCREEN_LAUNCHER:
      drawChrome("LAUNCHER", "1x:NEXT  2x:OPEN  HOLD:HOME");
      _launchPage    = -1;
      _launchPrevCur = -1;
      renderLauncherContent();
      break;
    case SCREEN_APP_VIEW:
      renderAppViewStatic();
      break;
    case SCREEN_WIFI_SCAN:
      drawChrome("WIFI SCAN", "1x:NEXT  2x:SELECT  HOLD:HOME");
      renderWifiScanContent();
      break;
    case SCREEN_NET_DIAG:
      drawChrome("NET DIAG", "1x:NEXT  2x:RUN  HOLD:HOME");
      renderNetDiagContent();
      break;
    case SCREEN_BLE_SCAN:
      drawChrome("BLE SCAN", "1x:NEXT  2x:ACT  HOLD:HOME");
      renderBleScanContent();
      break;
    case SCREEN_SYS_MON:
      renderSysMonStatic();
      break;
    case SCREEN_STORAGE:
      renderStorageStatic();
      break;
    case SCREEN_PC_MON:
      renderPcMonStatic();
      break;
    case SCREEN_SETTINGS:
      drawChrome("SETTINGS", "1x:NEXT  2x:EDIT  HOLD:SAVE+HOME");
      renderSettingsContent();
      break;
    case SCREEN_TOUCH_TEST:
      renderTouchTestStatic();
      break;
    default:
      break;
  }
}

void UiManager::renderScreenContent() {
  _dirtyContent = false;
  switch (_screen) {
    case SCREEN_LAUNCHER:   renderLauncherContent(); break;
    case SCREEN_APP_VIEW:   renderAppViewDynamic(); break;
    case SCREEN_WIFI_SCAN:  renderWifiScanContent(); break;
    case SCREEN_NET_DIAG:   renderNetDiagContent(); break;
    case SCREEN_BLE_SCAN:   renderBleScanContent(); break;
    case SCREEN_SYS_MON:    renderSysMonDynamic(); break;
    case SCREEN_STORAGE:    renderStorageDynamic(); break;
    case SCREEN_PC_MON:     renderPcMonDynamic(); break;
    case SCREEN_SETTINGS:   renderSettingsContent(); break;
    case SCREEN_TOUCH_TEST: renderTouchTestDynamic(); break;
    default: break;
  }
}

// ============================================================================
// TOUCH GESTURE DISPATCH
// ============================================================================
void UiManager::handleGesture(TouchGesture g) {
  if (g == GESTURE_NONE || _screen == SCREEN_BOOT) return;

  if (_screen == SCREEN_TOUCH_TEST) {
    if (g == GESTURE_SINGLE_TAP) {
      _touchTestItem = (_touchTestItem + 1) % 2;
    } else if (g == GESTURE_DOUBLE_TAP) {
      if (_touchTestItem == 0) {
        touchCtrl.resetStats();
      } else {
        switchScreen(SCREEN_SETTINGS);
        return;
      }
    }
    renderTouchTestDynamic();
    return;
  }

  if (g == GESTURE_LONG_PRESS) {
    if (_screen == SCREEN_SETTINGS) {
      settingsMgr.save();
    }
    if (_screen != SCREEN_HOME) {
      switchScreen(SCREEN_HOME);
    } else {
      netMgr.triggerWanCheck();
      renderHomeDynamic(true);
    }
    return;
  }

  switch (_screen) {
    case SCREEN_HOME:
      if (g == GESTURE_SINGLE_TAP) {
        _homeDockIdx = (_homeDockIdx + 1) % HOME_DOCK_COUNT;
        renderHomeDynamic();
      } else if (g == GESTURE_DOUBLE_TAP) {
        ScreenId target = HOME_DOCK_SCREENS[_homeDockIdx];
        switchScreen(target);
        if (target == SCREEN_WIFI_SCAN && netMgr.getNetworkCount() == 0) {
          netMgr.startScan();
        }
      }
      break;

    case SCREEN_LAUNCHER: {
      uint8_t catIcons[12];
      uint8_t catCount = collectCatIcons(_launchCat, catIcons, 12);
      uint8_t totalItems = catCount + 1;
      if (g == GESTURE_SINGLE_TAP) {
        _cursor = (_cursor + 1) % totalItems;
        _dirtyContent = true;
      } else if (g == GESTURE_DOUBLE_TAP) {
        if (_cursor < catCount) {
          launchIconApp(catIcons[_cursor]);
        } else {
          _launchCat = (_launchCat + 1) % ICON_CAT_COUNT;
          _cursor = 0;
          _launchPage = -1;
          _launchPrevCur = -1;
          _dirtyContent = true;
        }
      }
      break;
    }

    case SCREEN_APP_VIEW:
      if (g == GESTURE_SINGLE_TAP) {
        _cursor = (_cursor + 1) % 2;
        _dirtyContent = true;
      } else if (g == GESTURE_DOUBLE_TAP) {
        if (_cursor == 0) {
          switchScreen(SCREEN_LAUNCHER);
        } else {
          switchScreen(SCREEN_HOME);
        }
      }
      break;

    case SCREEN_WIFI_SCAN: {
      uint16_t maxIdx = 2 + netMgr.getNetworkCount();
      if (g == GESTURE_SINGLE_TAP) {
        _cursor = (_cursor + 1) % maxIdx;
        _dirtyContent = true;
      } else if (g == GESTURE_DOUBLE_TAP) {
        if (_cursor == 0) {
          netMgr.startScan(true);
          _dirtyContent = true;
        } else if (_cursor == 1) {
          switchScreen(SCREEN_HOME);
        } else {
          uint8_t idx = (uint8_t)(_cursor - 2);
          if (idx < netMgr.getNetworkCount()) {
            const WifiNetInfo& ap = netMgr.getNetwork(idx);
            if (ap.authMode == WIFI_AUTH_OPEN) {
              settingsMgr.data().wifiSsid = ap.ssid;
              settingsMgr.data().wifiPass = "";
              settingsMgr.save();
              netMgr.connectSaved();
              switchScreen(SCREEN_NET_DIAG);
            } else {
              netMgr.startConfigPortal();
              switchScreen(SCREEN_NET_DIAG);
            }
          }
        }
      }
      break;
    }

    case SCREEN_NET_DIAG:
      if (g == GESTURE_SINGLE_TAP) {
        _cursor = (_cursor + 1) % 4;
        _dirtyContent = true;
      } else if (g == GESTURE_DOUBLE_TAP) {
        if (_cursor == 0) {
          netMgr.triggerWanCheck();
          _dirtyContent = true;
        } else if (_cursor == 1) {
          netMgr.connectSaved();
          _dirtyContent = true;
        } else if (_cursor == 2) {
          if (netMgr.isPortalActive()) netMgr.stopConfigPortal();
          else netMgr.startConfigPortal();
          _dirtyContent = true;
        } else {
          switchScreen(SCREEN_HOME);
        }
      }
      break;

    case SCREEN_BLE_SCAN: {
      uint16_t maxIdx = 3 + bleMgr.getDeviceCount();
      if (g == GESTURE_SINGLE_TAP) {
        _cursor = (_cursor + 1) % maxIdx;
        _dirtyContent = true;
      } else if (g == GESTURE_DOUBLE_TAP) {
        if (_cursor == 0) {
          if (bleMgr.isScanning()) bleMgr.stopScan();
          else bleMgr.startScan();
          _dirtyContent = true;
        } else if (_cursor == 1) {
          bleMgr.clearDevices();
          _cursor = 0;
          _dirtyContent = true;
        } else if (_cursor == 2) {
          switchScreen(SCREEN_HOME);
        }
      }
      break;
    }

    case SCREEN_SYS_MON:
      if (g == GESTURE_SINGLE_TAP) {
        _cursor = (_cursor + 1) % 2;
        _dirtyContent = true;
      } else if (g == GESTURE_DOUBLE_TAP) {
        if (_cursor == 0) {
          switchScreen(SCREEN_STORAGE);
        } else {
          switchScreen(SCREEN_HOME);
        }
      }
      break;

    case SCREEN_STORAGE:
      if (g == GESTURE_SINGLE_TAP) {
        _cursor = (_cursor + 1) % 3;
        _dirtyContent = true;
      } else if (g == GESTURE_DOUBLE_TAP) {
        if (_cursor == 0) {
          settingsMgr.save();
          _dirtyContent = true;
        } else if (_cursor == 1) {
          settingsMgr.factoryResetNvs();
          applyRotation(settingsMgr.data().rotation);
          applyBrightness(settingsMgr.data().brightness);
          touchCtrl.setPolarity(settingsMgr.data().touchActiveHigh);
          _dirtyFull = true;
        } else {
          switchScreen(SCREEN_HOME);
        }
      }
      break;

    case SCREEN_PC_MON:
      if (g == GESTURE_SINGLE_TAP) {
        _cursor = (_cursor + 1) % 2;
        _dirtyContent = true;
      } else if (g == GESTURE_DOUBLE_TAP) {
        if (_cursor == 0) {
          pcMon.triggerRefresh();
          _dirtyContent = true;
        } else {
          switchScreen(SCREEN_HOME);
        }
      }
      break;

    case SCREEN_SETTINGS:
      if (g == GESTURE_SINGLE_TAP) {
        _cursor = (_cursor + 1) % SETTINGS_COUNT;
        _dirtyContent = true;
      } else if (g == GESTURE_DOUBLE_TAP) {
        CyberdeckSettings& cfg = settingsMgr.data();
        switch (_cursor) {
          case 0:
            cfg.brightness += 15;
            if (cfg.brightness > 100) cfg.brightness = 10;
            applyBrightness(cfg.brightness);
            settingsMgr.save();
            _dirtyContent = true;
            break;
          case 1:
            cfg.rotation = (cfg.rotation + 1) % 4;
            applyRotation(cfg.rotation);
            settingsMgr.save();
            break;
          case 2:
            netMgr.setRadioEnabled(!cfg.wifiEnabled);
            _dirtyContent = true;
            break;
          case 3:
            if (netMgr.isPortalActive()) netMgr.stopConfigPortal();
            else netMgr.startConfigPortal();
            _dirtyContent = true;
            break;
          case 4:
            cfg.bleAutoScan = !cfg.bleAutoScan;
            settingsMgr.save();
            _dirtyContent = true;
            break;
          case 5:
            cfg.bleScanSec = (cfg.bleScanSec == 5) ? 10 : (cfg.bleScanSec == 10 ? 15 : 5);
            settingsMgr.save();
            _dirtyContent = true;
            break;
          case 6:
            cfg.tzOffsetMin += 30;
            if (cfg.tzOffsetMin > 840) cfg.tzOffsetMin = -720;
            settingsMgr.save();
            netMgr.syncNtp();
            _dirtyContent = true;
            break;
          case 7:
            cfg.clock24h = !cfg.clock24h;
            settingsMgr.save();
            _dirtyContent = true;
            break;
          case 8:
            cfg.touchActiveHigh = !cfg.touchActiveHigh;
            touchCtrl.setPolarity(cfg.touchActiveHigh);
            settingsMgr.save();
            _dirtyContent = true;
            break;
          case 9:
            switchScreen(SCREEN_TOUCH_TEST);
            return;
          case 10:
            switchScreen(SCREEN_SYS_MON);
            return;
          case 11:
            _tft->fillScreen(COL_BG);
            _tft->setTextSize(2);
            _tft->setTextColor(COL_AMBER, COL_BG);
            _tft->setCursor(30, _h / 2 - 10);
            _tft->print("REBOOTING...");
            delay(400);
            ESP.restart();
            break;
          case 12:
            settingsMgr.save();
            switchScreen(SCREEN_HOME);
            return;
        }
      }
      break;

    default:
      break;
  }
}

void UiManager::recordHeapSample() {
  _heapHistKb[_heapHistHead] = (uint16_t)(ESP.getFreeHeap() / 1024UL);
  _heapHistHead = (_heapHistHead + 1) % HEAP_HIST_LEN;
}

void UiManager::update() {
  const uint32_t now = millis();

  // Sync brightness if changed remotely via Web Config Portal
  if (_appliedBright != settingsMgr.data().brightness) {
    applyBrightness(settingsMgr.data().brightness);
  }

  if (now - _lastHeapMs >= 1000UL) {
    _lastHeapMs = now;
    recordHeapSample();
  }

  if (_screen == SCREEN_WIFI_SCAN && _lastWifiScan != netMgr.isScanning()) {
    _lastWifiScan = netMgr.isScanning();
    _dirtyContent = true;
  }
  if (_screen == SCREEN_NET_DIAG && _lastWifiConn != netMgr.isConnected()) {
    _lastWifiConn = netMgr.isConnected();
    _dirtyContent = true;
  }
  if (_screen == SCREEN_BLE_SCAN) {
    uint8_t curCnt = bleMgr.getDeviceCount();
    if (_lastBleScan != bleMgr.isScanning() || _lastBleCount != curCnt) {
      _lastBleScan  = bleMgr.isScanning();
      _lastBleCount = curCnt;
      _dirtyContent = true;
    }
  }

  if (_dirtyFull) {
    renderScreenFull();
    _lastDynMs = now;
    return;
  }

  if (_dirtyContent) {
    drawTopClockAndBadges();
    renderScreenContent();
    _lastDynMs = now;
    return;
  }

  uint32_t interval = (_screen == SCREEN_TOUCH_TEST) ? 100UL : 500UL;
  if (now - _lastDynMs >= interval) {
    _lastDynMs = now;
    _spinStep++;
    drawTopClockAndBadges();
    if (_screen == SCREEN_HOME) {
      renderHomeDynamic();
    } else if (_screen == SCREEN_SYS_MON) {
      renderSysMonDynamic();
    } else if (_screen == SCREEN_STORAGE) {
      renderStorageDynamic();
    } else if (_screen == SCREEN_PC_MON) {
      renderPcMonDynamic();
    } else if (_screen == SCREEN_APP_VIEW) {
      renderAppViewDynamic();
    } else if (_screen == SCREEN_TOUCH_TEST) {
      renderTouchTestDynamic();
    } else if (_screen == SCREEN_BLE_SCAN && bleMgr.isScanning()) {
      static const char SPIN_CH[4] = {'|', '/', '-', '\\'};
      char spBuf[16];
      snprintf(spBuf, sizeof(spBuf), "SCANNING %c", SPIN_CH[_spinStep % 4]);
      drawStatusPill(_w - 88, 27, spBuf, COL_CYAN, COL_BG);
    } else if (_screen == SCREEN_NET_DIAG && netMgr.getWanStatus() == WAN_TESTING) {
      renderNetDiagContent();
    }
  }
}
