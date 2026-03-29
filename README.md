# epd_app

ESP32-C3 Supermini firmware for a WeAct 2.9" red/black/white e-paper display.
Shows a rotating set of screens — calendar, weather, joke of the day, or a custom
photo — refreshing every 30 minutes. Fully configurable via a built-in web
dashboard at `http://esp.local`.

---

## Hardware

| Part | Details |
|------|---------|
| MCU | ESP32-C3 Supermini |
| Display | WeAct 2.9" GDEM029C90 — 296×128 px, RBW 3-colour (SSD1680 controller) |
| Power | USB-C (always on — no deep sleep) |

### Wiring

| Signal | GPIO |
|--------|------|
| EPD BUSY | 2 |
| EPD DC | 3 |
| EPD RST | 4 |
| EPD SCK | 5 |
| EPD MOSI | 7 |
| EPD CS | 8 |

The BOOT button (GPIO 9) doubles as the config reset button.

---

## Dependencies

Install all via the Arduino Library Manager:

| Library | Purpose |
|---------|---------|
| GxEPD2 | E-paper display driver |
| U8g2_for_Adafruit_GFX | Font rendering on GxEPD2 |
| ArduinoJson (v6) | JSON parsing |

`WebServer`, `DNSServer`, `ESPmDNS`, `LittleFS`, `Preferences`, and `WiFiClientSecure`
are part of the ESP32 Arduino core and require no separate installation.

Board: **Seeed Studio XIAO ESP32-C3**. Required settings:
- CPU Frequency: **160 MHz**
- Partition Scheme: **No OTA (2MB APP / 2MB SPIFFS)** — the default 1.25MB partition is too small

---

## First Boot

1. Flash the firmware. On first boot the device starts in **AP mode**.
2. Connect to the Wi-Fi network `ESP AP` (open, no password).
3. A captive portal opens automatically. If it does not, navigate to
   `http://192.168.4.1`.
4. Enter your Wi-Fi SSID, password, and the URL of your events server.
5. Click **Save & Connect**. The device restarts and joins your network.
6. The device is then reachable at `http://esp.local` (mDNS) or its IP address
   printed on the Serial monitor at 115200 baud.

To re-enter AP mode at any time, hold the BOOT button (GPIO 9) while the device
is running, or at power-on.

---

## Display Layout

The screen is split into two panels by a vertical divider at x = 72.

```
┌──────────────┬─────────────────────────────────────────────────┐
│  Left pane   │                  Right pane                     │
│  (72 px)     │                  (221 px)                       │
│              │                                                 │
│  Day name    │  Content depends on display mode                │
│  Date (large)│                                                 │
│  Month       │                                                 │
│  Year        │                                                 │
│              │                                                 │
│  Temp (18pt) │                                                 │
│  Conditions  │                                                 │
│  Wind / Hum  │                                                 │
│              │                                                 │
│  HH:MM       │                                                 │
└──────────────┴─────────────────────────────────────────────────┘
```

The **left pane is identical across all modes**: it always shows the current date
and live weather conditions (city, temperature, short description, wind, humidity,
and the current time). If no weather location is configured or the fetch fails,
temperature shows as `---`.

---

## Display Modes

Select via the web dashboard or `POST /mode`.

### 0 — Summary (auto)
Default mode. Behaviour is chosen automatically:
- **Weekday with events this week** → Calendar view.
- **Weekend, or no events fetched** → Joke of the Day.

