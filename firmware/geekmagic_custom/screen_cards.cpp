// Ekrany: własna karta, powiadomienie, deszcz na 2 godziny, zegar nocny (240x240).
//
// Własna karta:                              Deszcz:
//   30  Prąd teraz             14:37          30  Deszcz                 14:37
//   44 ╭────────────────────────────╮         44 ╭────────────────────────────╮
//  102 │         42 gr/kWh          │         72 │ za 25 min           [ikona]│
//  126 ╰────────────────────────────╯         96 │ potrwa ok. 40 min          │
//  206   ▂▂▁▁▁▂▃▅▅▄▃▂▂▁▂▂▄▆▇▆▅▄▃▂            114 ╰────────────────────────────╯
//  228      najtaniej do 16:00               200   ▁ ▁ ▃ ▆ ▄ ▂ ▁ ▁
//                                            218  teraz       +1 h        +2 h
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "fonts.h"
#include "screen.h"
#include "screen_common.h"
#include "pstr.h"
#include "lang.h"

using namespace ScreenUtil;

#define DEG "\xC2\xB0"

namespace {

const int X = 6, W = 228;

bool onlyChars(const char* s, PGM_P allowed) {
  for (; *s; s++) {
    PGM_P p = allowed;
    while (pgm_read_byte(p) && pgm_read_byte(p) != (uint8_t)*s) p++;
    if (!pgm_read_byte(p)) return false;
  }
  return true;
}

// Wartość karty: liczba dużymi cyframi, słowa - powiększoną czcionką tekstową; jednostka obok.
void bigValue(Canvas& c, const CardData& d, int base, const Colors& k) {
  const int maxW = W - 24, unitW = d.unit[0] ? c.textWidth(d.unit, FONT_TEXT) + 8 : 0;
  int w;
  if (onlyChars(d.value, PSTR("0123456789-:.,%+ " DEG)) && (w = c.textWidth(d.value, FONT_TEMP)) + unitW <= maxW) {
    const int x = 120 - (w + unitW) / 2;
    c.text(d.value, x, base, FONT_TEMP, k.text, k.card, L_BASE, 0, false);
    if (unitW) c.text(d.unit, x + w + 8, base, FONT_TEXT, k.muted, k.card, L_BASE, 0, false);
    return;
  }
  char buf[sizeof d.value];
  strcpy(buf, d.value);
  int pct = 180;
  while (pct > 100 && c.textWidth(buf, FONT_TEXT) * pct / 100 + unitW > maxW) pct -= 20;
  fitText(c, buf, FONT_TEXT, maxW - unitW);
  w = c.textWidth(buf, FONT_TEXT) * pct / 100;
  const int x = 120 - (w + unitW) / 2;
  c.textScaled(buf, x, base - 6, FONT_TEXT, pct, k.text, k.card);
  if (unitW) c.text(d.unit, x + w + 8, base - 6, FONT_TEXT, k.muted, k.card, L_BASE, 0, false);
}

// Słupki bez wyróżnienia: przygaszony kolor pomocniczy motywu, widoczny także na jasnym tle.
uint16_t idle(const Colors& k) { return blend565(k.light ? 110 : 80, k.muted, k.bg); }

// "25 min", "1 h", "1 h 15 min"
void duration(char* buf, size_t n, int min) {
  if (min < 60) snprintf_P(buf, n, PSTR("%d min"), min);
  else if (min % 60) snprintf_P(buf, n, PSTR("%d h %d min"), min / 60, min % 60);
  else snprintf_P(buf, n, PSTR("%d h"), min / 60);
}

int round5(int min) { return min < 5 ? 5 : (min + 2) / 5 * 5; }

}  // namespace

