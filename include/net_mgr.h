#pragma once
#include <Arduino.h>
#include <WiFi.h>

constexpr uint8_t MAX_WIFI_RESULTS = 20;

struct WifiNetInfo {
  String  ssid;
  int32_t rssi;
  uint8_t channel;
  uint8_t authMode;
};

enum WanStatus : uint8_t {
  WAN_UNKNOWN = 0,
  WAN_TESTING,
  WAN_ONLINE,
  WAN_NO_INTERNET,
  WAN_WIFI_DOWN
};

class CyberNetManager {
public:
  void begin();
  void update();

  // Wi-Fi radio & station
  void setRadioEnabled(bool en);
  bool isRadioEnabled() const { return _radioEnabled; }
  bool isConnected() const { return _radioEnabled && WiFi.status() == WL_CONNECTED; }
  void connectSaved();
  void connectTo(const String& ssid, const String& pass);
  const char* getWifiStateText() const;

  // Async Wi-Fi scanner
  void startScan(bool force = false);
  bool isScanning() const { return _scanning; }
  bool hasScanError() const { return _scanError; }
  uint8_t getNetworkCount() const { return _netCount; }
  const WifiNetInfo& getNetwork(uint8_t idx) const { return _nets[idx]; }
  uint32_t getLastScanMs() const { return _lastScanMs; }
  static const char* authModeName(uint8_t mode);

  // Separate WAN / Internet connectivity test
  void triggerWanCheck();
  WanStatus getWanStatus() const { return _wanStatus; }
  uint32_t getWanLatencyMs() const { return _wanLatencyMs; }
  const char* getWanStatusText() const;

  // Standalone Config Web Portal (AP Mode) & HTTP Server (AP + STA)
  void startConfigPortal();
  void stopConfigPortal();
  bool isPortalActive() const { return _portalActive; }
  bool isHttpServerRunning() const { return _httpServerRunning; }
  String getPortalIp() const;

  // Clock / NTP
  void syncNtp();
  bool isNtpSynced() const { return _ntpSynced; }
  void getClockStrings(char* timeBuf, size_t timeLen, char* dateBuf, size_t dateLen) const;
  void getTzLabel(char* buf, size_t len) const;

  // Helpers
  String getStatusSummary() const;

private:
  void finishScan(int count);
  void runWanProbeNow();
  void setupWebRoutes();
  void ensureHttpServerRunning();
  void stopHttpServer();

  bool        _radioEnabled = true;
  bool        _scanning     = false;
  bool        _scanError    = false;
  WifiNetInfo _nets[MAX_WIFI_RESULTS];
  uint8_t     _netCount     = 0;
  uint32_t    _lastScanMs   = 0;

  WanStatus   _wanStatus    = WAN_WIFI_DOWN;
  bool        _wanPending   = false;
  uint32_t    _wanLatencyMs = 0;
  uint32_t    _lastWanMs    = 0;

  bool        _portalActive      = false;
  bool        _httpServerRunning = false;
  bool        _portalRoutesReady = false;
  bool        _wasStaConnected   = false;
  uint32_t    _portalCloseAtMs   = 0;
  bool        _connAttempt       = false;
  bool        _connTimedOut      = false;
  uint32_t    _connStartMs       = 0;
  bool        _ntpSynced         = false;
  bool        _ntpStarted        = false;
  uint32_t    _lastConnTryMs     = 0;
};

extern CyberNetManager netMgr;
