// Canvas dla PC: bufor RGB565, kształty i tekst z tego samego kodu co na urządzeniu (canvas_raster.cpp).
#pragma once
#include <vector>
#include "canvas_raster.h"

class HostCanvas : public RasterCanvas {
 public:
  HostCanvas(int w, int h) : w_(w), h_(h), px_(w * h, 0) {}
  int width() const { return w_; }
  int height() const { return h_; }
  uint16_t pixel(int x, int y) const { return px_[y * w_ + x]; }

  void rect(int x, int y, int w, int h, uint16_t c) override;
  Canvas* createLayer(int w, int h) override { return new HostCanvas(w, h); }
  void pushLayer(Canvas* layer, int x, int y) override;
  void deleteLayer(Canvas* layer) override { delete layer; }

  bool writePpm(const char* path, int scale = 1) const;

 protected:
  uint16_t under(int x, int y) const override { return x >= 0 && y >= 0 && x < w_ && y < h_ ? pixel(x, y) : 0; }

 private:
  void put(int x, int y, uint16_t c) {
    if (x >= 0 && y >= 0 && x < w_ && y < h_) px_[y * w_ + x] = c;
  }
  int w_, h_;
  std::vector<uint16_t> px_;
};
