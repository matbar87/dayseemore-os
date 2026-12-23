// Wspólny styl ekranów: palety, nagłówek, licznik, pierścień i poziom pola (opis: screen_common.h).
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "screen.h"
#include "screen_common.h"
#include "schedule.h"
#include "pstr.h"

Screen::Style Screen::style;

namespace {
// Jasność 0-255 koloru RGB565.
int luma(uint16_t c) { return ((c >> 11) * 8 * 299 + (c >> 5 & 63) * 4 * 587 + (c & 31) * 8 * 114) / 1000; }
}  // namespace

Colors::Colors(const Theme& t)
    : bg(rgb565(t.bg)), text(rgb565(t.text)), muted(rgb565(t.muted)), accent(rgb565(t.accent)), cold(rgb565(t.cold)),
      warm(rgb565(t.warm)), alert(rgb565(0xF43F5E)), light(luma(bg) > 140) {
  // Kolor linii musi się odcinać od tła; na jasnym - być od niego ciemniejszy (w motywie Jasny jest biały).
  line = rgb565(t.card);
  const int d = luma(line) - luma(bg);
  if (light ? d > -8 : d > -8 && d < 8) line = blend565(72, muted, bg);
}

Colors Colors::on(uint16_t c) const {
  Colors r = *this;
  r.bg = c;
  r.field = true;
  r.light = luma(c) > 110;
  r.text = r.muted = r.accent = r.cold = r.warm = r.alert = r.light ? rgb565(0x0B1220) : 0xFFFF;
  r.line = blend565(70, r.text, c);
  return r;
}

float ScreenUtil::sine(float a) {
  const float PI_F = 3.1415927f;
  while (a > PI_F) a -= 2 * PI_F;
  while (a < -PI_F) a += 2 * PI_F;
  if (a > PI_F / 2) a = PI_F - a;
  else if (a < -PI_F / 2) a = -PI_F - a;
  const float q = a * a;
  return a * (1 - q / 6 * (1 - q / 20 * (1 - q / 42 * (1 - q / 72))));
}

int ScreenUtil::mx() { return Screen::style.field ? 14 : 18; }
int ScreenUtil::low(int dy) { return Screen::style.field ? dy : 0; }

// ---------------------------------------------------------------- tekst
void ScreenUtil::put(Canvas& c, const char* s, int x, int y, const uint8_t* font, uint16_t col, const Colors& k,
                     Align a, int pad) {
  c.text(s, x, y, font, col, k.bg, (TextDatum)a, pad, pad > 0);
}

void ScreenUtil::putFit(Canvas& c, char* s, int x, int y, const uint8_t* font, uint16_t col, const Colors& k, int maxW,
                        Align a) {
  fitText(c, s, font, maxW);
  put(c, s, x, y, font, col, k, a);
}

void ScreenUtil::formatClock(char* buf, size_t n, const ScreenState& s) {
  if (s.timeValid) snprintf_P(buf, n, PSTR("%02d:%02d"), s.hour, s.minute);
  else snprintf_P(buf, n, PSTR("--:--"));
}

namespace {
using namespace ScreenUtil;

// Szerokość pola cyfry (najszersze jest zero) i dwukropka.
int cell(Canvas& c, char ch, const uint8_t* f) {
  const char one[2] = {ch == ':' ? ':' : '0', 0}, two[3] = {one[0], one[0], 0};
  return c.textWidth(two, f) - c.textWidth(one, f);
}
int digitsWidth(Canvas& c, const char* s, const uint8_t* f) {
  int w = 0;
  for (; *s; s++) w += cell(c, *s, f);
  return w;
}
int digits(Canvas& c, const char* s, int x, int y, const uint8_t* f, uint16_t col, const Colors& k) {
  for (; *s; s++) {
    const char one[2] = {*s, 0};
    const int w = cell(c, *s, f);
    put(c, one, x + w / 2, y, f, col, k, MID, w);
    x += w;
  }
  return x;
}
}  // namespace

