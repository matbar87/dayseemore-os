// Ekran kalendarza (240x240):
//
//   0 ┌──────────────────────────────────────┐
//  30 │ Kalendarz                      14:37 │  nagłówek + zegar
//  54 │ Czwartek, 17 grudnia                 │
//  64 │╭────────────────────────────────────╮│
//  86 ││▌ Teraz · do 15:30                  ││  kiedy (ciepły = start < 30 min)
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
#include "lang.h"

using namespace ScreenUtil;

// Godzina z dniem, gdy to nie dziś (wydarzenia wielodniowe): "17:00", "pt 17:00", "24.12 17:00".
void ScreenUtil::dayHhmm(char* buf, size_t n, long long t, long long now) {
  static const char WD[7][4] PROGMEM = {"nd", "pn", "wt", "śr", "cz", "pt", "sb"};
  static const char WE[7][4] PROGMEM = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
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
  else if (days >= -6 && days <= 6) {
    char wd[4];
    strncpy_P(wd, Lang::pl ? WD[a.tm_wday % 7] : WE[a.tm_wday % 7], sizeof wd - 1);
    wd[sizeof wd - 1] = 0;
    snprintf_P(buf, n, PSTR("%s %02u:%02u"), wd, h, mi);
  } else if (Lang::pl) snprintf_P(buf, n, PSTR("%02u.%02u %02u:%02u"), d, mo, h, mi);
  else snprintf_P(buf, n, PSTR("%02u/%02u %02u:%02u"), mo, d, h, mi);
}

