// Ekrany 240x240: zadania (Google Tasks), przypomnienia, dzień roku, status internetu.
// Rysowane w całości po zmianie danych (full=true); co minutę tylko nagłówek z zegarem.
#include <stdio.h>
#include <string.h>
#include "fonts.h"
#include "screen.h"
#include "screen_common.h"
#include "pstr.h"
#include "lang.h"

using namespace ScreenUtil;

namespace {

const uint32_t RED = 0xF43F5E, GREEN = 0x34D399;

// Kółko-obwódka (pole wyboru zadania).
void ring(Canvas& c, int x, int y, int r, uint16_t col, uint16_t bg) {
  c.fillCircle(x, y, r, col, bg);
  c.fillCircle(x, y, r - 2, bg, col);
}

// Mała statystyka: liczba (FONT_VALUE) i podpis pod nią, wyśrodkowane w cx.
void stat(Canvas& c, int cx, int y, int value, const char* label, uint16_t col, const Colors& k) {
  char b[12];
  snprintf_P(b, sizeof b, PSTR("%d"), value);
  c.text(b, cx, y, FONT_VALUE, col, k.card, C_BASE, 0, false);
  c.text(label, cx, y + 20, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
}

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
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, TR("Zadania", "Tasks"), k);
  if (!full) return;
  char buf[72];
  if (!configured) {
    centered(c, TR("Połącz skrypt Google", "Connect the Google script"), TR("w panelu: Kalendarz", "in the panel: Calendar"), k);
    return;
  }
  if (!d.valid) {
    centered(c, TR("Brak danych zadań", "No task data"), d.error[0] ? d.error : nullptr, k);
    return;
  }
  c.fillRoundRect(6, 44, 228, 62, 12, k.card, k.bg);
  stat(c, 44, 74, d.today, TR("na dziś", "today"), k.accent, k);
  stat(c, 120, 74, d.overdue, TR("zaległe", "overdue"), d.overdue ? rgb565(RED) : k.text, k);
  stat(c, 196, 74, d.open, TR("otwarte", "open"), k.text, k);
  if (!d.count) {
    c.text(TR("Na dziś wszystko zrobione", "All done for today"), 120, 150, FONT_TEXT, rgb565(GREEN), k.bg, C_BASE, 0, false);
  }
  for (int i = 0; i < d.count && i < 4; i++) {
    const int y = 134 + i * 24;
    ring(c, 18, y - 5, 6, d.items[i].overdue ? rgb565(RED) : k.muted, k.bg);
    snprintf_P(buf, sizeof buf, PSTR("%s"), d.items[i].title[0] ? d.items[i].title : TR("(bez tytułu)", "(no title)"));
    fitText(c, buf, FONT_TEXT, 196);
    c.text(buf, 32, y, FONT_TEXT, d.items[i].overdue ? rgb565(RED) : k.text, k.bg, L_BASE, 0, false);
  }
  if (d.nextDue > 0) {
    char when[16];
    dayHhmm(when, sizeof when, d.nextDue, now);
    // dayHhmm daje "pt 00:00" - termin zadania to tylko dzień, więc bez godziny.
    char* sp = strrchr(when, ' ');
    if (sp) *sp = 0;
    else snprintf_P(when, sizeof when, TRP("jutro", "tomorrow"));
    snprintf_P(buf, sizeof buf, TRP("Następne: %s · %s", "Next: %s · %s"), when, d.nextTitle);
    fitText(c, buf, FONT_SMALL, 224);
    c.text(buf, 120, 232, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
  }
}

void Screen::drawReminders(Canvas& c, const ScreenState& s, const ReminderView& v, long long now, const Theme& t,
                           bool full) {
  const Colors k(t);
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, TR("Przypomnienia", "Reminders"), k);
  if (!full) return;
  char buf[32], l1[64], l2[64], when[16];
  if (!v.count) {
    centered(c, TR("Brak przypomnień", "No reminders"), TR("dodaj je w panelu", "add them in the panel"), k);
    return;
  }
  // Karta: pierwsze (oczekujące albo najbliższe).
  const ReminderItem& a = v.it[0];
  const uint16_t accent = a.pending ? k.warm : k.accent;
  const uint16_t card = v.flash && a.pending ? accent : k.card;
  const uint16_t fg = v.flash && a.pending ? k.bg : k.text;
  c.fillRoundRect(6, 44, 228, 104, 12, card, k.bg);
  c.text(a.pending ? TR("Czas na", "Time for") : TR("Następne", "Next up"), 20, 68, FONT_SMALL,
         v.flash && a.pending ? k.bg : accent, card, L_BASE, 0, false);
  wrap2(c, a.name, FONT_TEXT, 200, l1, l2, sizeof l1);
  c.text(l1, 20, 92, FONT_TEXT, fg, card, L_BASE, 0, false);
  if (l2[0]) c.text(l2, 20, 112, FONT_TEXT, fg, card, L_BASE, 0, false);
  if (a.when > 0) {
    dayHhmm(when, sizeof when, a.when, now);
    relTime(buf, sizeof buf, a.when, now);
    snprintf_P(l1, sizeof l1, PSTR("%s · %s"), when, buf);
    c.text(l1, 20, 136, FONT_SMALL, v.flash && a.pending ? k.bg : k.muted, card, L_BASE, 0, false);
  }
  // Pozostałe.
  for (int i = 1; i < v.count && i < (a.pending ? 3 : 4); i++) {  // przy oczekującym miejsce na podpowiedź
    const ReminderItem& r = v.it[i];
    const int y = 146 + i * 24;
    if (r.pending) c.fillCircle(14, y - 5, 4, rgb565(RED), k.bg);
    snprintf_P(buf, sizeof buf, PSTR("%s"), r.name);
    fitText(c, buf, FONT_TEXT, 140);
    c.text(buf, 24, y, FONT_TEXT, k.text, k.bg, L_BASE, 0, false);
    if (r.when > 0) {
      dayHhmm(when, sizeof when, r.when, now);
      c.text(when, 228, y, FONT_SMALL, r.pending ? rgb565(RED) : k.muted, k.bg, R_BASE, 0, false);
    }
  }
  if (a.pending) c.text(TR("potwierdź w panelu lub aplikacji", "confirm in the panel or app"), 120, 234, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
}

void Screen::drawDayOfYear(Canvas& c, const ScreenState& s, const Theme& t, bool full) {
  const Colors k(t);
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, TR("Dzień roku", "Day of year"), k);
  if (!full) return;
  if (!s.timeValid) {
    centered(c, TR("Brak czasu", "No time yet"), TR("czekam na synchronizację", "waiting for time sync"), k);
    return;
  }
  char buf[48];
  const bool leap = (s.year % 4 == 0 && s.year % 100 != 0) || s.year % 400 == 0;
  const int days = leap ? 366 : 365, day = s.yday + 1, left = days - day;
  c.fillRoundRect(6, 44, 228, 112, 12, k.card, k.bg);
  snprintf_P(buf, sizeof buf, PSTR("%d"), day);
  c.text(buf, 120, 108, FONT_CLOCK, k.accent, k.card, C_BASE, 0, false);
  snprintf_P(buf, sizeof buf, TRP("dzień z %d", "day of %d"), days);
  c.text(buf, 120, 130, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
  bar(c, 22, 140, 196, (long)day * 1000 / days, k.accent, k);
  snprintf_P(buf, sizeof buf, TRP("%d,%d%% roku za nami", "%d.%d%% of the year done"), day * 100 / days, day * 1000 / days % 10);
  c.text(buf, 120, 182, FONT_TEXT, k.text, k.bg, C_BASE, 0, false);
  if (left) snprintf_P(buf, sizeof buf, TRP("do końca roku: %d %s", "%d %s left this year"), left, left == 1 ? TR("dzień", "day") : TR("dni", "days"));
  else snprintf_P(buf, sizeof buf, TRP("ostatni dzień roku!", "last day of the year!"));
  c.text(buf, 120, 206, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
  snprintf_P(buf, sizeof buf, TRP("tydzień %d", "week %d"), isoWeek(s.year, s.yday, s.wday));
  c.text(buf, 120, 228, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
}

void Screen::drawNet(Canvas& c, const ScreenState& s, const NetData& d, const Theme& t, bool full) {
  const Colors k(t);
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, RS("Internet"), k);
  if (!full) return;
  char buf[48];
  const bool online = d.wifi && d.netMs >= 0;
  const uint16_t col = !d.wifi ? rgb565(RED) : online ? rgb565(GREEN) : (d.gwMs >= 0 ? rgb565(0xFACC15) : rgb565(RED));
  c.fillRoundRect(6, 44, 228, 62, 12, k.card, k.bg);
  c.fillCircle(24, 70, 6, col, k.card);
  const char* st = !d.wifi ? TR("Brak Wi-Fi", "No Wi-Fi") : online ? RS("Online") : d.n ? TR("Brak internetu", "No internet") : TR("Sprawdzam...", "Checking...");
  c.text(st, 38, 76, FONT_TEXT, k.text, k.card, L_BASE, 0, false);
  if (d.upSec >= 0 && online) {
    const long m = d.upSec / 60;
    if (m >= 60) snprintf_P(buf, sizeof buf, TRP("bez przerwy %ld h %ld min", "up %ldh %ldmin"), m / 60, m % 60);
    else snprintf_P(buf, sizeof buf, TRP("bez przerwy %ld min", "up %ld min"), m);
    c.text(buf, 38, 96, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);
  }
  if (online) {
    snprintf_P(buf, sizeof buf, PSTR("%d"), d.netMs);
    c.text(buf, 202, 80, FONT_VALUE, k.accent, k.card, R_BASE, 0, false);
    c.text("ms", 224, 80, FONT_SMALL, k.muted, k.card, R_BASE, 0, false);
  }
  // Router, straty, sygnał.
  static const char LBL_PL[3][8] PROGMEM = {"router", "straty", "sygnał"};
  static const char LBL_EN[3][8] PROGMEM = {"router", "loss", "signal"};
  for (int i = 0; i < 3; i++) {
    const int cx = 40 + i * 80;
    if (i == 0) {
      if (d.gwMs >= 0) snprintf_P(buf, sizeof buf, PSTR("%d ms"), d.gwMs);
      else snprintf_P(buf, sizeof buf, PSTR("–"));
    } else if (i == 1) {
      snprintf_P(buf, sizeof buf, PSTR("%d%%"), d.n ? d.lost * 100 / d.n : 0);
    } else {
      snprintf_P(buf, sizeof buf, PSTR("%d dBm"), d.rssi);
    }
    c.text(buf, cx, 134, FONT_TEXT, i == 1 && d.lost ? rgb565(RED) : k.text, k.bg, C_BASE, 0, false);
    c.text(ramStr(Lang::pl ? LBL_PL[i] : LBL_EN[i]), cx, 152, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
  }
  // Historia pingu: słupki (wys. do 200 ms), strata = czerwony znacznik.
  const int x0 = 9, bw = 6, gap = 1, base = 222, hmax = 52;
  c.fillRect(x0, base + 1, NetData::HIST * (bw + gap) - gap, 1, k.card);
  for (int i = 0; i < d.n; i++) {
    const int x = x0 + (NetData::HIST - d.n + i) * (bw + gap);
    const int v = d.hist[i];
    if (v < 0) {
      c.fillRect(x, base - 6, bw, 6, rgb565(RED));
      continue;
    }
    const int h = 2 + (v >= 200 ? hmax - 2 : v * (hmax - 2) / 200);
    c.fillRect(x, base - h, bw, h, v < 60 ? rgb565(GREEN) : v < 150 ? rgb565(0xFACC15) : rgb565(0xFB923C));
  }
  c.text(TR("ping 1.1.1.1 · ostatnie 10 min", "ping 1.1.1.1 · last 10 min"), 120, 238, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
}
