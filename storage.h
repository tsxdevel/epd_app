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
  char     transit_stop_id[24];    // DB stop ID, e.g. "8000080"
  char     transit_stop_name[64];  // human-readable stop label
  uint16_t refresh_min;            // display refresh interval in minutes
  uint8_t  cycle_enabled;          // 0=fixed mode, 1=cycle through screens
  uint8_t  cycle_mask;             // bitmask of modes to cycle (bit N = MODE_N)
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
  prefs.getString("trid",  cfg.transit_stop_id,   sizeof(cfg.transit_stop_id));
  prefs.getString("trname",cfg.transit_stop_name, sizeof(cfg.transit_stop_name));
  // No default events URL — user must configure one via the web portal
  cfg.rotation      = prefs.getUChar( "rot",    1);
  cfg.display_mode  = prefs.getUChar( "mode",   MODE_SUMMARY);
  cfg.refresh_min   = prefs.getUShort("refmin", 30);
  cfg.cycle_enabled = prefs.getUChar( "cycle",  0);
  cfg.cycle_mask    = prefs.getUChar( "cycmask",0);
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

void saveTransitStop(const char* id, const char* name) {
  Preferences prefs;
  prefs.begin("epdcal", false);
  prefs.putString("trid",   id);
  prefs.putString("trname", name);
  prefs.end();
  strncpy(cfg.transit_stop_id,   id,   sizeof(cfg.transit_stop_id)   - 1);
  strncpy(cfg.transit_stop_name, name, sizeof(cfg.transit_stop_name) - 1);
}

void saveAppConfig(uint16_t refresh_min, uint8_t cycle_enabled, uint8_t cycle_mask) {
  Preferences prefs;
  prefs.begin("epdcal", false);
  prefs.putUShort("refmin",  refresh_min);
  prefs.putUChar( "cycle",   cycle_enabled);
  prefs.putUChar( "cycmask", cycle_mask);
  prefs.end();
  cfg.refresh_min   = refresh_min;
  cfg.cycle_enabled = cycle_enabled;
  cfg.cycle_mask    = cycle_mask;
}

bool hasCredentials() {
  return cfg.wifi_ssid[0] != '\0';
}
