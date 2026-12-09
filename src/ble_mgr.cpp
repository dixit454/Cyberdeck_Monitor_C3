#include "ble_mgr.h"
#include "settings_mgr.h"
#include <BLE.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

BleManager bleMgr;
static portMUX_TYPE s_bleMux = portMUX_INITIALIZER_UNLOCKED;

void BleManager::begin() {
  if (_initialized) return;

  BLE.begin("CYBERDECK");
  if (!BLE.isInitialized()) {
    _initialized = false;
    return;
  }

  BLEScan scan = BLE.getScan();
  scan.setActiveScan(true);
  scan.setInterval(100);
  scan.setWindow(50);
  scan.setFilterDuplicates(true);

  scan.onResult([](const BLEAdvertisedDevice& dev) {
    String addr = dev.getAddress().toString();
    String name = dev.getName();
    int rssi    = dev.getRSSI();
    bleMgr.recordDevice(addr.c_str(), name.c_str(), rssi);
  });

  scan.onComplete([](BLEScan::Results& results) {
    (void)results;
    bleMgr.markScanDone();
  });

  _initialized = true;

  if (settingsMgr.data().bleAutoScan) {
    startScan(settingsMgr.data().bleScanSec);
  }
}

void BleManager::startScan(uint8_t durationSec) {
  if (!_initialized) begin();
  if (!_initialized || _scanning) return;

  _scanDurSec  = (durationSec > 0) ? durationSec : settingsMgr.data().bleScanSec;
  _scanStartMs = millis();
  _scanning    = true;

  BLEScan scan = BLE.getScan();
  scan.clearResults();
  scan.clearDuplicateCache();
  BTStatus st = scan.start((uint32_t)_scanDurSec * 1000UL, false);
  if (!st) {
    _scanning = false;
  }
}

void BleManager::stopScan() {
  if (!_initialized || !_scanning) return;
  BLEScan scan = BLE.getScan();
  scan.stop();
  portENTER_CRITICAL(&s_bleMux);
  _scanning   = false;
  _lastScanMs = millis();
  sortDevicesLocked();
  portEXIT_CRITICAL(&s_bleMux);
}

void BleManager::clearDevices() {
  portENTER_CRITICAL(&s_bleMux);
  _count = 0;
  portEXIT_CRITICAL(&s_bleMux);
  if (_initialized) {
    BLE.getScan().clearResults();
  }
}

void BleManager::markScanDone() {
  portENTER_CRITICAL(&s_bleMux);
  _scanning   = false;
  _lastScanMs = millis();
  sortDevicesLocked();
  portEXIT_CRITICAL(&s_bleMux);
}

uint8_t BleManager::getDeviceCount() const {
  portENTER_CRITICAL(&s_bleMux);
  uint8_t c = _count;
  portEXIT_CRITICAL(&s_bleMux);
  return c;
}

bool BleManager::getDeviceCopy(uint8_t idx, BleDeviceInfo& out) const {
  bool ok = false;
  portENTER_CRITICAL(&s_bleMux);
  if (idx < _count) {
    out = _devices[idx];
    ok = true;
  }
  portEXIT_CRITICAL(&s_bleMux);
  return ok;
}

void BleManager::recordDevice(const char* addr, const char* name, int rssi) {
  if (!addr) return;
  const uint32_t now = millis();
  const bool validName = (name != nullptr && name[0] != '\0');

  portENTER_CRITICAL(&s_bleMux);
  for (uint8_t i = 0; i < _count; ++i) {
    if (strncmp(_devices[i].addr, addr, sizeof(_devices[i].addr)) == 0) {
      _devices[i].rssi       = rssi;
      _devices[i].lastSeenMs = now;
      if (validName) {
        strlcpy(_devices[i].name, name, sizeof(_devices[i].name));
        _devices[i].hasName = true;
      }
      portEXIT_CRITICAL(&s_bleMux);
      return;
    }
  }

  uint8_t target = _count;
  if (_count < MAX_BLE_DEVICES) {
    _count++;
  } else {
    uint8_t weakest = 0;
    for (uint8_t i = 1; i < _count; ++i) {
      if (_devices[i].rssi < _devices[weakest].rssi) weakest = i;
    }
    if (rssi <= _devices[weakest].rssi) {
      portEXIT_CRITICAL(&s_bleMux);
      return;
    }
    target = weakest;
  }

  strlcpy(_devices[target].addr, addr, sizeof(_devices[target].addr));
  strlcpy(_devices[target].name, validName ? name : "<unnamed>", sizeof(_devices[target].name));
  _devices[target].hasName    = validName;
  _devices[target].rssi       = rssi;
  _devices[target].lastSeenMs = now;
  portEXIT_CRITICAL(&s_bleMux);
}

void BleManager::sortDevicesLocked() {
  for (uint8_t i = 0; i + 1 < _count; ++i) {
    for (uint8_t j = i + 1; j < _count; ++j) {
      if (_devices[j].rssi > _devices[i].rssi) {
        BleDeviceInfo tmp = _devices[i];
        _devices[i] = _devices[j];
        _devices[j] = tmp;
      }
    }
  }
}

void BleManager::update() {
  if (_scanning) {
    if (!BLE.getScan().isScanning() && (millis() - _scanStartMs) > 500UL) {
      markScanDone();
    } else if ((millis() - _scanStartMs) > ((uint32_t)_scanDurSec * 1000UL + 1500UL)) {
      stopScan();
    }
  }
}
