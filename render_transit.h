#pragma once

// Transit departure display — Deutsche Bahn transport REST API v6.
// API docs: https://v6.db.transport.rest/
//
// Depends on globals: display, u8g2Fonts (epd_app.ino)
// Depends on: cfg (storage.h), drawString, drawWeatherLeftPane (render_weather.h)
// Depends on: SCREEN_HEIGHT, SCREEN_WIDTH, DIVIDER_X, RIGHT_X (config.h)

struct TransitDep {
  char line[12];   // e.g. "435", "SB40", "RE6"
  char dest[36];   // direction, trimmed
  char time[6];    // "HH:MM" or "--:--"
  int  delayMin;   // positive = late, 0 = on time
  bool cancelled;
};

static TransitDep _deps[15];
static int        _depCount  = 0;
static bool       _transitOk = false;
static struct tm  _transitTime;

// RAM cache — populated on every successful fetch, used as fallback when
// the API is unreachable. Cleared only on reboot; never written to NVS.
// Holds ~3 refresh-cycles worth of departures so past ones can be filtered
// out at render time and the next-upcoming ones shown when the API is down.
static TransitDep _cacheData[15];
static int        _cacheCount = 0;
static bool       _cacheValid = false;
static bool       _usingCache = false;

// Returns true if departure "HH:MM" is more than 1 minute in the past
// relative to `now`. Handles midnight wrap via 12-hour delta correction.
static bool _depIsPast(const TransitDep& d, const struct tm& now) {
  if (d.time[2] != ':') return false;  // "--:--" or malformed — keep it
  int depH    = (d.time[0] - '0') * 10 + (d.time[1] - '0');
  int depM    = (d.time[3] - '0') * 10 + (d.time[4] - '0');
  int depMins = depH * 60 + depM;
  int nowMins = now.tm_hour * 60 + now.tm_min;
  int diff    = depMins - nowMins;
  if (diff < -720) diff += 1440;  // dep is next calendar day
  if (diff >  720) diff -= 1440;  // dep was previous calendar day
  return diff < -1;               // 1-minute grace for departures right now
}

bool fetchTransit() {
  _depCount  = 0;
  _transitOk = false;
  if (WiFi.status() != WL_CONNECTED || cfg.transit_stop_id[0] == '\0') return false;

  char url[100];
  // Request 20 results to fill the 15-entry cache after AST filtering
  snprintf(url, sizeof(url),
           "https://v6.db.transport.rest/stops/%s/departures?results=20",
           cfg.transit_stop_id);

  String body;
  int code = -1;
  for (int attempt = 0; attempt < 2; attempt++) {
    if (attempt > 0) delay(3000);
    WiFiClientSecure client;
    client.setInsecure();
    HTTPClient http;
    http.setTimeout(10000);
    http.begin(client, url);
    code = http.GET();
    if (code == 200) {
      body = http.getString();
      http.end();
      break;
    }
    Serial.printf("Transit HTTP %d%s\n", code, attempt == 0 ? ", retrying..." : "");
    http.end();
  }
  if (code != 200) {
    if (_cacheValid) {
      memcpy(_deps, _cacheData, sizeof(TransitDep) * _cacheCount);
      _depCount   = _cacheCount;
      _usingCache = true;
      _transitOk  = true;
      Serial.println("Transit: using cached data");
    }
    return _transitOk;
  }
  Serial.printf("Transit body: %d bytes\n", body.length());
  if (body.length() < 10) return false;

  StaticJsonDocument<384> filter;
  filter["departures"][0]["line"]["name"] = true;
  filter["departures"][0]["direction"]    = true;
  filter["departures"][0]["when"]         = true;
  filter["departures"][0]["delay"]        = true;
  filter["departures"][0]["cancelled"]    = true;

  DynamicJsonDocument doc(4096);  // sized for up to 20 filtered entries
  DeserializationError err = deserializeJson(doc, body, DeserializationOption::Filter(filter));
  if (err) { Serial.printf("Transit JSON error: %s\n", err.c_str()); return false; }

  for (JsonObject dep : doc["departures"].as<JsonArray>()) {
    if (_depCount >= 15) break;  // cache cap; display is capped at 5 in render

    const char* lineFull = dep["line"]["name"] | "?";
    if (strstr(lineFull, "AST")) continue;  // skip on-demand Anruf-Sammel-Taxi

    TransitDep& d = _deps[_depCount];

    // Strip "Bus " prefix
    const char* lineDisp = (strncmp(lineFull, "Bus ", 4) == 0) ? lineFull + 4 : lineFull;
    strncpy(d.line, lineDisp, sizeof(d.line) - 1);
    d.line[sizeof(d.line) - 1] = '\0';

    // Direction: trim at first comma, then hard-truncate at 16 chars
    const char* dir = dep["direction"] | "?";
    char dest[64];
    strncpy(dest, dir, sizeof(dest) - 1);
    dest[sizeof(dest) - 1] = '\0';
    char* comma = strchr(dest, ',');
    if (comma) *comma = '\0';
    if (strlen(dest) > 16) { dest[14] = '.'; dest[15] = '.'; dest[16] = '\0'; }
    strncpy(d.dest, dest, sizeof(d.dest) - 1);
    d.dest[sizeof(d.dest) - 1] = '\0';

    // Time: extract HH:MM from ISO-8601 "YYYY-MM-DDTHH:MM:SS+TZ"
    const char* when = dep["when"] | "";
    if (strlen(when) >= 16) snprintf(d.time, sizeof(d.time), "%.5s", when + 11);
    else                    strncpy(d.time, "--:--", sizeof(d.time));

    d.delayMin  = (dep["delay"] | 0) / 60;
    d.cancelled = dep["cancelled"] | false;

    Serial.printf("Dep: %s | %s | %s %+dm%s\n",
                  d.line, d.dest, d.time, d.delayMin, d.cancelled ? " CANC" : "");
    _depCount++;
  }

  // Persist to RAM cache for fallback on next API failure
  memcpy(_cacheData, _deps, sizeof(TransitDep) * _depCount);
  _cacheCount = _depCount;
  _cacheValid = true;
  _usingCache = false;

  _transitOk = true;
  return true;
}

