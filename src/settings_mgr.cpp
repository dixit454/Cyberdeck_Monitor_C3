#include "settings_mgr.h"
#include <Preferences.h>
#include <nvs.h>
#include <nvs_flash.h>

SettingsManager settingsMgr;
static Preferences prefs;
static constexpr const char* NVS_NS = "cyberdeck";

void SettingsManager::begin() {
  load();
}

void SettingsManager::resetDefaults() {
  _cfg.brightness      = 85;
  _cfg.rotation        = 0;
  _cfg.wifiEnabled     = true;
  _cfg.wifiSsid        = "";
  _cfg.wifiPass        = "";
  _cfg.bleAutoScan     = false;
  _cfg.bleScanSec      = 10;
  _cfg.tzOffsetMin     = 0;
  _cfg.clock24h        = true;
  _cfg.touchActiveHigh = true;
  _cfg.pcHost          = "192.168.1.9";
  _cfg.pcPort          = 8765;
  _cfg.pcToken         = "cyberdeck-pc-v1";
}

void SettingsManager::load() {
  resetDefaults();
  if (!prefs.begin(NVS_NS, true)) {
    if (prefs.begin(NVS_NS, false)) {
      prefs.end();
      _nvsReady  = true;
      _nvsStatus = "INITIALIZED";
      save();
    } else {
      _nvsReady  = false;
      _nvsStatus = "NVS OPEN ERR";
    }
    return;
  }
  _cfg.brightness      = constrain(prefs.getUChar("bright", 85), 10, 100);
  _cfg.rotation        = prefs.getUChar("rot", 0) % 4;
  _cfg.wifiEnabled     = prefs.getBool("wifi_en", true);
  _cfg.wifiSsid        = prefs.getString("ssid", "");
  _cfg.wifiPass        = prefs.getString("pass", "");
  _cfg.bleAutoScan     = prefs.getBool("ble_auto", false);
  _cfg.bleScanSec      = prefs.getUChar("ble_sec", 10);
  if (_cfg.bleScanSec != 5 && _cfg.bleScanSec != 10 && _cfg.bleScanSec != 15) {
    _cfg.bleScanSec = 10;
  }
  _cfg.tzOffsetMin     = constrain((int)prefs.getShort("tz_min", 0), -720, 840);
  _cfg.clock24h        = prefs.getBool("clk24", true);
  _cfg.touchActiveHigh = prefs.getBool("t_high", true);
  _cfg.pcHost          = prefs.getString("pc_host", "192.168.1.9");
  _cfg.pcPort          = prefs.getUShort("pc_port", 8765);
  if (_cfg.pcPort == 0) _cfg.pcPort = 8765;
  _cfg.pcToken         = prefs.getString("pc_tok", "cyberdeck-pc-v1");
  prefs.end();

  _nvsReady  = true;
  _nvsStatus = "MOUNTED OK";
}

bool SettingsManager::save() {
  if (!prefs.begin(NVS_NS, false)) {
    _nvsReady  = false;
    _nvsStatus = "SAVE ERR";
    return false;
  }
  prefs.putUChar("bright", _cfg.brightness);
  prefs.putUChar("rot", _cfg.rotation);
  prefs.putBool("wifi_en", _cfg.wifiEnabled);
  prefs.putString("ssid", _cfg.wifiSsid);
  prefs.putString("pass", _cfg.wifiPass);
  prefs.putBool("ble_auto", _cfg.bleAutoScan);
  prefs.putUChar("ble_sec", _cfg.bleScanSec);
  prefs.putShort("tz_min", _cfg.tzOffsetMin);
  prefs.putBool("clk24h", _cfg.clock24h);
  prefs.putBool("t_high", _cfg.touchActiveHigh);
  prefs.putString("pc_host", _cfg.pcHost);
  prefs.putUShort("pc_port", _cfg.pcPort);
  prefs.putString("pc_tok", _cfg.pcToken);
  prefs.end();

  _nvsReady  = true;
  _nvsStatus = "SAVED OK";
  return true;
}

bool SettingsManager::factoryResetNvs() {
  if (!prefs.begin(NVS_NS, false)) {
    _nvsStatus = "RESET ERR";
    return false;
  }
  prefs.clear();
  prefs.end();
  resetDefaults();
  bool ok = save();
  if (ok) _nvsStatus = "DEFAULTS SAVED";
  return ok;
}

NvsInfo SettingsManager::getNvsStats() const {
  NvsInfo info{false, 0, 0, 0, 0};
  nvs_stats_t st;
  if (nvs_get_stats(NULL, &st) == ESP_OK) {
    info.ok             = true;
    info.usedEntries    = st.used_entries;
    info.freeEntries    = st.free_entries;
    info.totalEntries   = st.total_entries;
    info.namespaceCount = st.namespace_count;
  }
  return info;
}
