// Ekrany 240x240: zadania (Google Tasks), przypomnienia, dzień roku, status internetu.
// Rysowane w całości po zmianie danych (full=true); co minutę tylko nagłówek z zegarem.
#include <stdio.h>
#include <string.h>
#include "screen.h"
#include "screen_common.h"
#include "pstr.h"
#include "lang.h"

using namespace ScreenUtil;

namespace {

// "za 25 min", "za 3 h 10 min", "za 2 d" (do przodu) albo "15 min temu" (wstecz).
void relTime(char* b, size_t n, long long when, long long now) {
  long d = (long)(when - now);
  const bool past = d < 0;
  if (past) d = -d;
  const long m = d / 60;
  if (m < 60) snprintf_P(b, n, past ? TRP("%ld min temu", "%ld min ago") : TRP("za %ld min", "in %ld min"), m);
  else if (m < 24 * 60) snprintf_P(b, n, past ? TRP("%ld h temu", "%ld h ago") : TRP("za %ld h %ld min", "in %ldh %ldmin"), m / 60, m % 60);
  else snprintf_P(b, n, past ? TRP("%ld d temu", "%ld d ago") : TRP("za %ld d", "in %ld d"), m / 1440);
}

// Tydzień ISO 8601 (pon. pierwszy dzień tygodnia; tydzień 1 zawiera pierwszy czwartek roku).
int isoWeeks(int y) {
  auto p = [](int v) { return (v + v / 4 - v / 100 + v / 400) % 7; };
  return p(y) == 4 || p(y - 1) == 3 ? 53 : 52;
}
int isoWeek(int year, int yday, int wday) {
  const int iso = wday == 0 ? 7 : wday;
  const int w = (yday + 1 - iso + 10) / 7;
  if (w < 1) return isoWeeks(year - 1);
  if (w > isoWeeks(year)) return 1;
  return w;
}

}  // namespace

void Screen::drawTasks(Canvas& c, const ScreenState& s, const TasksData& d, bool configured, long long now,
                       const Theme& t, bool full) {
  const Colors k(t);
  const char* name = TR("Zadania", "Tasks");
  if (!configured || !d.valid) {
    if (!full) header(c, s, name, zone(c, k, k.accent, HEAD, false));
    else if (!configured) message(c, s, name, TR("Połącz konto Google", "Connect your Google account"), TR("panel: Urządzenie · Konto Google", "panel: Device · Google account"), k);
    else message(c, s, name, TR("Brak danych zadań", "No task data"), d.error, k);
    return;
  }
  const Colors z = zone(c, k, d.overdue ? k.alert : k.accent, 120, full);
  header(c, s, name, z);
  if (!full) return;
  char buf[72];
  const int x0 = mx(), x1 = 240 - x0, dy = low(2);
  for (int i = 0; i < 3; i++) {
    const int x = x0 + i * 74;
    const bool late = i == 1 && d.overdue;
    snprintf_P(buf, sizeof buf, PSTR("%d"), i == 0 ? d.today : i == 1 ? d.overdue : d.open);
    put(c, buf, x - 1, 96, FONT_MID, late ? z.alert : z.text, z);
    put(c, i == 0 ? TR("na dziś", "today") : i == 1 ? TR("zaległe", "overdue") : TR("otwarte", "open"), x, 113, FONT_SMALL,
        late ? z.alert : z.muted, z);
  }
  if (!d.count) put(c, TR("Na dziś wszystko zrobione", "All done for today"), 120, 164, FONT_TEXT, k.accent, k, MID);
  for (int i = 0; i < d.count && i < 4; i++) {
    const int y = 142 + dy + i * 21;
    c.fillCircle(x0 + 6, y - 6, 6, d.items[i].overdue ? k.alert : k.muted, k.bg);
    c.fillCircle(x0 + 6, y - 6, 4, k.bg, d.items[i].overdue ? k.alert : k.muted);
    snprintf_P(buf, sizeof buf, PSTR("%s"), d.items[i].title[0] ? d.items[i].title : TR("(bez tytułu)", "(no title)"));
    putFit(c, buf, x0 + 20, y, FONT_TEXT, k.text, k, x1 - x0 - 20);
  }
  if (d.nextDue > 0) {
    char when[16];
    dayHhmm(when, sizeof when, d.nextDue, now);
    // dayHhmm daje "pt 00:00" - termin zadania to tylko dzień, więc bez godziny.
    char* sp = strrchr(when, ' ');
    if (sp) *sp = 0;
    else snprintf_P(when, sizeof when, TRP("jutro", "tomorrow"));
    snprintf_P(buf, sizeof buf, TRP("Następne: %s · %s", "Next: %s · %s"), when, d.nextTitle);
    putFit(c, buf, x0, 228 + dy, FONT_SMALL, k.muted, k, x1 - x0);
  }
}

