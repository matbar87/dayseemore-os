#include "canvas_tft.h"
#include <new>
#include "st7789.h"

namespace {
// Przycięcie odcinka [a, a+n) do [0, max); zwraca, ile pominięto na początku.
int clip(int& a, int& n, int max) {
  const int skip = a < 0 ? -a : 0;
  a += skip;
  n -= skip;
  if (a + n > max) n = max - a;
  return skip;
}
}  // namespace

void TftCanvas::rect(int x, int y, int w, int h, uint16_t c) {
  y -= dy_;
  clip(x, w, w_);
  clip(y, h, h_);
  if (w <= 0 || h <= 0) return;
  if (!px_) {
    St7789::window(x, y, w, h);
    St7789::fill(c, (uint32_t)w * h);
    return;
  }
  for (uint16_t* row = px_ + y * w_ + x; h--; row += w_)
    for (int i = 0; i < w; i++) row[i] = c;
}

TftCanvas* TftCanvas::newLayer(int w, int h) {
  uint16_t* px = new (std::nothrow) uint16_t[w * h]();
  if (!px) return nullptr;  // za mało RAM: rysowanie pominie warstwę
  TftCanvas* t = new (std::nothrow) TftCanvas(w, h, px);
  if (!t) delete[] px;
  return t;
}

void TftCanvas::pushLayer(Canvas* layer, int x, int y) {
  if (!layer) return;
  const TftCanvas& l = *static_cast<TftCanvas*>(layer);
  int w = l.w_, h = l.h_;
  y -= dy_;
  const int sx = clip(x, w, w_), sy = clip(y, h, h_);
  if (w <= 0 || h <= 0) return;
  if (!px_) St7789::window(x, y, w, h);
  for (int j = 0; j < h; j++) {
    const uint16_t* row = l.px_ + (sy + j) * l.w_ + sx;
    if (px_) memcpy(px_ + (y + j) * w_ + x, row, w * 2);
    else St7789::push(row, w);
  }
}