void Screen::drawCard(Canvas& c, const ScreenState& s, const CardData* d, const Theme& t, bool full) {
  const Colors k(t);
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  char buf[sizeof d->title];
  snprintf_P(buf, sizeof buf, PSTR("%s"), d && d->title[0] ? d->title : TR("Własna karta", "Custom card"));
  fitText(c, buf, FONT_TEXT, 150);
  header(c, s, buf, k);
  if (!full) return;
  if (!d) {
    centered(c, TR("Brak kart", "No cards"), TR("dodaj kartę skryptem albo zapytaniem HTTP", "add one with a script or an HTTP request"), k);
    return;
  }
  char lines[3][64];
  if (!d->n) {  // bez wykresu: wyższa karta, opis w środku
    const int n = d->text[0] ? wrapLines(c, d->text, FONT_TEXT, W - 28, lines, 3) : 0;
    c.fillRoundRect(X, 52, W, 166, 12, k.card, k.bg);
    int y = 135 - ((d->value[0] ? 48 : 0) + n * 22) / 2;  // blok wyśrodkowany w karcie
    if (d->value[0]) {
      bigValue(c, *d, y + 36, k);
      y += 48;
    }
    for (int i = 0; i < n; i++, y += 22)
      c.text(lines[i], 120, y + 18, FONT_TEXT, d->value[0] ? k.muted : k.text, k.card, C_BASE, 0, false);
    return;
  }
  c.fillRoundRect(X, 44, W, 82, 12, k.card, k.bg);
  bigValue(c, *d, 102, k);
  const int bottom = d->text[0] ? 206 : 224, maxH = bottom - 140;
  const int step = 216 / d->n, bw = step > 40 ? 40 : step * 7 / 9 + (step < 9), x0 = 120 - (step * d->n - (step - bw)) / 2;
  for (int i = 0; i < d->n; i++) {
    const int h = d->bar[i] * maxH / 255, hh = h < 2 ? 2 : h;
    const uint16_t col = i == d->mark ? k.accent : d->warm >> i & 1 ? k.warm : idle(k);
    c.fillRoundRect(x0 + i * step, bottom - hh, bw, hh, hh > 4 ? 2 : 0, col, k.bg);
  }
  if (d->text[0]) {
    wrapLines(c, d->text, FONT_SMALL, 220, lines, 1);
    c.text(lines[0], 120, 228, FONT_SMALL, k.accent, k.bg, C_BASE, 0, false);
  }
}

void Screen::drawNotice(Canvas& c, const ScreenState& s, const NoticeView& v, const Theme& t, bool full) {
  const Colors k(t);
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, TR("Powiadomienie", "Notification"), k);
  const uint16_t card = v.high ? k.warm : k.accent;
  char lines[4][64], buf[48];
  const int n = v.text[0] ? wrapLines(c, v.text, FONT_TEXT, W - 24, lines, 4) : 0;
  const int rows = n + (v.title[0] ? 1 : 0), dy = rows > 4 ? 21 : 23, h = 48 + rows * dy, y0 = 119 - h / 2;
  int y = y0 + 28;
  if (full) {
    c.fillRoundRect(X, y0, W, h, 14, card, k.bg);
    if (v.title[0]) {
      char title[48];
      snprintf_P(title, sizeof title, PSTR("%s"), v.title);
      fitText(c, title, FONT_TEXT, W - 24);
      c.text(title, 120, y, FONT_TEXT, k.bg, card, C_BASE, 0, false);
      y += dy;
    }
    for (int i = 0; i < n; i++, y += dy) c.text(lines[i], 120, y, FONT_TEXT, k.bg, card, C_BASE, 0, false);
    c.text(v.from, 120, 212, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
  }
  if (v.ago < 60) snprintf_P(buf, sizeof buf, TRP("przed chwilą", "just now"));
  else snprintf_P(buf, sizeof buf, TRP("%ld min temu", "%ld min ago"), v.ago / 60);
  c.text(buf, 120, y0 + h - 12, FONT_SMALL, k.bg, card, C_BASE, 100);
  if (v.left < 100) snprintf_P(buf, sizeof buf, TRP("zniknie za %ld s", "closes in %ld s"), v.left);
  else snprintf_P(buf, sizeof buf, TRP("zniknie za %ld min", "closes in %ld min"), (v.left + 59) / 60);
  c.text(buf, 120, 231, FONT_SMALL, k.muted, k.bg, C_BASE, 160);
}

