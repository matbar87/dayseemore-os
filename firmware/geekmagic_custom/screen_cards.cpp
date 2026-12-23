// Ekrany: własna karta, powiadomienie, deszcz na 2 godziny, zegar nocny (240x240).
//
// Własna karta:                              Deszcz:
//   41  Prąd teraz             14:37          41  Deszcz                 14:37
//  118  42 gr/kWh                             68  za ok.                [ikona]
//  205  ▂▂▁▁▁▂▃▅▅▄▃▂▂▁▂▂▄▆▇▆▅▄▃▂             136  25 min         potrwa ok. 1 h
//  224  najtaniej do 16:00                   206  ▁ ▁ ▃ ▆ ▄ ▂ ▁ ▁
//                                            224  teraz       +1 h        +2 h
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "screen.h"
#include "screen_common.h"
#include "pstr.h"
#include "lang.h"

using namespace ScreenUtil;

#define DEG "\xC2\xB0"

namespace {

bool onlyChars(const char* s, PGM_P allowed) {
  for (; *s; s++) {
    PGM_P p = allowed;
    while (pgm_read_byte(p) && pgm_read_byte(p) != (uint8_t)*s) p++;
    if (!pgm_read_byte(p)) return false;
  }
  return true;
}

// Wartość karty: liczba największymi cyframi, które się mieszczą, słowa - powiększoną czcionką tekstową;
// jednostka obok.
void bigValue(Canvas& c, const CardData& d, int x, int base, const Colors& k) {
  const int maxW = 240 - 2 * x, unitW = d.unit[0] ? c.textWidth(d.unit, FONT_TEXT) + 6 : 0;
  int w;
  const uint8_t* f = nullptr;
  if (onlyChars(d.value, PSTR("0123456789:-,. ")) && c.textWidth(d.value, FONT_HERO) + unitW <= maxW) f = FONT_HERO;
  else if (onlyChars(d.value, PSTR("0123456789:-,. +%" DEG)) && c.textWidth(d.value, FONT_MID) + unitW <= maxW) f = FONT_MID;
  if (f) {
    w = c.textWidth(d.value, f);
    put(c, d.value, x - 1, base, f, k.text, k);
  } else {
    char buf[sizeof d.value];
    strcpy(buf, d.value);
    int pct = 220;
    while (pct > 100 && c.textWidth(buf, FONT_TEXT) * pct / 100 + unitW > maxW) pct -= 20;
    fitText(c, buf, FONT_TEXT, maxW - unitW);
    w = c.textWidth(buf, FONT_TEXT) * pct / 100;
    c.textScaled(buf, x, base, FONT_TEXT, pct, k.text, k.bg);
  }
  if (unitW) put(c, d.unit, x + w + 6, base, FONT_TEXT, k.muted, k);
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
  if (!d) {
    if (full) message(c, s, TR("Własna karta", "Custom card"), TR("Brak kart", "No cards"), TR("dodaj kartę skryptem albo zapytaniem HTTP", "add one with a script or an HTTP request"), k);
    else header(c, s, TR("Własna karta", "Custom card"), zone(c, k, k.accent, HEAD, false));
    return;
  }
  const char* title = d->title[0] ? d->title : TR("Własna karta", "Custom card");
  const Colors z = zone(c, k, k.accent, !d->value[0] ? HEAD : d->n ? 130 : 142, full);
  header(c, s, title, z);
  if (!full) return;
  const int x0 = mx(), w = 240 - 2 * x0;
  char lines[4][64];
  if (!d->n) {  // bez wykresu: opis pod wartością, do 4 wierszy
    const int n = d->text[0] ? wrapLines(c, d->text, FONT_TEXT, w, lines, 4) : 0;
    int y = 80;
    if (d->value[0]) {
      bigValue(c, *d, x0, 124, z);
      y = 168;
    }
    for (int i = 0; i < n; i++, y += 21) put(c, lines[i], x0, y, FONT_TEXT, d->value[0] ? k.muted : k.text, k);
    return;
  }
  if (d->value[0]) bigValue(c, *d, x0, 118, z);
  const int bottom = d->text[0] ? 205 : 220, maxH = bottom - (d->value[0] ? 142 : 72);
  const int step = (w + 2) / d->n, bw = step > 40 ? 40 : step * 7 / 9 + (step < 9);
  for (int i = 0; i < d->n; i++) {
    const int h = d->bar[i] * maxH / 255, hh = h < 2 ? 2 : h;
    const uint16_t col = i == d->mark ? k.accent : d->warm >> i & 1 ? k.warm : idle(k);
    c.fillRoundRect(x0 + i * step, bottom - hh, bw, hh, hh > 4 ? 2 : 0, col, k.bg);
  }
  if (d->text[0]) {
    wrapLines(c, d->text, FONT_SMALL, w, lines, 1);
    put(c, lines[0], x0, 224, FONT_SMALL, k.accent, k);
  }
}

// Powiadomienie: zwykłe w "Obwodzie" na tle motywu, ważne (i każde w "Polu") na całym ekranie w kolorze.
// Pierścień pokazuje czas do zniknięcia.
void Screen::drawNotice(Canvas& c, const ScreenState& s, const NoticeView& v, const Theme& t, bool full) {
  const Colors n(t);
  const Colors k = v.high ? n.on(n.warm) : style.field ? n.on(n.accent) : n;
  const int x = mx(), w = 240 - 2 * x;
  char lines[5][64], buf[64];
  if (full) {
    c.fillRect(0, 0, 240, SCREEN_END, k.bg);
    int y = 80;
    if (v.title[0]) {
      snprintf_P(buf, sizeof buf, PSTR("%s"), v.title);
      putFit(c, buf, x, y, FONT_TEXT, k.accent, k, w);
      y += 25;
    }
    const int rows = v.text[0] ? wrapLines(c, v.text, FONT_TEXT, w, lines, 4) : 0;
    for (int i = 0; i < rows; i++, y += 22) put(c, lines[i], x, y, FONT_TEXT, k.text, k);
  }
  header(c, s, TR("Powiadomienie", "Notification"), k);
  const Arc a{0, (int)(v.left * 1440LL / (v.ago + v.left > 0 ? v.ago + v.left : 1)), k.accent};
  ring(c, &a, 1, k);
  int l = 0;
  if (v.from[0]) l = snprintf_P(buf, sizeof buf, PSTR("%.40s · "), v.from);
  if (v.ago < 60) snprintf_P(buf + l, sizeof buf - l, TRP("przed chwilą", "just now"));
  else snprintf_P(buf + l, sizeof buf - l, TRP("%ld min temu", "%ld min ago"), v.ago / 60);
  fitText(c, buf, FONT_SMALL, w);
  put(c, buf, x, 202, FONT_SMALL, k.muted, k, LEFT, w);
  if (v.left < 100) snprintf_P(buf, sizeof buf, TRP("zniknie za %ld s", "closes in %ld s"), v.left);
  else snprintf_P(buf, sizeof buf, TRP("zniknie za %ld min", "closes in %ld min"), (v.left + 59) / 60);
  put(c, buf, x, 220, FONT_SMALL, k.muted, k, LEFT, 160);
}

void Screen::drawRain(Canvas& c, const ScreenState& s, const RainView& v, const Theme& t, bool full) {
  const Colors k(t);
  const char* name = v.snow ? TR("Śnieg", "Snow") : TR("Deszcz", "Rain");
  if (!v.valid) {
    if (full) message(c, s, name, TR("Brak danych o opadach", "No rain data"), s.locationSet ? TR("ponowię próbę za chwilę", "retrying shortly") : TR("ustaw miejsce w panelu", "set the location in the panel"), k);
    else header(c, s, name, zone(c, k, k.accent, HEAD, false));
    return;
  }
  const Colors z = zone(c, k, k.cold, 146, full);
  header(c, s, name, z);
  if (!full) return;
  const int x0 = mx(), x1 = 240 - x0;
  char d[24];
  const int icon = v.startMin > 0 ? 46 : 62;  // pod mniejszą ikoną mieści się czas trwania
  weatherIcon(c, x1 - icon, 58, icon, icon, v.startMin < 0 ? 3 : v.snow ? 73 : 63, true, z);
  if (v.startMin < 0) {
    put(c, TR("Bez opadów", "No rain"), x0, 90, FONT_TEXT, z.text, z);
    put(c, TR("przez najbliższe 2 h", "for the next 2 h"), x0, 112, FONT_SMALL, z.muted, z);
  } else {
    // Za ile zacznie albo (gdy już pada) ile jeszcze potrwa - dużymi cyframi.
    const bool now = v.startMin == 0;
    const int min = round5(now ? v.endMin : v.startMin);
    put(c, !now ? TR("za ok.", "in about") : v.open ? TR("Pada, co najmniej", "Falling, at least") : TR("Pada, jeszcze ok.", "Falling, about"),
        x0, 66, FONT_TEXT, z.accent, z);
    if (min < 60) snprintf_P(d, sizeof d, PSTR("%d"), min);
    else snprintf_P(d, sizeof d, PSTR("%d:%02d"), min / 60, min % 60);
    const int x = number(c, d, x0, 136, 150, z.text, z);
    put(c, min < 60 ? "min" : "h", x + 6, 136, FONT_TEXT, z.muted, z);
    if (!now) {
      duration(d, sizeof d, round5(v.endMin - v.startMin));
      put(c, v.open ? TR("co najmniej", "at least") : TR("potrwa ok.", "for about"), x1, 120, FONT_SMALL, z.muted, z, RIGHT);
      put(c, d, x1, 136, FONT_SMALL, z.muted, z, RIGHT);
    }
  }

  // Słupki: 1 mm / 15 min (ulewa) sięga góry; większy opad skaluje całość.
  int top = 10;
  for (uint8_t m : v.mm10)
    if (m > top) top = m;
  const int step = (x1 - x0 + 3) / RainView::BARS, base = 206 + low(2);
  for (int i = 0; i < RainView::BARS; i++) {
    const int h = v.mm10[i] ? 8 + v.mm10[i] * 38 / top : 4;
    c.fillRoundRect(x0 + i * step, base - h, step - 3, h, h > 4 ? 4 : 2, v.mm10[i] ? k.cold : idle(k), k.bg);
  }
  put(c, TR("teraz", "now"), x0, base + 18, FONT_SMALL, k.muted, k);
  put(c, RS("+1 h"), 120, base + 18, FONT_SMALL, k.muted, k, MID);
  put(c, RS("+2 h"), x1, base + 18, FONT_SMALL, k.muted, k, RIGHT);
}

// Zegar nocny: jedyny ekran poza kolorami motywu - ciemna czerwień na czerni nie razi w ciemności.
void Screen::drawNight(Canvas& c, const ScreenState& s) {
  const uint16_t red = rgb565(0x7A2410), dim = rgb565(0x5A2012);
  char buf[32];
  c.fillRect(0, 0, 240, SCREEN_END, 0);
  formatClock(buf, sizeof buf, s);
  const int pct = 125;
  c.textScaled(buf, 120 - c.textWidth(buf, FONT_HERO) * pct / 200, 142, FONT_HERO, pct, red, 0);
  if (s.wx && s.wx->valid) {
    const int temp = (int)lroundf(s.wx->temp);
    snprintf_P(buf, sizeof buf, temp < 0 ? TRP("−%d" DEG " na zewnątrz", "−%d" DEG " outside") : TRP("%d" DEG " na zewnątrz", "%d" DEG " outside"), temp < 0 ? -temp : temp);
    c.text(buf, 120, 184, FONT_TEXT, dim, 0, C_BASE, 0, false);
  }
}