void renderTransitContent() {
  // Column x positions within the right pane (RIGHT_X=75, SCREEN_WIDTH=296)
  const int colLine = RIGHT_X + 4;    // x=79  — line number (~35px wide)
  const int colDest = RIGHT_X + 50;   // x=115 — direction  (~116px wide)
  const int colTime = RIGHT_X + 160;  // x=235 — time + delay/cache marker

  struct tm* now = &_transitTime;
  display.fillScreen(GxEPD_WHITE);

  drawWeatherLeftPane(now);
  display.drawLine(DIVIDER_X, 0, DIVIDER_X, SCREEN_HEIGHT, GxEPD_BLACK);

  if (!_transitOk) {
    u8g2Fonts.setFont(u8g2_font_helvB10_tf);
    drawString(RIGHT_X + 4, 40, "Transit unavailable", GxEPD_RED);
    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    drawString(RIGHT_X + 4, 56,
               cfg.transit_stop_id[0] == '\0' ? "Set station in web UI"
                                               : "Check connection",
               GxEPD_BLACK);
    return;
  }

  // ── Header bar ────────────────────────────────────────────────────────────
  display.fillRect(RIGHT_X, 0, SCREEN_WIDTH - RIGHT_X, 18, GxEPD_RED);
  u8g2Fonts.setFont(u8g2_font_helvB08_tf);
  u8g2Fonts.setBackgroundColor(GxEPD_RED);
  u8g2Fonts.setForegroundColor(GxEPD_WHITE);
  u8g2Fonts.setCursor(colLine, 13); u8g2Fonts.print("LINE");
  u8g2Fonts.setCursor(colDest, 13); u8g2Fonts.print("DIRECTION");
  u8g2Fonts.setCursor(colTime, 13); u8g2Fonts.print("TIME");
  u8g2Fonts.setBackgroundColor(GxEPD_WHITE);

  // ── Departure rows: iterate cache, skip past, show up to 5 future ─────────
  u8g2Fonts.setFont(u8g2_font_helvB08_tf);
  int rendered = 0;
  for (int i = 0; i < _depCount && rendered < 5; i++) {
    TransitDep& d = _deps[i];
    if (_usingCache && _depIsPast(d, *now)) continue;

    int baseY = 20 + rendered * 18 + 13;

    if (d.cancelled) {
      drawString(colLine, baseY, d.line,      GxEPD_RED);
      drawString(colDest, baseY, "CANCELLED", GxEPD_RED);
    } else {
      drawString(colLine, baseY, d.line, GxEPD_BLACK);
      drawString(colDest, baseY, d.dest, GxEPD_BLACK);
      drawString(colTime, baseY, d.time, GxEPD_BLACK);
      if (!_usingCache && d.delayMin > 0) {
        char delBuf[8];
        snprintf(delBuf, sizeof(delBuf), "+%dm", d.delayMin);
        drawString(colTime + 33, baseY, delBuf, GxEPD_RED);
      }
    }
    // Red * in the delay column marks every stale-cache row
    if (_usingCache) {
      drawString(colTime + 33, baseY, "*", GxEPD_RED);
    }
    rendered++;
  }

  if (rendered == 0) {
    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    drawString(RIGHT_X + 4, 60, "No departures found", GxEPD_BLACK);
  }

  // ── Footer: stop name ─────────────────────────────────────────────────────
  display.drawLine(RIGHT_X, SCREEN_HEIGHT - 15, SCREEN_WIDTH - 1,
                   SCREEN_HEIGHT - 15, GxEPD_BLACK);
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  char stopBuf[33];
  strncpy(stopBuf, cfg.transit_stop_name, 32);
  stopBuf[32] = '\0';
  drawString(RIGHT_X + 4, SCREEN_HEIGHT - 3, stopBuf, GxEPD_BLACK);
}

void drawTransit(struct tm* now) {
  _transitTime = *now;
  fetchTransit();

  display.setFullWindow();
  display.firstPage();
  do { renderTransitContent(); } while (display.nextPage());
  display.hibernate();
}
