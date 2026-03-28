#pragma once

// Depends on globals: events[], eventCount (defined in epd_app.ino)
// Depends on: cfg (storage.h), JOKE_URL, NTP_SERVER, TZ_INFO (config.h)
// Depends on: CalEvent, MAX_EVENTS (types.h), parseDateTime (date_math.h)

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(cfg.wifi_ssid, cfg.wifi_pass);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  Serial.printf("WiFi connecting to '%s'", cfg.wifi_ssid);
  int tries = 0;
  while (WiFi.status() != WL_CONNECTED && tries < 40) {
    delay(500); Serial.print("."); yield(); tries++;
  }
  if (WiFi.status() == WL_CONNECTED)
    Serial.printf(" connected! IP: %s\n", WiFi.localIP().toString().c_str());
  else
    Serial.println(" FAILED");
}

void initTime() {
  configTime(0, 0, NTP_SERVER);
  setenv("TZ", TZ_INFO, 1);
  tzset();
  time_t now = time(nullptr);
  int tries = 0;
  while (now < 24 * 3600 && tries < 20) {
    delay(500); now = time(nullptr); tries++;
  }
  Serial.println("Time ready.");
}

bool fetchEvents() {
  if (WiFi.status() != WL_CONNECTED) return false;

  HTTPClient http;
  http.begin(cfg.events_url);
  int code = http.GET();
  if (code <= 0) { http.end(); return false; }

  StaticJsonDocument<256> filter;
  JsonArray filterArr = filter.to<JsonArray>();
  JsonObject fObj = filterArr.createNestedObject();
  fObj["subject"] = true;
  fObj["start"]   = true;
  fObj["end"]     = true;

  DynamicJsonDocument doc(8192);
  DeserializationError err = deserializeJson(doc, http.getStream(),
                                             DeserializationOption::Filter(filter));
  http.end();
  if (err) { Serial.println("JSON error"); return false; }

  eventCount = 0;
  for (JsonObject obj : doc.as<JsonArray>()) {
    if (eventCount >= MAX_EVENTS) break;
    CalEvent& ev = events[eventCount];

    const char* subj  = obj["subject"] | "";
    const char* start = obj["start"]   | "";
    const char* end   = obj["end"]     | "";

    strncpy(ev.subject, subj, sizeof(ev.subject) - 1);
    ev.subject[sizeof(ev.subject) - 1] = '\0';

    parseDateTime(start, &ev.startYear, &ev.startMonth, &ev.startDay, &ev.startHour, &ev.startMin);
    parseDateTime(end,   &ev.endYear,   &ev.endMonth,   &ev.endDay,   &ev.endHour,   &ev.endMin);

    ev.allDay = (ev.startHour == 0 && ev.startMin == 0);
    eventCount++;
  }

  Serial.printf("Loaded %d events\n", eventCount);
  return true;
}

// Fetches a joke from JOKE_URL. Handles both response shapes:
//   single:   {"type":"single","joke":"..."}
//   twopart:  {"type":"twopart","setup":"...","delivery":"..."}
bool fetchJoke(char* setup, int setupLen, char* delivery, int deliveryLen) {
  if (WiFi.status() != WL_CONNECTED) return false;

  char url[128];
  snprintf(url, sizeof(url), "%s?_=%lu", JOKE_URL, (unsigned long)time(nullptr));

  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.addHeader("Cache-Control", "no-cache");
  http.begin(client, url);
  int code = http.GET();
  if (code <= 0) { http.end(); return false; }

  String body = http.getString();
  http.end();

  StaticJsonDocument<512> doc;
  DeserializationError err = deserializeJson(doc, body);
  if (err || (doc["error"] | false)) return false;

  const char* type = doc["type"] | "single";
  if (strcmp(type, "twopart") == 0) {
    strncpy(setup,    doc["setup"]    | "", setupLen    - 1);
    strncpy(delivery, doc["delivery"] | "", deliveryLen - 1);
  } else {
    strncpy(setup, doc["joke"] | "", setupLen - 1);
    delivery[0] = '\0';
  }

  // Sanitise newlines (u8g2 resets cursor to x=0 on \n)
  for (char* p = setup;    *p; p++) if (*p == '\n' || *p == '\r') *p = ' ';
  for (char* p = delivery; *p; p++) if (*p == '\n' || *p == '\r') *p = ' ';

  setup[setupLen - 1]       = '\0';
  delivery[deliveryLen - 1] = '\0';
  return true;
}
