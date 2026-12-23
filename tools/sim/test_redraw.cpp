// Odświeżenie częściowe (bez migotania) musi zostawić na ekranie dokładnie to samo, co narysowanie całości:
// inaczej na wyświetlaczu zostają ślady poprzednich cyfr. Sprawdza oba kierunki, układy pogody i języki.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <functional>
#include <string>
#include "host_canvas.h"
#include "lang.h"
#include "schedule.h"
#include "screen.h"
#include "screen_common.h"
#include "themes.h"

namespace {
int failures = 0, checks = 0;

// part: ekran po odświeżeniach częściowych; full: rysuje ten sam stan od zera.
void same(const char* name, const Shot& part, const std::function<void(Canvas&)>& full) {
  Shot want;
  const bool snapshot = Screen::style.snapshot;
  Screen::style.snapshot = true;  // to nie jest rysowanie na "wyświetlaczu"
  full(want);
  Screen::style.snapshot = snapshot;
  int n = 0, x0 = 240, y0 = 240, x1 = -1, y1 = -1;
  for (int y = 0; y < want.height(); y++)
    for (int x = 0; x < 240; x++)
      if (part.pixel(x, y) != want.pixel(x, y)) {
        n++;
        x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1;
        y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
      }
  checks++;
  if (!n) return;
  static const char* last = "";
  static int shown = 0;
  failures++;
  shown = strcmp(last, name) ? 1 : shown + 1;
  last = name;
  if (shown <= 2)
    printf("ŹLE %-26s %s pogoda%d %s: %d px w x %d-%d, y %d-%d\n", name, Screen::style.field ? "pole" : "obwód",
           Screen::style.wxAll + 1, Lang::pl ? "pl" : "en", n, x0, x1, y0, y1);
}

WeatherData weather() {
  WeatherData w;
  w.valid = true;
  w.temp = -12.4f; w.feels = -18; w.tmin = -14.6f; w.tmax = -9.2f;
  w.humidity = 100; w.wind = 112; w.windDir = 225; w.pressure = 1013;
  w.code = 2; w.sunrise = 458; w.sunset = 924; w.aqi = 55; w.uvMax = 7; w.popToday = 100;
  w.days[0] = {true, 80, -14, -9, true, -12, 100, 14, 112};
  w.days[1] = {true, 2, -4, 3, true, 1, 5, 0, 12};
  return w;
}

void weatherDay(ScreenState s, const Theme& t) {
  Shot c;
  s.hour = 0; s.minute = 0;
  Screen::drawAll(c, s, t);
  for (int m = 1; m < 1440; m++) {
    s.hour = m / 60; s.minute = m % 60;
    s.showIp = m % 7 == 3;
    Screen::drawClock(c, s, t);
    Screen::drawInfoLine(c, s, t);
    s.page = m % 3;
    Screen::drawPage(c, s, t);
    if (m % 13 == 0) same("pogoda", c, [&](Canvas& f) { Screen::drawAll(f, s, t); });
  }
}

// Ekran z nagłówkiem: co minutę tylko zegar.
void minutes(const char* name, ScreenState s, const std::function<void(Canvas&, const ScreenState&, bool)>& draw) {
  Shot c;
  s.hour = 20; s.minute = 8;
  draw(c, s, true);
  s.hour = 11; s.minute = 11;
  draw(c, s, false);
  same(name, c, [&](Canvas& f) { draw(f, s, true); });
}

// Odliczanie co sekundę od from do to; cały ekran tylko po zmianie układu cyfr (jak w ui.cpp).
void seconds(const char* name, long from, long to, const std::function<void(Canvas&, long, bool)>& draw) {
  Shot c;
  int shape = -1;
  const int step = from < to ? 1 : -1;
  for (long v = from; v != to + step; v += step) {
    const int now = Screen::counterShape(v);
    draw(c, v, now != shape);
    shape = now;
    if (v % 7 == 0 || v == to) same(name, c, [&](Canvas& f) { draw(f, v, true); });
  }
}

void all(const Theme& t) {
  const WeatherData w = weather();
  ScreenState s;
  s.timeValid = true; s.wday = 6; s.mday = 28; s.mon = 1; s.yday = 58;
  s.ip = "192.168.100.123"; s.city = "Szczebrzeszyn"; s.locationSet = true; s.wx = &w;
  weatherDay(s, t);
  minutes("prognoza", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawForecast(c, x, t, full); });
  minutes("powietrze", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawAir(c, x, t, full); });

  const long long now = 1797950000;
  CalendarData cal;
  cal.configured = cal.valid = true;
  cal.count = 4;
  const char* titles[] = {"Spotkanie zespołu w sprawie budżetu na przyszły rok", "Dentysta", "Kolacja u rodziców", "Urodziny Ani"};
  for (int i = 0; i < 4; i++) {
    snprintf(cal.ev[i].title, sizeof cal.ev[i].title, "%s", titles[i]);
    cal.ev[i].start = now + 1830 + i * 5400;
    cal.ev[i].end = cal.ev[i].start + 3600;
    cal.ev[i].color = 0x33AA55 * (i + 1) & 0xFFFFFF;
    cal.ev[i].allDay = i == 3;
  }
  {
    const time_t tt = now;
    struct tm lt;
    localtime_r(&tt, &lt);
    ScreenState q = s;
    Shot c;
    q.hour = lt.tm_hour; q.minute = lt.tm_min;
    Screen::drawCalendar(c, q, cal, now, t, true, 0);
    for (int p = 1; p < 9; p++) {
      q.minute = (lt.tm_min + p) % 60;
      q.hour = (lt.tm_hour + (lt.tm_min + p) / 60) % 24;
      const long long at = now + p * 60;
      Screen::drawCalendar(c, q, cal, at, t, false, p);
      same("kalendarz", c, [&](Canvas& f) { Screen::drawCalendar(f, q, cal, at, t, true, p); });
    }
    // 30 minut przed początkiem zmienia się kolor.
    seconds("następne", 1830, 1770, [&](Canvas& k, long v, bool full) { Screen::drawNextEvent(k, q, cal, now + 1830 - v, t, full); });
  }

  TimerView tv;
  tv.active = true;
  tv.total = 600;
  snprintf(tv.status, sizeof tv.status, "Odliczanie");
  snprintf(tv.info, sizeof tv.info, "ustawiono 00:10:00");
  auto timer = [&](Canvas& c, long v, bool full) {
    tv.remaining = v;
    Screen::drawTimer(c, s, tv, t, full);
  };
  seconds("minutnik", 130, 0, timer);
  tv.total = 7200;
  seconds("minutnik 1 h", 3700, 3500, timer);
  tv.total = 0;
  seconds("minutnik bez paska", 130, 0, timer);
  tv.total = 11 * 86400;
  tv.total = 86400;
  seconds("minutnik 20 h", 72010, 71930, timer);
  tv.total = 11 * 86400;
  seconds("minutnik dni", 10 * 86400 + 20, 10 * 86400 - 40, timer);
  seconds("minutnik 2 dni", 2 * 86400 + 20, 2 * 86400 - 40, timer);
  {  // sam napis pod cyframi zmienia się bez rysowania całego ekranu, np. po ustawieniu czasu
    Shot c;
    const char* st[] = {"Synchronizacja czasu...", "Do terminu: dziś 17:00", "Do terminu: 24.12 20:00", "Counting since 12/24 20:00",
                        "Ready - start in the panel", "Pauza", "Until tomorrow 20:00", "Termin minął"};
    tv.total = 0;
    for (int i = 0; i < 8; i++) {
      snprintf(tv.status, sizeof tv.status, "%s", st[i]);
      snprintf(tv.info, sizeof tv.info, "%s", i % 2 ? "co miesiąc 28. dnia o 20:00" : "24.12.2026 o 20:00");
      timer(c, 1800 - i, !i);
      same("minutnik, napis", c, [&](Canvas& f) { timer(f, 1800 - i, true); });
    }
  }
  StopwatchView sv;
  sv.running = true;
  snprintf(sv.status, sizeof sv.status, "Liczy");
  auto watch = [&](Canvas& c, long v, bool full) {
    sv.elapsed = v;
    Screen::drawStopwatch(c, s, sv, t, full);
  };
  seconds("stoper", 0, 130, watch);
  seconds("stoper 10 h", 35980, 36070, watch);
  seconds("stoper doba", 86380, 86470, watch);
  PomoView pv;
  pv.phase = POMO_WORK;
  pv.running = true;
  pv.total = 1500;
  seconds("pomodoro", 1500, 1300, [&](Canvas& c, long v, bool full) {
    pv.remaining = v;
    Screen::drawPomodoro(c, s, pv, t, full);
  });
  for (int high = 0; high < 2; high++) {
    NoticeView n;
    n.title = "Czujnik dymu"; n.text = "Wykryto dym w kuchni."; n.from = "Home Assistant"; n.high = high;
    seconds("powiadomienie", 130, 0, [&](Canvas& c, long v, bool full) {
      n.left = v;
      n.ago = 130 - v;
      Screen::drawNotice(c, s, n, t, full);
    });
  }

  CalendarData empty;
  empty.configured = empty.valid = true;
  minutes("następne, pusto", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawNextEvent(c, x, empty, now, t, full); });

  MailData mail;
  minutes("gmail", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawMail(c, x, mail, true, t, full); });
  FxData fx;
  fx.valid = true;
  minutes("kursy", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawFx(c, x, fx, t, full); });
  TasksData tasks;
  tasks.valid = true;
  minutes("zadania", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawTasks(c, x, tasks, true, now, t, full); });
  ReminderView rv;
  minutes("przypomnienia", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawReminders(c, x, rv, now, t, full); });
  minutes("dzień roku", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawDayOfYear(c, x, t, full); });
  NetData net;
  minutes("internet", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawNet(c, x, net, t, full); });
  CardData card;
  snprintf(card.title, sizeof card.title, "Prąd teraz");
  snprintf(card.value, sizeof card.value, "42");
  minutes("karta", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawCard(c, x, &card, t, full); });
  minutes("brak kart", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawCard(c, x, nullptr, t, full); });
  RainView rain;
  rain.valid = true;
  minutes("deszcz", s, [&](Canvas& c, const ScreenState& x, bool full) { Screen::drawRain(c, x, rain, t, full); });
}
void expect(bool ok, const char* what, int a = 0) {
  checks++;
  if (!ok) failures++, printf("ŹLE %s: %d\n", what, a);
}

