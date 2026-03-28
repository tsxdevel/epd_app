#pragma once
#include <Preferences.h>

// ── Runtime config (populated from NVS by initNVS()) ─────────────────────────
struct AppConfig {
  char    wifi_ssid[64];
  char    wifi_pass[64];
  char    events_url[128];
  uint8_t rotation;        // 1=normal landscape, 3=flipped 180°
  uint8_t display_mode;    // MODE_SUMMARY/JOKE/WEATHER/PHOTO (see config.h)
  char    weather_loc[64]; // city name for weather mode
};

AppConfig cfg;

// ── NVS helpers ───────────────────────────────────────────────────────────────

void initNVS() {
  Preferences prefs;
  prefs.begin("epdcal", /*readOnly=*/true);
  prefs.getString("ssid",  cfg.wifi_ssid,   sizeof(cfg.wifi_ssid));
  prefs.getString("pass",  cfg.wifi_pass,   sizeof(cfg.wifi_pass));
  prefs.getString("url",   cfg.events_url,  sizeof(cfg.events_url));
  prefs.getString("wxloc", cfg.weather_loc, sizeof(cfg.weather_loc));
  if (cfg.events_url[0] == '\0')
    strncpy(cfg.events_url, "http://192.168.0.10:5000/events.json",
            sizeof(cfg.events_url) - 1);
  cfg.rotation     = prefs.getUChar("rot",  1);
  cfg.display_mode = prefs.getUChar("mode", MODE_SUMMARY);
  prefs.end();
  Serial.printf("NVS: ssid='%s' mode=%d rot=%d wxloc='%s'\n",
                cfg.wifi_ssid, cfg.display_mode, cfg.rotation, cfg.weather_loc);
}

void saveWiFiConfig(const char* ssid, const char* pass, const char* url) {
  Preferences prefs;
  prefs.begin("epdcal", false);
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
  prefs.begin("epdcal", false);
  prefs.putUChar("rot", rot);
  prefs.end();
  cfg.rotation = rot;
}

void saveDisplayMode(uint8_t mode) {
  Preferences prefs;
  prefs.begin("epdcal", false);
  prefs.putUChar("mode", mode);
  prefs.end();
  cfg.display_mode = mode;
}

void saveWeatherLocation(const char* loc) {
  Preferences prefs;
  prefs.begin("epdcal", false);
  prefs.putString("wxloc", loc);
  prefs.end();
  strncpy(cfg.weather_loc, loc, sizeof(cfg.weather_loc) - 1);
}

bool hasCredentials() {
  return cfg.wifi_ssid[0] != '\0';
}
