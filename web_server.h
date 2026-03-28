#pragma once
#include <WebServer.h>
#include <DNSServer.h>
#include <ArduinoJson.h>

// Depends on globals from epd_app.ino:
//   events[], eventCount, _jokeSetup, _jokeDelivery,
//   g_refreshRequested, g_lastRefreshMs
// Depends on: cfg (storage.h), display (for setRotation on invert),
//             saveRotation (storage.h)

// ── Internal instances ────────────────────────────────────────────────────────
WebServer _webServer(80);
DNSServer _dnsServer;

// ── HTML pages (stored in flash) ──────────────────────────────────────────────

static const char CONFIG_HTML[] =
  "<!DOCTYPE html><html><head>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>Calendar Setup</title><style>"
  "body{font-family:sans-serif;max-width:420px;margin:40px auto;padding:0 16px}"
  "label{font-size:13px;color:#555;display:block;margin-top:10px}"
  "input{width:100%;padding:8px;margin-top:4px;box-sizing:border-box;"
         "font-size:16px;border:1px solid #ccc;border-radius:4px}"
  ".btn{margin-top:20px;width:100%;padding:12px;background:#08f;color:#fff;"
        "border:none;font-size:16px;cursor:pointer;border-radius:4px}"
  "</style></head><body>"
  "<h2>Calendar Setup</h2>"
  "<form method='POST' action='/config'>"
  "<label>WiFi SSID</label>"
  "<input name='ssid' type='text' autocomplete='off' value='%SSID%'>"
  "<label>WiFi Password</label>"
  "<input name='pass' type='password' autocomplete='off'>"
  "<label>Events Server URL</label>"
  "<input name='url' type='url' value='%URL%'>"
  "<button class='btn'>Save &amp; Connect</button>"
  "</form></body></html>";

static const char DASHBOARD_HTML[] =
  "<!DOCTYPE html><html><head>"
  "<meta name='viewport' content='width=device-width,initial-scale=1'>"
  "<title>ESP Calendar</title><style>"
  "body{font-family:sans-serif;max-width:520px;margin:20px auto;padding:0 16px}"
  ".row{display:flex;gap:8px;flex-wrap:wrap;margin:14px 0}"
  ".btn{padding:10px 16px;font-size:14px;cursor:pointer;border:none;"
        "border-radius:4px;background:#eee;color:#333}"
  ".btn.p{background:#08f;color:#fff}"
  "#st{font-size:13px;color:#888;margin:0 0 12px}"
  "pre{background:#f5f5f5;padding:10px;border-radius:4px;font-size:12px;"
       "white-space:pre-wrap;overflow:auto}"
  "</style></head><body>"
  "<h2>ESP Calendar</h2>"
  "<p id='st'>Loading...</p>"
  "<div class='row'>"
  "<button class='btn p' onclick='act(\"/refresh\")'>Refresh Now</button>"
  "<button class='btn' onclick='act(\"/invert\")'>Invert Orientation</button>"
  "<button class='btn' onclick='location=\"/config\"'>WiFi Config</button>"
  "</div>"
  "<h3>This Week</h3><pre id='ev'>...</pre>"
  "<h3>Joke</h3><pre id='jk'>...</pre>"
  "<script>"
  "function act(u){fetch(u,{method:'POST'}).then(()=>setTimeout(load,600))}"
  "function load(){"
  " fetch('/status').then(r=>r.json()).then(d=>{"
  "  const ago=Math.floor((d.uptime-d.last_refresh)/1000);"
  "  document.getElementById('st').textContent="
  "   'IP: '+d.ip+' \u00b7 '+d.ssid+' \u00b7 uptime '+Math.floor(d.uptime/60000)+"
  "   'm \u00b7 refreshed '+(ago<60?ago+'s':Math.floor(ago/60)+'m')+' ago';"
  " }).catch(()=>{});"
  " fetch('/events').then(r=>r.json()).then(d=>{"
  "  document.getElementById('ev').textContent="
  "   d.length?d.map(e=>e.start.slice(0,16)+' '+e.subject).join('\\n'):'(none)';"
  " }).catch(()=>{});"
  " fetch('/joke').then(r=>r.json()).then(d=>{"
  "  document.getElementById('jk').textContent="
  "   d.setup+(d.delivery?'\\n\u2014 '+d.delivery:'');"
  " }).catch(()=>{});"
  "}load();"
  "</script></body></html>";

