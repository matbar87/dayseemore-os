// Ekrany "Następne wydarzenie" (odliczanie do wydarzenia z kalendarza) i "Pomodoro" (240x240).
//
// Następne wydarzenie:                         Pomodoro:
//   30  Następne               14:37            30  Pomodoro                 14:37
//   66  ● Spotkanie zespołu                     70          Skupienie
//   88    w sprawie budżetu                     84 ╭──────────────────────────────╮
//  100 ╭──────────────────────────────╮        136 │            24:59             │
//  122 │ Zaczyna się za               │        152 │ ━━━━━━━━━━━━━━━━━━━━━━━━━━━━ │
//  162 │          00:23:45            │        166 ╰──────────────────────────────╯
//  172 │ ━━━━━━━━━━━━━━━━━━━━━━━━━━━━ │        194        ● ● ○ ○   2/4
//  184 ╰──────────────────────────────╯        220      skupienie dziś 1 h 15 min
//  206        15:00 – 16:00
//  226   Następnie 17:00 Trening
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
}  // namespace

void ScreenUtil::header(Canvas& c, const ScreenState& s, const char* name, const Colors& k) {
  char buf[8];
  c.text(name, 12, 30, FONT_TEXT, k.text, k.bg, L_BASE, 150);
  if (s.timeValid) snprintf_P(buf, sizeof buf, PSTR("%02d:%02d"), s.hour, s.minute);
  else snprintf_P(buf, sizeof buf, PSTR("--:--"));
  c.text(buf, 228, 30, FONT_VALUE, k.accent, k.bg, R_BASE, 64);
}

// Pasek postępu 0..1000 (‰) w karcie.
void ScreenUtil::bar(Canvas& c, int x, int y, int w, long permille, uint16_t col, const Colors& k) {
  const int h = 6;
  if (permille < 0) permille = 0;
  if (permille > 1000) permille = 1000;
  const int fw = (int)(w * permille / 1000);
  c.fillRoundRect(x, y, w, h, h / 2, k.bg, k.card);
  if (fw >= h) c.fillRoundRect(x, y, fw, h, h / 2, col, k.bg);
}

