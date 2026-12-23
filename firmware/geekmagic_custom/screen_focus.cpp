// Ekrany "Następne wydarzenie" (odliczanie do wydarzenia z kalendarza) i "Pomodoro" (240x240).
//
// Następne wydarzenie:                         Pomodoro:
//   41  Następne               14:37            41  Pomodoro                 14:37
//   72  ● Dentysta  (albo 2 wiersze)            76          Skupienie
//  151          33:00                          151            14:59
//  180      Zaczyna się za                     180        ▬ ▬ ▬ ▬   2/4
//  198      15:10 – 15:40                      210   skupienie dziś 1 h 2 min
//  216  Następnie 16:00 Odebrać paczkę
// Pierścień albo poziom pola: ile zostało (do początku: z ostatniej godziny).
#include <algorithm>
#include <stdio.h>
#include <string.h>
#include "screen.h"
#include "screen_common.h"
#include "pstr.h"
#include "lang.h"

using namespace ScreenUtil;

int Screen::nextEvent(const CalendarData& cal, long long now) {
  if (!cal.valid) return -1;
  int best = -1;
  for (int i = 0; i < cal.count; i++) {  // najbliższe, które się jeszcze nie zaczęło
    const CalEvent& e = cal.ev[i];
    if (!e.allDay && e.start > now && (best < 0 || e.start < cal.ev[best].start)) best = i;
  }
  if (best >= 0) return best;
  for (int i = 0; i < cal.count; i++) {  // brak: trwające, które skończy się najwcześniej
    const CalEvent& e = cal.ev[i];
    if (!e.allDay && e.start <= now && e.end > now && (best < 0 || e.end < cal.ev[best].end)) best = i;
  }
  return best;
}

void Screen::drawNextEvent(Canvas& c, const ScreenState& s, const CalendarData& cal, long long now, const Theme& t,
                           bool full) {
  const Colors k(t);
  char l1[64], l2[64], when[40], label[32], after[80] = "";
  const char* name = TR("Następne", "Next event");
  const int idx = nextEvent(cal, now);
  if (idx < 0) {
    if (!full) return header(c, s, name, zone(c, k, k.accent, HEAD, false));
    if (!cal.configured) message(c, s, name, TR("Połącz kalendarz", "Connect your calendar"), TR("w panelu w przeglądarce", "in the web panel"), k);
    else if (!cal.valid) message(c, s, name, TR("Brak danych kalendarza", "No calendar data"), nullptr, k);
    else message(c, s, name, TR("Na dziś to wszystko", "That's all for today"), TR("brak kolejnych wydarzeń", "no more events"), k);
    return;
  }
  const CalEvent& e = cal.ev[idx];
  const bool ongoing = e.start <= now;
  const long rem = (long)(ongoing ? e.end - now : e.start - now);
  wrap2(c, e.title[0] ? e.title : TR("(bez tytułu)", "(no title)"), FONT_TEXT, 184, l1, l2, sizeof l1);
  timeRange(when, sizeof when, e, now);
  // Następne po tym (z godziną), jeśli jest.
  int nx = -1;
  for (int i = 0; i < cal.count; i++) {
    const CalEvent& x = cal.ev[i];
    if (i != idx && !x.allDay && (ongoing ? x.start > now : x.start >= e.start) && (nx < 0 || x.start < cal.ev[nx].start)) nx = i;
  }
  if (nx >= 0) {
    char at[16];
    dayHhmm(at, sizeof at, cal.ev[nx].start, now);
    snprintf_P(after, sizeof after, TRP("Następnie %s %s", "Then %s %s"), at, cal.ev[nx].title);
    fitText(c, after, FONT_SMALL, 196);
  }
  snprintf_P(label, sizeof label, ongoing ? TRP("Trwa · koniec za", "Now · ends in") : TRP("Zaczyna się za", "Starts in"));

  // Mniej niż 30 min do startu = ciepły (uwaga), poza tym akcent; cyfry jak w minutniku.
  const uint16_t col = !ongoing && rem < 1800 ? k.warm : k.accent;
  const long long span = ongoing ? e.end - e.start : 3600;
  const int left = rem >= span ? 1440 : (int)(rem * 1440LL / span);
  gauge(c, k, col, left, full, [&](Canvas& d, const Colors& p) {
    header(d, s, name, p);
    const int y = l2[0] ? 66 : 72, x = mx();
    d.fillCircle(x + 5, y - 6, 4.5f, p.field ? p.text : rgb565(e.color), p.bg);
    put(d, l1, x + 16, y, FONT_TEXT, p.text, p);
    if (l2[0]) put(d, l2, x + 16, y + 19, FONT_TEXT, p.text, p);
    counter(d, rem, p.text, p);
    const int dy = rem >= 86400 ? 14 : 0;  // pod dwoma wierszami cyfr nie ma już miejsca na godziny
    put(d, label, 120, 180 + dy, FONT_SMALL, p.field ? p.text : col, p, MID, 196);
    if (!dy) put(d, when, 120, 198, FONT_SMALL, p.text, p, MID, 196);
    put(d, dy ? when : after, 120, 216, FONT_SMALL, p.muted, p, MID, 196);
  });
}

