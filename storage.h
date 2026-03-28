#pragma once
#include <Preferences.h>

// ── Runtime config (populated from NVS by initNVS()) ─────────────────────────
struct AppConfig {
  char    wifi_ssid[64];
  char    wifi_pass[64];
  char    events_url[128];
  uint8_t rotation;          // 0 or 1
};

AppConfig cfg;

// ── NVS helpers ───────────────────────────────────────────────────────────────

void initNVS() {
  Preferences prefs;
  prefs.begin("epdcal", /*readOnly=*/true);
  prefs.getString("ssid", cfg.wifi_ssid,  sizeof(cfg.wifi_ssid));
  prefs.getString("pass", cfg.wifi_pass,  sizeof(cfg.wifi_pass));
  prefs.getString("url",  cfg.events_url, sizeof(cfg.events_url));
  if (cfg.events_url[0] == '\0')
    strncpy(cfg.events_url, "http://192.168.0.10:5000/events.json",
            sizeof(cfg.events_url) - 1);
  cfg.rotation = prefs.getUChar("rot", 1);
  prefs.end();
  Serial.printf("NVS: ssid='%s' url='%s' rot=%d\n",
                cfg.wifi_ssid, cfg.events_url, cfg.rotation);
}

void saveWiFiConfig(const char* ssid, const char* pass, const char* url) {
  Preferences prefs;
  prefs.begin("epdcal", /*readOnly=*/false);
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  prefs.putString("url",  url);
  prefs.end();
  strncpy(cfg.wifi_ssid,  ssid, sizeof(cfg.wifi_ssid)  - 1);
  strncpy(cfg.wifi_pass,  pass, sizeof(cfg.wifi_pass)  - 1);
  strncpy(cfg.events_url, url,  sizeof(cfg.events_url) - 1);
}

void saveRotation(uint8_t rot) {
  Preferences prefs;
  prefs.begin("epdcal", /*readOnly=*/false);
  prefs.putUChar("rot", rot);
  prefs.end();
  cfg.rotation = rot;
}

bool hasCredentials() {
  return cfg.wifi_ssid[0] != '\0';
}