void ScreenUtil::centered(Canvas& c, const char* a, const char* b, const Colors& k) {
  char l1[64], l2[64];
  c.fillRoundRect(6, 84, 228, 82, 12, k.card, k.bg);
  c.text(a, 120, 118, FONT_TEXT, k.text, k.card, C_BASE, 0, false);
  if (b) {  // dłuższy komunikat (np. błąd) w dwóch liniach
    wrap2(c, b, FONT_SMALL, 210, l1, l2, sizeof l1);
    c.text(l1, 120, l2[0] ? 140 : 142, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
    if (l2[0]) c.text(l2, 120, 157, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
  }
}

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
  char buf[64], l1[64], l2[64], t1[16], t2[16];
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, TR("Następne", "Next event"), k);

  const int idx = nextEvent(cal, now);
  if (idx < 0) {
    if (!full) return;
    if (!cal.configured) centered(c, TR("Połącz kalendarz", "Connect your calendar"), TR("w panelu w przeglądarce", "in the web panel"), k);
    else if (!cal.valid) centered(c, TR("Brak danych kalendarza", "No calendar data"), nullptr, k);
    else centered(c, TR("Na dziś to wszystko", "That's all for today"), TR("brak kolejnych wydarzeń", "no more events"), k);
    return;
  }
  const CalEvent& e = cal.ev[idx];
  const bool ongoing = e.start <= now;
  const long long rem = ongoing ? e.end - now : e.start - now;
  const long mins = (long)(rem / 60);

  if (full) {
    wrap2(c, e.title[0] ? e.title : (Lang::pl ? "(bez tytułu)" : "(no title)"), FONT_TEXT, 200, l1, l2, sizeof l1);
    const int y1 = l2[0] ? 66 : 76;
    c.fillCircle(17, y1 - 6, 4.5f, rgb565(e.color), k.bg);
    c.text(l1, 30, y1, FONT_TEXT, k.text, k.bg, L_BASE, 0, false);
    if (l2[0]) c.text(l2, 30, 88, FONT_TEXT, k.text, k.bg, L_BASE, 0, false);
    c.fillRoundRect(6, 100, 228, 84, 12, k.card, k.bg);

    dayHhmm(t1, sizeof t1, e.start, now);
    dayHhmm(t2, sizeof t2, e.end, now);
    snprintf_P(buf, sizeof buf, PSTR("%s – %s"), t1, t2);
    c.text(buf, 120, 206, FONT_SMALL, k.text, k.bg, C_BASE, 0, false);
    // Następne po tym (z godziną), jeśli jest.
    int nx = -1;
    for (int i = 0; i < cal.count; i++) {
      const CalEvent& x = cal.ev[i];
      if (i != idx && !x.allDay && x.start > (ongoing ? now : e.start) && (nx < 0 || x.start < cal.ev[nx].start))
        nx = i;
    }
    if (nx >= 0) {
      dayHhmm(t1, sizeof t1, cal.ev[nx].start, now);
      snprintf_P(buf, sizeof buf, TRP("Następnie %s %s", "Then %s %s"), t1, cal.ev[nx].title);
      fitText(c, buf, FONT_SMALL, 220);
      c.text(buf, 120, 227, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
    }
  }

  // Kolor wg pozostałego czasu: trwa = zielony, < 10 min = czerwony, < 30 min = ciepły, dalej akcent.
  const uint16_t col = ongoing ? rgb565(GREEN) : mins < 10 ? rgb565(RED) : mins < 30 ? k.warm : k.accent;
  if (rem >= 86400) {
    snprintf_P(buf, sizeof buf, ongoing ? TRP("Trwa · koniec za %ld d", "Now · ends in %ld d")
                                        : TRP("Zaczyna się za %ld d", "Starts in %ld d"), (long)(rem / 86400));
  } else {
    snprintf_P(buf, sizeof buf, ongoing ? TRP("Trwa · koniec za", "Now · ends in") : TRP("Zaczyna się za", "Starts in"));
  }
  c.text(buf, 22, 122, FONT_SMALL, col, k.card, L_BASE, 196);
  const long r = (long)(rem % 86400);
  snprintf_P(buf, sizeof buf, PSTR("%02ld:%02ld:%02ld"), r / 3600, (r / 60) % 60, r % 60);
  c.text(buf, 120, 162, FONT_TEMP, col, k.card, C_BASE, 216);
  long pm;
  if (ongoing) pm = e.end > e.start ? (long)((now - e.start) * 1000 / (e.end - e.start)) : 1000;
  else pm = rem >= 3600 ? 0 : (long)(1000 - rem * 1000 / 3600);  // ostatnia godzina przed startem
  bar(c, 22, 172, 196, pm, col, k);
}

void Screen::drawPomodoro(Canvas& c, const ScreenState& s, const PomoView& v, const Theme& t, bool full) {
  const Colors k(t);
  const uint16_t phaseCol = v.phase == POMO_WORK ? k.warm : v.phase == POMO_IDLE ? k.muted : rgb565(GREEN);
  const uint16_t card = v.flash ? phaseCol : k.card;
  const uint16_t fg = v.flash ? k.bg : (v.running ? k.text : k.muted);
  if (full) {
    c.fillRect(0, 0, 240, 240, k.bg);
    c.fillRoundRect(6, 84, 228, 82, 12, card, k.bg);
  }
  header(c, s, RS("Pomodoro"), k);

  char buf[48];
  const char* name = v.phase == POMO_WORK   ? TR("Skupienie", "Focus")
                     : v.phase == POMO_BREAK ? TR("Przerwa", "Break")
                     : v.phase == POMO_LONG  ? TR("Długa przerwa", "Long break")
                                             : TR("Gotowy", "Ready");
  if (v.phase != POMO_IDLE && !v.running) snprintf_P(buf, sizeof buf, TRP("%s · pauza", "%s · paused"), name);
  else snprintf_P(buf, sizeof buf, PSTR("%s"), name);
  c.text(buf, 120, 70, FONT_TEXT, v.running || v.phase == POMO_IDLE ? phaseCol : k.muted, k.bg, C_BASE, 220);

  const long r = v.remaining < 0 ? 0 : v.remaining;
  snprintf_P(buf, sizeof buf, PSTR("%02ld:%02ld"), r / 60, r % 60);
  c.text(buf, 120, 138, FONT_TEMP, fg, card, C_BASE, 200);
  const long pm = v.total > 0 ? (v.total - r) * 1000 / v.total : 0;
  if (!v.flash) bar(c, 26, 151, 188, pm, phaseCol, k);
  else c.fillRect(26, 151, 188, 6, card);

  // Cel dzienny: kropki (do 12) i "2/4"; bez celu - sama liczba sesji. Zmienia się tylko
  // po ukończonej sesji (wtedy ui.cpp rysuje cały ekran).
  const int shown = v.goal > 12 ? 12 : v.goal;
  if (full && shown > 0) {
    snprintf_P(buf, sizeof buf, PSTR("%d/%d"), v.done, v.goal);
    const int tw = c.textWidth(buf, FONT_SMALL), gap = 15;
    const int w = shown * gap + 6 + tw, x0 = 120 - w / 2;
    for (int i = 0; i < shown; i++) {
      const bool on = i < v.done;
      c.fillCircle(x0 + i * gap + 5, 191, 5, on ? k.warm : k.card, k.bg);
    }
    c.text(buf, x0 + shown * gap + 6, 196, FONT_SMALL, v.done >= v.goal ? rgb565(GREEN) : k.muted, k.bg, L_BASE, 0,
           false);
  } else if (full) {
    snprintf_P(buf, sizeof buf, TRP("sesje dziś: %d", "sessions today: %d"), v.done);
    c.text(buf, 120, 196, FONT_SMALL, k.muted, k.bg, C_BASE, 220);
  }
  const long m = v.focusSec / 60;
  if (m >= 60) snprintf_P(buf, sizeof buf, TRP("skupienie dziś %ld h %ld min", "focus today %ldh %ldmin"), m / 60, m % 60);
  else snprintf_P(buf, sizeof buf, TRP("skupienie dziś %ld min", "focus today %ld min"), m);
  c.text(buf, 120, 220, FONT_SMALL, k.muted, k.bg, C_BASE, 220);
}
