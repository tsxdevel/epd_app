#pragma once

// Depends on globals: display, u8g2Fonts, _jokeSetup, _jokeDelivery, _jokeTime,
//                     _jokeIsNoEvents (defined in epd_app.ino)
// Depends on: drawString, countWrappedLines, wordWrap (display_utils.h)
// Depends on: SCREEN_HEIGHT, DIVIDER_X, RIGHT_X, RIGHT_W (config.h)

void renderWeekendContent() {
  const char* dayNames[]   = {"Sunday","Monday","Tuesday","Wednesday",
                               "Thursday","Friday","Saturday"};
  const char* monthNames[] = {"January","February","March","April","May","June",
                               "July","August","September","October","November","December"};

  struct tm* now = &_jokeTime;
  int todayD = now->tm_mday;
  int todayM = now->tm_mon  + 1;
  int todayY = now->tm_year + 1900;

  display.fillScreen(GxEPD_WHITE);

  // ── Left panel ────────────────────────────────────────────────────────────
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(4, 12, dayNames[now->tm_wday], GxEPD_RED);

  u8g2Fonts.setFont(u8g2_font_helvB24_tf);
  char dayBuf[3];
  sprintf(dayBuf, "%02d", todayD);
  drawString(4, 62, dayBuf, GxEPD_BLACK);

  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(4, 76, monthNames[todayM - 1], GxEPD_BLACK);
  char yearBuf[8];
  snprintf(yearBuf, sizeof(yearBuf), "%d", todayY);
  drawString(4, 88, yearBuf, GxEPD_BLACK);
  drawString(4, 103, _jokeIsNoEvents ? "NO EVENTS" : "WEEKEND", GxEPD_RED);

  char timeBuf[8];
  snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", now->tm_hour, now->tm_min);
  drawString(4, SCREEN_HEIGHT - 4, timeBuf, GxEPD_RED);

  // ── Divider ───────────────────────────────────────────────────────────────
  display.drawLine(DIVIDER_X, 0, DIVIDER_X, SCREEN_HEIGHT, GxEPD_BLACK);

  // ── Right panel: joke ─────────────────────────────────────────────────────
  const int jx = RIGHT_X;
  const int jw = RIGHT_W;

  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(jx + 4, 12, _jokeIsNoEvents ? "NO EVENTS THIS WEEK" : "JOKE OF THE DAY", GxEPD_RED);

  // Pick largest font where setup + punchline still fit vertically
  struct JokeSize { const uint8_t* font; int charW; int lineH; };
  static const JokeSize sizes[] = {
    { u8g2_font_helvB12_tf, 11, 16 },
    { u8g2_font_helvB10_tf,  9, 13 },
    { u8g2_font_helvB08_tf,  7, 11 },
  };
  const int startY    = 30;
  const int available = SCREEN_HEIGHT - startY;
  const int gap       = 4;

  int fi = 0;
  for (; fi < 2; fi++) {
    int cw = sizes[fi].charW, lh = sizes[fi].lineH;
    int total = (countWrappedLines(_jokeSetup,    jw - 8, cw)
               + countWrappedLines(_jokeDelivery, jw - 8, cw)) * lh + gap;
    if (total <= available) break;
  }
  u8g2Fonts.setFont(sizes[fi].font);

  int lineY = startY;
  lineY = wordWrap(_jokeSetup,    jx + 4, lineY, jw - 8, sizes[fi].lineH, GxEPD_BLACK, sizes[fi].charW);
  lineY += gap;
  wordWrap(_jokeDelivery, jx + 4, lineY, jw - 8, sizes[fi].lineH, GxEPD_RED, sizes[fi].charW);
}

void drawWeekend(struct tm* now, const char* jokeSetup, const char* jokeDelivery) {
  strncpy(_jokeSetup,    jokeSetup,    sizeof(_jokeSetup)    - 1);
  strncpy(_jokeDelivery, jokeDelivery, sizeof(_jokeDelivery) - 1);
  _jokeTime = *now;

  display.setFullWindow();
  display.firstPage();
  do { renderWeekendContent(); } while (display.nextPage());
  display.hibernate();
}