void Screen::drawReminders(Canvas& c, const ScreenState& s, const ReminderView& v, long long now, const Theme& t,
                           bool full) {
  const Colors k(t);
  const char* name = TR("Przypomnienia", "Reminders");
  if (!v.count) {
    if (full) message(c, s, name, TR("Brak przypomnień", "No reminders"), TR("dodaj je w panelu", "add them in the panel"), k);
    else header(c, s, name, zone(c, k, k.accent, HEAD, false));
    return;
  }
  // U góry pierwsze: oczekujące albo najbliższe. Zaraz po terminie góra miga kolorem ostrzegawczym.
  const ReminderItem& a = v.it[0];
  const int cut = 152;
  Colors z = zone(c, k, a.pending ? k.warm : k.accent, cut, full);
  if (a.pending && v.flash) {
    z = style.field ? k : k.on(k.warm);
    if (full) c.fillRect(0, 0, 240, cut, z.bg);
  }
  header(c, s, name, z);
  if (!full) return;
  const int x0 = mx(), x1 = 240 - x0;
  const uint16_t col = a.pending ? z.warm : z.accent;
  char buf[32], l1[64], l2[64], when[16] = "";
  if (a.pending && !z.field) {  // pełny pierścień: czeka na potwierdzenie
    const Arc arc{0, 1440, k.warm};
    ring(c, &arc, 1, k);
  }
  if (a.when > 0) dayHhmm(when, sizeof when, a.when, now);
  // "14:10" dużymi cyframi; dzień ("pt 14:10") nad godziną względną.
  char* sp = strrchr(when, ' ');
  const char* hour = sp ? sp + 1 : when;
  if (sp) *sp = 0;
  put(c, hour, x0 - 1, 96, FONT_MID, z.text, z);
  const int x = x0 + 12 + c.textWidth(hour, FONT_MID);
  snprintf_P(l1, sizeof l1, sp ? PSTR("%s · %s") : PSTR("%s"), a.pending ? TR("Czas na", "Time for") : TR("Następne", "Next up"), when);
  putFit(c, l1, x, 78, FONT_TEXT, col, z, x1 - x);
  if (a.when > 0) {
    relTime(buf, sizeof buf, a.when, now);
    put(c, buf, x, 96, FONT_SMALL, z.muted, z);
  }
  wrap2(c, a.name, FONT_TEXT, x1 - x0, l1, l2, sizeof l1);
  put(c, l1, x0, l2[0] ? 122 : 130, FONT_TEXT, z.text, z);
  if (l2[0]) put(c, l2, x0, 142, FONT_TEXT, z.text, z);
  if (!z.field && !style.field) c.fillRect(x0, cut + 1, x1 - x0, 1, k.line);
  // Pozostałe; przy oczekującym zostaje miejsce na podpowiedź.
  for (int i = 1; i < v.count && i < (a.pending ? 3 : 4); i++) {
    const ReminderItem& r = v.it[i];
    const int y = 155 + i * 21;
    when[0] = 0;
    if (r.when > 0) dayHhmm(when, sizeof when, r.when, now);
    put(c, when, x1, y, FONT_SMALL, r.pending ? k.warm : k.muted, k, RIGHT);
    snprintf_P(buf, sizeof buf, PSTR("%s"), r.name);
    putFit(c, buf, x0, y, FONT_TEXT, r.pending ? k.warm : k.text, k, x1 - x0 - 10 - c.textWidth(when, FONT_SMALL));
  }
  if (a.pending) put(c, TR("potwierdź w panelu", "confirm in the panel"), x0, 220, FONT_SMALL, k.warm, k);
}