void Screen::drawRain(Canvas& c, const ScreenState& s, const RainView& v, const Theme& t, bool full) {
  const Colors k(t);
  char a[48], b[48], d[24];
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, v.snow ? TR("Śnieg", "Snow") : TR("Deszcz", "Rain"), k);
  if (!full) return;
  if (!v.valid) {
    centered(c, TR("Brak danych o opadach", "No rain data"), s.locationSet ? TR("ponowię próbę za chwilę", "retrying shortly") : TR("ustaw miejsce w panelu", "set the location in the panel"), k);
    return;
  }
  const bool dry = v.startMin < 0;
  if (dry) {
    snprintf_P(a, sizeof a, TRP("Bez opadów", "No rain"));
    snprintf_P(b, sizeof b, TRP("przez najbliższe 2 h", "for the next 2 h"));
  } else if (v.startMin == 0) {
    snprintf_P(a, sizeof a, TRP("Pada teraz", "Falling now"));
    duration(d, sizeof d, round5(v.endMin));
    snprintf_P(b, sizeof b, v.open ? TRP("co najmniej %s", "at least %s") : TRP("jeszcze ok. %s", "for about %s more"), d);
  } else {
    duration(d, sizeof d, round5(v.startMin));
    snprintf_P(a, sizeof a, TRP("za ok. %s", "in about %s"), d);
    duration(d, sizeof d, round5(v.endMin - v.startMin));
    snprintf_P(b, sizeof b, v.open ? TRP("co najmniej %s", "at least %s") : TRP("potrwa ok. %s", "lasts about %s"), d);
  }
  c.fillRoundRect(X, 44, W, 70, 12, k.card, k.bg);
  c.text(a, 18, 74, FONT_TEXT, k.text, k.card, L_BASE, 0, false);
  c.text(b, 18, 98, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);
  weatherIcon(c, 166, 47, dry ? 3 : v.snow ? 73 : 63, true, t, t.card);

  // Słupki: 1 mm / 15 min (ulewa) sięga góry; większy opad skaluje całość.
  int top = 10;
  for (uint8_t m : v.mm10)
    if (m > top) top = m;
  for (int i = 0; i < RainView::BARS; i++) {
    const int h = v.mm10[i] ? 8 + v.mm10[i] * 64 / top : 4;
    c.fillRoundRect(12 + i * 27, 200 - h, 24, h, h > 4 ? 4 : 2, v.mm10[i] ? k.cold : idle(k), k.bg);
  }
  c.text(TR("teraz", "now"), 12, 219, FONT_SMALL, k.muted, k.bg, L_BASE, 0, false);
  c.text(RS("+1 h"), 120, 219, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
  c.text(RS("+2 h"), 225, 219, FONT_SMALL, k.muted, k.bg, R_BASE, 0, false);
}

// Zegar nocny: jedyny ekran poza kolorami motywu - ciemna czerwień na czerni nie razi w ciemności.
void Screen::drawNight(Canvas& c, const ScreenState& s) {
  const uint16_t red = rgb565(0x7A2410), dim = rgb565(0x5A2012);
  char buf[32];
  c.fillRect(0, 0, 240, 240, 0);
  if (s.timeValid) snprintf_P(buf, sizeof buf, PSTR("%02d:%02d"), s.hour, s.minute);
  else snprintf_P(buf, sizeof buf, PSTR("--:--"));
  const int pct = 140;
  c.textScaled(buf, 120 - c.textWidth(buf, FONT_CLOCK) * pct / 200, 136, FONT_CLOCK, pct, red, 0);
  if (s.wx && s.wx->valid) {
    const int temp = (int)lroundf(s.wx->temp);
    snprintf_P(buf, sizeof buf, TRP("%d" DEG " na zewnątrz", "%d" DEG " outside"), temp);
    c.text(buf, 120, 180, FONT_TEXT, dim, 0, C_BASE, 0, false);
  }
}
