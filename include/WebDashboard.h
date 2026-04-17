#ifndef WEB_DASHBOARD_H
#define WEB_DASHBOARD_H

#include "Config.h"
#include <WiFi.h>
#include <WebServer.h>
#include "DataLogger.h"

// Snapshot of everything the dashboard needs, populated by the main loop
struct SensorSnapshot {
    float       temperature;
    float       humidity;
    int         soilMoisture;
    int         lightLevel;
    bool        fanOn;
    bool        pumpOn;
    bool        growLightOn;
    bool        systemOk;
    const char* mode;
    float       tempHighThresh;
    float       tempLowThresh;
    float       humHighThresh;
    float       humLowThresh;
    size_t      logEntries;
    unsigned long uptimeMs;
    bool        sdAvailable;
    unsigned long sdFileSize;
};

// Connects to an existing Wi-Fi network (station mode) and serves
// a live monitoring page on port 80.
// Routes:
//   /         — dashboard HTML
//   /api/data — live sensor JSON
//   /api/logs — recent log entries JSON

class WebDashboard {
private:
    WebServer      _server;
    bool           _online;
    SensorSnapshot _snap;
    DataLogger*    _logger;

public:
    WebDashboard() : _server(80), _online(false), _logger(nullptr) {
        memset(&_snap, 0, sizeof(_snap));
        _snap.mode = "INIT";
    }

    void setLogger(DataLogger* logger) { _logger = logger; }

    bool begin(const char* ssid, const char* password) {
        Serial.print("[WIFI] Connecting to "); Serial.print(ssid);

        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid, password);

        int tries = 0;
        while (WiFi.status() != WL_CONNECTED && tries < 30) {
            delay(500); Serial.print("."); tries++;
        }

        if (WiFi.status() != WL_CONNECTED) {
            Serial.println(" FAILED");
            Serial.println("[WIFI] No connection — system continues without dashboard");
            _online = false;
            return false;
        }

        Serial.println(" OK");
        Serial.print("[WIFI] IP: "); Serial.println(WiFi.localIP());

        _server.on("/",         [this]() { servePage(); });
        _server.on("/api/data", [this]() { serveData(); });
        _server.on("/api/logs", [this]() { serveLogs(); });
        _server.onNotFound(     [this]() { serve404();  });

        _server.begin();
        _online = true;
        Serial.println("[WIFI] Server up on port 80");
        return true;
    }

    void handleClient() { if (_online) _server.handleClient(); }

    void pushData(const SensorSnapshot& snap) { _snap = snap; }

    bool isConnected()    const { return _online; }
    String getIPAddress() const {
        if (!_online) return "Not connected";
        return WiFi.localIP().toString();
    }

