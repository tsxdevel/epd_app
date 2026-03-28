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
  const char* dayNames[]   = {"Sunday","Monday","Tuesday","Wednesday",
                               "Thursday","Friday","Saturday"};
  const char* monthNames[] = {"January","February","March","April","May","June",
                               "July","August","September","October","November","December"};

  struct tm* now = &_photoTime;
  int d = now->tm_mday, m = now->tm_mon + 1, y = now->tm_year + 1900;

  display.fillScreen(GxEPD_WHITE);

  // ── Left panel ────────────────────────────────────────────────────────────
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(4, 12, dayNames[now->tm_wday], GxEPD_RED);
  u8g2Fonts.setFont(u8g2_font_helvB24_tf);
  char db[3]; sprintf(db, "%02d", d);
  drawString(4, 62, db, GxEPD_BLACK);
  u8g2Fonts.setFont(u8g2_font_helvR08_tf);
  drawString(4, 76, monthNames[m - 1], GxEPD_BLACK);
  char yb[8]; snprintf(yb, sizeof(yb), "%d", y);
  drawString(4, 86, yb, GxEPD_BLACK);
  char tb[8]; snprintf(tb, sizeof(tb), "%02d:%02d", now->tm_hour, now->tm_min);
  drawString(4, SCREEN_HEIGHT - 4, tb, GxEPD_RED);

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
