#pragma once
#include <LittleFS.h>

// Depends on globals: display, u8g2Fonts (epd_app.ino)
// Depends on: drawString (display_utils.h)
// Depends on: PHOTO_W, PHOTO_H, PHOTO_BYTES, PHOTO_FILE, RIGHT_X (config.h)

// Static pixel buffer — pre-loaded before the firstPage/nextPage loop
static uint8_t   _photoData[PHOTO_BYTES];
static bool      _photoLoaded = false;
static struct tm _photoTime;

void renderPhotoContent() {
  struct tm* now = &_photoTime;

  display.fillScreen(GxEPD_WHITE);

  // ── Left panel: shared current-weather pane ───────────────────────────────
  drawWeatherLeftPane(now);

  // ── Divider ───────────────────────────────────────────────────────────────
  display.drawLine(DIVIDER_X, 0, DIVIDER_X, SCREEN_HEIGHT, GxEPD_BLACK);

  // ── Right panel: photo ────────────────────────────────────────────────────
  if (!_photoLoaded) {
    u8g2Fonts.setFont(u8g2_font_helvB10_tf);
    drawString(RIGHT_X + 4, 40, "No photo uploaded", GxEPD_RED);
    u8g2Fonts.setFont(u8g2_font_helvR08_tf);
    drawString(RIGHT_X + 4, 56, "Use web UI to upload", GxEPD_BLACK);
    return;
  }

  // Pixel encoding: 2 bits per pixel packed MSB-first
  //   00 = white,  01 = black,  10 = red
  for (int py = 0; py < PHOTO_H; py++) {
    for (int px = 0; px < PHOTO_W; px++) {
      int    idx   = py * PHOTO_W + px;
      int    byte  = idx >> 2;
      int    shift = 6 - ((idx & 3) << 1);
      uint8_t v    = (_photoData[byte] >> shift) & 0x03;
      uint16_t col = (v == 1) ? GxEPD_BLACK : (v == 2) ? GxEPD_RED : GxEPD_WHITE;
      display.drawPixel(RIGHT_X + px, py, col);
    }
  }
}

void drawPhoto(struct tm* now) {
  _photoLoaded = false;
  _photoTime   = *now;

  File f = LittleFS.open(PHOTO_FILE, "r");
  if (f) {
    if ((int)f.size() == PHOTO_BYTES) {
      f.read(_photoData, PHOTO_BYTES);
      _photoLoaded = true;
      Serial.println("Photo loaded from LittleFS.");
    } else {
      Serial.printf("Photo size mismatch: got %d, expected %d\n", (int)f.size(), PHOTO_BYTES);
    }
    f.close();
  } else {
    Serial.println("No photo file found.");
  }

  display.setFullWindow();
  display.firstPage();
  do { renderPhotoContent(); } while (display.nextPage());
  display.hibernate();
}
