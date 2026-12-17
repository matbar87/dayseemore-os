#include "host_canvas.h"
#include <math.h>
#include <stdio.h>
#include <algorithm>

namespace {

uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

// Metryki czcionki VLW liczone tak jak TFT_eSPI::loadMetrics().
struct Vlw {
  const uint8_t* base;
  int count, ascent, descent, maxAscent, maxDescent, yAdvance, spaceWidth;
  explicit Vlw(const uint8_t* f) : base(f) {
    count = be32(f);
    ascent = be32(f + 16);
    descent = be32(f + 20);
    maxAscent = ascent;
    maxDescent = descent;
    for (int i = 0; i < count; i++) {
      const uint8_t* g = f + 24 + i * 28;
      const int code = be32(g), h = be32(g + 4), dy = (int32_t)be32(g + 16);
      if (((code > 0x20 && code < 0xA0 && code != 0x7F) || code > 0xFF) && h - dy > maxDescent) maxDescent = h - dy;
    }
    yAdvance = maxAscent + maxDescent;
    spaceWidth = (ascent + descent) * 2 / 7;
  }
  struct G { int code, h, w, adv, dy, dx; const uint8_t* bmp; };
  bool find(int code, G& out) const {
    const uint8_t* bmp = base + 24 + count * 28;
    for (int i = 0; i < count; i++) {
      const uint8_t* g = base + 24 + i * 28;
      G cur{(int)be32(g), (int)be32(g + 4), (int)be32(g + 8), (int)be32(g + 12), (int32_t)be32(g + 16),
            (int32_t)be32(g + 20), bmp};
      if (cur.code == code) { out = cur; return true; }
      bmp += cur.w * cur.h;
    }
    return false;
  }
};

int decodeUtf8(const char*& s) {
  const uint8_t c = *s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return ((c & 0x1F) << 6) | (*s++ & 0x3F);
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) {
    int v = ((c & 0x0F) << 12) | ((s[0] & 0x3F) << 6) | (s[1] & 0x3F);
    s += 2;
    return v;
  }
  return c;
}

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

int HostCanvas::textWidth(const char* s, const uint8_t* font) {
  // jak TFT_eSPI::textWidth() dla czcionek wygładzanych
  Vlw f(font);
  int w = 0;
  while (*s) {
    const int code = decodeUtf8(s);
    if (code == 0x20) { w += f.spaceWidth; continue; }
    Vlw::G g;
    if (f.find(code, g)) {
      if (w == 0 && g.dx < 0) w -= g.dx;
      if (*s) w += g.adv;
      else w += g.dx + g.w;
    } else {
      w += f.spaceWidth + 1;
    }
  }
  return w;
}

void HostCanvas::text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
                      int padding, bool fill) {
  Vlw f(font);
  const int cwidth = textWidth(s, font), cheight = f.yAdvance, baseline = f.maxAscent;
  int px = x, py = y, align = 0;  // 0 lewo, 1 środek, 2 prawo
  switch (datum) {
    case TC: px -= cwidth / 2; align = 1; break;
    case TR: px -= cwidth; align = 2; break;
    case ML: py -= cheight / 2; break;
    case MC: px -= cwidth / 2; py -= cheight / 2; align = 1; break;
    case MR: px -= cwidth; py -= cheight / 2; align = 2; break;
    case BL: py -= cheight; break;
    case BC: px -= cwidth / 2; py -= cheight; align = 1; break;
    case BR: px -= cwidth; py -= cheight; align = 2; break;
    case L_BASE: py -= baseline; break;
    case C_BASE: px -= cwidth / 2; py -= baseline; align = 1; break;
    case R_BASE: px -= cwidth; py -= baseline; align = 2; break;
    default: break;
  }
  // tło pod tekstem (TFT_eSPI z fillbg wypełnia pole każdego glifu na całą wysokość wiersza)
  int cx = px;
  const char* p = s;
  while (fill && *p) {
    const int code = decodeUtf8(p);
    Vlw::G g;
    const int adv = code == 0x20 ? f.spaceWidth : (f.find(code, g) ? g.adv : f.spaceWidth + 1);
    fillRect(cx, py, adv, cheight, bg);
    cx += adv;
  }
  if (fill && padding > cwidth) {
    const int extra = padding - cwidth;
    if (align == 0) fillRect(px + cwidth, py, extra, cheight, bg);
    else if (align == 1) { fillRect(px - extra / 2, py, extra / 2, cheight, bg); fillRect(px + cwidth, py, extra / 2, cheight, bg); }
    else fillRect(px - extra, py, extra, cheight, bg);
  }
  // glify
  cx = px;
  p = s;
  while (*p) {
    const int code = decodeUtf8(p);
    if (code == 0x20) { cx += f.spaceWidth; continue; }
    Vlw::G g;
    if (!f.find(code, g)) { cx += f.spaceWidth + 1; continue; }
    if (cx == 0) cx -= g.dx;
    const int top = py + f.maxAscent - g.dy, left = cx + g.dx;
    for (int j = 0; j < g.h; j++)
      for (int i = 0; i < g.w; i++) {
        const uint8_t a = g.bmp[j * g.w + i];
        if (a) put(left + i, top + j, a == 255 ? fg : blend565(a, fg, bg));
      }
    cx += g.adv;
  }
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
