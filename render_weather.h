#pragma once

// Depends on globals: display, u8g2Fonts (epd_app.ino)
// Depends on: cfg (storage.h), drawString (display_utils.h)
// Depends on: SCREEN_HEIGHT, DIVIDER_X, RIGHT_X (config.h)

struct WeatherData {
  char city[64];
  int  tempC;
  int  minC;
  int  maxC;
  char desc[48];
  int  humidity;
  int  windKmph;
  bool valid;
};

static WeatherData _wx;
static struct tm   _wxTime;

// Minimal URL encoding (spaces → +, others → %XX)
static void _urlEncode(const char* src, char* dst, int dstLen) {
  int j = 0;
  for (int i = 0; src[i] && j < dstLen - 4; i++) {
    char c = src[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.') {
      dst[j++] = c;
    } else if (c == ' ') {
      dst[j++] = '+';
    } else {
      j += snprintf(&dst[j], 4, "%%%02X", (unsigned char)c);
    }
  }
  dst[j] = '\0';
}

bool fetchWeather() {
  if (WiFi.status() != WL_CONNECTED || cfg.weather_loc[0] == '\0') return false;

  char encoded[96];
  _urlEncode(cfg.weather_loc, encoded, sizeof(encoded));
  char url[160];
  snprintf(url, sizeof(url), "https://wttr.in/%s?format=j1", encoded);

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.begin(client, url);
  int code = http.GET();
  if (code <= 0) { http.end(); return false; }

  // wttr.in JSON is large — filter to only what we need
  StaticJsonDocument<192> filter;
  filter["current_condition"][0]["temp_C"]                  = true;
  filter["current_condition"][0]["weatherDesc"][0]["value"] = true;
  filter["current_condition"][0]["humidity"]                = true;
  filter["current_condition"][0]["windspeedKmph"]           = true;
  filter["weather"][0]["mintempC"]                          = true;
  filter["weather"][0]["maxtempC"]                          = true;

  DynamicJsonDocument doc(1536);
  DeserializationError err = deserializeJson(doc, http.getStream(),
                                             DeserializationOption::Filter(filter));
  http.end();
  if (err) { Serial.printf("Weather JSON error: %s\n", err.c_str()); return false; }

  JsonObject cur = doc["current_condition"][0];
  JsonObject day = doc["weather"][0];

  _wx.tempC    = atoi(cur["temp_C"]        | "0");
  _wx.minC     = atoi(day["mintempC"]      | "0");
  _wx.maxC     = atoi(day["maxtempC"]      | "0");
  _wx.humidity = atoi(cur["humidity"]      | "0");
  _wx.windKmph = atoi(cur["windspeedKmph"] | "0");
  strncpy(_wx.city, cfg.weather_loc,                          sizeof(_wx.city) - 1);
  strncpy(_wx.desc, cur["weatherDesc"][0]["value"] | "---",   sizeof(_wx.desc) - 1);
  _wx.valid = true;
  Serial.printf("Weather: %s %d°C %s\n", _wx.city, _wx.tempC, _wx.desc);
  return true;
}

void renderWeatherContent() {
  const char* dayNames[]   = {"Sunday","Monday","Tuesday","Wednesday",
                               "Thursday","Friday","Saturday"};
  const char* monthNames[] = {"January","February","March","April","May","June",
                               "July","August","September","October","November","December"};

  struct tm* now = &_wxTime;
  int d = now->tm_mday, m = now->tm_mon + 1, y = now->tm_year + 1900;

  display.fillScreen(GxEPD_WHITE);

  // ── Left panel ────────────────────────────────────────────────────────────
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(4, 12, dayNames[now->tm_wday], GxEPD_RED);
  u8g2Fonts.setFont(u8g2_font_helvB24_tf);
  char db[3]; sprintf(db, "%02d", d);
  drawString(4, 62, db, GxEPD_BLACK);
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(4, 76, monthNames[m - 1], GxEPD_BLACK);
  char yb[8]; snprintf(yb, sizeof(yb), "%d", y);
  drawString(4, 86, yb, GxEPD_BLACK);
  char tb[8]; snprintf(tb, sizeof(tb), "%02d:%02d", now->tm_hour, now->tm_min);
  drawString(4, SCREEN_HEIGHT - 4, tb, GxEPD_RED);

  // ── Divider ───────────────────────────────────────────────────────────────
  display.drawLine(DIVIDER_X, 0, DIVIDER_X, SCREEN_HEIGHT, GxEPD_BLACK);

  // ── Right panel: weather ──────────────────────────────────────────────────
  const int rx = RIGHT_X + 4;

  if (!_wx.valid) {
    u8g2Fonts.setFont(u8g2_font_helvB10_tf);
    drawString(rx, 40, "Weather unavailable", GxEPD_RED);
    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    drawString(rx, 56, "Set location in web UI", GxEPD_BLACK);
    return;
  }

  // City
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(rx, 12, _wx.city, GxEPD_RED);

  // Temperature (large)
  char tempBuf[12];
  snprintf(tempBuf, sizeof(tempBuf), "%d\xc2\xb0""C", _wx.tempC);
  u8g2Fonts.setFont(u8g2_font_helvB24_tf);
  drawString(rx, 56, tempBuf, GxEPD_BLACK);

  // Description
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  char descBuf[30];
  strncpy(descBuf, _wx.desc, sizeof(descBuf) - 1);
  descBuf[sizeof(descBuf) - 1] = '\0';
  drawString(rx, 70, descBuf, GxEPD_BLACK);

  // Lo / Hi
  char range[32];
  snprintf(range, sizeof(range), "Lo %d\xc2\xb0  Hi %d\xc2\xb0", _wx.minC, _wx.maxC);
  drawString(rx, 84, range, GxEPD_BLACK);

  // Wind / Humidity
  char extra[40];
  snprintf(extra, sizeof(extra), "Wind %d km/h  Hum %d%%", _wx.windKmph, _wx.humidity);
  drawString(rx, 98, extra, GxEPD_BLACK);
}

void drawWeather(struct tm* now) {
  _wx.valid = false;
  fetchWeather();
  _wxTime = *now;

  display.setFullWindow();
  display.firstPage();
  do { renderWeatherContent(); } while (display.nextPage());
  display.hibernate();
}
