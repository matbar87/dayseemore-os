// Co naprawdę trafia na matrycę ST7789: ekrany narysowane kodem z urządzenia (canvas_tft.cpp) na udawanym
// wyświetlaczu, dla każdego położenia obrazu z panelu (0-14 linii zasłoniętych przez obudowę).
//  * podgląd dla panelu i aplikacji = widoczna część matrycy, piksel w piksel;
//  * pierścień ma 3 px od każdej krawędzi widocznej części, treść jest w nim wyśrodkowana i nic go nie zamazuje;
//  * pierścień i znacznik pory dnia nie zamazują treści (każda minuta doby);
//  * nagłówek w "Polu" ma jednolite tło od górnej krawędzi (żadnego paska), przy każdym poziomie i dniu roku.
// Linker podmienia ScreenUtil::ring (--wrap w test.sh), żeby dało się narysować samą treść.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <initializer_list>
#include "canvas_tft.h"
#include "lang.h"
#include "schedule.h"
#include "screen.h"
#include "screen_common.h"
#include "st7789.h"
#include "themes.h"

// --- pierścień na żądanie ---
#define RING _ZN10ScreenUtil4ringER6CanvasPKNS_3ArcEiRK6Colorsbi
#define JOIN2(a, b) a##b
#define JOIN(a, b) JOIN2(a, b)
bool noRing = false;
extern "C" void JOIN(__real_, RING)(Canvas& c, const ScreenUtil::Arc* arcs, int n, const Colors& k, bool clock, int marker);
extern "C" void JOIN(__wrap_, RING)(Canvas& c, const ScreenUtil::Arc* arcs, int n, const Colors& k, bool clock, int marker) {
  if (!noRing) JOIN(__real_, RING)(c, arcs, n, k, clock, marker);
}

// --- udawany wyświetlacz ---
namespace {
uint16_t matrix[240][240];
int wx, wy, ww, wh, at;
void next(uint16_t c) {
  if (at >= ww * wh) printf("ŹLE: zapis poza oknem\n"), exit(1);
  matrix[wy + at / ww][wx + at % ww] = c;
  at++;
}
}  // namespace
void St7789::window(int x, int y, int w, int h) {
  if (x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > 240 || y + h > 240) printf("ŹLE: okno %d,%d %dx%d\n", x, y, w, h), exit(1);
  wx = x, wy = y, ww = w, wh = h, at = 0;
}
void St7789::fill(uint16_t c, uint32_t n) { while (n--) next(c); }
void St7789::push(const uint16_t* px, uint32_t n) { while (n--) next(*px++); }

namespace {
int checks = 0, failures = 0;
void check(bool ok, const char* what, int hidden, const char* name, int a = 0, int b = 0) {
  checks++;
  if (!ok && failures++ < 20) printf("ŹLE %s (zasłonięte %d, %s, %s): %d %d\n", what, hidden, Screen::style.field ? "pole" : "obwód", name, a, b);
}

struct Box { int left, right, top, bottom; };  // odstępy od krawędzi widocznej części
Box margins(int rows, uint16_t bg, int insetX, int inset) {
  Box m{240, 240, 240, 240};
  for (int y = inset; y < rows - inset; y++)
    for (int x = insetX; x < 240 - insetX; x++) {
      if (matrix[y][x] == bg) continue;
      if (x < m.left) m.left = x;
      if (239 - x < m.right) m.right = 239 - x;
      if (y < m.top) m.top = y;
      if (rows - 1 - y < m.bottom) m.bottom = rows - 1 - y;
    }
  return m;
}

// Podgląd składany z pasów po 16 linii jak w main.cpp (handleScreenshot).
template <class F>
int previewDiff(int rows, F draw) {
  int diff = 0;
  TftCanvas* strip = TftCanvas::newLayer(240, 16);
  Screen::style.snapshot = true;
  for (int y0 = 0; y0 < rows; y0 += 16) {
    strip->rect(0, 0, 240, 16, 0);
    ShiftedCanvas sc(*strip, y0 + Screen::style.top);
    draw(sc);
    for (int y = 0; y < 16 && y0 + y < rows; y++)
      for (int x = 0; x < 240; x++) diff += strip->pixel(x, y) != matrix[y0 + y][x];
  }
  Screen::style.snapshot = false;
  delete strip;
  return diff;
}

// Miejsca, w których jest pierścień ze znacznikiem (minute < 0: bez), nie mogą być puste, a znacznik - naruszony.
int badX = 0, badY = 0;  // pierwsze uszkodzone miejsce
int ringDamage(int rows, const Colors& k, int minute) {
  static uint16_t kept[240][240];
  memcpy(kept, matrix, sizeof kept);
  TftCanvas c;
  c.setShift(Screen::style.top);
  c.fillRect(0, 0, 240, SCREEN_END, k.bg);
  ScreenUtil::ring(c, nullptr, 0, k, true, minute);
  int bad = 0;
  for (int y = 0; y < rows; y++)
    for (int x = 0; x < 240; x++)
      if (matrix[y][x] != k.bg && (kept[y][x] == k.bg || (matrix[y][x] == k.text && kept[y][x] != k.text))) {
        if (!bad++) badX = x, badY = y;
      }
  memcpy(matrix, kept, sizeof kept);
  return bad;
}

// Piksele treści (draw bez pierścienia), które pierścień zmienił.
template <class F>
int contentDamage(int rows, uint16_t bg, F draw) {
  static uint16_t content[240][240];
  noRing = true;
  draw();
  noRing = false;
  memcpy(content, matrix, sizeof content);
  draw();
  int bad = 0;
  for (int y = 0; y < rows; y++)
    for (int x = 0; x < 240; x++)
      if (content[y][x] != bg && matrix[y][x] != content[y][x])
        if (!bad++) badX = x, badY = y;
  return bad;
}
}  // namespace

