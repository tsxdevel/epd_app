#pragma once

// Depends on globals: display, u8g2Fonts, _errorMsg (defined in epd_app.ino)
// Depends on: drawString (display_utils.h)
// Depends on: SCREEN_HEIGHT (config.h)

void renderErrorContent() {
  display.fillScreen(GxEPD_WHITE);
  u8g2Fonts.setFont(u8g2_font_helvB10_tf);
  drawString(10, SCREEN_HEIGHT / 2, _errorMsg, GxEPD_RED);
}

void drawError(const char* msg) {
  strncpy(_errorMsg, msg, sizeof(_errorMsg) - 1);
  display.setFullWindow();
  display.firstPage();
  do { renderErrorContent(); } while (display.nextPage());
  display.hibernate();
}
