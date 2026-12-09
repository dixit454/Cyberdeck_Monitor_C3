#pragma once
#include <Arduino.h>

constexpr uint8_t MAX_BLE_DEVICES = 24;

struct BleDeviceInfo {
  char     name[32];
  char     addr[18];
  int      rssi;
  uint32_t lastSeenMs;
  bool     hasName;
};

class BleManager {
public:
  void begin();
  void update();

  void startScan(uint8_t durationSec = 0);
  void stopScan();
  void clearDevices();

  bool isInitialized() const { return _initialized; }
  bool isScanning() const { return _scanning; }
  uint8_t getDeviceCount() const;
  bool getDeviceCopy(uint8_t idx, BleDeviceInfo& out) const;
  uint32_t getLastScanMs() const { return _lastScanMs; }

  // Called from NimBLE host task callbacks
  void recordDevice(const char* addr, const char* name, int rssi);
  void markScanDone();

private:
  void sortDevicesLocked();

  bool          _initialized = false;
  volatile bool _scanning    = false;
  BleDeviceInfo _devices[MAX_BLE_DEVICES];
  uint8_t       _count       = 0;
  uint32_t      _scanStartMs = 0;
  uint32_t      _lastScanMs  = 0;
  uint8_t       _scanDurSec  = 10;
};

extern BleManager bleMgr;
