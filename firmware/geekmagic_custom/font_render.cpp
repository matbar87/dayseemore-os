#include "font_render.h"
#include <Arduino.h>  // pgm_read_byte
#include <memory>
#include <new>

namespace {

uint16_t rd16(const uint8_t* p) { return pgm_read_byte(p) | (uint16_t)pgm_read_byte(p + 1) << 8; }

struct Glyph {
  int w, h, adv, dy, dx;
  const uint8_t* data;
};

struct Font {
  const uint8_t* f;
  int count, yAdv, base, space;
  explicit Font(const uint8_t* p)
      : f(p), count(rd16(p)), yAdv(pgm_read_byte(p + 2)), base(pgm_read_byte(p + 3)), space(pgm_read_byte(p + 4)) {}

  bool find(int code, Glyph& g) const {
    int lo = 0, hi = count - 1;
    while (lo <= hi) {  // tabela posortowana wg kodu
      const int mid = (lo + hi) / 2;
      const uint8_t* e = f + 6 + mid * 9;
      const int c = rd16(e);
      if (c < code) lo = mid + 1;
      else if (c > code) hi = mid - 1;
      else {
        g.w = pgm_read_byte(e + 2);
        g.h = pgm_read_byte(e + 3);
        g.adv = pgm_read_byte(e + 4);
        g.dy = (int8_t)pgm_read_byte(e + 5);
        g.dx = (int8_t)pgm_read_byte(e + 6);
        g.data = f + 6 + count * 9 + rd16(e + 7);
        return true;
      }
    }
    return false;
  }
};

int decodeUtf8(const char*& s) {
  const uint8_t c = *s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *s) return ((c & 0x1F) << 6) | (*s++ & 0x3F);
  if ((c & 0xF0) == 0xE0 && s[0] && s[1]) {
    const int v = ((c & 0x0F) << 12) | ((s[0] & 0x3F) << 6) | (s[1] & 0x3F);
    s += 2;
    return v;
  }
  return c;
}

// Dekoder RLE (opis formatu: tools/make_fonts.py, rle()).
struct Rle {
  const uint8_t* p;
  bool hi = true;
  uint8_t val = 0, run = 0, lit = 0;
  explicit Rle(const uint8_t* d) : p(d) {}
  uint8_t nib() {
    const uint8_t b = pgm_read_byte(p);
    if (hi) {
      hi = false;
      return b >> 4;
    }
    hi = true;
    p++;
    return b & 15;
  }
  uint8_t next() {
    if (run) {
      run--;
      return val;
    }
    if (lit) {
      lit--;
      return nib();
    }
    const uint8_t t = nib();
    if (t < 8) {
      val = 0;
      run = t;
      return 0;
    }
    if (t < 12) {
      val = 15;
      run = t - 8;
      return 15;
    }
    lit = t - 12;
    return nib();
  }
};

// Łączy kolejne piksele tego samego koloru w odcinki.
struct Runs {
  FontRender::Sink& out;
  int y = 0, x0 = 0, n = 0;
  uint16_t c = 0;
  explicit Runs(FontRender::Sink& o) : out(o) {}
  void px(int x, uint16_t col) {
    if (n && col == c && x == x0 + n) {
      n++;
      return;
    }
    flush();
    x0 = x;
    c = col;
    n = 1;
  }
  void flush() {
    if (n) out.hline(x0, y, n, c);
    n = 0;
  }
};

inline uint16_t shade(uint8_t a, uint16_t fg, uint16_t bg) {
  return a == 15 ? fg : blend565((uint8_t)(a * 17), fg, bg);
}

}  // namespace

int FontRender::textWidth(const uint8_t* font, const char* s) {
  const Font f(font);
  int w = 0;
  while (*s) {
    const int code = decodeUtf8(s);
    if (code == 0x20) {
      w += f.space;
      continue;
    }
    Glyph g;
    if (f.find(code, g)) {
      if (w == 0 && g.dx < 0) w -= g.dx;
      if (*s) w += g.adv;
      else w += g.dx + g.w;
    } else {
      w += f.space + 1;
    }
  }
  return w;
}