void Screen::drawPomodoro(Canvas& c, const ScreenState& s, const PomoView& v, const Theme& t, bool full) {
  const Colors k(t);
  const uint16_t phaseCol = v.phase == POMO_WORK ? k.warm : v.phase == POMO_IDLE ? k.muted : k.cold;
  const uint16_t col = v.running || v.phase == POMO_IDLE ? phaseCol : k.muted;
  char name[40], count[24], focus[40];
  const char* ph = v.phase == POMO_WORK   ? TR("Skupienie", "Focus")
                   : v.phase == POMO_BREAK ? TR("Przerwa", "Break")
                   : v.phase == POMO_LONG  ? TR("Długa przerwa", "Long break")
                                           : TR("Gotowy", "Ready");
  if (v.phase != POMO_IDLE && !v.running) snprintf_P(name, sizeof name, TRP("%s · pauza", "%s · paused"), ph);
  else snprintf_P(name, sizeof name, PSTR("%s"), ph);
  const long r = v.remaining < 0 ? 0 : v.remaining, m = v.focusSec / 60;
  if (m >= 60) snprintf_P(focus, sizeof focus, TRP("skupienie dziś %ld h %ld min", "focus today %ldh %ldmin"), m / 60, m % 60);
  else snprintf_P(focus, sizeof focus, TRP("skupienie dziś %ld min", "focus today %ld min"), m);
  // Cel dzienny: kreski (do 12) i "2/4"; bez celu - sama liczba sesji.
  const int shown = v.goal > 12 ? 12 : v.goal;
  if (shown > 0) snprintf_P(count, sizeof count, PSTR("%d/%d"), v.done, v.goal);
  else snprintf_P(count, sizeof count, TRP("sesje dziś: %d", "sessions today: %d"), v.done);

  auto body = [&](Canvas& d, const Colors& p) {
    header(d, s, RS("Pomodoro"), p);
    put(d, name, 120, 76, FONT_TEXT, p.field ? p.text : col, p, MID, 200);
    counter(d, r, v.running || v.flash ? p.text : p.muted, p);
    const int step = shown ? std::min(26, 160 / shown) : 0, bw = step - (step > 14 ? 6 : 3);
    const int x = 120 - (shown * step + c.textWidth(count, FONT_SMALL)) / 2;
    for (int i = 0; i < shown; i++)
      d.fillRoundRect(x + i * step, 174, bw, 6, 3, i < v.done ? (p.field ? p.text : k.warm) : p.line, p.bg);
    put(d, count, x + shown * step + (shown ? 2 : 0), 182, FONT_SMALL, p.muted, p);
    put(d, focus, 120, 210, FONT_SMALL, p.muted, p, MID, 190);
  };
  if (v.flash) {  // właśnie zmieniła się faza: cały ekran w jej kolorze
    if (full) c.fillRect(0, 0, 240, SCREEN_END, phaseCol);
    const Colors z = k.on(phaseCol);
    ring(c, nullptr, 0, z);
    return body(c, z);
  }
  gauge(c, k, col, v.total > 0 ? (int)(r * 1440LL / v.total) : 1440, full, body);
}
