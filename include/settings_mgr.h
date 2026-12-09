#pragma once
#include <Arduino.h>

struct CyberdeckSettings {
  uint8_t  brightness;       // 10..100 %
  uint8_t  rotation;         // 0..3 (0/2 = 240x320 portrait, 1/3 = 320x240 landscape)
  bool     wifiEnabled;
  String   wifiSsid;
  String   wifiPass;
  bool     bleAutoScan;
  uint8_t  bleScanSec;       // 5, 10, 15
  int16_t  tzOffsetMin;      // -720 .. +840 (30-min steps)
  bool     clock24h;
  bool     touchActiveHigh;  // true = standard TTP223 active HIGH, false = active LOW
  String   pcHost;           // Windows PC telemetry IP/host
  uint16_t pcPort;           // Windows PC telemetry port (default 8765)
  String   pcToken;          // Auth token for CyberdeckPC_Agent
};

struct NvsInfo {
  bool     ok;
  uint32_t usedEntries;
  uint32_t freeEntries;
  uint32_t totalEntries;
  uint32_t namespaceCount;
};

class SettingsManager {
public:
  void begin();
  void load();
  bool save();
  void resetDefaults();
  bool factoryResetNvs();

  bool isNvsReady() const { return _nvsReady; }
  const char* getNvsStatusText() const { return _nvsStatus; }
  NvsInfo getNvsStats() const;

  CyberdeckSettings& data() { return _cfg; }
  const CyberdeckSettings& data() const { return _cfg; }

private:
  CyberdeckSettings _cfg;
  bool              _nvsReady  = false;
  const char*       _nvsStatus = "INIT";
};

extern SettingsManager settingsMgr;
