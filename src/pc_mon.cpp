#include "pc_mon.h"
#include "settings_mgr.h"
#include "net_mgr.h"
#include <WiFiClient.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/portmacro.h>

PcMonitorClient pcMon;

static portMUX_TYPE s_pcMux = portMUX_INITIALIZER_UNLOCKED;
static TaskHandle_t s_pcTask = nullptr;
static constexpr uint32_t PC_POLL_INTERVAL_MS = 3000UL;

static bool extractJsonString(const char* json, const char* key, char* out, size_t outLen) {
  char pattern[40];
  snprintf(pattern, sizeof(pattern), "\"%s\":\"", key);
  const char* p = strstr(json, pattern);
  if (!p) return false;
  p += strlen(pattern);
  size_t i = 0;
  while (*p && *p != '"' && i + 1 < outLen) {
    if (*p == '\\' && *(p + 1)) p++;
    out[i++] = *p++;
  }
  out[i] = '\0';
  return true;
}

static bool extractJsonFloat(const char* json, const char* key, float& outVal) {
  char pattern[40];
  snprintf(pattern, sizeof(pattern), "\"%s\":", key);
  const char* p = strstr(json, pattern);
  if (!p) return false;
  p += strlen(pattern);
  while (*p == ' ') p++;
  if (*p == 't') { outVal = 1.0f; return true; }
  if (*p == 'f') { outVal = 0.0f; return true; }
  char* endp = nullptr;
  float v = strtof(p, &endp);
  if (endp == p) return false;
  outVal = v;
  return true;
}

void PcMonitorClient::begin() {
  if (s_pcTask != nullptr) return;
  memset(&_data, 0, sizeof(_data));
  strlcpy(_data.hostname, "PC", sizeof(_data.hostname));
  strlcpy(_data.uptimeStr, "--:--:--", sizeof(_data.uptimeStr));
  strlcpy(_data.gpuName, "N/A", sizeof(_data.gpuName));
  xTaskCreate(taskEntry, "pc_mon", 4096, this, 1, &s_pcTask);
}

void PcMonitorClient::setActive(bool active) {
  bool prev = _active;
  _active = active;
  if (active && !prev) {
    _forceRefresh = true;
  }
}

void PcMonitorClient::triggerRefresh() {
  _forceRefresh = true;
}

void PcMonitorClient::getSnapshot(PcTelemetry& out) const {
  portENTER_CRITICAL(&s_pcMux);
  out = _data;
  portEXIT_CRITICAL(&s_pcMux);
}

bool PcMonitorClient::isOnline() const {
  portENTER_CRITICAL(&s_pcMux);
  bool on = _data.online;
  portEXIT_CRITICAL(&s_pcMux);
  return on;
}

