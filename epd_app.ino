/*
  epd_app.ino
  ESP32-C3 Supermini + WeAct 2.9" E-Paper (RBW, 296×128)

  Weekday: fetches events from a local JSON server and shows a 5-row week summary.
  Weekend (or no events): fetches a joke from JokeAPI and displays it.

  First boot or hold GPIO9 at startup → AP config portal at 192.168.4.1
  After connecting → web dashboard at http://esp.local (or the device IP)

  Dependencies (install via Arduino Library Manager):
    GxEPD2 · U8g2_for_Adafruit_GFX · ArduinoJson (v7.x)
    WebServer and DNSServer are part of the ESP32 Arduino core.
*/

// ── Arduino / ESP32 libraries ─────────────────────────────────────────────────
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <LittleFS.h>
#include "time.h"
#define ENABLE_GxEPD2_display 0
#include <GxEPD2_3C.h>
#include <U8g2_for_Adafruit_GFX.h>

// ── Project headers: constants & types ───────────────────────────────────────
#include "config.h"
#include "types.h"

// ── Global display objects ────────────────────────────────────────────────────
// GDEM029C90 128×296, SSD1680 — RBW 3-colour
GxEPD2_3C<GxEPD2_290_C90c, GxEPD2_290_C90c::HEIGHT> display(
  GxEPD2_290_C90c(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));
U8G2_FOR_ADAFRUIT_GFX u8g2Fonts;

// ── Event store ───────────────────────────────────────────────────────────────
CalEvent events[MAX_EVENTS];
int      eventCount = 0;

// ── Shared render-state buffers ───────────────────────────────────────────────
// Written by draw*() entry-points, read inside the firstPage/nextPage loop.
char      _jokeSetup[192]    = "";
char      _jokeDelivery[192] = "";
struct tm _jokeTime;
bool      _jokeIsNoEvents    = false;
char      _errorMsg[64]      = "";

// ── Web-server / refresh state ────────────────────────────────────────────────
volatile bool  g_refreshRequested  = false;
unsigned long  g_lastRefreshMs     = 0;
int            g_cycleCurrentMode  = -1;  // -1 = not yet initialised

// ── Function headers ──────────────────────────────────────────────────────────
// Included after globals so each header can reference them directly.
#include "storage.h"          // initNVS, cfg — must come before display_utils/network
#include "date_math.h"
#include "display_utils.h"    // uses cfg.rotation
#include "network.h"          // uses cfg.wifi_ssid / cfg.events_url
#include "render_weather.h"
#include "render_transit.h"
#include "render_calendar.h"
#include "render_photo.h"
#include "render_joke.h"
#include "render_error.h"
#include "web_server.h"       // uses all globals above

// =============================================================================
// HELPERS
// =============================================================================

// True if any fetched event falls within Mon–Fri of the current week
bool hasEventsThisWeek(struct tm* now) {
  int todayY = now->tm_year + 1900;
  int todayM = now->tm_mon  + 1;
  int todayD = now->tm_mday;

  int monY, monM, monD, friY, friM, friD;
  getWeekMonday(todayY, todayM, todayD, &monY, &monM, &monD);
  addDays(monY, monM, monD, 4, &friY, &friM, &friD);

  for (int e = 0; e < eventCount; e++) {
    CalEvent& ev = events[e];
    int adjEY = ev.endYear, adjEM = ev.endMonth, adjED = ev.endDay;
    if (ev.endHour == 0 && ev.endMin == 0)
      addDays(adjEY, adjEM, adjED, -1, &adjEY, &adjEM, &adjED);

    int evStart = ev.startYear * 10000 + ev.startMonth * 100 + ev.startDay;
    int evEnd   = adjEY       * 10000 + adjEM          * 100 + adjED;
    int wkMon   = monY * 10000 + monM * 100 + monD;
    int wkFri   = friY * 10000 + friM * 100 + friD;

    if (evStart <= wkFri && evEnd >= wkMon) return true;
  }
  return false;
}

void showJokeScreen(struct tm* timeinfo, bool noEvents = false) {
  char jokeSetup[192]    = "";
  char jokeDelivery[192] = "";
  bool ok = fetchJoke(jokeSetup, sizeof(jokeSetup), jokeDelivery, sizeof(jokeDelivery));
  if (!ok) {
    strncpy(jokeSetup, "Why do programmers prefer dark mode?", sizeof(jokeSetup));
    strncpy(jokeDelivery, "Because light attracts bugs.",     sizeof(jokeDelivery));
  }
  _jokeIsNoEvents = noEvents;
  drawWeekend(timeinfo, jokeSetup, jokeDelivery);
}