// Zawijanie nie gubi tekstu, także ze słowem szerszym niż ekran, i nie przecina polskich liter.
void wrapping() {
  Shot c;
  const char* texts[] = {"supercalifragilisticexpialidocious i dalej", "żółćżółćżółćżółćżółćżółćżółćżółćżółć koniec", "https://example.com/dlugi/adres?x=1 reszta",
                         "ab  cd", "zwykły opis w dwóch wierszach na karcie"};
  for (const char* text : texts)
    for (int w = 60; w <= 220; w += 7) {
      char l[12][64], l1[64], l2[64];
      const int n = ScreenUtil::wrapLines(c, text, FONT_TEXT, w, l, 12);
      std::string got, want;
      for (int i = 0; i < n; i++) got += l[i], expect(c.textWidth(l[i], FONT_TEXT) <= w, "za szeroki wiersz", i);
      for (const char* p = text; *p; p++)
        if (*p != ' ') want += *p;
      got.erase(std::remove(got.begin(), got.end(), ' '), got.end());
      expect(got == want, text, w);
      ScreenUtil::wrap2(c, text, FONT_TEXT, w, l1, l2, sizeof l1);
      expect(c.textWidth(l1, FONT_TEXT) <= w && c.textWidth(l2, FONT_TEXT) <= w, "za szeroki tytuł", w);
      expect(!l2[0] || (l2[0] & 0xC0) != 0x80, "przecięta litera", w);
    }
}

