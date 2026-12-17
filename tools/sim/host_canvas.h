// Implementacja Canvas dla PC: bufor RGB565 + rysowanie odwzorowujące TFT_eSPI
// (czcionki VLW, metryki, mieszanie kolorów, wygładzanie kształtów).
#pragma once
#include <vector>
#include "canvas.h"

class HostCanvas : public Canvas {
 public:
  HostCanvas(int w, int h) : w_(w), h_(h), px_(w * h, 0) {}
  int width() const { return w_; }
  int height() const { return h_; }
  uint16_t pixel(int x, int y) const { return px_[y * w_ + x]; }

  void fillRect(int x, int y, int w, int h, uint16_t c) override;
  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c, uint32_t bg) override;
  void fillCircle(float x, float y, float r, uint16_t c, uint32_t bg) override;
  void wideLine(float x0, float y0, float x1, float y1, float w, uint16_t c, uint32_t bg) override;
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) override;
  void text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
            int padding, bool fill) override;
  int textWidth(const char* s, const uint8_t* font) override;
  Canvas* createLayer(int w, int h) override { return new HostCanvas(w, h); }
  void pushLayer(Canvas* layer, int x, int y) override;
  void deleteLayer(Canvas* layer) override { delete layer; }

  bool writePpm(const char* path, int scale = 1) const;

 private:
  void put(int x, int y, uint16_t c);
  void blendPx(int x, int y, float a, uint16_t c, uint32_t bg);
  int w_, h_;
  std::vector<uint16_t> px_;
};