### 1 — Joke of the Day
Always shows a joke fetched from [JokeAPI](https://v2.jokeapi.dev). Both single-line
and two-part (setup / punchline) jokes are supported. Text auto-sizes to fit the right
pane. A fallback joke is shown if the fetch fails.

### 2 — Weather
Right pane shows a **3-day forecast** (today + 2 days) from
[wttr.in](https://wttr.in). Each row shows the day/date, high/low temperatures,
and the noon-hour condition. Current conditions on the left pane are also sourced
from the same fetch. The location name is shown bottom-right.

### 3 — Photo Frame
Right pane renders an uploaded image, dithered to the 3-colour (white/black/red)
palette. Upload via the dashboard's **Photo Frame** link or `GET /photo`.

### 4 — Calendar
Always shows the calendar regardless of day of week. The right pane lists upcoming
days that have at least one event, starting from today, filling the screen top to
bottom. Each day has a red header band (white text) followed by one row per event.
Today's events are rendered in red. Days with no events are skipped; the view looks
up to 90 days ahead.

### 5 — Transit
Shows the next 5 Deutsche Bahn departures from a configured stop. Data is fetched
from the [DB Transport REST API v6](https://v6.db.transport.rest/). The right pane
shows a red header bar followed by rows of: line number, direction, scheduled time,
and delay in minutes (in red if late). Cancelled departures are shown in red.
On-demand Anruf-Sammel-Taxi (AST) services are filtered out automatically.

The departure stop is selected from the web dashboard: switch to Transit mode,
type a station name in the search box, and click a result. The stop ID and name
are persisted to NVS.

---

## Web Dashboard

Navigate to `http://esp.local` (or the device IP) after connecting to Wi-Fi.

### Controls

| Control | Action |
|---------|--------|
| Display Mode dropdown | Switches mode immediately and triggers a refresh |
| City field (Weather mode) | Sets the weather location (city name or coordinates) |
| **Refresh Now** | Forces an immediate display update |
| **WiFi Config** | Opens the WiFi/URL settings form |
| **Flip 180°** toggle | Rotates the display 180° and refreshes |

The status line shows the device IP, connected SSID, uptime, and time since the
last refresh.

The **This Week** panel lists all currently loaded calendar events.
The **Joke** panel shows the last fetched joke.

### HTTP API

| Method | Path | Description |
|--------|------|-------------|
| `GET` | `/` | Dashboard HTML |
| `GET` | `/config` | WiFi config form |
| `POST` | `/config` | Save `ssid`, `pass`, `url` → device restarts |
| `POST` | `/refresh` | Trigger display refresh (303 redirect) |
| `POST` | `/invert` | Toggle 180° rotation (303 redirect) |
| `POST` | `/mode` | Set display mode — body: `value=0..5` |
| `POST` | `/weather-loc` | Set weather city — body: `loc=<city>` |
| `POST` | `/transit-stop` | Set transit stop — body: `id=<stop_id>&name=<name>` |
| `GET` | `/photo` | Photo upload/crop page |
| `POST` | `/upload-photo` | Upload raw photo binary (multipart) |
| `GET` | `/events` | JSON array of loaded calendar events |
| `GET` | `/joke` | JSON `{"setup":"…","delivery":"…"}` |
| `GET` | `/status` | JSON device status (see below) |

`/status` response:
```json
{
  "ip": "192.168.1.42",
  "ssid": "HomeNetwork",
  "uptime": 123456,
  "last_refresh": 120000,
  "rotation": 1,
  "mode": 2,
  "weather_loc": "Dortmund",
  "transit_stop_name": "Dortmund Hbf"
}
```

---

## Calendar Events Server

A ready-to-run Python server lives in [`server/`](server/). It reads any iCal
source — a local `.ics` file or a remote URL from Google Calendar, Apple
Calendar, Nextcloud, etc. — and serves the JSON format the firmware expects.
See [`server/instructions.md`](server/instructions.md) for setup.

You can also point the device at any server that returns the format below. The
URL is set at first boot via the captive portal, or later via **WiFi Config** in
the dashboard.

### Event format

```json
[
  {
    "subject": "Team standup",
    "start":   "2026-03-28 10:00",
    "end":     "2026-03-28 10:30"
  },
  {
    "subject": "All-day event",
    "start":   "2026-03-29 00:00",
    "end":     "2026-03-30 00:00"
  }
]
```

- Dates are `YYYY-MM-DD HH:MM`.
- All-day events have `start`/`end` at midnight (`00:00`); the end date is
  treated as exclusive (end `2026-03-30 00:00` means the event ends on the 29th).
- Up to 40 events are loaded per refresh.

---

## Photo Frame

The photo upload page at `/photo` handles the entire image pipeline in the browser:

1. **Select** any image file.
2. **Drag** to pan and reposition the crop within the 221×128 target area.
3. **Preview dithered** to see the 3-colour result before uploading.
4. **Upload to Display** — the browser runs Floyd-Steinberg dithering against the
   palette `[white, black, red]`, packs the result to 2 bits per pixel, and POSTs
   a 7072-byte binary blob to `/upload-photo`.

The device stores the image in LittleFS at `/photo.bin` and automatically switches
to Photo Frame mode.

**Binary format** (for custom uploads):
- 221 × 128 pixels, 2 bits per pixel, packed MSB-first.
- Pixel values: `00` = white, `01` = black, `10` = red.
- Total size: `221 × 128 / 4 = 7072 bytes`.

---

## Configuration Storage

Settings are persisted in NVS (ESP32 Preferences) under the namespace `epdcal`.

| NVS key | Type | Description |
|---------|------|-------------|
| `ssid` | string | Wi-Fi network name |
| `pass` | string | Wi-Fi password |
| `url` | string | Events server URL |
| `wxloc` | string | Weather location (city name) |
| `rot` | uint8 | Display rotation — `1` = normal, `3` = flipped 180° |
| `mode` | uint8 | Display mode (0–5) |
| `trid` | string | Transit stop ID (DB API stop/station ID) |
| `trname` | string | Transit stop display name |

---

## File Structure

```
epd_app/
├── epd_app.ino          Main sketch — setup(), loop(), runDisplayCycle()
├── config.h             Pin definitions, layout constants, mode constants
├── types.h              CalEvent struct, MAX_EVENTS
├── storage.h            AppConfig struct, NVS read/write helpers
├── date_math.h          Pure date arithmetic (no dependencies)
├── display_utils.h      initDisplay(), drawString(), wordWrap()
├── network.h            connectWiFi(), initTime(), fetchEvents(), fetchJoke()
├── render_weather.h     WeatherData struct, fetchWeather(), drawWeatherLeftPane(),
│                        renderWeatherContent(), drawWeather()
├── render_calendar.h    renderCalendarContent(), drawCalendar()
├── render_joke.h        renderWeekendContent(), drawWeekend()
├── render_photo.h       renderPhotoContent(), drawPhoto()
├── render_error.h       renderErrorContent(), drawError()
├── render_transit.h     TransitDep struct, fetchTransit(), renderTransitContent(), drawTransit()
└── web_server.h         AP portal, dashboard, all HTTP handlers
```

### Include order in epd_app.ino

Headers must be included in dependency order within the single translation unit:

```
Arduino/ESP32 system headers
→ config.h, types.h
→ [global objects: display, u8g2Fonts, events[], shared buffers]
→ storage.h          (defines cfg — needed by display_utils and network)
→ date_math.h
→ display_utils.h    (uses cfg.rotation)
→ network.h          (uses cfg.wifi_ssid, cfg.events_url)
→ render_weather.h   (defines _wx, drawWeatherLeftPane — must precede other renders)
→ render_transit.h
→ render_calendar.h
→ render_photo.h
→ render_joke.h
→ render_error.h
→ web_server.h       (uses all globals above)
```

---

## Refresh Behaviour

- The display refreshes automatically every **30 minutes** (`REFRESH_INTERVAL_MS`).
- A refresh can be triggered immediately via the dashboard or `POST /refresh`.
- Each refresh cycle: fetches events, then fetches weather or joke depending on
  mode, then does a full e-paper redraw (~15–26 s for 3-colour).
- The web server remains responsive between refreshes. The flag-redirect pattern
  (`303` response before the slow redraw) prevents browser timeouts.

> **Note:** The GDEM029C90 is a 3-colour e-paper panel and does not support
> partial refresh. Every update is a full-screen redraw. Avoid triggering
> refreshes more frequently than needed — the display is rated for a finite
> number of refresh cycles.

---

## License

MIT — see [LICENSE](LICENSE).

---

## Timezone

Configured in `config.h`:

```cpp
#define NTP_SERVER  "pool.ntp.org"
#define TZ_INFO     "CET-1CEST,M3.5.0,M10.5.0/3"   // Central European, auto DST
```

Change `TZ_INFO` to a [POSIX timezone string](https://www.gnu.org/software/libc/manual/html_node/TZ-Variable.html)
for your region before flashing.
