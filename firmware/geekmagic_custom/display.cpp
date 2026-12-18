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

// Krzywe gamma ST7789 (rejestry PVGAMCTRL 0xE0 / NVGAMCTRL 0xE1, po 14 bajtów). Ciemne kolory
// (karty) na części matryc świecą za jasno albo w złym odcieniu - wtedy pomaga inna krzywa.
// 0: TFT_eSPI (domyślna), 1: wartości fabryczne ST7789, 2: Waveshare, 3: głębsze cienie.
static const uint8_t GAMMA[4][2][14] PROGMEM = {
    {{0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x32, 0x44, 0x42, 0x06, 0x0E, 0x12, 0x14, 0x17},
     {0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x31, 0x54, 0x47, 0x0E, 0x1C, 0x17, 0x1B, 0x1E}},
    {{0xD0, 0x00, 0x02, 0x07, 0x0B, 0x1A, 0x31, 0x54, 0x40, 0x29, 0x12, 0x12, 0x12, 0x17},
     {0xD0, 0x00, 0x02, 0x07, 0x05, 0x25, 0x2D, 0x44, 0x45, 0x1C, 0x18, 0x16, 0x1C, 0x1D}},
    {{0xD0, 0x04, 0x0D, 0x11, 0x13, 0x2B, 0x3F, 0x54, 0x4C, 0x18, 0x0D, 0x0B, 0x1F, 0x23},
     {0xD0, 0x04, 0x0C, 0x11, 0x13, 0x2C, 0x3F, 0x44, 0x51, 0x2F, 0x1F, 0x1F, 0x20, 0x23}},
    {{0xD0, 0x08, 0x11, 0x08, 0x0C, 0x15, 0x39, 0x33, 0x50, 0x36, 0x13, 0x14, 0x29, 0x2D},
     {0xD0, 0x08, 0x10, 0x08, 0x06, 0x06, 0x39, 0x44, 0x51, 0x0B, 0x16, 0x14, 0x2F, 0x31}},
};

void Display::setGamma(int mode) {
  mode = constrain(mode, 0, 3);
  for (int n = 0; n < 2; n++) {
    tft.writecommand(n ? ST7789_NVGAMCTRL : ST7789_PVGAMCTRL);
    for (int i = 0; i < 14; i++) tft.writedata(pgm_read_byte(&GAMMA[mode][n][i]));
  }
}

// Ekran startowy: znak (słońce/oko - „zobacz więcej”), nazwa, podtytuł i hasło marki, wersja i stan.
void Display::splash(const char* status, const Theme& t) {
  Canvas& c = tftCanvas;
  const uint16_t bg = rgb565(t.bg), acc = rgb565(t.accent), warm = rgb565(t.warm);
  c.fillRect(0, 0, 240, 240, bg);
  c.fillCircle(120, 62, 26, acc, bg);
  c.fillCircle(120, 62, 20, bg, acc);
  c.fillCircle(120, 62, 10, warm, bg);
  const int w1 = c.textWidth("Dayseemore", FONT_TEXT), w2 = c.textWidth(" OS", FONT_TEXT), x = 120 - (w1 + w2) / 2;
  c.text("Dayseemore", x, 124, FONT_TEXT, rgb565(t.text), bg, L_BASE);
  c.text(" OS", x + w1, 124, FONT_TEXT, acc, bg, L_BASE);
  c.text("SMART DISPLAY FIRMWARE", 120, 146, FONT_SMALL, rgb565(t.muted), bg, C_BASE);
  c.text("More to see. Every day.", 120, 176, FONT_SMALL, acc, bg, C_BASE);
  c.text(status, 120, 222, FONT_SMALL, rgb565(t.muted), bg, C_BASE);
}

void Display::message(const char* title, const char* line1, const char* line2, const Theme& t) {
  Canvas& c = tftCanvas;  // domyślne argumenty text() są zadeklarowane w interfejsie Canvas
  const uint16_t bg = rgb565(t.bg);
  c.fillRect(0, 0, 240, 240, bg);
  c.text(title, 120, 100, FONT_TEXT, rgb565(t.accent), bg, C_BASE);
  if (line1) c.text(line1, 120, 136, FONT_SMALL, rgb565(t.text), bg, C_BASE);
  if (line2) c.text(line2, 120, 160, FONT_SMALL, rgb565(t.muted), bg, C_BASE);
}
