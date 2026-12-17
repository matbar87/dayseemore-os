// Canvas na urządzeniu: TFT_eSPI (ekran) albo TFT_eSprite (warstwa w RAM).
#pragma once
#include <TFT_eSPI.h>
#include "canvas.h"

class TftCanvas : public Canvas {
 public:
  // self != nullptr: ten canvas rysuje do sprite'a (warstwy nakłada się wtedy na sprite, nie na ekran)
  explicit TftCanvas(TFT_eSPI& g, TFT_eSprite* self = nullptr) : g_(g), self_(self) {}
  void fillRect(int x, int y, int w, int h, uint16_t c) override {
    // Prostokąt sięgający dolnej krawędzi zamalowuje też pas odsłonięty przez przesunięcie.
    if (dy_ > 0 && y + h >= 240) h += dy_;
    g_.fillRect(x, y - dy_, w, h, c);
  }
  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c, uint32_t bg) override {
    g_.fillSmoothRoundRect(x, y - dy_, w, h, r, c, bg);
  }
  void fillCircle(float x, float y, float r, uint16_t c, uint32_t bg) override { g_.drawSpot(x, y - dy_, r, c, bg); }
  void wideLine(float x0, float y0, float x1, float y1, float w, uint16_t c, uint32_t bg) override {
    g_.drawWideLine(x0, y0 - dy_, x1, y1 - dy_, w, c, bg);
  }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) override {
    g_.fillTriangle(x0, y0 - dy_, x1, y1 - dy_, x2, y2 - dy_, c);
  }
  void text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
            int padding, bool fill) override;
  int textWidth(const char* s, const uint8_t* font) override;
  Canvas* createLayer(int w, int h) override;
  void pushLayer(Canvas* layer, int x, int y) override;
  void deleteLayer(Canvas* layer) override;

  TFT_eSPI& gfx() { return g_; }
  // Przesunięcie całego obrazu w górę o dy pikseli (obudowa zasłania dolny pas matrycy).
  void setShift(int dy) { dy_ = dy; }
  TFT_eSprite* sprite();
  // Samodzielny sprite (zwalniać przez deleteLayer na dowolnym TftCanvas); nullptr, gdy brak RAM.
  static TftCanvas* newSprite(TFT_eSPI& parent, int w, int h);

 private:
  void useFont(const uint8_t* font);

 public:
  // Zwalnia tablice załadowanej czcionki (~1-2 KB RAM); następny tekst załaduje ją ponownie.
  void releaseFont();

 private:
  TFT_eSPI& g_;
  TFT_eSprite* self_;
  const uint8_t* font_ = nullptr;
  int dy_ = 0;  // aktualnie załadowana czcionka (ładowanie kosztuje malloc + parsowanie)
};

// Canvas przesunięty w pionie: rysuje pas ekranu [dy, dy + wysokość) do sprite'a.
// Służy do zrzutu ekranu dla panelu (ekran ST7789 nie pozwala odczytać pamięci obrazu).
class ShiftedCanvas : public Canvas {
 public:
  ShiftedCanvas(Canvas& in, int dy) : in_(in), dy_(dy) {}
  void fillRect(int x, int y, int w, int h, uint16_t c) override { in_.fillRect(x, y - dy_, w, h, c); }
  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c, uint32_t bg) override {
    in_.fillRoundRect(x, y - dy_, w, h, r, c, bg);
  }
  void fillCircle(float x, float y, float r, uint16_t c, uint32_t bg) override { in_.fillCircle(x, y - dy_, r, c, bg); }
  void wideLine(float x0, float y0, float x1, float y1, float w, uint16_t c, uint32_t bg) override {
    in_.wideLine(x0, y0 - dy_, x1, y1 - dy_, w, c, bg);
  }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) override {
    in_.fillTriangle(x0, y0 - dy_, x1, y1 - dy_, x2, y2 - dy_, c);
  }
  void text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
            int padding, bool fill) override {
    in_.text(s, x, y - dy_, font, fg, bg, datum, padding, fill);
  }
  int textWidth(const char* s, const uint8_t* font) override { return in_.textWidth(s, font); }
  Canvas* createLayer(int w, int h) override { return in_.createLayer(w, h); }
  void pushLayer(Canvas* layer, int x, int y) override { in_.pushLayer(layer, x, y - dy_); }
  void deleteLayer(Canvas* layer) override { in_.deleteLayer(layer); }

 private:
  Canvas& in_;
  int dy_;
};