// Pierwszy wiersz nagłówka, którego tło różni się od górnej krawędzi (0 = jednolite).
int headerStrip() {
  for (int y = 1; y < ScreenUtil::HEAD - Screen::style.top; y++)
    for (int x : {0, 239})
      if (matrix[y][x] != matrix[0][x]) return y;
  return 0;
}

// Argument: wariant wyglądu 0-3 (test.sh uruchamia je równolegle); bez niego wszystkie.
int main(int argc, char** argv) {
  const int only = argc > 1 ? atoi(argv[1]) : -1;
  const Theme& t = THEME_PRESETS[0].t;
  const Colors k(t);
  WeatherData w;
  w.valid = true;
  w.temp = -12.4f; w.feels = -18; w.tmin = -14.6f; w.tmax = -9.2f;
  w.humidity = 100; w.wind = 112; w.windDir = 315; w.pressure = 1013;
  w.code = 2; w.sunrise = 458; w.sunset = 924; w.aqi = 55; w.uvMax = 7; w.popToday = 100;
  ScreenState s;
  s.timeValid = true; s.wday = 3; s.mday = 23; s.mon = 11; s.yday = 356;
  s.ip = "192.168.1.23"; s.city = "Kraków"; s.locationSet = true; s.wx = &w;
  const long long now = 1797990000;
  CalendarData cal;
  cal.configured = cal.valid = true;
  cal.count = 4;
  for (int i = 0; i < 4; i++) {
    snprintf(cal.ev[i].title, sizeof cal.ev[i].title, "Spotkanie zespołu %d w sprawie budżetu", i);
    cal.ev[i].start = now + 1830 + i * 5400;
    cal.ev[i].end = cal.ev[i].start + 3600;
    cal.ev[i].color = 0x33AA55;
  }
  TimerView tv;
  tv.active = true; tv.total = 600; tv.remaining = 431;
  snprintf(tv.status, sizeof tv.status, "Odliczanie");
  snprintf(tv.info, sizeof tv.info, "ustawiono 00:10:00");

  TftCanvas c;  // jeden wyświetlacz dla wszystkich położeń: po zmianie suwaka nic nie może zostać po poprzednim
  for (int style = 0; style < 4; style++) {
    if (only >= 0 && style != only) continue;
    Screen::style.field = style & 1;
    Screen::style.wxAll = style & 2;
    for (int i = 0; i <= 16; i++) {
      const int hidden = i <= 14 ? i : (16 - i) * 8, rows = 240 - hidden;
      Screen::style.window(hidden);
      c.setShift(Screen::style.top);
      auto draw = [&](const char* name, int minute, bool preview, auto f) {
        f(c, true);
        check(matrix[239][1] == matrix[rows - 1][1], "pas pod obudową", hidden, name);
        const int diff = preview ? previewDiff(rows, [&](Canvas& p) { f(p, true); }) : 0;
        check(!diff, "podgląd inny niż matryca", hidden, name, diff);
        if (Screen::style.field) {
          check(!headerStrip(), "pasek na nagłówku", hidden, name, headerStrip());
          f(c, false);
          check(!headerStrip(), "pasek na nagłówku po odświeżeniu", hidden, name, headerStrip());
          return;
        }
        int bad = ringDamage(rows, k, minute);
        check(!bad, "uszkodzony pierścień", hidden, name, badX, badY);
        f(c, false);
        bad = ringDamage(rows, k, minute);
        check(!bad, "uszkodzony pierścień po odświeżeniu", hidden, name, badX, badY);
      };
      for (int m = i % 7; m < 1440; m += 31) {
        s.hour = m / 60; s.minute = m % 60; s.page = m % 3;
        draw("pogoda", m, m % 5 == 0, [&](Canvas& d, bool full) {
          if (full) return Screen::drawAll(d, s, t);
          Screen::drawClock(d, s, t);
          Screen::drawInfoLine(d, s, t);
          Screen::drawPage(d, s, t);
        });
        if (m % 4 == 0 && style < 2) draw("kalendarz", m, m % 5 == 0, [&](Canvas& d, bool full) { Screen::drawCalendar(d, s, cal, now, t, full, m); });
      }
      if (!Screen::style.field && (i == 0 || i == 8 || i == 14))
        for (int m = 0; m < 1440; m++) {
          s.hour = m / 60; s.minute = m % 60; s.page = m % 3;
          int bad = contentDamage(rows, k.bg, [&] { Screen::drawAll(c, s, t); });
          check(!bad, "pierścień zamazał treść", hidden, "pogoda", badX, badY);
          if (style) continue;
          bad = contentDamage(rows, k.bg, [&] { Screen::drawCalendar(c, s, cal, now, t, true, 0); });
          check(!bad, "pierścień zamazał treść", hidden, "kalendarz", badX, badY);
        }
      if (style < 2) {
        // Każdy układ cyfr i każdy poziom: od pełnego do zera.
        for (long rem : {431L, 3599L, 35999L, 36000L, 75528L, 86399L, 86400L, 40 * 86400L}) {
          tv.remaining = rem;
          for (long total = rem; total <= rem * 1.4; total += Screen::style.field ? rem / 50 + 1 : rem / 3 + 1) {
            tv.total = total;
            draw("minutnik", -1, total == rem, [&](Canvas& d, bool full) { Screen::drawTimer(d, s, tv, t, full); });
          }
          StopwatchView sv;
          sv.running = true;
          sv.elapsed = rem;
          draw("stoper", -1, false, [&](Canvas& d, bool full) { Screen::drawStopwatch(d, s, sv, t, full); });
        }
        for (int v = 0; v <= 1500; v += Screen::style.field ? 7 : 125) {
          PomoView p;
          p.phase = POMO_WORK; p.running = true; p.total = 1500; p.remaining = 1500 - v;
          draw("pomodoro", -1, false, [&](Canvas& d, bool full) { Screen::drawPomodoro(d, s, p, t, full); });
          draw("następne", -1, false, [&](Canvas& d, bool full) { Screen::drawNextEvent(d, s, cal, now - 2100 + v * 2, t, full); });
        }
        ScreenState q = s;
        for (q.yday = 0; q.yday < 365; q.yday += Screen::style.field ? 1 : 45) {
          if (Screen::style.field) draw("dzień roku", -1, false, [&](Canvas& d, bool full) { Screen::drawDayOfYear(d, q, t, full); });
          else check(!contentDamage(rows, k.bg, [&] { Screen::drawDayOfYear(c, q, t, true); }), "pierścień zamazał treść", hidden, "dzień roku", badX, badY);
        }
      }
      if (Screen::style.field) continue;
      // Bez znacznika: sam pierścień i treść w środku.
      ScreenState q = s;
      q.timeValid = false;
      q.page = 0;
      Screen::drawAll(c, q, t);
      Box m = margins(rows, k.bg, 0, 0);
      check(m.left == 3 && m.right == 3 && m.top == 3 && m.bottom == 3, "odstęp pierścienia", hidden, "pogoda", m.top, m.bottom);
      s.hour = 9; s.minute = 0; s.page = 0;
      Screen::drawAll(c, s, t);  // z prawdziwymi cyframi zegara
      m = margins(rows, k.bg, 40, 9);
      check(abs(m.top - m.bottom) <= 6 && m.top >= 13, "treść nie na środku", hidden, "pogoda", m.top, m.bottom);
      if (i <= 14 && !style) printf("zasłonięte %2d: treść %d px od góry, %d px od dołu\n", hidden, m.top, m.bottom);
    }
  }
  printf("matryca: %d sprawdzeń, błędów: %d\n", checks, failures);
  return failures ? 1 : 0;
}
