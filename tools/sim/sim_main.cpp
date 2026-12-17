// Symulator ekranu: renderuje ekran pogody dla kilku scenariuszy do plików PPM.
//   tools/sim/render.sh  -> docs/img/*.png
#include <stdio.h>
#include <string.h>
#include <string>
#include "host_canvas.h"
#include "screen.h"
#include "themes.h"
#include "schedule.h"

static Theme preset(const char* name) {
  for (int i = 0; i < THEME_PRESET_COUNT; i++)
    if (!strcmp(THEME_PRESETS[i].name, name)) return THEME_PRESETS[i].t;
  return Theme();
}

static void render(const char* out, const ScreenState& s, const Theme& t) {
  HostCanvas c(240, 240);
  Screen::drawAll(c, s, t);
  c.writePpm(out);
  printf("%s\n", out);
}

int main(int argc, char** argv) {
  const std::string dir = argc > 1 ? argv[1] : ".";
  auto path = [&](const char* n) { return dir + "/" + n + ".ppm"; };

  WeatherData w;
  w.valid = true;
  w.temp = -2.4f; w.feels = -6.8f; w.tmin = -4.6f; w.tmax = 1.2f;
  w.humidity = 87; w.wind = 12.3f; w.windDir = 225; w.pressure = 1013.4f;
  w.code = 3; w.isDay = true;
  w.sunrise = 7 * 60 + 38; w.sunset = 15 * 60 + 24;
  w.aqi = 32; w.pm25 = 11; w.uvMax = 0.6f;

  ScreenState s;
  s.timeValid = true; s.hour = 14; s.minute = 37; s.wday = 4; s.mday = 17; s.mon = 11;
  s.ip = "192.168.1.23"; s.city = "Kraków"; s.locationSet = true; s.wx = &w;

  render(path("01_granat_pochmurno").c_str(), s, preset("Granat"));
  s.showIp = true;
  render(path("02_granat_ip").c_str(), s, preset("Granat"));
  s.showIp = false;

  WeatherData sunny = w;
  sunny.temp = 27.3f; sunny.feels = 28.9f; sunny.tmin = 16.2f; sunny.tmax = 29.0f; sunny.code = 0;
  sunny.humidity = 41; sunny.wind = 8; sunny.windDir = 90; sunny.pressure = 1019; sunny.aqi = 14;
  sunny.sunrise = 4 * 60 + 33; sunny.sunset = 21 * 60 + 1;
  ScreenState s2 = s; s2.wx = &sunny; s2.hour = 12; s2.minute = 5; s2.wday = 3; s2.mday = 1; s2.mon = 6;
  s2.city = "Gdańsk";
  render(path("03_las_slonecznie").c_str(), s2, preset("Las"));

  WeatherData rain = w;
  rain.temp = 9.8f; rain.feels = 6.1f; rain.tmin = 7.0f; rain.tmax = 11.4f; rain.code = 63; rain.humidity = 96;
  rain.wind = 31; rain.windDir = 300; rain.pressure = 998; rain.aqi = 55;
  ScreenState s3 = s; s3.wx = &rain; s3.city = "Wrocław"; s3.wday = 3; s3.mday = 30; s3.mon = 8;
  render(path("04_grafit_deszcz").c_str(), s3, preset("Grafit"));

  WeatherData storm = w;
  storm.temp = 22.0f; storm.feels = 24.0f; storm.tmin = 18; storm.tmax = 31; storm.code = 95; storm.isDay = false;
  storm.aqi = 71; storm.humidity = 78; storm.wind = 44; storm.windDir = 160;
  ScreenState s4 = s; s4.wx = &storm; s4.hour = 22; s4.minute = 48; s4.city = "Poznań";
  render(path("05_zmierzch_burza_noc").c_str(), s4, preset("Zmierzch"));

  WeatherData snow = w;
  snow.temp = -11; snow.feels = -18; snow.tmin = -15; snow.tmax = -9; snow.code = 73; snow.aqi = 95; snow.wind = 18;
  ScreenState s5 = s; s5.wx = &snow; s5.city = "Zakopane"; s5.hour = 8; s5.minute = 2;
  render(path("06_jasny_snieg").c_str(), s5, preset("Jasny"));

  WeatherData clearNight = w;
  clearNight.code = 1; clearNight.isDay = false; clearNight.aqi = -1; clearNight.uvMax = 1;
  ScreenState s6 = s; s6.wx = &clearNight; s6.hour = 23; s6.minute = 11; s6.city = "Szczebrzeszyn";
  render(path("07_bursztyn_noc_bez_aqi").c_str(), s6, preset("Bursztyn"));

  ScreenState ap; ap.timeValid = false; ap.ip = "192.168.4.1"; ap.apSsid = "GeekMagic-Setup";
  render(path("08_brak_wifi").c_str(), ap, preset("Granat"));

  ScreenState noloc = s; noloc.locationSet = false; noloc.wx = nullptr; noloc.city = "";
  render(path("09_brak_lokalizacji").c_str(), noloc, preset("Granat"));

  // Minutnik ręczny w trakcie, do terminu (cyklicznie), stoper, oczekiwanie na start, alarm
  {
    TimerView tv; tv.active = true; tv.remaining = 4 * 60 + 59; tv.total = 10 * 60;
    snprintf(tv.status, sizeof tv.status, "Odliczanie");
    snprintf(tv.info, sizeof tv.info, "ustawiono 00:10:00");
    HostCanvas c(240, 240); Screen::drawTimer(c, s, tv, preset("Granat"), true);
    c.writePpm(path("11_minutnik").c_str());

    TimerView td; td.name = "Koniec pracy"; td.active = true; td.remaining = 2 * 3600 + 23 * 60 + 5;
    snprintf(td.status, sizeof td.status, "Do terminu: dziś 17:00");
    Schedule sc; sc.repeat = R_WORKDAYS; sc.hour = 17; sc.minute = 0; sc.describe(td.info, sizeof td.info);
    HostCanvas c2(240, 240); Screen::drawTimer(c2, s, td, preset("Las"), true);
    c2.writePpm(path("12_minutnik_do_terminu").c_str());

    TimerView tp; tp.name = "Pranie"; tp.remaining = 45 * 60; tp.total = 45 * 60;  // planowany start, czeka
    snprintf(tp.status, sizeof tp.status, "Start: jutro 07:00");
    Schedule sp; sp.repeat = R_DAILY; sp.hour = 7; sp.minute = 0;
    sp.describe(tp.info, sizeof tp.info);
    HostCanvas c7(240, 240); Screen::drawTimer(c7, s, tp, preset("Grafit"), true);
    c7.writePpm(path("12b_minutnik_planowany_start").c_str());

    StopwatchView sv; sv.running = true; sv.elapsed = 3 * 86400 + 5 * 3600 + 7 * 60 + 42; sv.name = "Bez papierosa";
    snprintf(sv.status, sizeof sv.status, "Liczy od 14.12 08:00");
    snprintf(sv.info, sizeof sv.info, "jednorazowo");
    HostCanvas c3(240, 240); Screen::drawStopwatch(c3, s, sv, preset("Zmierzch"), true);
    c3.writePpm(path("13_stoper_od_terminu").c_str());

    StopwatchView sw; sw.waiting = true; sw.untilStart = 41 * 60 + 9; sw.name = "Trening";
    snprintf(sw.status, sizeof sw.status, "Start za");
    Schedule s2c; s2c.repeat = R_DAILY; s2c.hour = 15; s2c.minute = 18; s2c.describe(sw.info, sizeof sw.info);
    HostCanvas c4(240, 240); Screen::drawStopwatch(c4, s, sw, preset("Grafit"), true);
    c4.writePpm(path("14_stoper_oczekuje").c_str());

    TimerView ta; ta.alarm = true; ta.name = "Herbata";
    HostCanvas c5(240, 240); Screen::drawAlarm(c5, ta, preset("Granat"), true);
    c5.writePpm(path("15_alarm_a").c_str());
    HostCanvas c6(240, 240); Screen::drawAlarm(c6, ta, preset("Granat"), false);
    c6.writePpm(path("16_alarm_b").c_str());
  }

  // Arkusz wszystkich ikon (dzień i noc)
  const int codes[] = {0, 2, 3, 45, 53, 63, 81, 66, 73, 95};
  HostCanvas sheet(10 * 64, 128);
  Theme t = preset("Granat");
  WeatherData iw = w;
  ScreenState is = s; is.wx = &iw;
  for (int i = 0; i < 10; i++)
    for (int n = 0; n < 2; n++) {
      iw.code = codes[i]; iw.isDay = n == 0;
      HostCanvas full(240, 240);
      Screen::drawWeather(full, is, t);
      for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) sheet.fillRect(i * 64 + x, n * 64 + y, 1, 1, full.pixel(170 + x, y));
    }
  sheet.writePpm(path("10_ikony").c_str());
  printf("%s\n", path("10_ikony").c_str());
  return 0;
}
