#pragma once

// ── Screen ───────────────────────────────────────────────────────────────────
#define SCREEN_WIDTH  296
#define SCREEN_HEIGHT 128

// ── Pins ─────────────────────────────────────────────────────────────────────
static const uint8_t EPD_BUSY = 2;
static const uint8_t EPD_CS   = 8;
static const uint8_t EPD_RST  = 4;
static const uint8_t EPD_DC   = 3;
static const uint8_t EPD_SCK  = 5;
static const uint8_t EPD_MISO = (uint8_t)-1;
static const uint8_t EPD_MOSI = 7;

// ── Layout ───────────────────────────────────────────────────────────────────
#define LEFT_PANEL_W  72    // date block width
#define DIVIDER_X     72
#define RIGHT_X       75    // right panel start x
#define RIGHT_W       221   // SCREEN_WIDTH - RIGHT_X

// ── URLs (WiFi credentials and events URL are stored in NVS — see storage.h) ─
// Single-type joke: JSON response has {"joke":"..."} field
// Two-part joke: JSON response has {"setup":"..."} and {"delivery":"..."}field
#define JOKE_URL  "https://v2.jokeapi.dev/joke/Any"

// ── NTP ──────────────────────────────────────────────────────────────────────
#define NTP_SERVER  "pool.ntp.org"
#define TZ_INFO     "CET-1CEST,M3.5.0,M10.5.0/3"  // Germany, auto DST

// ── Refresh interval (replaces deep sleep) ───────────────────────────────────
#define REFRESH_INTERVAL_MS  (30UL * 60UL * 1000UL)

// ── AP config portal ─────────────────────────────────────────────────────────
#define AP_SSID           "ESP AP"   // open AP, no password
#define MDNS_NAME         "esp"      // device reachable at esp.local
#define CONFIG_BUTTON_PIN 9          // GPIO9 = BOOT button on ESP32-C3 Supermini

// ── Display modes ─────────────────────────────────────────────────────────────
#define MODE_SUMMARY   0   // auto: calendar on weekdays, joke on weekends/no events
#define MODE_JOKE      1   // always show joke
#define MODE_WEATHER   2   // always show weather
#define MODE_PHOTO     3   // always show uploaded photo
#define MODE_CALENDAR  4   // always show calendar
#define MODE_TRANSIT   5   // Deutsche Bahn departure board

// ── Photo frame ───────────────────────────────────────────────────────────────
// Right-pane dimensions; 2 bits/pixel → 221×128/4 = 7072 bytes
#define PHOTO_W     221
#define PHOTO_H     128
#define PHOTO_BYTES 7072
#define PHOTO_FILE  "/photo.bin"
