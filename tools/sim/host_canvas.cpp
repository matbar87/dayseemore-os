#include "host_canvas.h"
#include "font_render.h"
#include <math.h>
#include <stdio.h>
#include <algorithm>

namespace {

float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

}  // namespace

void HostCanvas::put(int x, int y, uint16_t c) {
  if (x >= 0 && y >= 0 && x < w_ && y < h_) px_[y * w_ + x] = c;
}

void HostCanvas::blendPx(int x, int y, float a, uint16_t c, uint32_t bg) {
  if (x < 0 || y < 0 || x >= w_ || y >= h_ || a <= 0) return;
  const uint16_t b = bg == BG_READ ? px_[y * w_ + x] : (uint16_t)bg;
  px_[y * w_ + x] = a >= 1 ? c : blend565((uint8_t)(a * 255 + 0.5f), c, b);
}

void HostCanvas::fillRect(int x, int y, int w, int h, uint16_t c) {
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) put(i, j, c);
}

void HostCanvas::fillRoundRect(int x, int y, int w, int h, int r, uint16_t c, uint32_t bg) {
  // odległość od zaokrąglonego prostokąta (SDF), krawędź wygładzona na ~1 px
  const float cx = x + w / 2.0f, cy = y + h / 2.0f, hx = w / 2.0f - r, hy = h / 2.0f - r;
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++) {
      const float qx = fabsf(i + 0.5f - cx) - hx, qy = fabsf(j + 0.5f - cy) - hy;
      const float ox = std::max(qx, 0.0f), oy = std::max(qy, 0.0f);
      const float d = sqrtf(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.0f) - r;
      blendPx(i, j, clamp01(0.5f - d), c, bg);
    }
}

void HostCanvas::wideLine(float x0, float y0, float x1, float y1, float w, uint16_t c, uint32_t bg) {
  const float r = w / 2;
  const int minx = (int)floorf(std::min(x0, x1) - r - 1), maxx = (int)ceilf(std::max(x0, x1) + r + 1);
  const int miny = (int)floorf(std::min(y0, y1) - r - 1), maxy = (int)ceilf(std::max(y0, y1) + r + 1);
  const float dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
  for (int j = miny; j <= maxy; j++)
    for (int i = minx; i <= maxx; i++) {
      // TFT_eSPI liczy odległość od środka piksela w punkcie (i, j)
      float t = len2 > 0 ? ((i - x0) * dx + (j - y0) * dy) / len2 : 0;
      t = clamp01(t);
      const float ex = i - (x0 + t * dx), ey = j - (y0 + t * dy);
      blendPx(i, j, clamp01(r + 0.5f - sqrtf(ex * ex + ey * ey)), c, bg);
    }
}

void HostCanvas::fillCircle(float x, float y, float r, uint16_t c, uint32_t bg) { wideLine(x, y, x, y, r * 2, c, bg); }

void HostCanvas::fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
  const int minx = std::min({x0, x1, x2}), maxx = std::max({x0, x1, x2});
  const int miny = std::min({y0, y1, y2}), maxy = std::max({y0, y1, y2});
  auto edge = [](int ax, int ay, int bx, int by, int px, int py) { return (bx - ax) * (py - ay) - (by - ay) * (px - ax); };
  const int area = edge(x0, y0, x1, y1, x2, y2);
  for (int j = miny; j <= maxy; j++)
    for (int i = minx; i <= maxx; i++) {
      int a = edge(x1, y1, x2, y2, i, j), b = edge(x2, y2, x0, y0, i, j), d = edge(x0, y0, x1, y1, i, j);
      if (area < 0) { a = -a; b = -b; d = -d; }
      if (a >= 0 && b >= 0 && d >= 0) put(i, j, c);
    }
}

namespace {
struct HostSink : FontRender::Sink {
  HostCanvas& c;
  explicit HostSink(HostCanvas& h) : c(h) {}
  void hline(int x, int y, int w, uint16_t col) override { c.fillRect(x, y, w, 1, col); }
  void rect(int x, int y, int w, int h, uint16_t col) override { c.fillRect(x, y, w, h, col); }
};
}  // namespace

int HostCanvas::textWidth(const char* s, const uint8_t* font) { return FontRender::textWidth(font, s); }

void HostCanvas::text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
                      int padding, bool fill) {
  HostSink sink(*this);
  FontRender::draw(sink, s, x, y, font, fg, bg, datum, padding, fill);
}

void HostCanvas::pushLayer(Canvas* layer, int x, int y) {
  HostCanvas* l = static_cast<HostCanvas*>(layer);
  for (int j = 0; j < l->h_; j++)
    for (int i = 0; i < l->w_; i++) put(x + i, y + j, l->px_[j * l->w_ + i]);
}

bool HostCanvas::writePpm(const char* path, int scale) const {
  FILE* f = fopen(path, "wb");
  if (!f) return false;
  fprintf(f, "P6\n%d %d\n255\n", w_ * scale, h_ * scale);
  for (int y = 0; y < h_ * scale; y++)
    for (int x = 0; x < w_ * scale; x++) {
      const uint16_t c = px_[(y / scale) * w_ + x / scale];
      const uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 0x1F) * 255 / 31), (uint8_t)(((c >> 5) & 0x3F) * 255 / 63),
                              (uint8_t)((c & 0x1F) * 255 / 31)};
      fwrite(rgb, 1, 3, f);
    }
  fclose(f);
  return true;
}
