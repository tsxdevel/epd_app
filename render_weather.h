#pragma once

// Depends on globals: display, u8g2Fonts (epd_app.ino)
// Depends on: cfg (storage.h), drawString (display_utils.h)
// Depends on: SCREEN_HEIGHT, SCREEN_WIDTH, DIVIDER_X, RIGHT_X (config.h)

struct ForecastDay {
  char date[12];  // "YYYY-MM-DD"
  char desc[32];  // noon condition description
  int  minC;
  int  maxC;
};

struct WeatherData {
  char city[64];
  int  tempC;
  char desc[48];
  int  humidity;
  int  windKmph;
  ForecastDay days[5];
  int  numDays;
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

// ── Shared left-pane renderer ─────────────────────────────────────────────────
// Called by all render modes so current weather always appears on the left.
// Layout (72px wide, 128px tall):
//   y=10  day name    — small, red
//   y=40  day number  — large (24pt), prominent
//   y=54  month name  — small
//   y=64  year        — small
//   y=88  temperature — 18pt (~75% of date)
//   y=102 description — small
//   y=112 wind/hum    — small
//   y=124 time        — small, red
void drawWeatherLeftPane(struct tm* now) {
  const char* dayNames[]   = {"Sunday","Monday","Tuesday","Wednesday",
                               "Thursday","Friday","Saturday"};
  const char* monthNames[] = {"January","February","March","April","May","June",
                               "July","August","September","October","November","December"};
  const int lx = 4;
  int d = now->tm_mday, m = now->tm_mon + 1, y = now->tm_year + 1900;

  // Day name — small, red, top
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(lx, 10, dayNames[now->tm_wday], GxEPD_RED);

  // Day number — prominent (24pt)
  char dayBuf[3];
  snprintf(dayBuf, sizeof(dayBuf), "%d", d);
  u8g2Fonts.setFont(u8g2_font_helvB24_tf);
  drawString(lx, 40, dayBuf, GxEPD_BLACK);

  // Month and year — small, under the date
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(lx, 54, monthNames[m - 1], GxEPD_BLACK);
  char yearBuf[8];
  snprintf(yearBuf, sizeof(yearBuf), "%d", y);
  drawString(lx, 64, yearBuf, GxEPD_BLACK);

  // Temperature — 18pt (~75% of 24pt date)
  if (_wx.valid) {
    char tempBuf[12];
    snprintf(tempBuf, sizeof(tempBuf), "%d\xc2\xb0""C", _wx.tempC);
    u8g2Fonts.setFont(u8g2_font_helvB18_tf);
    drawString(lx, 98, tempBuf, GxEPD_BLACK);

    // Condition description — trim to fit left pane by pixel width
    // u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    // char descBuf[49];
    // strncpy(descBuf, _wx.desc, 48);
    // descBuf[48] = '\0';
    // int descMaxW = DIVIDER_X - lx - 2;  // 66px usable
    // int dlen = strlen(descBuf);
    // while (dlen > 0 && (int)u8g2Fonts.getUTF8Width(descBuf) > descMaxW)
    //   descBuf[--dlen] = '\0';
    // drawString(lx, 102, descBuf, GxEPD_BLACK);

    // Wind & humidity compact: "W12 H75%"
    char statBuf[14];
    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    snprintf(statBuf, sizeof(statBuf), "W%d H%d%%", _wx.windKmph, _wx.humidity);
    drawString(lx, 112, statBuf, GxEPD_BLACK);
  } else {
    u8g2Fonts.setFont(u8g2_font_helvB18_tf);
    drawString(lx, 88, "---", GxEPD_BLACK);
  }

  // Time — small, red, bottom
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  char tb[8];
  snprintf(tb, sizeof(tb), "%02d:%02d", now->tm_hour, now->tm_min);
  drawString(lx, SCREEN_HEIGHT - 4, tb, GxEPD_RED);
}

// ─────────────────────────────────────────────────────────────────────────────

bool fetchWeather() {
  if (WiFi.status() != WL_CONNECTED || cfg.weather_loc[0] == '\0') return false;

  char encoded[96];
  _urlEncode(cfg.weather_loc, encoded, sizeof(encoded));
  char url[160];
  snprintf(url, sizeof(url), "https://wttr.in/%s?format=j1", encoded);

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setTimeout(10000);
  http.begin(client, url);
  int code = http.GET();
  if (code != 200) { Serial.printf("Weather HTTP %d\n", code); http.end(); return false; }

  String body = http.getString();
  http.end();
  Serial.printf("Weather body: %d bytes\n", body.length());
  if (body.length() < 100) return false;

  StaticJsonDocument<512> filter;
  filter["current_condition"][0]["temp_C"]                        = true;
  filter["current_condition"][0]["weatherDesc"][0]["value"]       = true;
  filter["current_condition"][0]["humidity"]                      = true;
  filter["current_condition"][0]["windspeedKmph"]                 = true;
  filter["weather"][0]["date"]                                    = true;
  filter["weather"][0]["mintempC"]                                = true;
  filter["weather"][0]["maxtempC"]                                = true;
  // [0] acts as wildcard → all hourly entries pass, each filtered to weatherDesc only
  filter["weather"][0]["hourly"][0]["weatherDesc"][0]["value"]    = true;

  DynamicJsonDocument doc(3072);
  DeserializationError err = deserializeJson(doc, body, DeserializationOption::Filter(filter));
  if (err) { Serial.printf("Weather JSON error: %s\n", err.c_str()); return false; }

  JsonObject cur = doc["current_condition"][0];
  _wx.tempC    = atoi(cur["temp_C"]        | "0");
  _wx.humidity = atoi(cur["humidity"]      | "0");
  _wx.windKmph = atoi(cur["windspeedKmph"] | "0");
  strncpy(_wx.city, cfg.weather_loc,                        sizeof(_wx.city) - 1);
  strncpy(_wx.desc, cur["weatherDesc"][0]["value"] | "---", sizeof(_wx.desc) - 1);

  _wx.numDays = 0;
  JsonArray wxArr = doc["weather"];
  for (JsonObject day : wxArr) {
    if (_wx.numDays >= 5) break;
    const char* dateStr = day["date"] | "";
    if (strlen(dateStr) < 10) continue;
    ForecastDay& fd = _wx.days[_wx.numDays++];
    strncpy(fd.date, dateStr, sizeof(fd.date) - 1);
    fd.date[sizeof(fd.date) - 1] = '\0';
    fd.minC = atoi(day["mintempC"] | "0");
    fd.maxC = atoi(day["maxtempC"] | "0");
    // hourly[4] = noon entry for daily condition
    const char* cond = day["hourly"][4]["weatherDesc"][0]["value"] | "";
    strncpy(fd.desc, cond, sizeof(fd.desc) - 1);
    fd.desc[sizeof(fd.desc) - 1] = '\0';
  }

  _wx.valid = true;
  Serial.printf("Weather: %s %d°C, %d forecast days\n", _wx.city, _wx.tempC, _wx.numDays);
  return true;
}

void renderWeatherContent() {
  const char* dayAbbr[] = {"Mon","Tue","Wed","Thu","Fri","Sat","Sun"};
  const char* monAbbr[] = {"Jan","Feb","Mar","Apr","May","Jun",
                            "Jul","Aug","Sep","Oct","Nov","Dec"};

  struct tm* now = &_wxTime;
  display.fillScreen(GxEPD_WHITE);

  // ── Left panel: shared current-weather pane ───────────────────────────────────
  drawWeatherLeftPane(now);

  // ── Divider ───────────────────────────────────────────────────────────────────
  display.drawLine(DIVIDER_X, 0, DIVIDER_X, SCREEN_HEIGHT, GxEPD_BLACK);

  // ── Right panel: multi-day forecast ──────────────────────────────────────────
  if (!_wx.valid || _wx.numDays == 0) {
    u8g2Fonts.setFont(u8g2_font_helvB10_tf);
    drawString(RIGHT_X + 4, 40, "Forecast unavailable", GxEPD_RED);
    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    drawString(RIGHT_X + 4, 56, "Set location in web UI", GxEPD_BLACK);
    return;
  }

  u8g2Fonts.setFont(u8g2_font_helvB08_tf);
  const int rx   = RIGHT_X + 4;   // x = 79
  const int rowH = SCREEN_HEIGHT / _wx.numDays;

  for (int i = 0; i < _wx.numDays; i++) {
    int rowTop = i * rowH;

    if (i > 0)
      display.drawLine(RIGHT_X, rowTop, SCREEN_WIDTH - 1, rowTop, GxEPD_BLACK);

    // Parse "YYYY-MM-DD"
    const char* ds = _wx.days[i].date;
    int fy = atoi(ds);
    int fm = atoi(ds + 5);
    int fd = atoi(ds + 8);

    bool isToday = (fd == now->tm_mday && fm == (now->tm_mon + 1)
                    && fy == (now->tm_year + 1900));
    uint16_t col = isToday ? GxEPD_RED : GxEPD_BLACK;

    // "Sat 28 Mar"
    int dow = dayOfWeek(fy, fm, fd);  // 0=Mon … 6=Sun
    char dayLabel[12];
    snprintf(dayLabel, sizeof(dayLabel), "%s %02d %s",
             dayAbbr[dow], fd, monAbbr[fm - 1]);
    drawString(rx, rowTop + 14, dayLabel, col);

    // "H:12° L:5°"
    char tempRange[18];
    snprintf(tempRange, sizeof(tempRange), "H:%d\xc2\xb0 L:%d\xc2\xb0",
             _wx.days[i].maxC, _wx.days[i].minC);
    drawString(rx + 108, rowTop + 14, tempRange, col);

    // Condition description (second line, truncated)
    if (_wx.days[i].desc[0] != '\0') {
      char dBuf[29];
      strncpy(dBuf, _wx.days[i].desc, 28);
      dBuf[28] = '\0';
      drawString(rx, rowTop + 27, dBuf, col);
    }
  }

  // Location — bottom-right of right pane, weather screen only
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  uint16_t cityW = u8g2Fonts.getUTF8Width(_wx.city);
  int cityX = SCREEN_WIDTH - (int)cityW - 4;
  if (cityX < RIGHT_X + 4) cityX = RIGHT_X + 4;  // clamp if name is very long
  drawString(cityX, SCREEN_HEIGHT - 4, _wx.city, GxEPD_BLACK);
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