void ScreenUtil::counter(Canvas& c, long sec, uint16_t col, const Colors& k) {
  char a[16], b[16];
  if (sec < 0) sec = 0;
  const long days = sec / 86400;
  const int h = sec / 3600 % 24, m = sec / 60 % 60, s = sec % 60;
  if (days) {
    snprintf_P(a, sizeof a, PSTR("%ld"), days);
    const char* word = daysWord(days);
    const int w = c.textWidth(a, FONT_HERO), x = 120 - (w + 10 + c.textWidth(word, FONT_TEXT)) / 2;
    put(c, a, x, 123, FONT_HERO, col, k, LEFT, w);
    put(c, word, x + w + 10, 123, FONT_TEXT, k.muted, k, LEFT, 40);
    snprintf_P(b, sizeof b, PSTR("%02d:%02d:%02d"), h, m, s);
    digits(c, b, 120 - digitsWidth(c, b, FONT_MID) / 2, 174, FONT_MID, col, k);
    return;
  }
  if (h) {
    snprintf_P(a, sizeof a, PSTR("%d:%02d"), h, m);
    snprintf_P(b, sizeof b, PSTR("%02d"), s);
  } else {
    snprintf_P(a, sizeof a, PSTR("%02d:%02d"), m, s);
    b[0] = 0;
  }
  const uint8_t* small = h >= 10 ? FONT_VALUE : FONT_MID;  // "20:58 48" większymi sekundami zachodziłoby na pierścień
  const int gap = b[0] ? 8 : 0;
  const int x = 120 - (digitsWidth(c, a, FONT_HERO) + gap + digitsWidth(c, b, small)) / 2;
  digits(c, b, digits(c, a, x, 151, FONT_HERO, col, k) + gap, 151, small, k.muted, k);
}

int ScreenUtil::number(Canvas& c, const char* s, int x, int y, int maxW, uint16_t col, const Colors& k) {
  const uint8_t* f = c.textWidth(s, FONT_HERO) <= maxW ? FONT_HERO : FONT_MID;
  put(c, s, x - 1, y, f, col, k);
  return x - 1 + c.textWidth(s, f);
}

// ---------------------------------------------------------------- kompozycja
void Screen::Style::window(int hidden) {
  top = 4 + hidden / 2;
  bottom = top + 240 - hidden;
}

Colors ScreenUtil::zone(Canvas& c, const Colors& k, uint16_t col, int cut, bool full) {
  const Colors z = Screen::style.field ? k.on(col) : k;
  if (full) {
    c.fillRect(0, 0, 240, cut, z.bg);
    c.fillRect(0, cut, 240, SCREEN_END - cut, k.bg);
  }
  return z;
}

void ScreenUtil::header(Canvas& c, const ScreenState& s, const char* name, const Colors& k) {
  char buf[64];
  const int x = mx();
  snprintf_P(buf, sizeof buf, PSTR("%s"), name);
  fitText(c, buf, FONT_TEXT, 146);
  put(c, buf, x, 41, FONT_TEXT, k.text, k, LEFT, 146);
  formatClock(buf, sizeof buf, s);
  put(c, buf, 240 - x, 44, FONT_VALUE, k.accent, k, RIGHT, 56);
}

void ScreenUtil::message(Canvas& c, const ScreenState& s, const char* name, const char* a, const char* b,
                         const Colors& k, const char* d) {
  char l[3][64], title[64];
  snprintf_P(title, sizeof title, PSTR("%s"), a);
  header(c, s, name, zone(c, k, k.accent, HEAD, true));
  const int n = b && *b ? wrapLines(c, b, FONT_SMALL, 208, l, 3) : 0;
  int y = 138 - (n + !!d) * 10;
  putFit(c, title, 120, y, FONT_TEXT, k.text, k, 216, MID);
  y += 24;
  for (int i = 0; i < n; i++, y += 20) put(c, l[i], 120, y, FONT_SMALL, k.muted, k, MID);
  if (d) put(c, d, 120, y, FONT_SMALL, k.accent, k, MID);
}

void ScreenUtil::triangle(Canvas& c, int x, int y, bool up, uint16_t col) {
  if (up) c.fillTriangle(x, y, x + 8, y, x + 4, y - 7, col);
  else c.fillTriangle(x, y - 7, x + 8, y - 7, x + 4, y, col);
}

