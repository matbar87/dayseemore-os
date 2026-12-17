#include "display.h"
#include "config.h"
#include "fonts.h"

// Pusty system plików zamiast SPIFFS (patrz tools/tft_no_spiffs.h) - nigdy nie jest używany.
fs::FS TFT_NO_FS{fs::FSImplPtr()};

static TFT_eSPI tft;
static TftCanvas tftCanvas(tft);
static int currentBrightness = -1;

void Display::begin() {
  // Podświetlenie aktywne stanem niskim: najpierw wyłącz, żeby nie było widać śmieci z RAM ekranu.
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
  if (percent == currentBrightness) return;
  currentBrightness = percent;
  // inverted: 1023 = wyłączone, 0 = pełna jasność
  analogWrite(PIN_BACKLIGHT, 1023 - (percent * 1023) / 100);
}

int Display::brightness() { return currentBrightness; }

TftCanvas& Display::canvas() { return tftCanvas; }

void Display::swapRedBlue(bool swap) {
  // MADCTL dla rotacji 0 to sam bit kolejności kolorów; bit 3 (0x08) zamienia R z B.
  tft.writecommand(ST7789_MADCTL);
  tft.writedata(swap ? (TFT_MAD_COLOR_ORDER ^ 0x08) : TFT_MAD_COLOR_ORDER);
}

void Display::message(const char* title, const char* line1, const char* line2, const Theme& t) {
  Canvas& c = tftCanvas;  // domyślne argumenty text() są zadeklarowane w interfejsie Canvas
  const uint16_t bg = rgb565(t.bg);
  c.fillRect(0, 0, 240, 240, bg);
  c.text(title, 120, 100, FONT_TEXT, rgb565(t.accent), bg, C_BASE);
  if (line1) c.text(line1, 120, 136, FONT_SMALL, rgb565(t.text), bg, C_BASE);
  if (line2) c.text(line2, 120, 160, FONT_SMALL, rgb565(t.muted), bg, C_BASE);
}
