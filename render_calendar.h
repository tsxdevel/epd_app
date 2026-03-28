#pragma once

// Depends on globals: display, u8g2Fonts, events[], eventCount (defined in epd_app.ino)
// Depends on: drawString (display_utils.h), date math (date_math.h)
// Depends on: SCREEN_WIDTH, SCREEN_HEIGHT, DIVIDER_X, RIGHT_X, RIGHT_W (config.h)

void renderCalendarContent(struct tm* now) {
  const char* dayNames[]   = {"Monday","Tuesday","Wednesday","Thursday","Friday","Saturday","Sunday"};
  const char* monthNames[] = {"January","February","March","April","May","June",
                               "July","August","September","October","November","December"};
  const char* colHeaders[] = {"MON","TUE","WED","THU","FRI"};

  int todayY = now->tm_year + 1900;
  int todayM = now->tm_mon  + 1;
  int todayD = now->tm_mday;

  display.fillScreen(GxEPD_WHITE);

  // ── Left panel ────────────────────────────────────────────────────────────
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(4, 12, dayNames[dayOfWeek(todayY, todayM, todayD)], GxEPD_RED);

  u8g2Fonts.setFont(u8g2_font_helvB24_tf);
  char dayBuf[3];
  sprintf(dayBuf, "%02d", todayD);
  drawString(4, 62, dayBuf, GxEPD_BLACK);

  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(4, 76, monthNames[todayM - 1], GxEPD_BLACK);
  char yearBuf[8];
  snprintf(yearBuf, sizeof(yearBuf), "%d", todayY);
  drawString(4, 86, yearBuf, GxEPD_BLACK);

  char timeBuf[8];
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", now->tm_hour, now->tm_min);
  drawString(4, SCREEN_HEIGHT - 4, timeBuf, GxEPD_RED);

  // ── Divider ───────────────────────────────────────────────────────────────
  display.drawLine(DIVIDER_X, 0, DIVIDER_X, SCREEN_HEIGHT, GxEPD_BLACK);

  // ── Week summary (5 rows, Mon–Fri) ────────────────────────────────────────
  int monY, monM, monD;
  getWeekMonday(todayY, todayM, todayD, &monY, &monM, &monD);

  const int rowH       = SCREEN_HEIGHT / 5;   // 25px per day row
  const int labelW     = 46;                  // "MON 30" column width
  const int evX        = RIGHT_X + labelW;
  const int maxEvChars = (SCREEN_WIDTH - evX - 4) / 7;

  display.drawLine(evX - 1, 0, evX - 1, SCREEN_HEIGHT, GxEPD_BLACK);

  for (int row = 0; row < 5; row++) {
    int colY, colM, colD;
    addDays(monY, monM, monD, row, &colY, &colM, &colD);
    bool isToday = (colY == todayY && colM == todayM && colD == todayD);

    int      ry     = row * rowH;
    uint16_t dayCol = isToday ? GxEPD_RED : GxEPD_BLACK;

    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    char dayLabel[10];
    snprintf(dayLabel, sizeof(dayLabel), "%s %d", colHeaders[row], colD);
    drawString(RIGHT_X + 2, ry + 11, dayLabel, dayCol);

    // Collect up to 2 events; if more, show "+N more" in red
    char line1[52] = "", line2[52] = "";
    int total = 0;
    for (int e = 0; e < eventCount; e++) {
      CalEvent& ev = events[e];
      int adjEY = ev.endYear, adjEM = ev.endMonth, adjED = ev.endDay;
      if (ev.endHour == 0 && ev.endMin == 0)
        addDays(adjEY, adjEM, adjED, -1, &adjEY, &adjEM, &adjED);
      if (!dateInRange(colY, colM, colD,
                       ev.startYear, ev.startMonth, ev.startDay,
                       adjEY, adjEM, adjED)) continue;
      total++;
      if (total == 1) {
        if (ev.allDay) strncpy(line1, ev.subject, sizeof(line1) - 1);
        else snprintf(line1, sizeof(line1), "%02d:%02d %s", ev.startHour, ev.startMin, ev.subject);
      } else if (total == 2) {
        if (ev.allDay) strncpy(line2, ev.subject, sizeof(line2) - 1);
        else snprintf(line2, sizeof(line2), "%02d:%02d %s", ev.startHour, ev.startMin, ev.subject);
      }
    }
    if (total > 2)
      snprintf(line2, sizeof(line2), "+%d more", total - 1);

    if (line1[0]) {
      if ((int)strlen(line1) > maxEvChars) { line1[maxEvChars-2]='.'; line1[maxEvChars-1]='.'; line1[maxEvChars]='\0'; }
      drawString(evX + 2, ry + 11, line1, dayCol);
    }
    if (line2[0]) {
      if ((int)strlen(line2) > maxEvChars) { line2[maxEvChars-2]='.'; line2[maxEvChars-1]='.'; line2[maxEvChars]='\0'; }
      drawString(evX + 2, ry + 22, line2, total > 2 ? GxEPD_RED : dayCol);
    }

    if (row < 4)
      display.drawLine(RIGHT_X, ry + rowH - 1, SCREEN_WIDTH - 1, ry + rowH - 1, GxEPD_BLACK);
  }
}

void drawCalendar(struct tm* now) {
  display.setFullWindow();
  display.firstPage();
  do { renderCalendarContent(now); } while (display.nextPage());
  display.hibernate();
}
