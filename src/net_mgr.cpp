#include "net_mgr.h"
#include "settings_mgr.h"
#include <WebServer.h>
#include <time.h>

CyberNetManager netMgr;
static WebServer portalServer(80);

static const char* PORTAL_AP_SSID = "CYBERDECK-CFG";
static const char* PORTAL_AP_PASS = "cyberdeck";

static String htmlEsc(const String& s) {
  String out;
  out.reserve(s.length());
  for (size_t i = 0; i < s.length(); ++i) {
    char c = s[i];
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else if (c == '\'') out += "&#39;";
    else if (c == '"') out += "&quot;";
    else out += c;
  }
  return out;
}

static String jsonEsc(const String& s) {
  String out;
  out.reserve(s.length() + 4);
  for (size_t i = 0; i < s.length(); ++i) {
    char c = s[i];
    if (c == '\\') out += "\\\\";
    else if (c == '"') out += "\\\"";
    else if (c == '\n') out += "\\n";
    else if (c == '\r') out += "\\r";
    else if (c == '\t') out += "\\t";
    else if ((uint8_t)c >= 0x20) out += c;
  }
  return out;
}

void CyberNetManager::begin() {
  _radioEnabled = settingsMgr.data().wifiEnabled;
  _wanStatus    = _radioEnabled ? WAN_UNKNOWN : WAN_WIFI_DOWN;

  if (!_radioEnabled) {
    WiFi.mode(WIFI_OFF);
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  if (settingsMgr.data().wifiSsid.length() > 0) {
    connectSaved();
  }
}

void CyberNetManager::setRadioEnabled(bool en) {
  _radioEnabled = en;
  settingsMgr.data().wifiEnabled = en;
  settingsMgr.save();

  if (!en) {
    stopConfigPortal();
    stopHttpServer();
    _scanning        = false;
    _scanError       = false;
    _connAttempt     = false;
    _wasStaConnected = false;
    WiFi.scanDelete();
    WiFi.disconnect(true, false);
    WiFi.mode(WIFI_OFF);
    _wanStatus = WAN_WIFI_DOWN;
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    _wanStatus = WAN_UNKNOWN;
    if (settingsMgr.data().wifiSsid.length() > 0) {
      connectSaved();
    }
  }
}

void CyberNetManager::connectSaved() {
  if (!_radioEnabled) return;
  const String& ssid = settingsMgr.data().wifiSsid;
  const String& pass = settingsMgr.data().wifiPass;
  if (ssid.length() == 0) return;
  connectTo(ssid, pass);
}

void CyberNetManager::connectTo(const String& ssid, const String& pass) {
  if (!_radioEnabled) setRadioEnabled(true);
  if (_scanning) {
    WiFi.scanDelete();
    _scanning = false;
  }
  WiFi.mode(_portalActive ? WIFI_AP_STA : WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  _lastConnTryMs = millis();
  _connStartMs   = millis();
  _connAttempt   = true;
  _connTimedOut  = false;
  _wanStatus     = WAN_UNKNOWN;
  _ntpStarted    = false;
}

const char* CyberNetManager::getWifiStateText() const {
  if (!_radioEnabled) return "RADIO OFF";
  if (WiFi.status() == WL_CONNECTED) return "CONNECTED";
  if (_connTimedOut) return "CONN TIMEOUT";
  switch (WiFi.status()) {
    case WL_CONNECT_FAILED:  return "AUTH FAIL";
    case WL_NO_SSID_AVAIL:   return "NO SSID";
    case WL_CONNECTION_LOST: return "LINK LOST";
    case WL_IDLE_STATUS:
      return (settingsMgr.data().wifiSsid.length() > 0) ? "CONNECTING" : "NO SSID SET";
    case WL_DISCONNECTED:
      return (_connAttempt || settingsMgr.data().wifiSsid.length() > 0) ? "CONNECTING" : "DISCONNECTED";
    default:                 return "DISCONNECTED";
  }
}

void CyberNetManager::startScan(bool force) {
  if (!_radioEnabled) {
    _scanError = true;
    return;
  }
  if (_scanning && !force) return;

  if (force && _scanning) {
    WiFi.scanDelete();
    _scanning = false;
  }

  _scanError = false;
  WiFi.mode(_portalActive ? WIFI_AP_STA : WIFI_STA);

  // If STA is not currently associated, pause background STA reconnect so
  // async 2.4 GHz scan does not fail with WIFI_SCAN_FAILED (-2).
  if (!isConnected() && !_connAttempt) {
    WiFi.disconnect(false);
  }

  int res = WiFi.scanNetworks(true, false);
  if (res == WIFI_SCAN_RUNNING) {
    _scanning = true;
  } else if (res >= 0) {
    finishScan(res);
  } else {
    _scanning  = false;
    _scanError = true;
  }
}

void CyberNetManager::finishScan(int count) {
  _scanning   = false;
  _lastScanMs = millis();
  _netCount   = 0;

  if (count < 0) {
    _scanError = true;
    WiFi.scanDelete();
    return;
  }
  _scanError = false;
  if (count == 0) {
    WiFi.scanDelete();
    return;
  }

  // Sort indices by strongest RSSI first
  int indices[64];
  int total = min(count, 64);
  for (int i = 0; i < total; ++i) indices[i] = i;

  for (int i = 0; i < total - 1; ++i) {
    for (int j = i + 1; j < total; ++j) {
      if (WiFi.RSSI(indices[j]) > WiFi.RSSI(indices[i])) {
        int tmp = indices[i];
        indices[i] = indices[j];
        indices[j] = tmp;
      }
    }
  }

  // Keep unique SSIDs with strongest signal first
  for (int i = 0; i < total && _netCount < MAX_WIFI_RESULTS; ++i) {
    int idx = indices[i];
    String s = WiFi.SSID(idx);
    if (s.length() == 0) s = "<HIDDEN>";

    bool dup = false;
    if (s != "<HIDDEN>") {
      for (uint8_t k = 0; k < _netCount; ++k) {
        if (_nets[k].ssid == s) {
          dup = true;
          break;
        }
      }
    }
    if (dup) continue;

    _nets[_netCount].ssid     = s;
    _nets[_netCount].rssi     = WiFi.RSSI(idx);
    _nets[_netCount].channel  = (uint8_t)WiFi.channel(idx);
    _nets[_netCount].authMode = (uint8_t)WiFi.encryptionType(idx);
    _netCount++;
  }
  WiFi.scanDelete();
}

const char* CyberNetManager::authModeName(uint8_t mode) {
  switch ((wifi_auth_mode_t)mode) {
    case WIFI_AUTH_OPEN:            return "OPEN";
    case WIFI_AUTH_WEP:             return "WEP";
    case WIFI_AUTH_WPA_PSK:         return "WPA";
    case WIFI_AUTH_WPA2_PSK:        return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA/2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "ENT";
    case WIFI_AUTH_WPA3_PSK:        return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK:   return "W2/W3";
    default:                        return "SEC";
  }
}

void CyberNetManager::triggerWanCheck() {
  if (!isConnected()) {
    _wanStatus    = WAN_WIFI_DOWN;
    _wanLatencyMs = 0;
    _wanPending   = false;
    return;
  }
  _wanStatus  = WAN_TESTING;
  _wanPending = true;
}

void CyberNetManager::runWanProbeNow() {
  _wanPending = false;
  if (!isConnected()) {
    _wanStatus    = WAN_WIFI_DOWN;
    _wanLatencyMs = 0;
    return;
  }

  WiFiClient client;
  const uint32_t t0 = millis();
  bool ok = client.connect(IPAddress(1, 1, 1, 1), 53, 500);
  if (ok) {
    client.stop();
    _wanLatencyMs = max<uint32_t>(1, millis() - t0);
    _wanStatus    = WAN_ONLINE;
  } else {
    const uint32_t t1 = millis();
    ok = client.connect(IPAddress(8, 8, 8, 8), 53, 500);
    if (ok) {
      client.stop();
      _wanLatencyMs = max<uint32_t>(1, millis() - t1);
      _wanStatus    = WAN_ONLINE;
    } else {
      _wanLatencyMs = 0;
      _wanStatus    = WAN_NO_INTERNET;
    }
  }
  _lastWanMs = millis();
}

const char* CyberNetManager::getWanStatusText() const {
  switch (_wanStatus) {
    case WAN_ONLINE:      return "ONLINE";
    case WAN_NO_INTERNET: return "NO INTERNET";
    case WAN_TESTING:     return "TESTING...";
    case WAN_WIFI_DOWN:   return "WIFI DOWN";
    default:              return "UNTESTED";
  }
}

void CyberNetManager::syncNtp() {
  if (!isConnected()) return;
  const long gmtOffsetSec = (long)settingsMgr.data().tzOffsetMin * 60L;
  configTime(gmtOffsetSec, 0, "pool.ntp.org", "time.nist.gov", "time.google.com");
  _ntpStarted = true;
}

void CyberNetManager::getTzLabel(char* buf, size_t len) const {
  int16_t tz = settingsMgr.data().tzOffsetMin;
  int16_t ah = abs(tz) / 60;
  int16_t am = abs(tz) % 60;
  snprintf(buf, len, "UTC%c%02d:%02d", tz >= 0 ? '+' : '-', ah, am);
}

void CyberNetManager::getClockStrings(char* timeBuf, size_t timeLen, char* dateBuf, size_t dateLen) const {
  static const char* WDAYS[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  time_t now = time(nullptr);
  if (_ntpSynced && now > 1700000000L) {
    struct tm tmInfo;
    localtime_r(&now, &tmInfo);
    if (settingsMgr.data().clock24h) {
      snprintf(timeBuf, timeLen, "%02d:%02d:%02d", tmInfo.tm_hour, tmInfo.tm_min, tmInfo.tm_sec);
    } else {
      int h = tmInfo.tm_hour % 12;
      if (h == 0) h = 12;
      snprintf(timeBuf, timeLen, "%02d:%02d %s", h, tmInfo.tm_min,
               tmInfo.tm_hour >= 12 ? "PM" : "AM");
    }
    const char* wd = (tmInfo.tm_wday >= 0 && tmInfo.tm_wday < 7) ? WDAYS[tmInfo.tm_wday] : "---";
    snprintf(dateBuf, dateLen, "%s %04d-%02d-%02d",
             wd, tmInfo.tm_year + 1900, tmInfo.tm_mon + 1, tmInfo.tm_mday);
  } else {
    uint32_t secTotal = millis() / 1000UL;
    uint32_t hrs  = (secTotal / 3600UL) % 24UL;
    uint32_t mins = (secTotal / 60UL) % 60UL;
    uint32_t secs = secTotal % 60UL;
    if (settingsMgr.data().clock24h) {
      snprintf(timeBuf, timeLen, "%02lu:%02lu:%02lu",
               (unsigned long)hrs, (unsigned long)mins, (unsigned long)secs);
    } else {
      uint32_t h = hrs % 12;
      if (h == 0) h = 12;
      snprintf(timeBuf, timeLen, "%02lu:%02lu %s",
               (unsigned long)h, (unsigned long)mins, hrs >= 12 ? "PM" : "AM");
    }
    snprintf(dateBuf, dateLen, "LOCAL // NO NTP");
  }
}

void CyberNetManager::setupWebRoutes() {
  if (_portalRoutesReady) return;
  _portalRoutesReady = true;

  portalServer.on("/", HTTP_GET, [this]() {
    // Automatically scan 2.4 GHz networks on page load (non-blocking)
    if (!_scanning && (_netCount == 0 || (millis() - _lastScanMs) > 15000UL)) {
      startScan(false);
    }

    const CyberdeckSettings& cfg = settingsMgr.data();
    String html;
    html.reserve(5600);
    html += F(
      "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
      "<title>CYBERDECK CONFIG</title>"
      "<style>"
      "body{background:#05080c;color:#e6faff;font-family:monospace;padding:16px;max-width:460px;margin:auto}"
      "h2{color:#00f5ff;border-bottom:1px solid #00a5b5;padding-bottom:6px;margin-top:4px}"
      "label{display:block;margin-top:12px;color:#8be9fd;font-size:13px}"
      "input,select{width:100%;padding:9px;margin-top:4px;background:#0b141d;color:#fff;border:1px solid #00a5b5;box-sizing:border-box;font-family:monospace}"
      ".row{display:flex;gap:8px;align-items:center;margin-top:6px}"
      ".row input{margin-top:0;flex:1}"
      "button{padding:10px 12px;background:#00d8e6;color:#000;font-weight:bold;border:none;cursor:pointer;font-family:monospace}"
      ".btn-sec{background:#0d222d;color:#00f5ff;border:1px solid #00a5b5;width:100%;margin-top:8px}"
      ".btn-main{width:100%;margin-top:16px;padding:12px;font-size:14px}"
      ".btn-sm{padding:9px 10px;background:#0d222d;color:#00f5ff;border:1px solid #00a5b5;white-space:nowrap}"
      ".card{background:#081018;border:1px solid #0a3c47;padding:12px;margin-top:14px;font-size:13px;line-height:1.5}"
      ".ok{border-color:#00ff88;color:#00ff88}.warn{border-color:#ffaa00;color:#ffaa00}.err{border-color:#ff4455;color:#ff5566}"
      ".hide{display:none}"
      "</style></head><body>"
      "<h2>CYBERDECK V1.0 // SETUP</h2>"
      "<form id='cfgForm'>"
      "<label>2.4 GHz Wi-Fi Network</label>"
      "<select id='netSel'><option value='__SCAN__'>Scanning nearby 2.4 GHz networks...</option></select>"
      "<button type='button' class='btn-sec' id='rescanBtn' onclick='triggerRescan()'>RESCAN NETWORKS</button>"
      "<div id='manualBox' class='hide'>"
      "<label>Manual / Hidden SSID</label>"
      "<input id='manualSsid' maxlength='32' placeholder='Enter hidden SSID' value=''>"
      "</div>"
      "<label>Wi-Fi Password</label>"
      "<div class='row'>"
      "<input id='pass' type='password' maxlength='64' autocomplete='new-password' placeholder='Enter password'>"
      "<button type='button' class='btn-sm' id='eyeBtn' onclick='togglePass()'>SHOW</button>"
      "</div>"
    );

    html += "<label>Timezone Offset (minutes from UTC, e.g. 330 for +05:30)</label>";
    html += "<input id='tz' type='number' min='-720' max='840' step='30' value='" + String(cfg.tzOffsetMin) + "'>";
    html += "<label>Brightness (10-100%)</label>";
    html += "<input id='bright' type='number' min='10' max='100' value='" + String(cfg.brightness) + "'>";
    html += "<label>Clock Format</label><select id='clk24'>";
    html += String("<option value='1'") + (cfg.clock24h ? " selected" : "") + ">24-Hour</option>";
    html += String("<option value='0'") + (!cfg.clock24h ? " selected" : "") + ">12-Hour</option></select>";
    html += "<label>Windows PC Monitor IP:Port</label><div class='row'>";
    html += "<input id='pcHost' maxlength='48' value='" + htmlEsc(cfg.pcHost) + "' placeholder='192.168.1.9'>";
    html += "<input id='pcPort' type='number' min='1' max='65535' style='max-width:96px' value='" + String(cfg.pcPort) + "'></div>";
    html += "<label>PC Agent Auth Token (leave blank to keep saved)</label>";
    html += "<input id='pcTok' type='password' maxlength='64' autocomplete='new-password' placeholder='Enter token if changed'>";

    html += F(
      "<button type='submit' class='btn-main' id='saveBtn'>SAVE &amp; CONNECT</button>"
      "</form>"
      "<div id='statusBox' class='card'>Status: Checking...</div>"
      "<div id='closeBox' class='hide'><button type='button' class='btn-sec' onclick='closePortal()'>CLOSE SETUP PORTAL</button></div>"
      "<script>"
      "const savedSsid='"
    );
    html += htmlEsc(cfg.wifiSsid);
    html += F(
      "';"
      "const hasSavedPass="
    );
    html += (cfg.wifiPass.length() > 0) ? "true" : "false";
    html += F(
      ";"
      "let pollTimer=null;"
      "function el(id){return document.getElementById(id);}"
      "function togglePass(){"
      "  const p=el('pass');const b=el('eyeBtn');"
      "  if(p.type==='password'){p.type='text';b.textContent='HIDE';}"
      "  else{p.type='password';b.textContent='SHOW';}"
      "}"
      "function onNetChange(){"
      "  const v=el('netSel').value;"
      "  const opt=el('netSel').selectedOptions[0];"
      "  el('manualBox').className=(v==='__MANUAL__')?'':'hide';"
      "  if(v===savedSsid && hasSavedPass){el('pass').placeholder='Leave blank to keep saved password';}"
      "  else if(opt && opt.dataset.open==='1'){el('pass').placeholder='Open network (no password required)';}"
      "  else{el('pass').placeholder='Enter Wi-Fi password';}"
      "}"
      "el('netSel').addEventListener('change',onNetChange);"
      "async function loadNetworks(){"
      "  try{"
      "    const r=await fetch('/api/networks');const d=await r.json();"
      "    if(d.scanning){"
      "      el('rescanBtn').disabled=true;el('rescanBtn').textContent='SCANNING 2.4GHz...';"
      "      setTimeout(loadNetworks,900);return;"
      "    }"
      "    el('rescanBtn').disabled=false;el('rescanBtn').textContent='RESCAN NETWORKS';"
      "    const sel=el('netSel');const prev=sel.value;sel.innerHTML='';"
      "    if(d.error){"
      "      const o=document.createElement('option');o.value='__MANUAL__';"
      "      o.textContent='Scan failed — enter SSID manually or Rescan';sel.appendChild(o);"
      "    }else if(!d.nets || d.nets.length===0){"
      "      const o=document.createElement('option');o.value='__MANUAL__';"
      "      o.textContent='No 2.4 GHz networks found — enter manually';sel.appendChild(o);"
      "    }else{"
      "      let matched=false;"
      "      d.nets.forEach(n=>{"
      "        if(n.ssid==='<HIDDEN>')return;"
      "        const o=document.createElement('option');o.value=n.ssid;o.dataset.open=n.open?'1':'0';"
      "        o.textContent=n.ssid+' ('+n.rssi+' dBm, '+n.auth+', CH'+n.ch+')';"
      "        if(prev && prev===n.ssid){o.selected=true;matched=true;}"
      "        else if(!prev && savedSsid && savedSsid===n.ssid){o.selected=true;matched=true;}"
      "        sel.appendChild(o);"
      "      });"
      "      const m=document.createElement('option');m.value='__MANUAL__';"
      "      m.textContent='-- Manual / Hidden SSID --';"
      "      if(!matched && savedSsid){m.selected=true;el('manualSsid').value=savedSsid;}"
      "      sel.appendChild(m);"
      "    }"
      "    onNetChange();"
      "  }catch(e){setTimeout(loadNetworks,1200);}"
      "}"
      "async function triggerRescan(){"
      "  el('rescanBtn').disabled=true;el('rescanBtn').textContent='SCANNING 2.4GHz...';"
      "  try{await fetch('/api/scan',{method:'POST'});}catch(e){}"
      "  setTimeout(loadNetworks,700);"
      "}"
      "async function pollStatus(attempts){"
      "  try{"
      "    const r=await fetch('/api/status');const s=await r.json();"
      "    const box=el('statusBox');"
      "    if(s.connected){"
      "      box.className='card ok';"
      "      box.innerHTML='<b>CONNECTED!</b><br>SSID: '+s.ssid+'<br>Assigned IP: <b>'+s.ip+'</b><br>RSSI: '+s.rssi+' dBm | WAN: '+s.wan+'<br>Portal: http://'+s.ip+'/';"
      "      el('saveBtn').disabled=false;el('closeBox').className=s.ap_active?'':'hide';"
      "      return;"
      "    }"
      "    if(s.state==='AUTH FAIL'||s.state==='NO SSID'||s.state==='CONN TIMEOUT'){"
      "      box.className='card err';"
      "      box.innerHTML='<b>CONNECTION FAILED: '+s.state+'</b><br>Check SSID/password and try again.';"
      "      el('saveBtn').disabled=false;return;"
      "    }"
      "    box.className='card warn';"
      "    box.textContent='Connecting to Wi-Fi ('+s.state+')...';"
      "    if(attempts>0)setTimeout(()=>pollStatus(attempts-1),1000);"
      "    else{box.className='card err';box.textContent='Connection timed out. Verify credentials.';el('saveBtn').disabled=false;}"
      "  }catch(e){"
      "    if(attempts>0)setTimeout(()=>pollStatus(attempts-1),1200);"
      "    else{el('saveBtn').disabled=false;}"
      "  }"
      "}"
      "el('cfgForm').addEventListener('submit',async(e)=>{"
      "  e.preventDefault();"
      "  const selVal=el('netSel').value;"
      "  const opt=el('netSel').selectedOptions[0];"
      "  const ssid=(selVal==='__MANUAL__')?el('manualSsid').value.trim():selVal;"
      "  if(!ssid||ssid==='__SCAN__'){el('statusBox').className='card err';el('statusBox').textContent='Select or enter an SSID.';return;}"
      "  const body=new URLSearchParams({"
      "    ssid:ssid,pass:el('pass').value,open:(opt&&opt.dataset.open==='1')?'1':'0',"
      "    tz:el('tz').value,bright:el('bright').value,clk24:el('clk24').value,"
      "    pc_host:el('pcHost').value.trim(),pc_port:el('pcPort').value,pc_tok:el('pcTok').value"
      "  });"
      "  el('saveBtn').disabled=true;el('statusBox').className='card warn';"
      "  el('statusBox').textContent='Saving to NVS and connecting to '+ssid+'...';"
      "  try{await fetch('/save',{method:'POST',body});setTimeout(()=>pollStatus(18),1000);}"
      "  catch(err){el('statusBox').className='card err';el('statusBox').textContent='Request failed.';el('saveBtn').disabled=false;}"
      "});"
      "async function closePortal(){try{await fetch('/api/close',{method:'POST'});}catch(e){}el('statusBox').textContent='Setup portal stopped.';}"
      "loadNetworks();"
      "(async()=>{try{const r=await fetch('/api/status');const s=await r.json();const b=el('statusBox');"
      "if(s.connected){b.className='card ok';b.innerHTML='Connected: <b>'+s.ssid+'</b><br>IP: <b>'+s.ip+'</b> | RSSI: '+s.rssi+' dBm<br>FW: '+s.fw_version+' | Uptime: '+s.uptime_s+'s';el('closeBox').className=s.ap_active?'':'hide';}"
      "else{b.textContent='Status: '+s.state;}}catch(e){}})();"
      "</script></body></html>"
    );
    portalServer.send(200, "text/html", html);
  });

  portalServer.on("/api/networks", HTTP_GET, [this]() {
    String json;
    json.reserve(1600);
    json += "{\"scanning\":";
    json += _scanning ? "true" : "false";
    json += ",\"error\":";
    json += _scanError ? "true" : "false";
    json += ",\"count\":";
    json += String(_netCount);
    json += ",\"nets\":[";
    for (uint8_t i = 0; i < _netCount; ++i) {
      if (i > 0) json += ",";
      bool isOpen = (_nets[i].authMode == WIFI_AUTH_OPEN);
      json += "{\"ssid\":\"";
      json += jsonEsc(_nets[i].ssid);
      json += "\",\"rssi\":";
      json += String(_nets[i].rssi);
      json += ",\"ch\":";
      json += String(_nets[i].channel);
      json += ",\"auth\":\"";
      json += authModeName(_nets[i].authMode);
      json += "\",\"open\":";
      json += isOpen ? "true" : "false";
      json += "}";
    }
    json += "]}";
    portalServer.send(200, "application/json", json);
  });

  portalServer.on("/api/scan", HTTP_POST, [this]() {
    startScan(true);
    portalServer.send(200, "application/json", "{\"started\":true}");
  });

  portalServer.on("/api/status", HTTP_GET, [this]() {
    bool linked = isConnected();
    String json = "{\"connected\":";
    json += linked ? "true" : "false";
    json += ",\"state\":\"";
    json += getWifiStateText();
    json += "\",\"ssid\":\"";
    json += jsonEsc(linked ? WiFi.SSID() : settingsMgr.data().wifiSsid);
    json += "\",\"ip\":\"";
    json += linked ? WiFi.localIP().toString() : String("0.0.0.0");
    json += "\",\"ap_active\":";
    json += _portalActive ? "true" : "false";
    json += ",\"ap_ip\":\"";
    json += _portalActive ? WiFi.softAPIP().toString() : String("0.0.0.0");
    json += "\",\"rssi\":";
    json += linked ? String(WiFi.RSSI()) : String(0);
    json += ",\"wan\":\"";
    json += getWanStatusText();
    json += "\",\"uptime_s\":";
    json += String(millis() / 1000UL);
    json += ",\"fw_version\":\"";
    json += CYBERDECK_FW_VERSION;
    json += "\"}";
    portalServer.send(200, "application/json", json);
  });

  portalServer.on("/save", HTTP_POST, [this]() {
    CyberdeckSettings& cfg = settingsMgr.data();
    String prevSsid = cfg.wifiSsid;
    String newSsid  = portalServer.hasArg("ssid") ? portalServer.arg("ssid") : String("");
    newSsid.trim();
    String newPass  = portalServer.hasArg("pass") ? portalServer.arg("pass") : String("");
    bool isOpenNet  = (portalServer.hasArg("open") && portalServer.arg("open") == "1");

    if (newSsid.length() > 0) {
      cfg.wifiSsid = newSsid;
      if (newPass.length() > 0) {
        cfg.wifiPass = newPass;
      } else if (isOpenNet || newSsid != prevSsid) {
        cfg.wifiPass = "";
      }
      // If same SSID and blank non-open password, preserve existing saved password
    }
    if (portalServer.hasArg("tz")) {
      cfg.tzOffsetMin = constrain(portalServer.arg("tz").toInt(), -720, 840);
    }
    if (portalServer.hasArg("bright")) {
      cfg.brightness = constrain(portalServer.arg("bright").toInt(), 10, 100);
    }
    if (portalServer.hasArg("clk24")) {
      cfg.clock24h = (portalServer.arg("clk24") == "1");
    }
    if (portalServer.hasArg("pc_host")) {
      String h = portalServer.arg("pc_host");
      h.trim();
      if (h.length() > 0) cfg.pcHost = h;
    }
    if (portalServer.hasArg("pc_port")) {
      long p = portalServer.arg("pc_port").toInt();
      if (p > 0 && p <= 65535) cfg.pcPort = (uint16_t)p;
    }
    if (portalServer.hasArg("pc_tok")) {
      String t = portalServer.arg("pc_tok");
      if (t.length() > 0) cfg.pcToken = t;
    }
    cfg.wifiEnabled = true;
    settingsMgr.save();

    portalServer.send(200, "application/json", "{\"saved\":true}");

    if (cfg.wifiSsid.length() > 0) {
      connectSaved();
    } else if (isConnected()) {
      syncNtp();
    }
  });

  portalServer.on("/api/close", HTTP_POST, [this]() {
    portalServer.send(200, "application/json", "{\"closing\":true}");
    _portalCloseAtMs = millis() + 250UL;
  });
}

void CyberNetManager::ensureHttpServerRunning() {
  if (!isConnected() && !_portalActive) return;
  if (!_httpServerRunning) {
    setupWebRoutes();
    portalServer.begin();
    _httpServerRunning = true;
    Serial.printf("[HTTP] Server started on port 80 | STA=%s | AP=%s\n",
                  isConnected() ? ("http://" + WiFi.localIP().toString() + "/").c_str() : "OFF",
                  _portalActive ? ("http://" + WiFi.softAPIP().toString() + "/").c_str() : "OFF");
  }
}

void CyberNetManager::stopHttpServer() {
  if (!_httpServerRunning) return;
  portalServer.stop();
  _httpServerRunning = false;
  Serial.println("[HTTP] Server stopped");
}

void CyberNetManager::startConfigPortal() {
  if (_portalActive) return;
  _radioEnabled = true;
  _portalCloseAtMs = 0;
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(PORTAL_AP_SSID, PORTAL_AP_PASS);
  _portalActive = true;
  Serial.printf("[WIFI] AP %s started | IP=%s\n", PORTAL_AP_SSID, WiFi.softAPIP().toString().c_str());
  ensureHttpServerRunning();
  startScan(false);
}

void CyberNetManager::stopConfigPortal() {
  if (!_portalActive) return;
  WiFi.softAPdisconnect(true);
  _portalActive = false;
  WiFi.mode(_radioEnabled ? WIFI_STA : WIFI_OFF);
  Serial.println("[WIFI] AP CYBERDECK-CFG stopped");
  // Keep HTTP server alive if STA is still connected on LAN
  if (!isConnected()) {
    stopHttpServer();
  } else {
    Serial.printf("[HTTP] Portal remains active on STA http://%s/\n", WiFi.localIP().toString().c_str());
  }
}

String CyberNetManager::getPortalIp() const {
  if (!_portalActive) return "OFF";
  return WiFi.softAPIP().toString();
}

String CyberNetManager::getStatusSummary() const {
  if (!_radioEnabled) return "RADIO OFF";
  if (isConnected()) return "STA: " + WiFi.SSID() + " (" + WiFi.localIP().toString() + ")";
  if (_portalActive) return "AP: " + String(PORTAL_AP_SSID) + " (" + WiFi.softAPIP().toString() + ")";
  return String(getWifiStateText());
}

void CyberNetManager::update() {
  if (_httpServerRunning) {
    portalServer.handleClient();
  }
  if (_portalActive && _portalCloseAtMs != 0 && (int32_t)(millis() - _portalCloseAtMs) >= 0) {
    _portalCloseAtMs = 0;
    stopConfigPortal();
  }

  if (!_radioEnabled) return;

  if (_scanning) {
    int n = WiFi.scanComplete();
    if (n >= 0) {
      finishScan(n);
    } else if (n == WIFI_SCAN_FAILED) {
      _scanning  = false;
      _scanError = true;
    }
  }

  if (isConnected()) {
    if (!_wasStaConnected) {
      _wasStaConnected = true;
      Serial.printf("[WIFI] STA connected | SSID=%s | IP=%s | GW=%s | DNS=%s\n",
                    WiFi.SSID().c_str(),
                    WiFi.localIP().toString().c_str(),
                    WiFi.gatewayIP().toString().c_str(),
                    WiFi.dnsIP().toString().c_str());
      ensureHttpServerRunning();
    }
    _connAttempt  = false;
    _connTimedOut = false;
    if (!_ntpStarted) {
      syncNtp();
    }
    if (!_ntpSynced && time(nullptr) > 1700000000L) {
      _ntpSynced = true;
    }
    if (_wanStatus == WAN_WIFI_DOWN || _wanStatus == WAN_UNKNOWN) {
      if (millis() - _lastWanMs > 3000) {
        _wanPending = true;
      }
    }
  } else {
    if (_wasStaConnected) {
      _wasStaConnected = false;
      Serial.println("[WIFI] STA disconnected");
      if (!_portalActive) {
        stopHttpServer();
      }
    }
    _ntpSynced = false;
    if (_connAttempt && (millis() - _connStartMs) > 15000UL) {
      _connAttempt  = false;
      _connTimedOut = true;
    }
    if (_wanStatus != WAN_WIFI_DOWN && !_wanPending) {
      _wanStatus    = WAN_WIFI_DOWN;
      _wanLatencyMs = 0;
    }
  }

  if (_wanPending) {
    runWanProbeNow();
  }
}
