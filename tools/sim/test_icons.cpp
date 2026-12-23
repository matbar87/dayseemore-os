// Ikony pogody nie mogą być ucięte: każda musi zostawić wolny piksel przy każdej krawędzi swojego pola,
// a na gotowym ekranie nic (tekst, pierścień, dolna krawędź obudowy) nie może jej przykryć.
#include <stdio.h>
#include <set>
#include <string>
#include "host_canvas.h"
#include "lang.h"
#include "schedule.h"
#include "screen.h"
#include "screen_common.h"
#include "themes.h"

namespace {
int failures = 0, checks = 0;
const int CODES[] = {0, 1, 3, 45, 53, 63, 80, 66, 73, 95};  // po jednym kodzie na każdy rysunek
std::set<std::pair<int, int>> sizes;                        // pola, w których ekrany naprawdę rysują ikony

void check(bool ok, const char* what, int code, bool day, int a, int b) {
  static std::set<std::string> seen;
  checks++;
  if (ok) return;
  failures++;
  if (!seen.insert(std::string(what) + char('a' + code) + char('0' + day + 2 * Screen::style.field + 4 * Screen::style.wxAll)).second) return;
  printf("ŹLE %s: kod %d %s, %s%s, %d %d\n", what, code, day ? "dzień" : "noc", Screen::style.field ? "pole" : "obwód",
         Screen::style.wxAll ? " (wszystko naraz)" : "", a, b);
}

// Zapamiętuje narysowane ikony, żeby porównać je z gotowym ekranem.
struct Spy : HostCanvas {
  struct Icon { HostCanvas px; int x, y; };
  std::vector<Icon> icons;
  Spy(int h) : HostCanvas(240, h) {}
  void pushLayer(Canvas* layer, int x, int y) override {
    icons.push_back({*static_cast<HostCanvas*>(layer), x, y});
    HostCanvas::pushLayer(layer, x, y);
  }
};

template <class Draw>
void screen(const char* name, int code, bool day, size_t count, Draw draw) {
  Spy spy(Screen::style.bottom - Screen::style.top);
  ShiftedCanvas c(spy, Screen::style.top);
  draw(c);
  check(spy.icons.size() == count, name, code, day, spy.icons.size(), count);
  for (const Spy::Icon& i : spy.icons) {
    const uint16_t bg = i.px.pixel(0, 0);
    int hidden = 0, first = -1;  // pierwszy przykryty wiersz ikony
    sizes.insert({i.px.width(), i.px.height()});
    for (int y = 0; y < i.px.height(); y++)
      for (int x = 0; x < i.px.width(); x++) {
        const int sx = i.x + x, sy = i.y + y;
        const bool in = sx >= 0 && sy >= 0 && sx < spy.width() && sy < spy.height();
        if (i.px.pixel(x, y) == bg || (in && spy.pixel(sx, sy) == i.px.pixel(x, y))) continue;
        if (!hidden++) first = y;
      }
    check(!hidden, name, code, day, hidden, first);
  }
}

void edges(int w, int h, int code, bool day, const Colors& k) {
  HostCanvas c(w, h);
  ScreenUtil::weatherIcon(c, 0, 0, w, h, code, day, k);
  int cut = 0, any = 0;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const bool ink = c.pixel(x, y) != k.bg;
      any += ink;
      cut += ink && (!x || !y || x == w - 1 || y == h - 1);
    }
  check(any && !cut, "ikona ucięta w polu", code, day, w, h);
}
}  // namespace

int main() {
  const Theme& t = THEME_PRESETS[0].t;
  WeatherData w;
  w.valid = true;
  w.temp = -12.4f; w.feels = -18; w.tmin = -14.6f; w.tmax = -9.2f;
  w.humidity = 100; w.wind = 112; w.windDir = 225; w.pressure = 1013;
  w.sunrise = 458; w.sunset = 924; w.aqi = 55; w.uvMax = 7; w.popToday = 100;
  ScreenState s;
  s.timeValid = true; s.wday = 3; s.mday = 23; s.mon = 11; s.yday = 356;
  s.ip = "192.168.1.23"; s.city = "Świnoujście"; s.locationSet = true; s.wx = &w;
  for (int v = 0; v < 4; v++) {
    Screen::style.field = v & 1;
    Screen::style.wxAll = v & 2;
    for (int hide : {0, 8, 16}) {
      Screen::style.window(hide);
      for (int code : CODES)
        for (int day = 0; day < 2; day++) {
          w.code = code;
          w.isDay = day;
          for (auto& d : w.days) d = {true, code, -14, -9, true, -12, 100, 14, 112};
          for (int hour = 0; hour < 24; hour++) {
            s.hour = hour;
            s.minute = hour * 7 % 60;
            screen("zegar", code, day, 1, [&](Canvas& c) { Screen::drawAll(c, s, t); });
          }
          screen("prognoza", code, day, 2, [&](Canvas& c) { Screen::drawForecast(c, s, t, true); });
        }
      for (int start : {-1, 0, 25})
        for (bool snow : {false, true}) {
          RainView r;
          r.valid = true; r.startMin = start; r.endMin = 60; r.snow = snow;
          screen("deszcz", start, snow, 1, [&](Canvas& c) { Screen::drawRain(c, s, r, t, true); });
        }
    }
  }
  const Colors k(t);
  sizes.insert({600, 600});  // duża skala: granice rysunków w ICON_BOX co do ułamka jednostki
  for (auto& z : sizes)
    for (int code : CODES)
      for (int day = 0; day < 2; day++) edges(z.first, z.second, code, day, k);
  printf("ikony: %d sprawdzeń (%d rozmiarów), błędów: %d\n", checks, (int)sizes.size(), failures);
  return failures != 0;
}
