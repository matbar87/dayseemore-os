// Ekran kalendarza (240x240):
//
//   0 ┌──────────────────────────────────────┐
//  30 │ Kalendarz                      14:37 │  nagłówek + zegar
//  54 │ Czwartek, 17 grudnia                 │
//  64 │╭────────────────────────────────────╮│
//  86 ││▌ Teraz · do 15:30                  ││  kiedy (akcent / ciepły = trwa)
// 110 ││▌ Spotkanie zespołu projektowego    ││  tytuł, do 2 linii
// 130 ││▌ w sprawie budżetu                 ││
// 152 ││▌ 14:00 – 15:30                     ││  godziny
// 168 │╰────────────────────────────────────╯│
// 190 │ ● 16:00   Trening                    │  kolejne wydarzenia (do 3)
// 212 │ ● 18:30   Kolacja u rodziców         │
// 234 │ ● cały dzień  Urodziny Ani           │
//     └──────────────────────────────────────┘
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "fonts.h"
#include "screen.h"
#include "screen_common.h"
#include "pstr.h"

using namespace ScreenUtil;

namespace {

const int CARD_X = 6, CARD_Y = 64, CARD_W = 228, CARD_H = 104;
const int TX = 26, TW = CARD_X + CARD_W - 12 - TX;  // kolumna tekstu w karcie
const int ROW0 = 190, ROW_H = 22;

void hhmm(char* buf, size_t n, long long t) {
  time_t tt = (time_t)t;
  struct tm a;
  localtime_r(&tt, &a);
  snprintf_P(buf, n, PSTR("%02d:%02d"), a.tm_hour, a.tm_min);
}

// Godzina z dniem, gdy to nie dziś (wydarzenia wielodniowe): "17:00", "pt 17:00", "24.12 17:00".
void dayHhmm(char* buf, size_t n, long long t, long long now) {
  static const char WD[7][4] = {"nd", "pn", "wt", "śr", "cz", "pt", "sb"};
  time_t tt = (time_t)t, tn = (time_t)now;
  struct tm a, b;
  localtime_r(&tt, &a);
  localtime_r(&tn, &b);
  // różnica dni kalendarzowych (północ do północy, odporna na zmianę czasu)
  struct tm da = a, db = b;
  da.tm_hour = db.tm_hour = 12;
  da.tm_min = db.tm_min = da.tm_sec = db.tm_sec = 0;
  da.tm_isdst = db.tm_isdst = -1;
  const long days = lround(difftime(mktime(&da), mktime(&db)) / 86400.0);
  const unsigned h = (uint8_t)a.tm_hour, mi = (uint8_t)a.tm_min, d = (uint8_t)a.tm_mday, mo = (uint8_t)(a.tm_mon + 1);
  if (days == 0) snprintf_P(buf, n, PSTR("%02u:%02u"), h, mi);
  else if (days >= -6 && days <= 6) snprintf_P(buf, n, PSTR("%s %02u:%02u"), WD[a.tm_wday % 7], h, mi);
  else snprintf_P(buf, n, PSTR("%02u.%02u %02u:%02u"), d, mo, h, mi);
}

// Zawijanie tytułu do 2 linii (po słowach); nadmiar kończy się kropką.
void wrap2(Canvas& c, const char* title, const uint8_t* font, int maxW, char* l1, char* l2, size_t n) {
  l1[0] = l2[0] = 0;
  snprintf_P(l1, n, PSTR("%s"), title);
  if (c.textWidth(l1, font) <= maxW) return;
  // najdłuższy prefiks do spacji, który się mieści
  size_t best = 0;
  for (size_t i = 1; title[i]; i++) {
    if (title[i] != ' ') continue;
    char tmp[64];
    snprintf_P(tmp, sizeof tmp, PSTR("%.*s"), (int)i, title);
    if (c.textWidth(tmp, font) <= maxW) best = i;
    else break;
  }
  if (best == 0) {  // jedno bardzo długie słowo
    fitText(c, l1, font, maxW);
    return;
  }
  snprintf_P(l1, n, PSTR("%.*s"), (int)best, title);
  snprintf_P(l2, n, PSTR("%s"), title + best + 1);
  fitText(c, l2, font, maxW);
}

void message(Canvas& c, const char* a, const char* b, const char* d, const Colors& k) {
  c.text(a, 120, CARD_Y + 40, FONT_TEXT, k.text, k.card, C_BASE, 0, false);
  if (b) c.text(b, 120, CARD_Y + 64, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
  if (d) c.text(d, 120, CARD_Y + 86, FONT_SMALL, k.accent, k.card, C_BASE, 0, false);
}

}  // namespace

void Screen::drawCalendar(Canvas& c, const ScreenState& s, const CalendarData& cal, long long now, const Theme& t,
                          bool full) {
  const Colors k(t);
  char buf[sizeof(CalendarData::error)], l1[64], l2[64], t1[16], t2[16];
  if (full) c.fillRect(0, 0, 240, 240, k.bg);

  // Nagłówek
  c.text(RS("Kalendarz"), 12, 30, FONT_TEXT, k.text, k.bg, L_BASE, 150);
  if (s.timeValid) snprintf_P(buf, sizeof buf, PSTR("%02d:%02d"), s.hour, s.minute);
  else snprintf_P(buf, sizeof buf, PSTR("--:--"));
  c.text(buf, 228, 30, FONT_VALUE, k.accent, k.bg, R_BASE, 64);
  if (s.timeValid) snprintf_P(buf, sizeof buf, PSTR("%s, %d %s"), DAYS[s.wday % 7], s.mday, MONTHS[s.mon % 12]);
  else buf[0] = 0;
  c.text(buf, 12, 54, FONT_SMALL, k.muted, k.bg, L_BASE, 216);

  c.fillRoundRect(CARD_X, CARD_Y, CARD_W, CARD_H, 12, k.card, k.bg);
  c.fillRect(0, ROW0 - 18, 240, 240 - (ROW0 - 18), k.bg);

  if (!cal.configured) {
    snprintf_P(buf, sizeof buf, PSTR("http://%s"), s.ip);
    message(c, RS("Połącz kalendarz"), RS("w panelu w przeglądarce:"), s.ip[0] ? buf : nullptr, k);
    return;
  }
  if (!cal.valid) {
    if (cal.error[0]) {
      snprintf_P(buf, sizeof buf, PSTR("%s"), cal.error);
      fitText(c, buf, FONT_SMALL, CARD_W - 16);
      message(c, RS("Brak danych kalendarza"), buf, nullptr, k);
    } else {
      message(c, RS("Pobieranie kalendarza..."), nullptr, nullptr, k);
    }
    return;
  }

  // Wybór: trwające albo najbliższe wydarzenie z godziną; gdy brak - pierwsze całodniowe.
  int main = -1;
  for (int i = 0; i < cal.count && main < 0; i++)
    if (!cal.ev[i].allDay && cal.ev[i].end > now) main = i;
  for (int i = 0; i < cal.count && main < 0; i++)
    if (cal.ev[i].allDay && cal.ev[i].end > now) main = i;
  if (main < 0) {
    message(c, RS("Na dziś to wszystko"), RS("brak kolejnych wydarzeń"), nullptr, k);
    return;
  }

  const CalEvent& e = cal.ev[main];
  const uint16_t evCol = rgb565(e.color);
  c.fillRoundRect(CARD_X + 9, CARD_Y + 12, 5, CARD_H - 24, 2, evCol, k.card);

  // Kiedy
  uint16_t whenCol = k.accent;
  dayHhmm(t1, sizeof t1, e.start, now);
  dayHhmm(t2, sizeof t2, e.end, now);
  if (e.allDay) {
    snprintf_P(buf, sizeof buf, PSTR("Cały dzień"));
  } else if (e.start <= now) {
    snprintf_P(buf, sizeof buf, PSTR("Teraz · do %s"), t2);
    whenCol = k.warm;
  } else {
    const long mins = (long)((e.start - now + 59) / 60);
    if (mins < 60) snprintf_P(buf, sizeof buf, PSTR("Za %ld min · %s"), mins, t1);
    else snprintf_P(buf, sizeof buf, PSTR("O %s · za %ld g %ld min"), t1, mins / 60, mins % 60);
  }
  c.text(buf, TX, CARD_Y + 22, FONT_SMALL, whenCol, k.card, L_BASE, 0, false);

  // Tytuł (1-2 linie)
  wrap2(c, e.title[0] ? e.title : "(bez tytułu)", FONT_TEXT, TW, l1, l2, sizeof l1);
  c.text(l1, TX, CARD_Y + (l2[0] ? 46 : 56), FONT_TEXT, k.text, k.card, L_BASE, 0, false);
  if (l2[0]) c.text(l2, TX, CARD_Y + 66, FONT_TEXT, k.text, k.card, L_BASE, 0, false);

  // Godziny
  if (e.allDay) snprintf_P(buf, sizeof buf, PSTR("wydarzenie całodniowe"));
  else snprintf_P(buf, sizeof buf, PSTR("%s – %s"), t1, t2);
  c.text(buf, TX, CARD_Y + 88, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);

  // Kolejne: wydarzenia z godziną po głównym, potem całodniowe
  int order[CalendarData::MAX], n = 0;
  for (int i = 0; i < cal.count; i++)
    if (i != main && !cal.ev[i].allDay && cal.ev[i].end > now && cal.ev[i].start >= e.start) order[n++] = i;
  for (int i = 0; i < cal.count; i++)
    if (i != main && cal.ev[i].allDay && cal.ev[i].end > now) order[n++] = i;
  const int rows = n > 3 ? 3 : n;
  for (int r = 0; r < rows; r++) {
    const CalEvent& x = cal.ev[order[r]];
    const int y = ROW0 + r * ROW_H;
    if (r == 2 && n > 3) {  // nie mieści się więcej: podsumowanie
      snprintf_P(buf, sizeof buf, PSTR("i jeszcze %d %s"), n - 2, n - 2 < 5 ? "wydarzenia" : "wydarzeń");
      c.text(buf, 26, y, FONT_SMALL, k.muted, k.bg, L_BASE, 0, false);
      break;
    }
    c.fillCircle(16, y - 5, 4, rgb565(x.color), k.bg);
    if (x.allDay) snprintf_P(t1, sizeof t1, PSTR("dziś"));
    else if (x.start <= now) snprintf_P(t1, sizeof t1, PSTR("teraz"));  // trwa (np. od wczoraj)
    else hhmm(t1, sizeof t1, x.start);
    c.text(t1, 26, y, FONT_SMALL, k.text, k.bg, L_BASE, 0, false);
    snprintf_P(buf, sizeof buf, PSTR("%s"), x.title[0] ? x.title : "(bez tytułu)");
    fitText(c, buf, FONT_SMALL, 228 - 72);
    c.text(buf, 72, y, FONT_SMALL, k.muted, k.bg, L_BASE, 0, false);
  }
}