// ---------------------------------------------------------------- poziom pola
void ScreenUtil::Band::rect(int x, int y, int w, int h, uint16_t c) {
  if (y < y0_) {
    h -= y0_ - y;
    y = y0_;
  }
  if (y + h > y1_) h = y1_ - y;
  if (h > 0 && w > 0) in_.fillRect(x, y, w, h, c);
}

int ScreenUtil::level(Canvas& c, const Colors& upper, const Colors& lower, int cut, bool full) {
  // Co jest teraz na wyświetlaczu: granica i oba kolory (zmiana koloru = całe tło od nowa).
  static int last = 0;
  static uint16_t up = 0, down = 0;
  int a = 0, b = SCREEN_END;
  if (!full && up == upper.bg && down == lower.bg) {
    a = last < cut ? last : cut;
    b = last < cut ? cut : last;
  }
  if (!Screen::style.snapshot) {
    last = cut;
    up = upper.bg;
    down = lower.bg;
  }
  if (cut > a) c.fillRect(0, a, 240, cut - a, upper.bg);
  if (b > cut) c.fillRect(0, cut, 240, b - cut, lower.bg);
  return cut;
}

// ---------------------------------------------------------------- pierścień
// Pas szerokości 5 px, 3 px od krawędzi widocznego obszaru; narożniki o promieniu 21-26 px.
// Położenie na obwodzie w pikselach, od środka górnej krawędzi zgodnie z ruchem wskazówek zegara.
namespace {
const int CORNER = 37, HALF = 91;  // długość łuku i połowy górnej krawędzi

struct Path {
  uint16_t col[16];
  int16_t from[16], to[16];
  int n = 0, side, len, shift;  // side: długość boku pionowego
  int gap = -1;  // znacznik: przerwa po 8 px w obie strony (tylko w pasie, bo treść jest tuż obok)
  uint16_t track, bg;

  // Kolor w punkcie p; edge: skrajne linie pasa, krótsze o 1 px (zaokrąglone końce odcinków).
  uint16_t at(int p, bool edge) const {
    p = (p + shift) % len;
    const int d = abs(p - gap);
    if (gap >= 0 && (d < 8 + edge || d > len - 8 - edge)) return bg;
    for (int i = n - 1; i >= 0; i--)
      if (p >= from[i] + edge && p < to[i] - edge) return col[i];
    return track;
  }
};

// Prosty bok: od (x, y) co piksel w kierunku (dx, dy), wiersze pasa w prawo / w dół od niego.
void straight(Canvas& c, const Path& r, int x, int y, int dx, int dy, int len, int p) {
  for (int edge = 0; edge < 2; edge++) {
    int s = 0;
    uint16_t col = r.at(p, edge);
    for (int i = 1; i <= len; i++) {
      const uint16_t next = i < len ? r.at(p + i, edge) : 0;
      if (i < len && next == col) continue;
      const int last = i - 1;
      const int x0 = x + (dx < 0 ? -last : dx * s), y0 = y + (dy < 0 ? -last : dy * s), w = i - s;
      if (dx) {
        c.fillRect(x0, y0 + !edge, w, edge ? 1 : 3, col);
        if (edge) c.fillRect(x0, y0 + 4, w, 1, col);
      } else {
        c.fillRect(x0 + !edge, y0, edge ? 1 : 3, w, col);
        if (edge) c.fillRect(x0 + 4, y0, 1, w, col);
      }
      s = i;
      col = next;
    }
  }
}

// Narożnik: (x, y) = piksel najbliżej środka łuku, (sx, sy) = na zewnątrz; swap: łuk zaczyna się od osi x.
void corner(Canvas& c, const Path& r, int x, int y, int sx, int sy, bool swap, int p, uint16_t bg) {
  for (int v = 0; v < 26; v++)
    for (int u = 0; u < 26; u++) {
      const int a = 2 * u + 1, b = 2 * v + 1, d2 = a * a + b * b;  // w połówkach piksela
      if (d2 < 41 * 41 || d2 > 53 * 53) continue;
      const int d = (int)(sqrtf(d2) * 16);  // odległość od środka, 1/32 px
      const int in = d - 21 * 32, out = 26 * 32 - d, k = ((in < out ? in : out) + 16) * 8;
      if (k <= 0) continue;
      const uint16_t col = r.at(p + CORNER * (swap ? b : a) / (a + b), in < 32 || out < 32);
      c.fillRect(x + sx * u, y + sy * v, 1, 1, k >= 255 ? col : blend565(k, col, bg));
    }
}

// Środek pasa w punkcie p.
void point(const Path& r, int p, float& x, float& y) {
  const int top = Screen::style.top, bottom = Screen::style.bottom;
  int side = 0;
  for (p += HALF + CORNER + r.side; p >= 2 * CORNER + 182 + r.side; p -= 2 * CORNER + 182 + r.side) side = !side;
  // side 0: od dołu lewego boku, przez lewy górny narożnik i górną krawędź; 1: naprzeciwko.
  if (p < r.side) x = 5, y = bottom - 30 - p;
  else if ((p -= r.side) < CORNER) {
    const float a = p * (float)M_PI / 2 / CORNER;
    x = 28.5f - 23.5f * cosine(a);
    y = top + 28.5f - 23.5f * sine(a);
  } else if ((p -= CORNER) < 182) x = 29 + p, y = top + 5;
  else {
    const float a = (p - 182) * (float)M_PI / 2 / CORNER;
    x = 210.5f + 23.5f * sine(a);
    y = top + 28.5f - 23.5f * cosine(a);
  }
  if (side) x = 239 - x, y = top + bottom - 1 - y;
}
}  // namespace