// Returns the next mode enabled in cycle_mask after 'current'
static int nextCycleMode(int current) {
  for (int i = 1; i <= 6; i++) {
    int next = (current + i) % 6;
    if (cfg.cycle_mask & (1 << next)) return next;
  }
  return current;
}

// One full fetch + render cycle (replaces the old loop-then-sleep pattern)
void runDisplayCycle() {
  display.setRotation(cfg.rotation);   // apply any orientation change

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    drawError("Time sync failed");
    return;
  }

  int  wday      = timeinfo.tm_wday;          // 0=Sun, 6=Sat
  bool isWeekend = (wday == 0 || wday == 6);

  // Fetch data needed by all screens (left pane + calendar/summary logic)
  fetchWeather();
  bool fetched = fetchEvents();

  // Determine which mode to render (cycling overrides fixed mode)
  int modeToRender = cfg.display_mode;
  if (cfg.cycle_enabled && cfg.cycle_mask) {
    if (g_cycleCurrentMode < 0 || !(cfg.cycle_mask & (1 << g_cycleCurrentMode))) {
      // First run or current mode was deselected — find first enabled mode
      g_cycleCurrentMode = 0;
      while (g_cycleCurrentMode < 6 && !(cfg.cycle_mask & (1 << g_cycleCurrentMode)))
        g_cycleCurrentMode++;
    } else {
      g_cycleCurrentMode = nextCycleMode(g_cycleCurrentMode);
    }
    modeToRender = g_cycleCurrentMode;
  }

  switch (modeToRender) {
    case MODE_JOKE:
      showJokeScreen(&timeinfo);
      break;

    case MODE_WEATHER:
      drawWeather(&timeinfo);
      break;

    case MODE_PHOTO:
      drawPhoto(&timeinfo);
      break;

    case MODE_CALENDAR:
      drawCalendar(&timeinfo);
      break;

    case MODE_TRANSIT:
      drawTransit(&timeinfo);
      break;

    case MODE_SUMMARY:
    default:
      // Auto: weekday=calendar, weekend/no events=joke
      if (isWeekend) {
        showJokeScreen(&timeinfo);
      } else if (!fetched || !hasEventsThisWeek(&timeinfo)) {
        showJokeScreen(&timeinfo, /*noEvents=*/true);
      } else {
        drawCalendar(&timeinfo);
      }
      break;
  }

  g_lastRefreshMs = millis();
}

// =============================================================================
// SETUP
// =============================================================================
void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n=== Calendar Display ===");

  setCpuFrequencyMhz(160);

  initNVS();      // populate cfg from NVS (must come before initDisplay)
  initDisplay();  // uses cfg.rotation
  if (!LittleFS.begin(/*formatOnFail=*/true))
    Serial.println("LittleFS failed");

  pinMode(CONFIG_BUTTON_PIN, INPUT_PULLUP);

  // Enter AP config portal if: no credentials saved, or button held at boot
  if (!hasCredentials() || digitalRead(CONFIG_BUTTON_PIN) == LOW) {
    startAPMode();    // blocking — calls ESP.restart() after save
    return;           // never reached
  }

  connectWiFi();

  if (WiFi.status() != WL_CONNECTED) {
    drawError("WiFi failed — hold BOOT to reconfigure");
    startAPMode();    // let user fix credentials
    return;
  }

  if (MDNS.begin(MDNS_NAME))
    Serial.printf("mDNS: http://%s.local\n", MDNS_NAME);

  startWebServer();
  initTime();
  runDisplayCycle();   // draw immediately on first boot
}

// =============================================================================
// LOOP — serves web requests and refreshes the display on a timer
// =============================================================================
void loop() {
  handleClient();   // poll WebServer

  // Config button: hold to re-enter AP portal
  if (digitalRead(CONFIG_BUTTON_PIN) == LOW) {
    delay(50);  // debounce
    if (digitalRead(CONFIG_BUTTON_PIN) == LOW) {
      Serial.println("Config button held — entering AP mode");
      startAPMode();
    }
  }

  // Refresh if explicitly requested (web button) or interval elapsed
  if (g_refreshRequested ||
      (millis() - g_lastRefreshMs) >= (unsigned long)cfg.refresh_min * 60000UL) {
    g_refreshRequested = false;
    runDisplayCycle();
  }
}
