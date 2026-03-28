# epd_app Events Server

A lightweight Flask server that reads a calendar (local `.ics` file or any
remote iCal URL) and exposes upcoming events in the JSON format expected by
the ESP firmware at `GET /events.json`.

---

## Requirements

- Python 3.8 or newer
- pip

---

## Installation

```bash
cd server/
python3 -m venv .venv
source .venv/bin/activate       # Windows: .venv\Scripts\activate
pip install -r requirements.txt
```

---

## Getting your iCal URL or file

### Google Calendar
1. Open [calendar.google.com](https://calendar.google.com).
2. Click the three-dot menu next to the calendar you want → **Settings and sharing**.
3. Scroll to **Secret address in iCal format** and copy the URL.
4. Set `ICS_SOURCE` to that URL (see Configuration below).

> Use the **secret** address — the public URL only includes events marked as public.

### Apple Calendar (iCloud)
1. Open **Calendar** on macOS → right-click a calendar → **Share Calendar**.
2. Enable **Public Calendar** and copy the link.
3. Replace `webcal://` with `https://` in the URL.

### Nextcloud / Baikal / Radicale (CalDAV)
Export or subscribe to the calendar's iCal feed URL from your server's
web interface. It usually looks like:
```
https://your-server/remote.php/dav/calendars/<user>/<calendar-name>?export
```

### Local file
Export your calendar as `.ics` from any app (File → Export in Google Calendar,
Apple Calendar, Outlook, Thunderbird, etc.) and place it in the `server/`
directory.

---

## Configuration

All settings are controlled by environment variables:

| Variable | Default | Description |
|----------|---------|-------------|
| `ICS_SOURCE` | `calendar.ics` | Path to a local `.ics` file **or** a remote iCal URL |
| `LOOKAHEAD_DAYS` | `30` | How many days ahead to include in the response |
| `TIMEZONE` | `Europe/Berlin` | IANA timezone name for localising times |
| `HOST` | `0.0.0.0` | Interface to bind — `0.0.0.0` listens on all interfaces (LAN + localhost); use `127.0.0.1` if the server is behind a reverse proxy |
| `PORT` | `5000` | TCP port |

---

## Running

### Directly

```bash
# Local file
ICS_SOURCE=calendar.ics python3 server.py

# Remote iCal URL
ICS_SOURCE="https://calendar.google.com/calendar/ical/..." python3 server.py
```

The server prints the endpoint URL on startup:
```
epd_app events server starting on http://0.0.0.0:5000/events.json
```

Test it in your browser or with curl:
```bash
curl http://localhost:5000/events.json
```

---

## Running as a systemd service (Linux)

Create `/etc/systemd/system/epd-server.service`:

```ini
[Unit]
Description=epd_app calendar events server
After=network.target

[Service]
Type=simple
User=<your-username>
WorkingDirectory=/path/to/epd_app/server
Environment=ICS_SOURCE=https://calendar.google.com/calendar/ical/...
Environment=LOOKAHEAD_DAYS=30
Environment=TIMEZONE=Europe/Berlin
Environment=PORT=5000
ExecStart=/path/to/epd_app/server/.venv/bin/python server.py
Restart=on-failure
RestartSec=10

[Install]
WantedBy=multi-user.target
```

Enable and start:
```bash
sudo systemctl daemon-reload
sudo systemctl enable --now epd-server
sudo systemctl status epd-server
```

---

## Configuring the ESP

In the web dashboard at `http://esp.local`:

1. Click **WiFi Config**.
2. Set **Events Server URL** to `http://<server-ip>:5000/events.json`.
3. Save — the device restarts and will fetch from your server every 30 minutes.

If the server is on the same machine every time, you can reserve its IP in
your router's DHCP settings so it never changes.

---

## Event format reference

The server returns a JSON array sorted by start time:

```json
[
  {
    "subject": "Team standup",
    "start":   "2026-03-28 10:00",
    "end":     "2026-03-28 10:30"
  },
  {
    "subject":  "Conference",
    "start":    "2026-03-29 00:00",
    "end":      "2026-04-01 00:00"
  }
]
```

- Dates are `YYYY-MM-DD HH:MM` in the configured timezone.
- All-day events use `00:00` for both start and end times; the end date is
  exclusive (end `2026-04-01 00:00` means the event ends on March 31st).
- Recurring events are fully expanded — each occurrence appears as a
  separate entry.
