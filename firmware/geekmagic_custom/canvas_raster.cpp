#include "canvas_raster.h"
#include <math.h>
#include "font_render.h"

// ESP8266 nie ma jednostki zmiennoprzecinkowej, dlatego kształty liczone są na liczbach całkowitych
// w 1/32 piksela (Q5). Współrzędne do ok. +-700 px mieszczą się w int32 także po podniesieniu do kwadratu.
namespace {
const int Q = 32;

int q5(float v) { return (int)lroundf(v * Q); }

// Krycie piksela: d = odległość jego środka od krawędzi kształtu (Q5, dodatnia = w środku).
uint8_t coverage(int d) {
  const int a = (d + Q / 2) * 8;
  return a <= 0 ? 0 : a > 255 ? 255 : a;
}
}  // namespace

void RasterCanvas::blend(int x, int y, uint8_t alpha, uint16_t c, uint32_t bg) {
  if (!alpha) return;
  if (alpha < 255) c = blend565(alpha, c, bg == BG_READ ? under(x, y) : (uint16_t)bg);
  rect(x, y, 1, 1, c);
}

void RasterCanvas::fillRoundRect(int x, int y, int w, int h, int r, uint16_t c, uint32_t bg) {
  if (r > w / 2) r = w / 2;
  if (r > h / 2) r = h / 2;
  if (r < 0) r = 0;
  for (int j = 0; j < r; j++) {
    int full = r;  // pierwsza w całości pokryta kolumna w tym wierszu narożnika
    for (int i = 0; i < r; i++) {
      const int dx = 2 * (r - i) - 1, dy = 2 * (r - j) - 1;  // środki pikseli, w połówkach
      const uint8_t a = coverage(r * Q - (int)(sqrtf(dx * dx + dy * dy) * (Q / 2)));
      if (a == 255) {
        full = i;
        break;
      }
      blend(x + i, y + j, a, c, bg);
      blend(x + w - 1 - i, y + j, a, c, bg);
      blend(x + i, y + h - 1 - j, a, c, bg);
      blend(x + w - 1 - i, y + h - 1 - j, a, c, bg);
    }
    rect(x + full, y + j, w - 2 * full, 1, c);
    rect(x + full, y + h - 1 - j, w - 2 * full, 1, c);
  }
  rect(x, y + r, w, h - 2 * r, c);
}

// Gruba linia z zaokrąglonymi końcami (przy zerowej długości: koło).
void RasterCanvas::wideLine(float fx0, float fy0, float fx1, float fy1, float w, uint16_t c, uint32_t bg) {
  const int x0 = q5(fx0), y0 = q5(fy0), x1 = q5(fx1), y1 = q5(fy1), r = q5(w / 2);
  const int dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy;
  const float invLen = len2 ? 1 / sqrtf(len2) : 0;
  const int out = r + Q / 2, in = r > Q / 2 ? r - Q / 2 : 0;  // poza out nic, wewnątrz in pełne krycie
  const int ax = (x0 < x1 ? x0 : x1) - out, bx = (x0 < x1 ? x1 : x0) + out;
  const int ay = (y0 < y1 ? y0 : y1) - out, by = (y0 < y1 ? y1 : y0) + out;
  const int left = ax >> 5, right = (bx >> 5) + 1, bottom = (by >> 5) + 1;
  // Rzut na linię i odległość od niej zmieniają się o stałą na piksel - wystarcza dodawanie.
  const int cIn = (int)((float)in / (invLen ? invLen : 1)), cOut = (int)((float)out / (invLen ? invLen : 1));
  for (int j = ay >> 5; j <= bottom; j++) {
    const int ey = j * Q - y0;
    int ex = left * Q - x0;
    int dot = ex * dx + ey * dy, cross = ex * dy - ey * dx;
    int run = 0;       // długość bieżącego odcinka pełnego krycia
    bool seen = false;
    for (int i = left; i <= right; i++, ex += Q, dot += Q * dx, cross += Q * dy) {
      uint8_t a;
      if (dot > 0 && dot < len2) {
        const int k = cross < 0 ? -cross : cross;
        a = k >= cOut ? 0 : k <= cIn && r > Q / 2 ? 255 : coverage(r - (int)(k * invLen));
      } else {
        const int px = dot <= 0 ? ex : ex - dx, py = dot <= 0 ? ey : ey - dy;
        const int d2 = px * px + py * py;
        a = d2 >= out * out ? 0 : d2 <= in * in && r > Q / 2 ? 255 : coverage(r - (int)sqrtf(d2));
      }
      if (a == 255) {
        run++;
        seen = true;
        continue;
      }
      if (run) rect(i - run, j, run, 1, c);
      run = 0;
      if (a) {
        blend(i, j, a, c, bg);
        seen = true;
      } else if (seen) break;  // kształt jest wypukły: dalej w tym wierszu już nic nie ma
    }
    if (run) rect(right + 1 - run, j, run, 1, c);
  }
}

void RasterCanvas::fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
  const int X[3] = {x0, x1, x2}, Y[3] = {y0, y1, y2};
  int top = y0, bottom = y0;
  for (int e = 1; e < 3; e++) {
    if (Y[e] < top) top = Y[e];
    if (Y[e] > bottom) bottom = Y[e];
  }
  for (int y = top; y <= bottom; y++) {
    int lo = 32767, hi = -32768;
    for (int e = 0; e < 3; e++) {
      int a = e, b = (e + 1) % 3;
      if (Y[a] > Y[b]) {
        const int t = a;
        a = b;
        b = t;
      }
      if (y < Y[a] || y > Y[b]) continue;
      const int h = Y[b] - Y[a];
      const int xa = h ? X[a] + (X[b] - X[a]) * (y - Y[a]) / h : X[a], xb = h ? xa : X[b];
      if (xa < lo) lo = xa;
      if (xb < lo) lo = xb;
      if (xa > hi) hi = xa;
      if (xb > hi) hi = xb;
    }
    if (hi >= lo) rect(lo, y, hi - lo + 1, 1, c);
  }
}

namespace {
struct RasterSink : FontRender::Sink {
  RasterCanvas& g;
  explicit RasterSink(RasterCanvas& t) : g(t) {}
  void hline(int x, int y, int w, uint16_t c) override { g.rect(x, y, w, 1, c); }
  void rect(int x, int y, int w, int h, uint16_t c) override { g.rect(x, y, w, h, c); }
};
}  // namespace

void RasterCanvas::text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
                        int padding, bool fill) {
  RasterSink sink(*this);
  FontRender::draw(sink, s, x, y, font, fg, bg, datum, padding, fill);
}

void RasterCanvas::textScaled(const char* s, int x, int base, const uint8_t* font, int pct, uint16_t fg, uint16_t bg) {
  RasterSink sink(*this);
  FontRender::drawScaled(sink, s, x, base, font, pct, fg, bg);
}

int RasterCanvas::textWidth(const char* s, const uint8_t* font) { return FontRender::textWidth(font, s); }
