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

// Full-screen AP setup instructions shown whenever the device enters AP mode.
void drawAPPrompt() {
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    drawString(8, 16, "1. Connect to Wi-Fi (no password):", GxEPD_BLACK);
    u8g2Fonts.setFont(u8g2_font_helvB18_tf);
    drawString(8, 42, "ESP AP", GxEPD_RED);
    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    drawString(8, 64, "2. Open in your browser:", GxEPD_BLACK);
    u8g2Fonts.setFont(u8g2_font_helvB18_tf);
    drawString(8, 90, "192.168.4.1", GxEPD_BLACK);
  } while (display.nextPage());
  display.hibernate();
}
