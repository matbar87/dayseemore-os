// Ekran kalendarza (240x240):
//
//   41  Kalendarz                      14:37   nagłówek + zegar
//   61  Czwartek, 17 gru                 1/4
//   86  Teraz · do 15:30                       kiedy (ciepły = start < 30 min)
//  107  Spotkanie zespołu w                    tytuł, do 2 linii
//  127  sprawie budżetu
//  146  14:00 – 15:30                          godziny
//  157  ─────────────────────────────────
//  178  ● 17:00   Trening                      kolejne wydarzenia (do 3)
// Pierścień: doba z wydarzeniami w ich kolorach i bieżącą godziną; w "Polu" góra w kolorze wydarzenia.
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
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

int ScreenUtil::wrapLines(Canvas& c, const char* text, const uint8_t* font, int maxW, char (*out)[64], int maxLines) {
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

void ScreenUtil::timeRange(char* buf, size_t n, const CalEvent& e, long long now) {
  char a[16], b[16];
  dayHhmm(a, sizeof a, e.start, now);
  dayHhmm(b, sizeof b, e.end, now);
  snprintf_P(buf, n, PSTR("%s – %s"), a, b);
}

void Screen::drawCalendar(Canvas& c, const ScreenState& s, const CalendarData& cal, long long now, const Theme& t,
                          bool full, int page) {
  const Colors k(t);
  char buf[64], l1[64], l2[64], t1[16];
  const char* name = TR("Kalendarz", "Calendar");
  if (!cal.configured) {
    snprintf_P(buf, sizeof buf, PSTR("http://%s"), s.ip);
    return message(c, s, name, TR("Połącz kalendarz", "Connect your calendar"), TR("w panelu w przeglądarce:", "in the web panel:"), k, s.ip[0] ? buf : nullptr);
  }
  if (!cal.valid) {
    if (cal.error[0]) message(c, s, name, TR("Brak danych kalendarza", "No calendar data"), cal.error, k);
    else message(c, s, name, TR("Pobieranie kalendarza...", "Loading calendar..."), nullptr, k);
    return;
  }

  // Aktualne wydarzenia: z godziną (trwające i przyszłe, wg początku), potem całodniowe.
  // Góra ekranu pokazuje po kolei każde z nich (page zmienia się co kilka sekund).
  int act[CalendarData::MAX], na = 0;
  for (int day = 0; day < 2; day++)
    for (int i = 0; i < cal.count; i++)
      if (cal.ev[i].allDay == (day == 1) && cal.ev[i].end > now) act[na++] = i;
  if (na == 0) return message(c, s, name, TR("Na dziś to wszystko", "That's all for today"), TR("brak kolejnych wydarzeń", "no more events"), k);
  const int cur = (page < 0 ? 0 : page) % na;
  const CalEvent& e = cal.ev[act[cur]];
  // Następna pozycja (co kilka sekund): w "Obwodzie" czyszczony jest tylko środek, bez pierścienia.
  const Colors z = zone(c, k, rgb565(e.color), 156, full || style.field);
  const int x0 = mx(), x1 = 240 - x0, w = x1 - x0;
  if (!full && !style.field) c.fillRect(15, 48, 210, 178, k.bg);
  header(c, s, name, z);
  if (s.timeValid) {
    formatDate(buf, sizeof buf, s.wday, s.mday, s.mon);
    put(c, buf, x0, 61, FONT_SMALL, z.muted, z);
  }
  if (na > 1) {  // numer pozycji
    snprintf_P(buf, sizeof buf, PSTR("%u/%u"), (uint8_t)(cur + 1), (uint8_t)na);
    put(c, buf, x1, 61, FONT_SMALL, z.muted, z, RIGHT);
  }

  // Kiedy
  uint16_t whenCol = z.accent;
  if (e.allDay) {
    snprintf_P(buf, sizeof buf, TRP("Cały dzień", "All day"));
  } else if (e.start <= now) {
    dayHhmm(t1, sizeof t1, e.end, now);
    snprintf_P(buf, sizeof buf, TRP("Teraz · do %s", "Now · until %s"), t1);
  } else {  // jak na ekranie "Następne": < 30 min do startu = ciepły
    const long mins = (long)((e.start - now + 59) / 60);
    if (mins <= 30) whenCol = z.warm;
    if (mins < 60) snprintf_P(buf, sizeof buf, TRP("Za %ld min", "In %ld min"), mins);
    else snprintf_P(buf, sizeof buf, TRP("Za %ld h %ld min", "In %ldh %ldmin"), mins / 60, mins % 60);
  }
  put(c, buf, x0, 86, FONT_SMALL, whenCol, z);

  // Tytuł (1-2 linie) i godziny
  wrap2(c, e.title[0] ? e.title : TR("(bez tytułu)", "(no title)"), FONT_TEXT, w, l1, l2, sizeof l1);
  put(c, l1, x0, l2[0] ? 107 : 114, FONT_TEXT, z.text, z);
  if (l2[0]) put(c, l2, x0, 127, FONT_TEXT, z.text, z);
  if (e.allDay) snprintf_P(buf, sizeof buf, TRP("wydarzenie całodniowe", "all-day event"));
  else timeRange(buf, sizeof buf, e, now);
  put(c, buf, x0, l2[0] ? 146 : 138, FONT_SMALL, z.muted, z);
  if (!z.field) c.fillRect(x0, 157, w, 1, k.line);

  // Lista: kolejne pozycje po tej z góry (po ostatniej wraca do początku).
  const int n = na - 1, rows = n > 3 ? 3 : n;
  for (int r = 0; r < rows; r++) {
    const CalEvent& x = cal.ev[act[(cur + 1 + r) % na]];
    const int y = 178 + low(2) + r * (21 + low(2));
    if (r == 2 && n > 3) {  // nie mieści się więcej: podsumowanie
      if (Lang::pl) snprintf_P(buf, sizeof buf, PSTR("i jeszcze %d %s"), n - 2, n - 2 < 5 ? "wydarzenia" : "wydarzeń");
      else snprintf_P(buf, sizeof buf, PSTR("and %d more events"), n - 2);
      put(c, buf, x0 + 14, y, FONT_SMALL, k.muted, k);
      break;
    }
    c.fillCircle(x0 + 4, y - 5, 3.6f, rgb565(x.color), k.bg);
    if (x.allDay) snprintf_P(t1, sizeof t1, TRP("dziś", "today"));
    else if (x.start <= now) snprintf_P(t1, sizeof t1, TRP("teraz", "now"));  // trwa (np. od wczoraj)
    else dayHhmm(t1, sizeof t1, x.start, x.start);                            // sama godzina
    put(c, t1, x0 + 14, y, FONT_SMALL, k.text, k);
    snprintf_P(buf, sizeof buf, PSTR("%s"), x.title[0] ? x.title : TR("(bez tytułu)", "(no title)"));
    putFit(c, buf, x0 + 58, y, FONT_SMALL, k.muted, k, w - 58);
  }

  // Doba na obwodzie. Wydarzenia, które się skończyły, znikają też z danych.
  Arc arcs[CalendarData::MAX];
  const long long midnight = now - (s.hour * 60 + s.minute) * 60LL;
  int m = 0;
  for (int i = 0; i < cal.count; i++) {
    const CalEvent& x = cal.ev[i];
    if (x.allDay || x.end <= midnight || x.start >= midnight + 86400) continue;
    const int a = x.start < midnight ? 0 : (int)((x.start - midnight) / 60);
    const int b = x.end > midnight + 86400 ? 1440 : (int)((x.end - midnight) / 60);
    arcs[m++] = {a, b < a + 12 ? a + 12 : b, rgb565(x.color)};  // krótkie też mają być widoczne
  }
  ring(c, arcs, m, k, true, s.timeValid ? s.hour * 60 + s.minute : -1);
}
