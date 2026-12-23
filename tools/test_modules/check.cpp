// Moduł uruchomiony na PC tym samym kodem, co na urządzeniu. Wynik (JSON) trafia na wyjście, a obraz ekranu do pliku PPM.
//   check <definicja.json> <odpowiedzi.json> <czas unix> <szer.> <dł.> <pl|en> <motyw> [ekran.ppm]
// odpowiedzi.json: {"początek adresu": odpowiedź, …}. Strefę czasową bierze ze zmiennej TZ.
#include <fstream>
#include <iostream>
#include <sstream>
#include <time.h>
#include "host_canvas.h"
#include "lang.h"
#include "modules.h"
#include "screen.h"
#include "settings.h"
#include "themes.h"
#include "world.h"

static std::string read(const char* path) {
  std::ifstream f(path);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

int main(int argc, char** argv) {
  if (argc < 8) return fprintf(stderr, "check <definicja.json> <odpowiedzi.json> <czas unix> <szer.> <dł.> <pl|en> <motyw> [ekran.ppm]\n"), 2;
  world.now = atoll(argv[3]);
  settings.lat = atof(argv[4]);
  settings.lon = atof(argv[5]);
  Lang::pl = !strcmp(argv[6], "pl");
  JsonDocument net;
  if (deserializeJson(net, read(argv[2]))) return fprintf(stderr, "%s: to nie JSON\n", argv[2]), 2;
  for (JsonPairConst n : net.as<JsonObjectConst>()) serializeJson(n.value(), world.net[n.key().c_str()]);
  if (const char* e = Modules::save(0, read(argv[1]))) return printf("{\"error\":\"%s\"}\n", e), 1;
  world.ms = 60000;
  Modules::loop();
  String out;
  Modules::toJson(out);
  JsonDocument all, r;
  deserializeJson(all, out);
  r.set(all[0]);
  r.remove("def");
  const CardData& c = *Modules::card(0);
  r["bars"] = c.n;
  r["mark"] = c.mark;
  std::string text;
  serializeJson(r, text);
  puts(text.c_str());
  if (argc > 8) {
    Theme th = THEME_PRESETS[0].t;
    for (const ThemePreset& t : THEME_PRESETS)
      if (!strcmp(t.name, argv[7])) th = t.t;
    const time_t now = world.now;
    struct tm t;
    localtime_r(&now, &t);
    ScreenState s;
    s.timeValid = true;
    s.hour = t.tm_hour, s.minute = t.tm_min, s.wday = t.tm_wday, s.mday = t.tm_mday, s.mon = t.tm_mon, s.yday = t.tm_yday, s.year = t.tm_year + 1900;
    s.ip = "192.168.1.23";
    Shot shot;
    Screen::drawCard(shot, s, &c, th, true);
    shot.writePpm(argv[8]);
  }
  return !(all[0]["error"] | "")[0] ? 0 : 1;
}
