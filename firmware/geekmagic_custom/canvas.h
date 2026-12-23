// Minimalny interfejs rysowania używany przez kod ekranu (screen.cpp).
// Implementacje: canvas_tft.cpp (urządzenie) i tools/sim/host_canvas.cpp (symulator na PC),
// dzięki czemu ten sam kod układu ekranu można obejrzeć jako PNG przed wgraniem.
#pragma once
#include <stdint.h>

// Punkt zaczepienia tekstu.
enum TextDatum : uint8_t {
  TL = 0, TC = 1, TR = 2, ML = 3, MC = 4, MR = 5, BL = 6, BC = 7, BR = 8,
  L_BASE = 9, C_BASE = 10, R_BASE = 11
};

// Dla kształtów wygładzanych: "tło" = odczytaj piksel spod spodu (tylko na warstwie/sprite'cie!).
static const uint32_t BG_READ = 0x00FFFFFF;

// Koniec tła całego ekranu: obraz jest przesuwany w górę (najwyżej o 12 px), więc tło sięga poniżej wiersza 239.
static const int SCREEN_END = 256;

class Canvas {
 public:
  virtual ~Canvas() {}
  virtual void fillRect(int x, int y, int w, int h, uint16_t c) = 0;
  // Kształty wygładzane: krawędź mieszana z kolorem bg (albo z odczytanym pikselem, gdy bg == BG_READ).
  virtual void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c, uint32_t bg) = 0;
  virtual void fillCircle(float x, float y, float r, uint16_t c, uint32_t bg) = 0;
  virtual void wideLine(float x0, float y0, float x1, float y1, float w, uint16_t c, uint32_t bg) = 0;
  virtual void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) = 0;
  // Tekst UTF-8 czcionką VLW (fonts.h), wygładzany względem koloru bg.
  // fill=true: całe pole tekstu (i padding) jest zamalowywane kolorem bg - nadpisanie starej wartości
  //            nie migocze i nie zostawia śladów (zegar, data).
  // fill=false: rysowane są tylko litery (tekst na świeżo zamalowanym kafelku; pola mogą na siebie zachodzić).
  virtual void text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg,
                    TextDatum datum, int padding = 0, bool fill = true) = 0;
  // Tekst powiększony (pct = 100-250 %) od x, na tle bg; do dużych cyfr zegara nocnego bez osobnej czcionki.
  virtual void textScaled(const char* s, int x, int base, const uint8_t* font, int pct, uint16_t fg, uint16_t bg) = 0;
  virtual int textWidth(const char* s, const uint8_t* font) = 0;

  // Warstwa pozaekranowa (na urządzeniu: sprite 16 bit) - do ikon z nakładającymi się kształtami.
  virtual Canvas* createLayer(int w, int h) = 0;
  virtual void pushLayer(Canvas* layer, int x, int y) = 0;
  virtual void deleteLayer(Canvas* layer) = 0;
};

static inline uint16_t rgb565(uint32_t rgb) {
  return ((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F);
}

// Mieszanie kolorów (alpha 0..255: 255 = fg).
static inline uint16_t blend565(uint8_t alpha, uint16_t fg, uint16_t bg) {
  uint32_t rxb = bg & 0xF81F;
  rxb += ((fg & 0xF81F) - rxb) * (alpha >> 2) >> 6;
  uint32_t xgx = bg & 0x07E0;
  xgx += ((fg & 0x07E0) - xgx) * alpha >> 8;
  return (rxb & 0xF81F) | (xgx & 0x07E0);
}