// Prognoza po północy bez nowych danych: "pojutrze" staje się "jutrem", a potem nie ma już nic.
void rolling() {
  WeatherData w = weather();
  w.days[0].mday = 31;
  w.days[1].mday = 1;
  expect(!w.roll(30) && w.days[0].tmax == -9, "prognoza w dniu pobrania");
  expect(w.roll(31) && w.days[0].valid && w.days[0].tmax == 3 && !w.days[1].valid && w.tmax == -9, "prognoza dzień później");
  expect(!w.roll(31), "przesunięcie tylko raz");
  expect(w.roll(1) && !w.days[0].valid && w.tmax == 3 && w.popToday == 5, "prognoza dwa dni później");
  expect(!w.roll(2), "brak prognozy");
}

// Zachód słońca po północy: dzień na pierścieniu ma tyle samo pikseli co równie długi bez północy w środku.
void lateSunset(const Theme& t) {
  if (Screen::style.field) return;
  WeatherData w = weather();
  ScreenState s;
  s.locationSet = true; s.wx = &w;
  int px[2];
  for (int i = 0; i < 2; i++) {
    w.sunrise = i ? 175 : 100;
    w.sunset = i ? 5 : 1370;
    Shot c;
    Screen::drawAll(c, s, t);
    px[i] = 0;
    for (int y = 0; y < c.height(); y++) px[i] += c.pixel(4, y) == rgb565(t.warm);
  }
  expect(px[0] > 100 && abs(px[0] - px[1]) < 12, "zachód po północy", px[1]);
}
}  // namespace

// Bez argumentu: wszystkie warianty wyglądu; z numerem (0-15): jeden (test.sh uruchamia je równolegle).
int main(int argc, char** argv) {
  const int only = argc > 1 ? atoi(argv[1]) : -1;
  for (int v = 0; v < 16; v++) {
    if (only >= 0 && v != only) continue;
    static const int HIDDEN[4] = {8, 0, 14, 5};  // linie zasłonięte przez obudowę
    Screen::style.field = v & 1;
    Screen::style.wxAll = v & 2;
    Lang::pl = !(v & 4);
    Screen::style.window(HIDDEN[v / 4]);
    all(THEME_PRESETS[v % THEME_PRESET_COUNT].t);
    if (v < 2) wrapping();
    if (!v) rolling();
    lateSunset(THEME_PRESETS[0].t);
  }
  printf("odświeżanie: %d porównań, błędów: %d\n", checks, failures);
  return failures ? 1 : 0;
}