void PcMonitorClient::taskEntry(void* arg) {
  PcMonitorClient* self = static_cast<PcMonitorClient*>(arg);
  uint32_t lastPollMs = 0;

  for (;;) {
    if (self->_active) {
      uint32_t now = millis();
      if (self->_forceRefresh || lastPollMs == 0 || (now - lastPollMs) >= PC_POLL_INTERVAL_MS) {
        self->_forceRefresh = false;
        lastPollMs = now;
        self->pollOnce();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void PcMonitorClient::pollOnce() {
  if (!netMgr.isConnected() || settingsMgr.data().pcHost.length() == 0) {
    portENTER_CRITICAL(&s_pcMux);
    _data.online   = false;
    _data.fetching = false;
    _data.httpCode = 0;
    portEXIT_CRITICAL(&s_pcMux);
    return;
  }

  String host  = settingsMgr.data().pcHost;
  uint16_t port = settingsMgr.data().pcPort ? settingsMgr.data().pcPort : 8765;
  String tok   = settingsMgr.data().pcToken;

  portENTER_CRITICAL(&s_pcMux);
  _data.fetching = true;
  portEXIT_CRITICAL(&s_pcMux);

  WiFiClient client;
  client.setTimeout(900);
  const uint32_t t0 = millis();

  if (!client.connect(host.c_str(), port, 850)) {
    portENTER_CRITICAL(&s_pcMux);
    _data.online   = false;
    _data.fetching = false;
    _data.httpCode = -1;
    _data.failCount++;
    portEXIT_CRITICAL(&s_pcMux);
    return;
  }

  client.printf("GET /api/status HTTP/1.1\r\nHost: %s:%u\r\n", host.c_str(), port);
  if (tok.length() > 0) {
    client.printf("X-Cyberdeck-Token: %s\r\n", tok.c_str());
  }
  client.print("Connection: close\r\n\r\n");

  // Wait briefly for response headers + body without blocking loopTask
  uint32_t waitStart = millis();
  while (!client.available() && client.connected() && (millis() - waitStart) < 1200UL) {
    vTaskDelay(pdMS_TO_TICKS(10));
  }

  String resp;
  resp.reserve(768);
  while (client.connected() || client.available()) {
    while (client.available()) {
      char c = (char)client.read();
      if (resp.length() < 1024) resp += c;
    }
    if (!client.available()) {
      if ((millis() - waitStart) > 1500UL) break;
      vTaskDelay(pdMS_TO_TICKS(5));
    }
  }
  client.stop();

  int httpCode = 0;
  int sp = resp.indexOf(' ');
  if (sp > 0) {
    httpCode = resp.substring(sp + 1).toInt();
  }

  int bodyIdx = resp.indexOf("\r\n\r\n");
  if (httpCode != 200 || bodyIdx < 0) {
    portENTER_CRITICAL(&s_pcMux);
    _data.online   = false;
    _data.fetching = false;
    _data.httpCode = (httpCode > 0) ? httpCode : -2;
    _data.failCount++;
    portEXIT_CRITICAL(&s_pcMux);
    return;
  }

  const char* json = resp.c_str() + bodyIdx + 4;
  PcTelemetry next;
  portENTER_CRITICAL(&s_pcMux);
  next = _data;
  portEXIT_CRITICAL(&s_pcMux);

  next.online       = true;
  next.fetching     = false;
  next.httpCode     = 200;
  next.latencyMs    = max<uint32_t>(1, millis() - t0);
  next.lastUpdateMs = millis();

  extractJsonString(json, "hostname", next.hostname, sizeof(next.hostname));
  extractJsonString(json, "ip", next.ip, sizeof(next.ip));
  extractJsonString(json, "uptime_str", next.uptimeStr, sizeof(next.uptimeStr));
  extractJsonString(json, "gpu_name", next.gpuName, sizeof(next.gpuName));

  float fval = 0.0f;
  if (extractJsonFloat(json, "cpu_pct", fval))     next.cpuPct     = fval;
  if (extractJsonFloat(json, "ram_pct", fval))     next.ramPct     = fval;
  if (extractJsonFloat(json, "ram_used_gb", fval)) next.ramUsedGb  = fval;
  if (extractJsonFloat(json, "ram_total_gb", fval))next.ramTotalGb = fval;
  if (extractJsonFloat(json, "gpu_ok", fval))      next.gpuOk      = (fval > 0.5f);
  if (extractJsonFloat(json, "gpu_pct", fval))     next.gpuPct     = fval;
  if (extractJsonFloat(json, "vram_used_mb", fval))next.vramUsedMb = (uint32_t)fval;
  if (extractJsonFloat(json, "vram_total_mb",fval))next.vramTotalMb= (uint32_t)fval;
  if (extractJsonFloat(json, "vram_pct", fval))    next.vramPct    = fval;
  if (extractJsonFloat(json, "gpu_temp_c", fval))  { next.gpuTempOk = true; next.gpuTempC = (int)fval; } else { next.gpuTempOk = false; }
  if (extractJsonFloat(json, "gpu_power_w", fval)) { next.gpuPowerOk = true; next.gpuPowerW = fval; } else { next.gpuPowerOk = false; }
  if (extractJsonFloat(json, "gpu_fan_pct", fval)) { next.gpuFanOk = true; next.gpuFanPct = (int)fval; } else { next.gpuFanOk = false; }
  if (extractJsonFloat(json, "disk_pct", fval))    next.diskPct    = fval;
  if (extractJsonFloat(json, "disk_used_gb", fval))next.diskUsedGb = fval;
  if (extractJsonFloat(json, "disk_total_gb",fval))next.diskTotalGb= fval;

  portENTER_CRITICAL(&s_pcMux);
  _data = next;
  portEXIT_CRITICAL(&s_pcMux);
}
