#pragma once
#include <Arduino.h>

struct PcTelemetry {
  bool     online;
  bool     fetching;
  int      httpCode;
  uint32_t latencyMs;
  uint32_t lastUpdateMs;
  uint32_t failCount;
  char     hostname[28];
  char     ip[20];
  char     uptimeStr[20];
  float    cpuPct;
  float    ramPct;
  float    ramUsedGb;
  float    ramTotalGb;
  bool     gpuOk;
  char     gpuName[28];
  float    gpuPct;
  uint32_t vramUsedMb;
  uint32_t vramTotalMb;
  float    vramPct;
  bool     gpuTempOk;
  int      gpuTempC;
  bool     gpuPowerOk;
  float    gpuPowerW;
  bool     gpuFanOk;
  int      gpuFanPct;
  float    diskPct;
  float    diskUsedGb;
  float    diskTotalGb;
};

class PcMonitorClient {
public:
  void begin();
  void setActive(bool active);
  void triggerRefresh();
  void getSnapshot(PcTelemetry& out) const;
  bool isOnline() const;

private:
  static void taskEntry(void* arg);
  void pollOnce();

  volatile bool _active       = false;
  volatile bool _forceRefresh = false;
  PcTelemetry   _data         = {};
};

extern PcMonitorClient pcMon;