private:
    void servePage() {
        String html = R"rawhtml(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Greenhouse Monitor</title>
<style>
  * { box-sizing: border-box; margin: 0; padding: 0; }

  body {
    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
    background: #0d0621;
    min-height: 100vh;
    padding: 20px;
    position: relative;
    overflow-x: hidden;
  }

  body::before {
    content: '';
    position: fixed;
    width: 600px; height: 600px;
    background: radial-gradient(circle, rgba(120,60,220,0.2) 0%, transparent 65%);
    top: -180px; left: -120px;
    pointer-events: none;
  }

  body::after {
    content: '';
    position: fixed;
    width: 500px; height: 500px;
    background: radial-gradient(circle, rgba(70,30,160,0.15) 0%, transparent 65%);
    bottom: -140px; right: -100px;
    pointer-events: none;
  }

  .wrap {
    max-width: 820px;
    margin: 0 auto;
    position: relative;
    z-index: 1;
  }

  .topbar {
    display: flex;
    align-items: center;
    justify-content: space-between;
    margin-bottom: 22px;
    flex-wrap: wrap;
    gap: 10px;
  }

  .title {
    font-size: 1.25em;
    font-weight: 700;
    color: #d4b8ff;
    letter-spacing: 0.05em;
  }

  .topbar-right {
    display: flex;
    align-items: center;
    gap: 12px;
    font-size: 0.75em;
    color: #6a5a88;
  }

  .live-pill {
    display: flex;
    align-items: center;
    gap: 6px;
    background: rgba(136,85,255,0.12);
    border: 1px solid rgba(136,85,255,0.25);
    border-radius: 20px;
    padding: 4px 12px;
    color: #b090ee;
    font-weight: 600;
  }

  .live-dot {
    width: 7px; height: 7px;
    border-radius: 50%;
    background: #8855ff;
    animation: blink 2s ease-in-out infinite;
  }

  @keyframes blink {
    0%, 100% { opacity: 1; }
    50%       { opacity: 0.25; }
  }

  .mode-badge {
    background: rgba(100,50,200,0.18);
    border: 1px solid rgba(160,100,255,0.22);
    border-radius: 20px;
    padding: 4px 12px;
    color: #9a78cc;
    font-weight: 500;
  }

  .uptime-label { color: #5a4d78; }

  .grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(165px, 1fr));
    gap: 14px;
    margin-bottom: 16px;
  }

  .card {
    background: rgba(255,255,255,0.045);
    border: 1px solid rgba(180,140,255,0.13);
    border-radius: 16px;
    padding: 20px 16px;
    text-align: center;
    backdrop-filter: blur(14px);
    -webkit-backdrop-filter: blur(14px);
    position: relative;
    overflow: hidden;
  }

  .card::before {
    content: '';
    position: absolute;
    inset: 0;
    border-radius: 16px;
    background: linear-gradient(145deg, rgba(255,255,255,0.04) 0%, transparent 60%);
    pointer-events: none;
  }

  .card-label {
    font-size: 0.68em;
    color: #6a5a88;
    text-transform: uppercase;
    letter-spacing: 0.1em;
    margin-bottom: 8px;
  }

  .card-value {
    font-size: 2.1em;
    font-weight: 700;
    line-height: 1;
    margin-bottom: 6px;
  }

  .card-value small {
    font-size: 0.42em;
    font-weight: 400;
    opacity: 0.8;
  }

  .card-range { font-size: 0.64em; color: #3d3058; }

  .ok      { color: #4caf50; }
  .warn    { color: #ff9800; }
  .alert   { color: #f44336; }
  .neutral { color: #9b80cc; }

  .actuators {
    display: flex;
    flex-wrap: wrap;
    justify-content: center;
    gap: 10px;
    margin-bottom: 18px;
  }

  .act {
    padding: 7px 20px;
    border-radius: 24px;
    font-size: 0.73em;
    font-weight: 700;
    letter-spacing: 0.07em;
    border: 1px solid;
    backdrop-filter: blur(10px);
    -webkit-backdrop-filter: blur(10px);
    transition: background 0.3s, border-color 0.3s, color 0.3s;
  }

  .act.on {
    background: rgba(76,175,80,0.14);
    border-color: rgba(76,175,80,0.45);
    color: #4caf50;
  }

  .act.off {
    background: rgba(255,255,255,0.025);
    border-color: rgba(255,255,255,0.07);
    color: #3a2e55;
  }

  .log-heading {
    text-align: center;
    font-size: 0.72em;
    color: #6a5a88;
    text-transform: uppercase;
    letter-spacing: 0.1em;
    margin-bottom: 10px;
  }

  .log-wrap { overflow-x: auto; margin-bottom: 18px; }

  .log-table {
    width: 100%;
    border-collapse: collapse;
    font-size: 0.72em;
  }

  .log-table th {
    background: rgba(255,255,255,0.04);
    color: #5a4d78;
    text-transform: uppercase;
    letter-spacing: 0.08em;
    font-size: 0.85em;
    font-weight: 600;
    padding: 8px 10px;
    text-align: left;
    border-bottom: 1px solid rgba(180,140,255,0.1);
  }

  .log-table td {
    padding: 7px 10px;
    border-bottom: 1px solid rgba(255,255,255,0.04);
    color: #8878aa;
  }

  .log-table tr:hover td { background: rgba(255,255,255,0.03); }

  .log-on-fan  { color: #f44336; }
  .log-on-pump { color: #ff9800; }
  .log-on-grow { color: #4caf50; }
  .log-off     { color: #2e2548; }

  .footer {
    text-align: center;
    font-size: 0.69em;
    color: #3d3058;
    letter-spacing: 0.03em;
  }

  .footer span { color: #5a4d78; }
</style>
</head>
<body>
<div class="wrap">

  <div class="topbar">
    <div class="title">Greenhouse Monitor</div>
    <div class="topbar-right">
      <div class="live-pill">
        <div class="live-dot" id="live-dot"></div>
        Live
      </div>
      <div class="mode-badge" id="mode">--</div>
      <div class="uptime-label" id="uptime-top">--</div>
    </div>
  </div>

  <div class="grid">
    <div class="card">
      <div class="card-label">Temperature</div>
      <div class="card-value neutral" id="temp">--</div>
      <div class="card-range" id="temp-range"></div>
    </div>
    <div class="card">
      <div class="card-label">Humidity</div>
      <div class="card-value neutral" id="hum">--</div>
      <div class="card-range" id="hum-range"></div>
    </div>
    <div class="card">
      <div class="card-label">Soil Moisture</div>
      <div class="card-value neutral" id="soil">--</div>
      <div class="card-range">raw ADC</div>
    </div>
    <div class="card">
      <div class="card-label">Light Level</div>
      <div class="card-value neutral" id="light">--</div>
      <div class="card-range">raw ADC</div>
    </div>
  </div>

  <div class="actuators">
    <div class="act off" id="act-fan">FAN</div>
    <div class="act off" id="act-pump">PUMP</div>
    <div class="act off" id="act-light">GROW LIGHT</div>
    <div class="act off" id="act-ok">SYSTEM OK</div>
  </div>

  <div class="log-heading">Recent log entries</div>
  <div class="log-wrap">
    <table class="log-table">
      <thead>
        <tr>
          <th>Time</th><th>Temp</th><th>Hum</th><th>Soil</th><th>Light</th><th>Fan</th><th>Pump</th><th>Grow</th>
        </tr>
      </thead>
      <tbody id="log-body">
        <tr><td colspan="8" style="text-align:center;color:#3a2e55;">Loading&#8230;</td></tr>
      </tbody>
    </table>
  </div>

  <div class="footer">
    Log entries: <span id="log-count">0</span>
    &nbsp;&middot;&nbsp;
    SD: <span id="sd-status">--</span>
    &nbsp;&middot;&nbsp;
    Uptime: <span id="uptime">--</span>
  </div>

</div>

<script>
  function formatUptime(ms) {
    var s = Math.floor(ms / 1000);
    var h = Math.floor(s / 3600); s %= 3600;
    var m = Math.floor(s / 60);   s %= 60;
    return h + 'h ' + m + 'm ' + s + 's';
  }

  function formatLogTime(ms) {
    var s = Math.floor(ms / 1000);
    var h = Math.floor(s / 3600); s %= 3600;
    var m = Math.floor(s / 60);   s %= 60;
    return (h<10?'0':'')+h+':'+(m<10?'0':'')+m+':'+(s<10?'0':'')+s;
  }

  function setAct(id, on) {
    document.getElementById(id).className = 'act ' + (on ? 'on' : 'off');
  }

  function colorClass(val, lo, hi) {
    if (val > hi) return 'alert';
    if (val < lo) return 'warn';
    return 'ok';
  }

  function update() {
    fetch('/api/data')
      .then(function(r) { return r.json(); })
      .then(function(d) {
        var te = document.getElementById('temp');
        te.innerHTML = d.temp.toFixed(1) + '<small>&deg;C</small>';
        te.className = 'card-value ' + colorClass(d.temp, d.tlo, d.thi);
        document.getElementById('temp-range').textContent =
          d.tlo.toFixed(1) + ' \u2013 ' + d.thi.toFixed(1) + ' C';

        var he = document.getElementById('hum');
        he.innerHTML = d.hum.toFixed(1) + '<small>%</small>';
        he.className = 'card-value ' + colorClass(d.hum, d.hlo, d.hhi);
        document.getElementById('hum-range').textContent =
          d.hlo.toFixed(1) + ' \u2013 ' + d.hhi.toFixed(1) + ' %';

        document.getElementById('soil').textContent  = d.soil;
        document.getElementById('light').textContent = d.light;
        document.getElementById('mode').textContent  = d.mode;

        var up = formatUptime(d.uptime);
        document.getElementById('uptime').textContent     = up;
        document.getElementById('uptime-top').textContent = up;

        document.getElementById('log-count').textContent = d.logs;
        document.getElementById('sd-status').textContent =
          d.sd ? (d.sdsize + ' bytes') : 'N/A';

        setAct('act-fan',   d.fan);
        setAct('act-pump',  d.pump);
        setAct('act-light', d.glight);
        setAct('act-ok',    d.ok);

        document.getElementById('live-dot').style.background = '#8855ff';
      })
      .catch(function() {
        document.getElementById('live-dot').style.background = '#f44336';
      });
  }

  function updateLogs() {
    fetch('/api/logs')
      .then(function(r) { return r.json(); })
      .then(function(entries) {
        var tbody = document.getElementById('log-body');
        if (!entries.length) {
          tbody.innerHTML = '<tr><td colspan="8" style="text-align:center;color:#3a2e55;">No entries yet</td></tr>';
          return;
        }
        var html = '';
        for (var i = entries.length - 1; i >= 0; i--) {
          var e = entries[i];
          html += '<tr>';
          html += '<td>' + formatLogTime(e.t) + '</td>';
          html += '<td>' + e.tc.toFixed(1) + '&deg;C</td>';
          html += '<td>' + e.h.toFixed(1) + '%</td>';
          html += '<td>' + e.s + '</td>';
          html += '<td>' + e.l + '</td>';
          html += '<td class="' + (e.f ? 'log-on-fan'  : 'log-off') + '">' + (e.f ? 'ON' : 'off') + '</td>';
          html += '<td class="' + (e.p ? 'log-on-pump' : 'log-off') + '">' + (e.p ? 'ON' : 'off') + '</td>';
          html += '<td class="' + (e.g ? 'log-on-grow' : 'log-off') + '">' + (e.g ? 'ON' : 'off') + '</td>';
          html += '</tr>';
        }
        tbody.innerHTML = html;
      })
      .catch(function() {});
  }

  setInterval(update, 2000);
  setInterval(updateLogs, 10000);
  update();
  updateLogs();
</script>
</body>
</html>
)rawhtml";
        _server.send(200, "text/html", html);
    }

    void serveData() {
        String j = "{";
        j += "\"temp\":"   + String(_snap.temperature, 2);
        j += ",\"hum\":"   + String(_snap.humidity, 2);
        j += ",\"soil\":"  + String(_snap.soilMoisture);
        j += ",\"light\":" + String(_snap.lightLevel);
        j += ",\"fan\":"   + String(_snap.fanOn      ? "true" : "false");
        j += ",\"pump\":"  + String(_snap.pumpOn     ? "true" : "false");
        j += ",\"glight\":"+ String(_snap.growLightOn? "true" : "false");
        j += ",\"ok\":"    + String(_snap.systemOk   ? "true" : "false");
        j += ",\"mode\":\"" + String(_snap.mode) + "\"";
        j += ",\"thi\":"   + String(_snap.tempHighThresh, 1);
        j += ",\"tlo\":"   + String(_snap.tempLowThresh,  1);
        j += ",\"hhi\":"   + String(_snap.humHighThresh,  1);
        j += ",\"hlo\":"   + String(_snap.humLowThresh,   1);
        j += ",\"logs\":"  + String(_snap.logEntries);
        j += ",\"uptime\":"+ String(_snap.uptimeMs);
        j += ",\"sd\":"    + String(_snap.sdAvailable ? "true" : "false");
        j += ",\"sdsize\":"+ String(_snap.sdFileSize);
        j += "}";
        _server.send(200, "application/json", j);
    }

    void serveLogs() {
        if (!_logger || _logger->getCount() == 0) {
            _server.send(200, "application/json", "[]");
            return;
        }

        size_t total = _logger->getCount();
        size_t from  = (total > 20) ? total - 20 : 0;

        String j = "[";
        for (size_t i = from; i < total; i++) {
            const DataPoint& dp = _logger->getEntry(i);
            if (i > from) j += ",";
            j += "{\"t\":"  + String(dp.timestamp);
            j += ",\"tc\":" + String(dp.temperature, 1);
            j += ",\"h\":"  + String(dp.humidity, 1);
            j += ",\"s\":"  + String(dp.soilMoisture);
            j += ",\"l\":"  + String(dp.lightLevel);
            j += ",\"f\":"  + String(dp.fanOn      ? "true" : "false");
            j += ",\"p\":"  + String(dp.pumpOn     ? "true" : "false");
            j += ",\"g\":"  + String(dp.growLightOn? "true" : "false");
            j += "}";
        }
        j += "]";
        _server.send(200, "application/json", j);
    }

    void serve404() {
        _server.send(404, "text/plain", "Not found");
    }
};

#endif // WEB_DASHBOARD_H