// ── Internal handlers ─────────────────────────────────────────────────────────

void _serveConfigForm() {
  String page(CONFIG_HTML);
  page.replace("%SSID%", cfg.wifi_ssid);
  page.replace("%URL%",  cfg.events_url);
  _webServer.send(200, "text/html", page);
}

void _handleConfigPost() {
  String ssid = _webServer.arg("ssid");
  String pass = _webServer.arg("pass");
  String url  = _webServer.arg("url");
  if (ssid.isEmpty()) { _webServer.send(400, "text/plain", "SSID required"); return; }
  if (url.isEmpty())  url = cfg.events_url;
  saveWiFiConfig(ssid.c_str(), pass.c_str(), url.c_str());
  _webServer.send(200, "text/html",
    "<html><body><p>Saved. Restarting in 2 seconds...</p></body></html>");
  delay(2000);
  ESP.restart();
}

void _handleDashboard() {
  _webServer.send(200, "text/html", DASHBOARD_HTML);
}

void _handleRefresh() {
  g_refreshRequested = true;
  _webServer.sendHeader("Location", "/");
  _webServer.send(303);
}

void _handleInvert() {
  cfg.rotation = (cfg.rotation == 1) ? 0 : 1;
  saveRotation(cfg.rotation);
  display.setRotation(cfg.rotation);
  g_refreshRequested = true;
  _webServer.sendHeader("Location", "/");
  _webServer.send(303);
}

void _handleEvents() {
  DynamicJsonDocument doc(4096);
  JsonArray arr = doc.to<JsonArray>();
  for (int i = 0; i < eventCount; i++) {
    JsonObject obj = arr.createNestedObject();
    obj["subject"] = events[i].subject;
    char buf[18];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
             events[i].startYear, events[i].startMonth, events[i].startDay,
             events[i].startHour, events[i].startMin);
    obj["start"] = buf;
  }
  String out;
  serializeJson(doc, out);
  _webServer.send(200, "application/json", out);
}

void _handleJoke() {
  StaticJsonDocument<512> doc;
  doc["setup"]    = _jokeSetup;
  doc["delivery"] = _jokeDelivery;
  String out;
  serializeJson(doc, out);
  _webServer.send(200, "application/json", out);
}

void _handleStatus() {
  StaticJsonDocument<256> doc;
  doc["ip"]           = WiFi.localIP().toString();
  doc["ssid"]         = cfg.wifi_ssid;
  doc["uptime"]       = (uint32_t)millis();
  doc["last_refresh"] = (uint32_t)g_lastRefreshMs;
  String out;
  serializeJson(doc, out);
  _webServer.send(200, "application/json", out);
}

// ── Public API ────────────────────────────────────────────────────────────────

// Blocking AP config portal — never returns (calls ESP.restart() on save)
void startAPMode() {
  Serial.println("Starting AP mode: 'ESP AP'");
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID);
  Serial.printf("AP IP: %s\n", WiFi.softAPIP().toString().c_str());

  _dnsServer.start(53, "*", WiFi.softAPIP());

  _webServer.on("/",       HTTP_GET,  _serveConfigForm);
  _webServer.on("/config", HTTP_GET,  _serveConfigForm);
  _webServer.on("/config", HTTP_POST, _handleConfigPost);
  _webServer.onNotFound(_serveConfigForm);   // captive portal probe redirect
  _webServer.begin();

  Serial.println("AP portal running — connect to 'ESP AP', open 192.168.4.1");
  while (true) {
    _dnsServer.processNextRequest();
    _webServer.handleClient();
    yield();
  }
}

// Register dashboard routes and start the web server (STA mode)
void startWebServer() {
  _webServer.on("/",        HTTP_GET,  _handleDashboard);
  _webServer.on("/refresh", HTTP_POST, _handleRefresh);
  _webServer.on("/invert",  HTTP_POST, _handleInvert);
  _webServer.on("/events",  HTTP_GET,  _handleEvents);
  _webServer.on("/joke",    HTTP_GET,  _handleJoke);
  _webServer.on("/status",  HTTP_GET,  _handleStatus);
  _webServer.on("/config",  HTTP_GET,  _serveConfigForm);
  _webServer.on("/config",  HTTP_POST, _handleConfigPost);
  _webServer.begin();
  Serial.println("Web server started.");
}

// Call every loop() iteration
void handleClient() {
  _webServer.handleClient();
}