// Zawijanie tytułu do 2 linii (po słowach); nadmiar kończy się kropką.
void ScreenUtil::wrap2(Canvas& c, const char* title, const uint8_t* font, int maxW, char* l1, char* l2, size_t n) {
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

// Zawijanie po słowach do maks. maxLines linii (każda do n bajtów); nadmiar w ostatniej linii
// kończy się kropką. Zwraca liczbę linii.
int wrapLines(Canvas& c, const char* text, const uint8_t* font, int maxW, char (*out)[64], int maxLines) {
  int lines = 0;
  const char* p = text;
  while (*p && lines < maxLines) {
    while (*p == ' ') p++;
    char* l = out[lines++];
    snprintf_P(l, 64, PSTR("%s"), p);
    if (c.textWidth(l, font) <= maxW) break;
    if (lines == maxLines) {
      fitText(c, l, font, maxW);
      break;
    }
    size_t best = 0;
    for (size_t i = 1; p[i] && i < 63; i++) {
      if (p[i] != ' ') continue;
      char tmp[64];
      snprintf_P(tmp, sizeof tmp, PSTR("%.*s"), (int)i, p);
      if (c.textWidth(tmp, font) <= maxW) best = i;
      else break;
    }
    if (best == 0) {  // jedno bardzo długie słowo
      fitText(c, l, font, maxW);
      break;
    }
    l[best] = 0;
    p += best;
  }
  return lines;
}

// Komunikat w karcie: tytuł, opis (zawijany, do 3 linii) i opcjonalna linia w kolorze akcentu.
void message(Canvas& c, const char* a, const char* b, const char* d, const Colors& k) {
  char lines[3][64];
  const int n = b ? wrapLines(c, b, FONT_SMALL, CARD_W - 20, lines, d ? 2 : 3) : 0;
  const int total = 1 + n + (d ? 1 : 0);
  int y = CARD_Y + 52 - (total - 1) * 10;  // blok wyśrodkowany w karcie
  c.text(a, 120, y, FONT_TEXT, k.text, k.card, C_BASE, 0, false);
  y += 24;
  for (int i = 0; i < n; i++, y += 20) c.text(lines[i], 120, y, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
  if (d) c.text(d, 120, y, FONT_SMALL, k.accent, k.card, C_BASE, 0, false);
}

}  // namespace

void Screen::drawCalendar(Canvas& c, const ScreenState& s, const CalendarData& cal, long long now, const Theme& t,
                          bool full, int page) {
  const Colors k(t);
  char buf[sizeof(CalendarData::error)], l1[64], l2[64], t1[16], t2[16];
  if (full) c.fillRect(0, 0, 240, 240, k.bg);

  // Nagłówek
  c.text(TR("Kalendarz", "Calendar"), 12, 30, FONT_TEXT, k.text, k.bg, L_BASE, 150);
  if (s.timeValid) snprintf_P(buf, sizeof buf, PSTR("%02d:%02d"), s.hour, s.minute);
  else snprintf_P(buf, sizeof buf, PSTR("--:--"));
  c.text(buf, 228, 30, FONT_VALUE, k.accent, k.bg, R_BASE, 64);
  if (s.timeValid) formatDate(buf, sizeof buf, s.wday, s.mday, s.mon);
  else buf[0] = 0;
  c.text(buf, 12, 54, FONT_SMALL, k.muted, k.bg, L_BASE, 216);

  c.fillRoundRect(CARD_X, CARD_Y, CARD_W, CARD_H, 12, k.card, k.bg);
  c.fillRect(0, ROW0 - 18, 240, 240 - (ROW0 - 18), k.bg);

  if (!cal.configured) {
    snprintf_P(buf, sizeof buf, PSTR("http://%s"), s.ip);
    message(c, TR("Połącz kalendarz", "Connect your calendar"), TR("w panelu w przeglądarce:", "in the web panel:"), s.ip[0] ? buf : nullptr, k);
    return;
  }
  if (!cal.valid) {
    if (cal.error[0]) {
      message(c, TR("Brak danych kalendarza", "No calendar data"), cal.error, nullptr, k);
    } else {
      message(c, TR("Pobieranie kalendarza...", "Loading calendar..."), nullptr, nullptr, k);
    }
    return;
  }

  // Aktualne wydarzenia: z godziną (trwające i przyszłe, wg początku), potem całodniowe.
  // Główna karta pokazuje po kolei każde z nich (page zmienia się co kilka sekund).
  int act[CalendarData::MAX], na = 0;
  for (int i = 0; i < cal.count; i++)
    if (!cal.ev[i].allDay && cal.ev[i].end > now) act[na++] = i;
  for (int i = 0; i < cal.count; i++)
    if (cal.ev[i].allDay && cal.ev[i].end > now) act[na++] = i;
  if (na == 0) {
    message(c, TR("Na dziś to wszystko", "That's all for today"), TR("brak kolejnych wydarzeń", "no more events"), nullptr, k);
    return;
  }
  const int cur = (page < 0 ? 0 : page) % na;
  const int main = act[cur];

  const CalEvent& e = cal.ev[main];
  const uint16_t evCol = rgb565(e.color);
  c.fillRoundRect(CARD_X + 9, CARD_Y + 12, 5, CARD_H - 24, 2, evCol, k.card);

  // Kiedy
  uint16_t whenCol = k.accent;
  dayHhmm(t1, sizeof t1, e.start, now);
  dayHhmm(t2, sizeof t2, e.end, now);
  if (e.allDay) {
    snprintf_P(buf, sizeof buf, TRP("Cały dzień", "All day"));
  } else if (e.start <= now) {
    snprintf_P(buf, sizeof buf, TRP("Teraz · do %s", "Now · until %s"), t2);
  } else {  // jak na ekranie "Następne": < 30 min do startu = ciepły
    const long mins = (long)((e.start - now + 59) / 60);
    if (mins <= 30) whenCol = k.warm;
    if (mins < 60) snprintf_P(buf, sizeof buf, TRP("Za %ld min · %s", "In %ld min · %s"), mins, t1);
    else snprintf_P(buf, sizeof buf, TRP("O %s · za %ld g %ld min", "At %s · in %ldh %ldmin"), t1, mins / 60, mins % 60);
  }
  int whenW = TW;
  if (na > 1) {  // numer pozycji w prawym górnym rogu karty
    char pg[8];
    snprintf_P(pg, sizeof pg, PSTR("%u/%u"), (uint8_t)(cur + 1), (uint8_t)na);
    c.text(pg, CARD_X + CARD_W - 12, CARD_Y + 22, FONT_SMALL, k.muted, k.card, R_BASE, 0, false);
    whenW -= c.textWidth(pg, FONT_SMALL) + 8;
  }
  fitText(c, buf, FONT_SMALL, whenW);
  c.text(buf, TX, CARD_Y + 22, FONT_SMALL, whenCol, k.card, L_BASE, 0, false);

  // Tytuł (1-2 linie)
  wrap2(c, e.title[0] ? e.title : (Lang::pl ? "(bez tytułu)" : "(no title)"), FONT_TEXT, TW, l1, l2, sizeof l1);
  c.text(l1, TX, CARD_Y + (l2[0] ? 46 : 56), FONT_TEXT, k.text, k.card, L_BASE, 0, false);
  if (l2[0]) c.text(l2, TX, CARD_Y + 66, FONT_TEXT, k.text, k.card, L_BASE, 0, false);

  // Godziny
  if (e.allDay) snprintf_P(buf, sizeof buf, TRP("wydarzenie całodniowe", "all-day event"));
  else snprintf_P(buf, sizeof buf, PSTR("%s – %s"), t1, t2);
  c.text(buf, TX, CARD_Y + 88, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);

  // Lista: kolejne pozycje po tej z karty (po ostatniej wraca do początku).
  int order[CalendarData::MAX], n = 0;
  for (int j = 1; j < na; j++) order[n++] = act[(cur + j) % na];
  const int rows = n > 3 ? 3 : n;
  for (int r = 0; r < rows; r++) {
    const CalEvent& x = cal.ev[order[r]];
    const int y = ROW0 + r * ROW_H;
    if (r == 2 && n > 3) {  // nie mieści się więcej: podsumowanie
      if (Lang::pl) snprintf_P(buf, sizeof buf, PSTR("i jeszcze %d %s"), n - 2, n - 2 < 5 ? "wydarzenia" : "wydarzeń");
      else snprintf_P(buf, sizeof buf, PSTR("and %d more events"), n - 2);
      c.text(buf, 26, y, FONT_SMALL, k.muted, k.bg, L_BASE, 0, false);
      break;
    }
    c.fillCircle(16, y - 5, 4, rgb565(x.color), k.bg);
    if (x.allDay) snprintf_P(t1, sizeof t1, TRP("dziś", "today"));
    else if (x.start <= now) snprintf_P(t1, sizeof t1, TRP("teraz", "now"));  // trwa (np. od wczoraj)
    else hhmm(t1, sizeof t1, x.start);
    c.text(t1, 26, y, FONT_SMALL, k.text, k.bg, L_BASE, 0, false);
    snprintf_P(buf, sizeof buf, PSTR("%s"), x.title[0] ? x.title : (Lang::pl ? "(bez tytułu)" : "(no title)"));
    fitText(c, buf, FONT_SMALL, 228 - 72);
    c.text(buf, 72, y, FONT_SMALL, k.muted, k.bg, L_BASE, 0, false);
  }
}
