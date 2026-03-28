#pragma once

// Depends on globals: display, u8g2Fonts, events[], eventCount (defined in epd_app.ino)
// Depends on: drawString (display_utils.h), date math (date_math.h)
// Depends on: SCREEN_WIDTH, SCREEN_HEIGHT, DIVIDER_X, RIGHT_X, RIGHT_W (config.h)

void renderCalendarContent(struct tm* now) {
  const char* dayAbbr[] = {"Mon","Tue","Wed","Thu","Fri","Sat","Sun"};

  int todayY = now->tm_year + 1900;
  int todayM = now->tm_mon  + 1;
  int todayD = now->tm_mday;

  display.fillScreen(GxEPD_WHITE);
  drawWeatherLeftPane(now);
  display.drawLine(DIVIDER_X, 0, DIVIDER_X, SCREEN_HEIGHT, GxEPD_BLACK);

  const int bandH  = 11;   // red day-header band
  const int evH    = 11;   // height per event line
  const int rightW = SCREEN_WIDTH - RIGHT_X;

  int curY = 0;   // tracks next free pixel row in the right pane

  for (int offset = 0; offset < 90 && curY < SCREEN_HEIGHT; offset++) {
    int colY, colM, colD;
    addDays(todayY, todayM, todayD, offset, &colY, &colM, &colD);

    // ── Collect all events for this day ────────────────────────────────────
    // Buffer up to 16 per day (832 bytes on stack — fine for ESP32)
    char evBuf[16][52];
    int  evCnt = 0;
    for (int e = 0; e < eventCount && evCnt < 16; e++) {
      CalEvent& ev = events[e];
      int adjEY = ev.endYear, adjEM = ev.endMonth, adjED = ev.endDay;
      if (ev.endHour == 0 && ev.endMin == 0)
        addDays(adjEY, adjEM, adjED, -1, &adjEY, &adjEM, &adjED);
      if (!dateInRange(colY, colM, colD,
                       ev.startYear, ev.startMonth, ev.startDay,
                       adjEY, adjEM, adjED)) continue;
      if (ev.allDay)
        strncpy(evBuf[evCnt], ev.subject, 51);
      else
        snprintf(evBuf[evCnt], 52, "%02d:%02d %s",
                 ev.startHour, ev.startMin, ev.subject);
      evBuf[evCnt][51] = '\0';
      evCnt++;
    }

    if (evCnt == 0) continue;

    // Stop if there's no room for even the band
    if (curY + bandH > SCREEN_HEIGHT) break;

    // ── Red band with white day label ─────────────────────────────────────
    display.fillRect(RIGHT_X, curY, rightW, bandH, GxEPD_RED);
    char dayLabel[10];
    snprintf(dayLabel, sizeof(dayLabel), "%s %d",
             dayAbbr[dayOfWeek(colY, colM, colD)], colD);
    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    u8g2Fonts.setBackgroundColor(GxEPD_RED);
    u8g2Fonts.setForegroundColor(GxEPD_WHITE);
    u8g2Fonts.setCursor(RIGHT_X + 2, curY + 9);
    u8g2Fonts.print(dayLabel);
    u8g2Fonts.setBackgroundColor(GxEPD_WHITE);
    curY += bandH;

    // ── Event lines ───────────────────────────────────────────────────────
    bool isToday = (colY == todayY && colM == todayM && colD == todayD);
    uint16_t evCol = isToday ? GxEPD_RED : GxEPD_BLACK;
    u8g2Fonts.setFont(u8g2_font_helvB08_tf);

    for (int i = 0; i < evCnt; i++) {
      if (curY + evH > SCREEN_HEIGHT) break;

      char line[52];
      strncpy(line, evBuf[i], 51);
      line[51] = '\0';
      int dlen = strlen(line);
      while (dlen > 0 && (int)u8g2Fonts.getUTF8Width(line) > rightW - 4)
        line[--dlen] = '\0';

      drawString(RIGHT_X + 2, curY + 10, line, evCol);
      curY += evH;
    }
  }
}

void drawCalendar(struct tm* now) {
  display.setFullWindow();
  display.firstPage();
  do { renderCalendarContent(now); } while (display.nextPage());
  display.hibernate();
}