void Screen::drawDayOfYear(Canvas& c, const ScreenState& s, const Theme& t, bool full) {
  const Colors k(t);
  const char* name = TR("Dzień roku", "Day of year");
  if (!s.timeValid) {
    if (full) message(c, s, name, TR("Brak czasu", "No time yet"), TR("czekam na synchronizację", "waiting for time sync"), k);
    return;
  }
  char num[12], of[24], pct[40], rest[48], week[24];
  const bool leap = (s.year % 4 == 0 && s.year % 100 != 0) || s.year % 400 == 0;
  const int days = leap ? 366 : 365, day = s.yday + 1, left = days - day;
  snprintf_P(num, sizeof num, PSTR("%d"), day);
  snprintf_P(of, sizeof of, TRP("dzień z %d", "day of %d"), days);
  snprintf_P(pct, sizeof pct, TRP("%d,%d%% roku za nami", "%d.%d%% of the year done"), day * 100 / days, day * 1000 / days % 10);
  if (left) snprintf_P(rest, sizeof rest, TRP("do końca roku: %d %s", "%d %s left this year"), left, left == 1 ? TR("dzień", "day") : TR("dni", "days"));
  else snprintf_P(rest, sizeof rest, TRP("ostatni dzień roku!", "last day of the year!"));
  snprintf_P(week, sizeof week, TRP("tydzień %d", "week %d"), isoWeek(s.year, s.yday, s.wday));
  // Rok podzielony na miesiące (obwód albo pasek w "Polu"); ciemniejsze: dni, które dopiero będą.
  static const uint8_t LEN[12] PROGMEM = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  const int end = style.field ? 240 - 2 * mx() : 1440, half = style.field ? 1 : 4, now = day * end / days;
  Arc m[13];
  int n = 0, from = 0;
  for (int i = 0; i < 12; i++) {
    const int to = from + pgm_read_byte(&LEN[i]) + (i == 1 && leap);
    const int a = from ? from * end / days + half : style.field ? 0 : half, b = to < days || !style.field ? to * end / days - half : end;
    if (a < now) m[n++] = {a, b < now ? b : now, k.accent};
    if (b > now) m[n++] = {a > now ? a : now, b, k.line};
    from = to;
  }
  if (style.field) {
    const Colors z = zone(c, k, k.accent, 142, full);
    header(c, s, name, z);
    if (!full) return;
    put(c, of, number(c, num, mx(), 124, 150, z.text, z) + 8, 124, FONT_TEXT, z.muted, z);
    for (int i = 0; i < n; i++) c.fillRect(mx() + m[i].from, 156, m[i].to - m[i].from, 8, m[i].col);
    put(c, pct, mx(), 188, FONT_TEXT, k.accent, k);
    put(c, rest, mx(), 207, FONT_SMALL, k.muted, k);
    put(c, week, mx(), 224, FONT_SMALL, k.muted, k);
    return;
  }
  if (full) {
    c.fillRect(0, 0, 240, SCREEN_END, k.bg);
    put(c, num, 120, 130, FONT_HERO, k.text, k, MID);
    put(c, of, 120, 154, FONT_SMALL, k.muted, k, MID);
    put(c, pct, 120, 182, FONT_TEXT, k.accent, k, MID);
    put(c, rest, 120, 202, FONT_SMALL, k.muted, k, MID);
    put(c, week, 120, 219, FONT_SMALL, k.muted, k, MID);
  }
  header(c, s, name, k);
  Colors gap = k;
  gap.line = k.bg;  // przerwy między miesiącami w kolorze tła
  ring(c, m, n, gap);
}

