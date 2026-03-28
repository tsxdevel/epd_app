#!/usr/bin/env python3
"""
epd_app calendar events server.

Reads a local or remote iCal (.ics) source and exposes upcoming events
as JSON at GET /events.json — the format expected by the ESP firmware.

Configuration via environment variables (see instructions.md).
"""

import os
import datetime

import pytz
import requests
from flask import Flask, jsonify
from icalendar import Calendar
import recurring_ical_events

app = Flask(__name__)

# ── Configuration ─────────────────────────────────────────────────────────────
ICS_SOURCE     = os.environ.get("ICS_SOURCE",     "calendar.ics")
LOOKAHEAD_DAYS = int(os.environ.get("LOOKAHEAD_DAYS", "30"))
TIMEZONE       = os.environ.get("TIMEZONE",       "Europe/Berlin")
HOST           = os.environ.get("HOST",           "127.0.0.1")
PORT           = int(os.environ.get("PORT",       "5000"))

tz = pytz.timezone(TIMEZONE)


# ── Helpers ───────────────────────────────────────────────────────────────────

def _load_calendar() -> Calendar:
    """Fetch and parse the iCal source (file path or HTTP/HTTPS URL)."""
    if ICS_SOURCE.startswith(("http://", "https://")):
        resp = requests.get(ICS_SOURCE, timeout=15)
        resp.raise_for_status()
        data = resp.content
    else:
        if not os.path.exists(ICS_SOURCE):
            raise FileNotFoundError(
                f"ICS file not found: '{ICS_SOURCE}'. "
                "Set ICS_SOURCE to a file path or a remote iCal URL."
            )
        with open(ICS_SOURCE, "rb") as f:
            data = f.read()
    return Calendar.from_ical(data)


def _to_str(dt) -> str:
    """Return 'YYYY-MM-DD HH:MM' for both date and datetime values."""
    if isinstance(dt, datetime.datetime):
        if dt.tzinfo:
            dt = dt.astimezone(tz)
        return dt.strftime("%Y-%m-%d %H:%M")
    # date-only value (all-day event boundary)
    return f"{dt.year:04d}-{dt.month:02d}-{dt.day:02d} 00:00"


# ── Route ─────────────────────────────────────────────────────────────────────

@app.route("/events.json")
def events():
    now   = datetime.datetime.now(tz)
    start = now.replace(hour=0, minute=0, second=0, microsecond=0)
    end   = start + datetime.timedelta(days=LOOKAHEAD_DAYS)

    try:
        cal = _load_calendar()
    except Exception as exc:
        app.logger.error("Failed to load calendar: %s", exc)
        return jsonify({"error": "Failed to load calendar. Check server logs."}), 500

    components = recurring_ical_events.of(cal).between(start, end)

    result = []
    for component in components:
        if component.name != "VEVENT":
            continue

        subject = str(component.get("SUMMARY", "(no title)"))

        dtstart_prop = component.get("DTSTART")
        dtend_prop   = component.get("DTEND") or component.get("DUE")
        if dtstart_prop is None:
            continue

        dtstart = dtstart_prop.dt

        if dtend_prop is None:
            # No DTEND: assume 1-hour timed or 1-day all-day
            if isinstance(dtstart, datetime.datetime):
                dtend = dtstart + datetime.timedelta(hours=1)
            else:
                dtend = dtstart + datetime.timedelta(days=1)
        else:
            dtend = dtend_prop.dt

        result.append({
            "subject": subject,
            "start":   _to_str(dtstart),
            "end":     _to_str(dtend),
        })

    result.sort(key=lambda e: e["start"])
    return jsonify(result)


# ── Entry point ───────────────────────────────────────────────────────────────

if __name__ == "__main__":
    print(f"epd_app events server starting on http://{HOST}:{PORT}/events.json")
    print(f"  ICS_SOURCE:     {ICS_SOURCE}")
    print(f"  LOOKAHEAD_DAYS: {LOOKAHEAD_DAYS}")
    print(f"  TIMEZONE:       {TIMEZONE}")
    app.run(host=HOST, port=PORT, debug=False)
