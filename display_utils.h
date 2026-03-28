#pragma once

// Depends on globals: display, u8g2Fonts (defined in epd_app.ino)
// Depends on: cfg (storage.h), SCREEN_HEIGHT (config.h)

void initDisplay() {
  pinMode(EPD_RST, OUTPUT);
  digitalWrite(EPD_RST, LOW);  delay(10);
  digitalWrite(EPD_RST, HIGH); delay(10);

  display.init(115200, true, 20, false);

  // Re-init SPI with explicit pins after display.init()
  SPI.end();
  SPI.begin(EPD_SCK, EPD_MISO, EPD_MOSI, EPD_CS);

  display.setRotation(cfg.rotation);
  u8g2Fonts.begin(display);
  u8g2Fonts.setFontMode(1);
  u8g2Fonts.setFontDirection(0);

  display.setFullWindow();
  display.firstPage();
  do { display.fillScreen(GxEPD_WHITE); } while (display.nextPage());

  Serial.println("Display init done.");
}

void drawString(int x, int y, const char* text, uint16_t color = GxEPD_BLACK) {
  u8g2Fonts.setForegroundColor(color);
  u8g2Fonts.setBackgroundColor(GxEPD_WHITE);
  u8g2Fonts.setCursor(x, y);
  u8g2Fonts.print(text);
}

// Count lines a word-wrap would produce without drawing anything
int countWrappedLines(const char* text, int maxW, int charW) {
  int cpl = maxW / charW;
  if (cpl < 1) return 1;
  int lines = 1, col = 0;
  const char* p = text;
  while (*p) {
    const char* w = p;
    while (*p && *p != ' ') p++;
    int wlen = p - w;
    if (col == 0)                    col  = wlen;
    else if (col + 1 + wlen <= cpl)  col += 1 + wlen;
    else                           { lines++; col = wlen; }
    if (*p == ' ') p++;
  }
  return lines;
}

// Word-wrap text into display, returns Y after the last line drawn
// charW: approximate pixel width per character for the active font
int wordWrap(const char* text, int x, int y, int maxW, int lineH, uint16_t color, int charW = 7) {
  int charsPerLine = maxW / charW;
  int len = strlen(text);
  int start = 0;

  while (start < len) {
    int end = start + charsPerLine;
    if (end >= len) {
      end = len;
    } else {
      while (end > start && text[end] != ' ') end--;
      if (end == start) end = start + charsPerLine;  // no space found, hard break
    }

    char lineBuf[64];
    int lineLen = end - start;
    if (lineLen > 63) lineLen = 63;
    strncpy(lineBuf, text + start, lineLen);
    lineBuf[lineLen] = '\0';

    drawString(x, y, lineBuf, color);
    y += lineH;

    start = end;
    if (start < len && text[start] == ' ') start++;

    if (y > SCREEN_HEIGHT - lineH) break;
  }
  return y;
}
