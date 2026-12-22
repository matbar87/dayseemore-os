// Canvas na urządzeniu: ekran (st7789) albo warstwa w RAM (bufor RGB565).
#pragma once
#include "canvas_raster.h"

class TftCanvas : public RasterCanvas {
 public:
  TftCanvas() {}  // ekran
  ~TftCanvas() override { delete[] px_; }
  void fillRect(int x, int y, int w, int h, uint16_t c) override {
    // Prostokąt sięgający dolnej krawędzi zamalowuje też pas odsłonięty przez przesunięcie.
    if (dy_ > 0 && y + h >= h_) h += dy_;
    rect(x, y, w, h, c);
  }
  void rect(int x, int y, int w, int h, uint16_t c) override;
  Canvas* createLayer(int w, int h) override { return newLayer(w, h); }
  void pushLayer(Canvas* layer, int x, int y) override;
  void deleteLayer(Canvas* layer) override { delete layer; }

  // Przesunięcie całego obrazu w górę o dy pikseli (obudowa zasłania dolny pas matrycy).
  void setShift(int dy) { dy_ = dy; }
  // Samodzielna warstwa (zwalniać przez deleteLayer na dowolnym canvasie); nullptr, gdy brak RAM.
  static TftCanvas* newLayer(int w, int h);
  uint16_t pixel(int x, int y) const { return px_[y * w_ + x]; }  // tylko warstwa

 protected:
  uint16_t under(int x, int y) const override {
    return px_ && x >= 0 && y >= 0 && x < w_ && y < h_ ? pixel(x, y) : 0;
  }

 private:
  TftCanvas(int w, int h, uint16_t* px) : w_(w), h_(h), px_(px) {}
  int w_ = 240, h_ = 240;
  uint16_t* px_ = nullptr;  // nullptr = ekran
  int dy_ = 0;              // przesunięcie obrazu w górę (tylko ekran)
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
  void textScaled(const char* s, int x, int base, const uint8_t* font, int pct, uint16_t fg, uint16_t bg) override {
    in_.textScaled(s, x, base - dy_, font, pct, fg, bg);
  }
  int textWidth(const char* s, const uint8_t* font) override { return in_.textWidth(s, font); }
  Canvas* createLayer(int w, int h) override { return in_.createLayer(w, h); }
  void pushLayer(Canvas* layer, int x, int y) override { in_.pushLayer(layer, x, y - dy_); }
  void deleteLayer(Canvas* layer) override { in_.deleteLayer(layer); }

 private:
  Canvas& in_;
  int dy_;
};