void ScreenUtil::ring(Canvas& c, const Arc* arcs, int n, const Colors& k, bool clock, int marker) {
  if (Screen::style.field) return;
  const int top = Screen::style.top, bottom = Screen::style.bottom;
  Path r;
  r.side = bottom - 58 - top;
  r.len = 2 * (182 + r.side) + 4 * CORNER;
  r.shift = clock ? r.len / 2 : 0;
  r.track = k.line;
  r.bg = k.bg;
  if (marker >= 0) r.gap = marker * r.len / 1440;
  for (int i = 0; i < n && r.n < 16; i++) {
    const int a = arcs[i].from < 0 ? 0 : arcs[i].from, b = arcs[i].to > 1440 ? 1440 : arcs[i].to;
    if (b <= a) continue;
    const bool whole = b - a >= 1440;  // pełny obwód: bez zaokrąglonych końców
    r.from[r.n] = a * r.len / 1440 - whole;
    r.to[r.n] = b * r.len / 1440 + whole;
    r.col[r.n++] = arcs[i].col;
  }
  const int s = r.side, y0 = top + 3;
  straight(c, r, 120, y0, 1, 0, HALF, 0);
  corner(c, r, 211, top + 28, 1, -1, false, HALF, k.bg);
  straight(c, r, 232, top + 29, 0, 1, s, HALF + CORNER);
  corner(c, r, 211, bottom - 29, 1, 1, true, HALF + CORNER + s, k.bg);
  straight(c, r, 210, bottom - 8, -1, 0, 182, HALF + 2 * CORNER + s);
  corner(c, r, 28, bottom - 29, -1, 1, false, HALF + 2 * CORNER + s + 182, k.bg);
  straight(c, r, 3, bottom - 30, 0, -1, s, HALF + 3 * CORNER + s + 182);
  corner(c, r, 28, top + 28, -1, -1, true, HALF + 3 * CORNER + 2 * s + 182, k.bg);
  straight(c, r, 29, y0, 1, 0, HALF, HALF + 4 * CORNER + 2 * s + 182);
  if (marker < 0) return;
  for (int old = 1; old >= 0; old--) {  // najpierw kasowane jest położenie sprzed minuty (najwyżej 1 px wcześniej)
    float x, y;
    point(r, (r.gap - old + r.shift + r.len) % r.len, x, y);
    c.fillCircle(x, y, 4.5f, old ? k.bg : k.text, k.bg);
  }
}