void Screen::drawNet(Canvas& c, const ScreenState& s, const NetData& d, const Theme& t, bool full) {
  const Colors k(t);
  const bool online = d.wifi && d.netMs >= 0;
  // Online = akcent; router odpowiada, internet nie = ciepły; brak Wi-Fi / routera = alert.
  const uint16_t col = online || (d.wifi && !d.n) ? k.accent : d.wifi && d.gwMs >= 0 ? k.warm : k.alert;
  const Colors z = zone(c, k, col, 130, full);
  header(c, s, RS("Internet"), z);
  if (!full) return;
  const int x0 = mx(), x1 = 240 - x0, dy = low(6);
  char buf[48];
  int x = x0;
  if (online) {
    snprintf_P(buf, sizeof buf, PSTR("%d"), d.netMs);
    const int nx = number(c, buf, x0, 118, 84, z.text, z);
    put(c, "ms", nx + 5, 118, FONT_SMALL, z.muted, z);
    x = 130;
  }
  c.fillCircle(x + 5, 80, 4.5f, z.field ? z.text : col, z.bg);
  put(c, !d.wifi ? TR("Brak Wi-Fi", "No Wi-Fi") : online ? RS("Online") : d.n ? TR("Brak internetu", "No internet") : TR("Sprawdzam...", "Checking..."),
      x + 15, 86, FONT_TEXT, z.text, z);
  if (online && d.upSec >= 0) {
    const long m = d.upSec / 60;
    put(c, TR("bez przerwy", "up for"), x, 104, FONT_SMALL, z.muted, z);
    if (m >= 60) snprintf_P(buf, sizeof buf, PSTR("%ld h %ld min"), m / 60, m % 60);
    else snprintf_P(buf, sizeof buf, PSTR("%ld min"), m);
    put(c, buf, x, 120, FONT_SMALL, z.muted, z);
  }
  // Router, straty, sygnał.
  for (int i = 0; i < 3; i++) {
    const Align a = i == 2 ? RIGHT : LEFT;
    const int px = i == 2 ? x1 : x0 + i * 85;
    if (i == 1) snprintf_P(buf, sizeof buf, PSTR("%d%%"), d.n ? d.lost * 100 / d.n : 0);
    else if (i == 2) snprintf_P(buf, sizeof buf, PSTR("–%d dBm"), d.rssi < 0 ? -d.rssi : 0);
    else if (d.gwMs >= 0) snprintf_P(buf, sizeof buf, PSTR("%d ms"), d.gwMs);
    else snprintf_P(buf, sizeof buf, PSTR("–"));
    if (i == 2 && (!d.wifi || d.rssi >= 0)) snprintf_P(buf, sizeof buf, PSTR("–"));
    put(c, buf, px, 150 + dy, FONT_TEXT, i == 1 && d.lost ? k.alert : k.text, k, a);
    put(c, i == 0 ? RS("router") : i == 1 ? TR("straty", "loss") : TR("sygnał", "signal"), px, 167 + dy, FONT_SMALL, k.muted, k, a);
  }
  // Historia pingu: słupki (wys. do 200 ms; od 100 ms ciepłe), strata = znacznik alertu.
  const int bw = (x1 - x0 + 2) / NetData::HIST, base = 208 + dy, hmax = 32;
  for (int i = 0; i < d.n; i++) {
    const int bx = x0 + (NetData::HIST - d.n + i) * bw, v = d.hist[i];
    const int h = v < 0 ? 6 : 3 + (v >= 200 ? hmax - 3 : v * (hmax - 3) / 200);
    c.fillRect(bx, base - h, bw - 2, h, v < 0 ? k.alert : v < 100 ? k.accent : k.warm);
  }
  put(c, TR("ping 1.1.1.1 · ostatnie 10 min", "ping 1.1.1.1 · last 10 min"), x0, base + 17, FONT_SMALL, k.muted, k);
}
