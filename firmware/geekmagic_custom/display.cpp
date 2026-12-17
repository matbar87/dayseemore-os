#include "display.h"
#include "config.h"
#include <TFT_eSPI.h>
#include <time.h>

static TFT_eSPI tft;
static bool clockEnabled = false;
static time_t lastDrawn = 0;

void Display::begin() {
  // Podświetlenie aktywne stanem niskim: najpierw wyłącz, żeby nie migało śmieciami z RAM ekranu.
  pinMode(PIN_BACKLIGHT, OUTPUT);
  digitalWrite(PIN_BACKLIGHT, HIGH);
  analogWriteRange(1023);
  analogWriteFreq(1000);
  tft.init();
  tft.setRotation(0);
  tft.fillScreen(TFT_BLACK);
}

void Display::setBrightness(int percent) {
  percent = constrain(percent, 0, 100);
  // inverted: 1023 = wyłączone, 0 = pełna jasność
  analogWrite(PIN_BACKLIGHT, 1023 - (percent * 1023) / 100);
}

void Display::showMessage(const String& title, const String& line1, const String& line2, uint16_t color) {
  clockEnabled = false;
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(color, TFT_BLACK);
  tft.drawString(title, 120, 70, 4);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(line1, 120, 130, 2);
  tft.drawString(line2, 120, 160, 2);
}

void Display::showStatus(const String& host, const String& ip, bool apMode) {
  tft.fillScreen(TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(apMode ? TFT_ORANGE : TFT_DARKGREY, TFT_BLACK);
  tft.drawString(apMode ? String(F("AP: " FALLBACK_AP_SSID)) : host, 120, 200, 2);
  tft.drawString(ip, 120, 222, 2);
  clockEnabled = true;
  lastDrawn = 0;
}

void Display::loop() {
  if (!clockEnabled) return;
  time_t now = time(nullptr);
  if (now == lastDrawn) return;
  lastDrawn = now;
  tft.setTextDatum(MC_DATUM);
  if (now < 1600000000) {  // brak synchronizacji NTP
    tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
    tft.drawString(F("--:--"), 120, 95, 7);
    return;
  }
  struct tm t;
  localtime_r(&now, &t);
  char buf[16];
  snprintf(buf, sizeof(buf), "%02d:%02d", t.tm_hour, t.tm_min);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.drawString(buf, 120, 95, 7);   // font 7: 7-segmentowy, rysowany z tłem -> bez migotania
  static const char* const days[] = {"Nd", "Pn", "Wt", "Sr", "Cz", "Pt", "So"};
  snprintf(buf, sizeof(buf), " %s %02d.%02d  :%02d ", days[t.tm_wday], t.tm_mday, t.tm_mon + 1, t.tm_sec);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString(buf, 120, 150, 4);
}