void FontRender::draw(Sink& out, const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg,
                      TextDatum datum, int padding, bool fill) {
  const Font f(font);
  const int cwidth = textWidth(font, s), cheight = f.yAdv;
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
    case L_BASE: py -= f.base; break;
    case C_BASE: px -= cwidth / 2; py -= f.base; align = 1; break;
    case R_BASE: px -= cwidth; py -= f.base; align = 2; break;
    default: break;
  }
  if (fill && padding > cwidth) {  // tło poza tekstem (stała szerokość pola: bez śladów dłuższej wartości)
    const int extra = padding - cwidth;
    if (align == 0) out.rect(px + cwidth, py, extra, cheight, bg);
    else if (align == 1) {
      const int left = x - padding / 2;  // pole zawsze w tym samym miejscu, także przy nieparzystej różnicy
      out.rect(left, py, px - left, cheight, bg);
      out.rect(px + cwidth, py, left + padding - px - cwidth, cheight, bg);
    } else out.rect(px - extra, py, extra, cheight, bg);
  }

  Runs runs(out);
  int cx = px;
  while (*s) {
    const int code = decodeUtf8(s);
    Glyph g;
    const bool has = code != 0x20 && f.find(code, g);
    const int adv = code == 0x20 ? f.space : (has ? g.adv : f.space + 1);
    if (!has) {
      if (fill) out.rect(cx, py, adv, cheight, bg);
      cx += adv;
      continue;
    }
    const int top = py + f.base - g.dy, left = cx + g.dx;
    Rle r(g.data);
    if (fill) {
      // Jedno przejście wiersz po wierszu (tło komórki + glif): zmiana cyfr bez migotania.
      for (int j = top; j < py; j++)  // wiersze glifu nad komórką (w praktyce nie występują)
        for (int i = 0; i < g.w; i++) r.next();
      const int x0 = cx < left ? cx : left, x1 = cx + adv > left + g.w ? cx + adv : left + g.w;
      for (int row = 0; row < cheight; row++) {
        runs.y = py + row;
        const int gy = runs.y - top;
        const bool inGlyph = gy >= 0 && gy < g.h;
        for (int xx = x0; xx < x1; xx++) {
          const uint8_t a = inGlyph && xx >= left && xx < left + g.w ? r.next() : 0;
          const bool inCell = xx >= cx && xx < cx + adv;
          if (a == 0 && !inCell) {
            runs.flush();
            continue;
          }
          runs.px(xx, a ? shade(a, fg, bg) : bg);
        }
        runs.flush();
      }
    } else {
      for (int j = 0; j < g.h; j++) {
        runs.y = top + j;
        for (int i = 0; i < g.w; i++) {
          const uint8_t a = r.next();
          if (a == 0) {
            runs.flush();
            continue;
          }
          runs.px(left + i, shade(a, fg, bg));
        }
        runs.flush();
      }
    }
    cx += adv;
  }
}

void FontRender::drawScaled(Sink& out, const char* s, int x, int base, const uint8_t* font, int pct, uint16_t fg,
                            uint16_t bg) {
  const Font f(font);
  Runs runs(out);
  const int step = 25600 / pct;  // krok po glifie na piksel ekranu, w 1/256
  int pos = x * 100;
  while (*s) {
    const int code = decodeUtf8(s);
    Glyph g;
    if (code == 0x20 || !f.find(code, g)) {
      pos += f.space * pct;
      continue;
    }
    std::unique_ptr<uint8_t[]> a(new (std::nothrow) uint8_t[g.w * g.h]);
    if (!a) return;
    Rle r(g.data);
    for (int i = 0; i < g.w * g.h; i++) a[i] = r.next();
    // Krycie 0-15 w punkcie glifu; poza nim 0.
    auto at = [&](int i, int j) { return i < 0 || j < 0 || i >= g.w || j >= g.h ? 0 : a[j * g.w + i]; };
    const int left = (pos + g.dx * pct) / 100, top = base - g.dy * pct / 100;
    for (int j = -1; j <= g.h * pct / 100 + 1; j++) {
      runs.y = top + j;
      const int sy = (2 * j + 1) * step / 2 - 128, y0 = sy >> 8, fy = sy & 255;
      for (int i = -1; i <= g.w * pct / 100 + 1; i++) {
        const int sx = (2 * i + 1) * step / 2 - 128, x0 = sx >> 8, fx = sx & 255;
        const int v = ((at(x0, y0) * (256 - fx) + at(x0 + 1, y0) * fx) * (256 - fy) +
                       (at(x0, y0 + 1) * (256 - fx) + at(x0 + 1, y0 + 1) * fx) * fy) >> 12;  // 0-240
        if (v < 8) runs.flush();
        else runs.px(left + i, v >= 232 ? fg : blend565(v, fg, bg));
      }
      runs.flush();
    }
    pos += g.adv * pct;
  }
}
