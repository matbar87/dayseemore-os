#include <math.h>
#include <time.h>
#include <stdlib.h>
// Symulator ekranu: renderuje ekran pogody dla kilku scenariuszy do plików PPM.
//   tools/sim/render.sh  -> docs/img/*.png
#include <stdio.h>
#include <string.h>
#include <string>
#include "host_canvas.h"
#include "screen.h"
#include "screen_common.h"
#include "themes.h"
#include "schedule.h"
#include "lang.h"
#include "rain_calc.h"
#include <initializer_list>

static Theme preset(const char* name) {
  // SIM_THEME=Nazwa: wszystkie scenariusze w jednym motywie (audyt kolorów).
  if (getenv("SIM_THEME")) name = getenv("SIM_THEME");
  for (int i = 0; i < THEME_PRESET_COUNT; i++)
    if (!strcmp(THEME_PRESETS[i].name, name)) return THEME_PRESETS[i].t;
  return Theme();
}

static void render(const char* out, const ScreenState& s, const Theme& t0) {
  Shot c;
  const Theme& t = t0;
  Screen::drawAll(c, s, t);
  c.writePpm(out);
  printf("%s\n", out);
}

// Dane przykładowe w języku podglądu.
static const char* L(const char* pl, const char* en) { return Lang::pl ? pl : en; }

int main(int argc, char** argv) {
  const std::string dir = argc > 1 ? argv[1] : ".";
  auto path = [&](const char* n) { return dir + "/" + n + ".ppm"; };
  // Język: SIM_LANG=en (domyślnie polski - arkusze w docs/img są osobne dla obu README).
  Lang::pl = !(getenv("SIM_LANG") && strcmp(getenv("SIM_LANG"), "en") == 0);
  // Wygląd: SIM_STYLE=pole (domyślnie obwód), SIM_WX=1 - pogoda z wszystkimi danymi naraz.
  Screen::style.field = getenv("SIM_STYLE") && !strcmp(getenv("SIM_STYLE"), "pole");
  Screen::style.wxAll = getenv("SIM_WX") && !strcmp(getenv("SIM_WX"), "1");

  WeatherData w;
  w.valid = true;
  w.temp = -2.4f; w.feels = -6.8f; w.tmin = -4.6f; w.tmax = 1.2f;
  w.humidity = 87; w.wind = 12.3f; w.windDir = 225; w.pressure = 1013.4f;
  w.code = 3; w.isDay = true;
  w.sunrise = 7 * 60 + 38; w.sunset = 15 * 60 + 24;
  w.aqi = 32; w.pm25 = 11; w.uvMax = 0.6f; w.popToday = 40;

  ScreenState s;
  s.timeValid = true; s.hour = 14; s.minute = 37; s.wday = 4; s.mday = 17; s.mon = 11;
  s.ip = "192.168.1.23"; s.city = L("Kraków", "London"); s.locationSet = true; s.wx = &w;

  render(path("01_bursztyn_pochmurno").c_str(), s, preset("Bursztyn"));
  s.page = 1;
  render(path("01b_bursztyn_dane_2").c_str(), s, preset("Bursztyn"));
  s.page = 2;
  render(path("01c_bursztyn_dane_3").c_str(), s, preset("Bursztyn"));
  s.page = 0;
  s.showIp = true;
  render(path("02_bursztyn_ip").c_str(), s, preset("Bursztyn"));
  s.showIp = false;

  WeatherData sunny = w;
  sunny.temp = 27.3f; sunny.feels = 28.9f; sunny.tmin = 16.2f; sunny.tmax = 29.0f; sunny.code = 0;
  sunny.humidity = 41; sunny.wind = 8; sunny.windDir = 90; sunny.pressure = 1019; sunny.aqi = 14;
  sunny.popToday = 5; sunny.sunrise = 4 * 60 + 33; sunny.sunset = 21 * 60 + 1;
  ScreenState s2 = s; s2.wx = &sunny; s2.hour = 12; s2.minute = 5; s2.wday = 3; s2.mday = 1; s2.mon = 6;
  s2.city = L("Gdańsk", "Lisbon");
  render(path("03_las_slonecznie").c_str(), s2, preset("Las"));
  sunny.uvMax = 7.4f;
  s2.page = 1;
  render(path("03b_las_uv").c_str(), s2, preset("Las"));

  WeatherData rain = w;
  rain.temp = 9.8f; rain.feels = 6.1f; rain.tmin = 7.0f; rain.tmax = 11.4f; rain.code = 63; rain.humidity = 96;
  rain.wind = 31; rain.windDir = 300; rain.pressure = 998; rain.aqi = 55; rain.popToday = 100;
  ScreenState s3 = s; s3.wx = &rain; s3.city = L("Wrocław", "Dublin"); s3.wday = 3; s3.mday = 30; s3.mon = 8;
  render(path("04_grafit_deszcz").c_str(), s3, preset("Grafit"));

  WeatherData storm = w;
  storm.temp = 22.0f; storm.feels = 24.0f; storm.tmin = 18; storm.tmax = 31; storm.code = 95; storm.isDay = false;
  storm.aqi = 71; storm.humidity = 78; storm.wind = 44; storm.windDir = 160;
  ScreenState s4 = s; s4.wx = &storm; s4.hour = 22; s4.minute = 48; s4.city = L("Poznań", "Berlin");
  render(path("05_zmierzch_burza_noc").c_str(), s4, preset("Zmierzch"));

  WeatherData snow = w;
  snow.temp = -11; snow.feels = -18; snow.tmin = -15; snow.tmax = -9; snow.code = 73; snow.aqi = 95; snow.wind = 18; snow.popToday = 100;
  ScreenState s5 = s; s5.page = 2; s5.wx = &snow; s5.city = L("Zakopane", "Oslo"); s5.hour = 8; s5.minute = 2;
  render(path("06_jasny_snieg").c_str(), s5, preset("Jasny"));

  WeatherData clearNight = w;
  clearNight.code = 1; clearNight.isDay = false; clearNight.aqi = -1; clearNight.uvMax = 1;
  ScreenState s6 = s; s6.wx = &clearNight; s6.hour = 23; s6.minute = 11; s6.city = L("Szczebrzeszyn", "San Francisco");
  render(path("07_granat_noc_bez_aqi").c_str(), s6, preset("Granat"));

  ScreenState ap; ap.timeValid = false; ap.ip = "192.168.4.1"; ap.apSsid = "Dayseemore-Setup";
  render(path("08_brak_wifi").c_str(), ap, preset("Bursztyn"));

  ScreenState noloc = s; noloc.locationSet = false; noloc.wx = nullptr; noloc.city = "";
  render(path("09_brak_lokalizacji").c_str(), noloc, preset("Bursztyn"));

  // Minutnik ręczny w trakcie, do terminu (cyklicznie), stoper, oczekiwanie na start, alarm
  {
    TimerView tv; tv.name = L("Minutnik", "Timer"); tv.active = true; tv.remaining = 4 * 60 + 59; tv.total = 10 * 60;
    snprintf(tv.status, sizeof tv.status, Lang::pl ? "Odliczanie" : "Counting down");
    snprintf(tv.info, sizeof tv.info, Lang::pl ? "ustawiono 00:10:00" : "set to 00:10:00");
    Shot c; Screen::drawTimer(c, s, tv, preset("Bursztyn"), true);
    c.writePpm(path("11_minutnik").c_str());

    TimerView td; td.name = Lang::pl ? "Koniec pracy" : "End of work"; td.active = true; td.remaining = 2 * 3600 + 23 * 60 + 5;
    snprintf(td.status, sizeof td.status, Lang::pl ? "Do terminu: dziś 17:00" : "Until today 17:00");
    Schedule sc; sc.repeat = R_WORKDAYS; sc.hour = 17; sc.minute = 0; sc.describe(td.info, sizeof td.info);
    Shot c2; Screen::drawTimer(c2, s, td, preset("Las"), true);
    c2.writePpm(path("12_minutnik_do_terminu").c_str());

    TimerView tp; tp.name = Lang::pl ? "Pranie" : "Laundry"; tp.remaining = 45 * 60; tp.total = 45 * 60;  // planowany start, czeka
    snprintf(tp.status, sizeof tp.status, Lang::pl ? "Start: jutro 07:00" : "Starts tomorrow 07:00");
    Schedule sp; sp.repeat = R_DAILY; sp.hour = 7; sp.minute = 0;
    sp.describe(tp.info, sizeof tp.info);
    Shot c7; Screen::drawTimer(c7, s, tp, preset("Grafit"), true);
    c7.writePpm(path("12b_minutnik_planowany_start").c_str());

    StopwatchView sv; sv.running = true; sv.elapsed = 3 * 86400 + 5 * 3600 + 7 * 60 + 42; sv.name = Lang::pl ? "Bez papierosa" : "Smoke-free";
    snprintf(sv.status, sizeof sv.status, Lang::pl ? "Liczy od 14.12 08:00" : "Counting since 12/14 08:00");
    snprintf(sv.info, sizeof sv.info, Lang::pl ? "jednorazowo" : "once");
    Shot c3; Screen::drawStopwatch(c3, s, sv, preset("Zmierzch"), true);
    c3.writePpm(path("13_stoper_od_terminu").c_str());

    StopwatchView sw; sw.waiting = true; sw.untilStart = 41 * 60 + 9; sw.name = Lang::pl ? "Trening" : "Workout";
    snprintf(sw.status, sizeof sw.status, Lang::pl ? "Start za" : "Starts in");
    Schedule s2c; s2c.repeat = R_DAILY; s2c.hour = 15; s2c.minute = 18; s2c.describe(sw.info, sizeof sw.info);
    Shot c4; Screen::drawStopwatch(c4, s, sw, preset("Grafit"), true);
    c4.writePpm(path("14_stoper_oczekuje").c_str());

    TimerView ta; ta.alarm = true; ta.name = Lang::pl ? "Herbata" : "Tea";
    Shot c5; Screen::drawAlarm(c5, ta, preset("Bursztyn"), true);
    c5.writePpm(path("15_alarm_a").c_str());
    Shot c6; Screen::drawAlarm(c6, ta, preset("Bursztyn"), false);
    c6.writePpm(path("16_alarm_b").c_str());
  }

  // Kalendarz: 17.12.2026 14:37 czasu polskiego
  {
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    struct tm d = {};
    d.tm_year = 126; d.tm_mon = 11; d.tm_mday = 17; d.tm_hour = 0; d.tm_isdst = -1;
    const long long day = (long long)mktime(&d), now = day + 14 * 3600 + 37 * 60;
    auto ev = [&](CalendarData& c, const char* title, int h0, int m0, int h1, int m1, uint32_t col, bool allDay = false) {
      CalEvent& e = c.ev[c.count++];
      snprintf(e.title, sizeof e.title, "%s", title);
      e.start = allDay ? day : day + h0 * 3600 + m0 * 60;
      e.end = allDay ? day + 86400 : day + h1 * 3600 + m1 * 60;
      e.allDay = allDay;
      e.color = col;
    };
    CalendarData a; a.configured = a.valid = true;
    ev(a, L("Urodziny Ani", "Anna's birthday"), 0, 0, 0, 0, 0xF472B6, true);
    ev(a, L("Spotkanie zespołu w sprawie budżetu na przyszły rok", "Team meeting about next year's budget"), 14, 0, 15, 30, 0x60A5FA);
    ev(a, L("Trening", "Workout"), 17, 0, 18, 0, 0x34D399);
    ev(a, L("Kolacja u rodziców", "Dinner with parents"), 19, 30, 21, 0, 0xFBBF24);
    Shot c1; Screen::drawCalendar(c1, s, a, now, preset("Bursztyn"), true);
    c1.writePpm(path("17_kalendarz_teraz").c_str());

    CalendarData b; b.configured = b.valid = true;
    ev(b, L("Dentysta", "Dentist"), 15, 10, 15, 40, 0xF87171);
    ev(b, L("Odebrać paczkę", "Pick up the parcel"), 16, 0, 16, 15, 0x60A5FA);
    ev(b, L("Trening", "Workout"), 17, 0, 18, 0, 0x34D399);
    ev(b, L("Kolacja u rodziców", "Dinner with parents"), 19, 30, 21, 0, 0xFBBF24);
    ev(b, "Serial", 21, 0, 22, 0, 0xA78BFA);
    Shot c2; Screen::drawCalendar(c2, s, b, now, preset("Las"), true);
    c2.writePpm(path("18_kalendarz_za_chwile").c_str());

    CalendarData e0; e0.configured = e0.valid = true;
    Shot c3; Screen::drawCalendar(c3, s, e0, now, preset("Grafit"), true);
    c3.writePpm(path("19_kalendarz_pusty").c_str());

    CalendarData nc;
    Shot c4; Screen::drawCalendar(c4, s, nc, now, preset("Jasny"), true);
    c4.writePpm(path("20_kalendarz_niepolaczony").c_str());

    // Wydarzenie wielodniowe: od wczoraj 9:00 do jutra 17:00 (o 20:58 dziś).
    CalendarData md; md.configured = md.valid = true;
    ev(md, L("Wyjazd służbowy", "Business trip"), 0, 0, 0, 0, 0x60A5FA);
    md.ev[0].start = day - 86400 + 9 * 3600;
    md.ev[0].end = day + 86400 + 17 * 3600;
    ev(md, "Kolacja", 21, 30, 22, 30, 0xFBBF24);
    ScreenState s2 = s; s2.hour = 20; s2.minute = 58;
    Shot c5; Screen::drawCalendar(c5, s2, md, day + 20 * 3600 + 58 * 60, preset("Bursztyn"), true);
    c5.writePpm(path("24_kalendarz_wielodniowy").c_str());

    // Rotacja: druga pozycja w karcie (page 1)
    Shot c6; Screen::drawCalendar(c6, s, a, now, preset("Bursztyn"), true, 1);
    c6.writePpm(path("25_kalendarz_pozycja_2").c_str());

    // Długi komunikat błędu (zawijany)
    CalendarData er; er.configured = true;
    snprintf(er.error, sizeof er.error, "%s", L("awaria pobierania (brak pamięci?), ponowię za 10 min", "download failed (out of memory?), retrying in 10 min"));
    Shot c7; Screen::drawCalendar(c7, s, er, now, preset("Bursztyn"), true);
    c7.writePpm(path("26_kalendarz_blad").c_str());

    // Ekran "Następne wydarzenie": daleko (akcent), < 30 min (ciepły), < 10 min (czerwony), trwające.
    Shot n1; Screen::drawNextEvent(n1, s, a, now, preset("Bursztyn"), true);
    n1.writePpm(path("27_nastepne_za_2h").c_str());
    Shot n2; Screen::drawNextEvent(n2, s, b, now, preset("Las"), true);
    n2.writePpm(path("28_nastepne_za_33min").c_str());
    const long long now2 = day + 15 * 3600 + 3 * 60 + 12;
    ScreenState s3 = s; s3.hour = 15; s3.minute = 3;
    Shot n3; Screen::drawNextEvent(n3, s3, b, now2, preset("Grafit"), true);
    n3.writePpm(path("29_nastepne_za_6min").c_str());
    CalendarData og; og.configured = og.valid = true;
    ev(og, L("Spotkanie zespołu", "Team meeting"), 14, 0, 15, 30, 0x60A5FA);
    Shot n4; Screen::drawNextEvent(n4, s, og, now, preset("Jasny"), true);
    n4.writePpm(path("30_nastepne_trwa").c_str());
  }

  // Pomodoro: skupienie, przerwa (pauza), gotowy, miganie po końcu fazy
  {
    PomoView p; p.phase = POMO_WORK; p.running = true; p.total = 25 * 60; p.remaining = 14 * 60 + 59;
    p.done = 2; p.goal = 4; p.focusSec = 62 * 60;
    Shot c1; Screen::drawPomodoro(c1, s, p, preset("Bursztyn"), true);
    c1.writePpm(path("31_pomodoro_skupienie").c_str());
    PomoView q = p; q.phase = POMO_BREAK; q.running = false; q.total = 5 * 60; q.remaining = 3 * 60 + 12; q.done = 4;
    q.focusSec = 100 * 60;
    Shot c2; Screen::drawPomodoro(c2, s, q, preset("Las"), true);
    c2.writePpm(path("32_pomodoro_przerwa_pauza").c_str());
    PomoView r; r.total = r.remaining = 50 * 60; r.goal = 8; r.done = 0;
    Shot c3; Screen::drawPomodoro(c3, s, r, preset("Jasny"), true);
    c3.writePpm(path("33_pomodoro_gotowy").c_str());
    PomoView f = p; f.phase = POMO_LONG; f.total = f.remaining = 15 * 60; f.flash = true; f.done = 4;
    Shot c4; Screen::drawPomodoro(c4, s, f, preset("Bursztyn"), true);
    c4.writePpm(path("34_pomodoro_koniec_fazy").c_str());
  }

  // Gmail, powietrze, kursy NBP
  {
    MailData m; m.valid = true; m.unread = 74452; m.today = 3; m.count = 3;
    snprintf(m.m[0].from, sizeof m.m[0].from, "%s", L("Jan Kowalski", "John Smith"));
    snprintf(m.m[0].subj, sizeof m.m[0].subj, "%s", L("Faktura za grudzień – prośba o akceptację do piątku", "December invoice – please approve by Friday"));
    snprintf(m.m[1].from, sizeof m.m[1].from, "%s", L("Allegro", "Amazon"));
    snprintf(m.m[1].subj, sizeof m.m[1].subj, "%s", L("Twoja paczka jest w drodze", "Your parcel is on its way"));
    snprintf(m.m[2].from, sizeof m.m[2].from, "%s", L("Zespół projektu SmallTV", "SmallTV project team"));
    snprintf(m.m[2].subj, sizeof m.m[2].subj, "%s", L("Re: spotkanie w czwartek", "Re: meeting on Thursday"));
    Shot c1; Screen::drawMail(c1, s, m, true, preset("Bursztyn"), true);
    c1.writePpm(path("35_gmail").c_str());
    MailData e; snprintf(e.error, sizeof e.error, Lang::pl ? "zaktualizuj skrypt (instrukcja w panelu)" : "update the script (see the panel)");
    Shot c2; Screen::drawMail(c2, s, e, true, preset("Jasny"), true);
    c2.writePpm(path("36_gmail_blad").c_str());
    MailData q = m; q.today = 0;
    Shot cq; Screen::drawMail(cq, s, q, true, preset("Bursztyn"), true);
    cq.writePpm(path("36b_gmail_nic_nowego").c_str());

    WeatherData a = w; a.aqi = 34; a.pm25 = 14; a.pm10 = 22; a.no2 = 31; a.o3 = 48;
    const int16_t nx[12] = {34, 38, 45, 52, 61, 66, 58, 47, 39, 30, 24, 22};
    for (int i = 0; i < 12; i++) a.aqiNext[i] = nx[i];
    a.bestHour = 1; a.bestAqi = 22;
    ScreenState as = s; as.wx = &a;
    Shot c3; Screen::drawAir(c3, as, preset("Bursztyn"), true);
    c3.writePpm(path("37_powietrze").c_str());
    a.aqi = 86; a.pm25 = 58; a.pm10 = 91; a.no2 = 44; a.o3 = 12; a.bestHour = 3; a.bestAqi = 35;
    const int16_t nx2[12] = {86, 92, 104, 98, 80, 70, 61, 52, 44, 38, 35, -1};
    for (int i = 0; i < 12; i++) a.aqiNext[i] = nx2[i];
    Shot c4; Screen::drawAir(c4, as, preset("Grafit"), true);
    c4.writePpm(path("38_powietrze_smog").c_str());

    FxData fx; fx.valid = true; fx.count = 4;
    const char* codes[4] = {"EUR", "USD", "CHF", "GOLD"};
    const float rate[4] = {4.2615f, 3.9480f, 4.4672f, 512.34f}, prev[4] = {4.2564f, 3.9612f, 4.4672f, 508.10f};
    for (int i = 0; i < 4; i++) {
      FxItem& it = fx.it[i];
      snprintf(it.code, sizeof it.code, "%s", codes[i]);
      it.rate = rate[i]; it.prev = prev[i]; it.n = 30;
      for (int j = 0; j < 30; j++) it.hist[j] = (uint8_t)(128 + 100 * sin(j * 0.35 + i) * (i == 3 ? 0.5 + j / 60.0 : 1) );
    }
    Shot c5; Screen::drawFx(c5, s, fx, preset("Bursztyn"), true);
    c5.writePpm(path("39_kursy").c_str());
    fx.count = 2;
    Shot c6; Screen::drawFx(c6, s, fx, preset("Jasny"), true);
    c6.writePpm(path("40_kursy_2").c_str());
  }

  // Prognoza na jutro / pojutrze
  {
    WeatherData f = w;
    f.days[0].valid = true; f.days[0].code = 81; f.days[0].tmin = -3.2f; f.days[0].tmax = 4.1f;
    f.days[0].hasDay = true; f.days[0].tday = 2.4f; f.days[0].pop = 80; f.days[0].precip = 3.4f; f.days[0].windMax = 25;
    f.days[1].valid = true; f.days[1].code = 2; f.days[1].tmin = -6.0f; f.days[1].tmax = 1.0f;
    f.days[1].hasDay = true; f.days[1].tday = -0.4f; f.days[1].pop = 5; f.days[1].precip = 0; f.days[1].windMax = 12;
    ScreenState fs = s; fs.wx = &f;
    Shot c1; Screen::drawForecast(c1, fs, preset("Bursztyn"), true);
    c1.writePpm(path("21_prognoza").c_str());
    f.days[0].code = 73; f.days[0].pop = 95; f.days[0].precip = 12; f.days[1].code = 65; f.days[1].tmin = 11; f.days[1].tmax = 18;
    f.days[1].tday = 16.3f; f.days[1].pop = 70; f.days[1].precip = 0.4f;
    Shot c2; Screen::drawForecast(c2, fs, preset("Jasny"), true);
    c2.writePpm(path("22_prognoza_jasny").c_str());
    // Mróz i pewne opady: najdłuższe teksty (w obu kartach znika suma mm), brak danych o opadach w jednej z kart.
    f.days[0].tday = -11.8f; f.days[0].tmin = -15; f.days[0].tmax = -10; f.days[0].pop = 100; f.days[0].precip = 14;
    Shot c4; Screen::drawForecast(c4, fs, preset("Grafit"), true);
    c4.writePpm(path("22b_prognoza_mroz").c_str());
    f.tmin = -12; f.tmax = -10; f.popToday = 100; f.temp = -12; f.feels = -18;
    Shot c5; Screen::drawAll(c5, fs, preset("Bursztyn"));
    c5.writePpm(path("06b_mroz_opady").c_str());
    ScreenState ns = s; ns.wx = nullptr;
    Shot c3; Screen::drawForecast(c3, ns, preset("Las"), true);
    c3.writePpm(path("23_prognoza_brak").c_str());
  }

  // Zadania, przypomnienia, dzień roku, internet
  {
    const long long now = 1797600000LL;  // czw. 17 gru 2026 ok. 14:40 (sim: czas lokalny = UTC)
    TasksData td;
    td.valid = true; td.open = 9; td.overdue = 2; td.today = 3; td.count = 4;
    snprintf(td.items[0].title, sizeof td.items[0].title, "%s", L("Zapłacić rachunek za prąd", "Pay the electricity bill")); td.items[0].overdue = true;
    snprintf(td.items[1].title, sizeof td.items[1].title, "%s", L("Oddać książki do biblioteki miejskiej", "Return books to the city library")); td.items[1].overdue = true;
    snprintf(td.items[2].title, sizeof td.items[2].title, "%s", L("Kupić prezenty", "Buy presents")); td.items[2].overdue = false;
    snprintf(td.items[3].title, sizeof td.items[3].title, "%s", L("Zadzwonić do mamy", "Call mum")); td.items[3].overdue = false;
    snprintf(td.nextTitle, sizeof td.nextTitle, "%s", L("Przegląd auta", "Car service")); td.nextDue = now + 3 * 86400;
    Shot c1; Screen::drawTasks(c1, s, td, true, now, preset("Bursztyn"), true);
    c1.writePpm(path("41_zadania").c_str());
    TasksData te; te.valid = true; te.open = 4;
    Shot c2; Screen::drawTasks(c2, s, te, true, now, preset("Jasny"), true);
    c2.writePpm(path("42_zadania_puste").c_str());

    ReminderView rv;
    rv.count = 4; rv.flash = false;
    rv.it[0].name = L("Leki - witamina D i magnez", "Pills - vitamin D and zinc"); rv.it[0].pending = true; rv.it[0].when = now - 600;
    rv.it[1].name = L("Podlać storczyki", "Water the orchids"); rv.it[1].pending = false; rv.it[1].when = now + 3600 * 5;
    rv.it[2].name = L("Wynieść śmieci", "Take out the trash"); rv.it[2].pending = false; rv.it[2].when = now + 86400;
    rv.it[3].name = L("Opłacić czynsz", "Pay the rent"); rv.it[3].pending = false; rv.it[3].when = now + 86400 * 9;
    Shot c3; Screen::drawReminders(c3, s, rv, now, preset("Bursztyn"), true);
    c3.writePpm(path("43_przypomnienie").c_str());
    rv.flash = true;
    Shot c4; Screen::drawReminders(c4, s, rv, now, preset("Bursztyn"), true);
    c4.writePpm(path("44_przypomnienie_miga").c_str());
    rv.it[0].pending = false; rv.it[0].when = now + 25 * 60; rv.flash = false;
    Shot c5; Screen::drawReminders(c5, s, rv, now, preset("Las"), true);
    c5.writePpm(path("45_przypomnienie_nastepne").c_str());

    ScreenState ds = s; ds.year = 2026; ds.yday = 350;
    Shot c6; Screen::drawDayOfYear(c6, ds, preset("Bursztyn"), true);
    c6.writePpm(path("46_dzien_roku").c_str());

    NetData nd;
    nd.wifi = true; nd.rssi = -58; nd.gwMs = 3; nd.netMs = 18; nd.upSec = 3 * 3600 + 1260;
    const int h[] = {16, 18, 22, 17, 19, 25, 140, 21, 18, -1, 17, 16, 20, 18, 19, 22, 17, 85, 18, 16, 17, 19, 21, 18, 17, 20, 230, 18, 17, 18};
    for (int v : h) nd.hist[nd.n++] = v;
    nd.lost = 1;
    Shot c7; Screen::drawNet(c7, s, nd, preset("Bursztyn"), true);
    c7.writePpm(path("47_internet").c_str());
    nd.netMs = -1; nd.upSec = -1; nd.lost = 3;
    Shot c8; Screen::drawNet(c8, s, nd, preset("Jasny"), true);
    c8.writePpm(path("48_internet_brak").c_str());
  }

  // Arkusz wszystkich ikon (dzień i noc)
  const int codes[] = {0, 2, 3, 45, 53, 63, 81, 66, 73, 95};
  HostCanvas sheet(10 * 64, 128);
  const Colors ik(preset("Bursztyn"));
  for (int i = 0; i < 10; i++)
    for (int n = 0; n < 2; n++)
      ScreenUtil::weatherIcon(sheet, i * 64, n * 64, 64, 64, codes[i], n == 0, Screen::style.field ? ik.on(ik.accent) : ik);
  sheet.writePpm(path("10_ikony").c_str());
  printf("%s\n", path("10_ikony").c_str());
  // Własne karty, powiadomienia, deszcz na 2 godziny, zegar nocny
  {
    CardData d;
    snprintf(d.title, sizeof d.title, "%s", L("Prąd teraz", "Power price now")); snprintf(d.value, sizeof d.value, "42");
    snprintf(d.unit, sizeof d.unit, "%s", L("gr/kWh", "c/kWh")); snprintf(d.text, sizeof d.text, "%s", L("najtaniej do 16:00", "cheapest until 16:00"));
    const int h[24] = {22, 20, 18, 17, 17, 20, 34, 48, 52, 44, 34, 24, 18, 14, 16, 24, 38, 58, 66, 60, 48, 38, 30, 26};
    d.n = 24; d.mark = 14;
    for (int i = 0; i < 24; i++) { d.bar[i] = h[i] * 255 / 66; if (h[i] > 45) d.warm |= 1u << i; }
    auto card = [&](const char* n, const CardData* cd, const char* th) {
      Shot c; Screen::drawCard(c, s, cd, preset(th), true); c.writePpm(path(n).c_str());
    };
    card("60_karta_wykres", &d, "Bursztyn");
    card("60b_karta_wykres_jasny", &d, "Jasny");
    CardData b;
    snprintf(b.title, sizeof b.title, "%s", L("Temperatura w salonie", "Living room temperature")); snprintf(b.value, sizeof b.value, "21,5"); snprintf(b.unit, sizeof b.unit, "°C");
    snprintf(b.text, sizeof b.text, "%s", L("wilgotność 48%, okno otwarte od 20 minut", "humidity 48%, window open for 20 minutes"));
    card("61_karta_bez_wykresu", &b, "Jasny");
    CardData g;
    snprintf(g.title, sizeof g.title, "%s", L("Garaż", "Garage")); snprintf(g.value, sizeof g.value, "%s", L("Otwarty", "Open")); snprintf(g.text, sizeof g.text, "%s", L("od 12 minut", "for 12 minutes"));
    card("62_karta_slowo", &g, "Las");
    d.n = 7; d.mark = 6; d.warm = 0; d.text[0] = 0; snprintf(d.title, sizeof d.title, "%s", L("Kroki", "Steps")); snprintf(d.value, sizeof d.value, "8 421"); d.unit[0] = 0;
    card("63_karta_7_slupkow", &d, "Granat");
    card("64_karta_brak", nullptr, "Zmierzch");

    NoticeView v; v.title = L("Pralka", "Washing machine"); v.text = L("Pranie gotowe", "Laundry is done"); v.from = "Home Assistant"; v.left = 30;
    auto note = [&](const char* n, const char* th) {
      Shot c; Screen::drawNotice(c, s, v, preset(th), true); c.writePpm(path(n).c_str());
    };
    note("65_powiadomienie", "Bursztyn");
    v.high = true; v.title = L("Czujnik dymu", "Smoke detector"); v.text = L("Wykryto dym w kuchni. Sprawdź kuchenkę i otwórz okno, zanim włączy się alarm.", "Smoke in the kitchen. Check the stove and open a window before the alarm goes off."); v.ago = 130; v.left = 170;
    note("66_powiadomienie_wazne", "Jasny");
    v.high = false; v.title = ""; v.text = L("Kolacja za 10 minut", "Dinner in 10 minutes"); v.from = L("telefon", "phone"); v.ago = 0; v.left = 12;
    note("67_powiadomienie_krotkie", "Grafit");

    RainData r; r.valid = true; r.start = 1000000;
    auto rain = [&](const char* n, const char* th, int now, std::initializer_list<int> mm, int snow) {
      int i = 0; for (int x : mm) r.mm10[i++] = x;
      for (; i < RainData::N; i++) r.mm10[i] = 0;
      r.snow = snow;
      RainView rv; RainCalc::view(r, 1000000 + now, rv);
      Shot c; Screen::drawRain(c, s, rv, preset(th), true); c.writePpm(path(n).c_str());
    };
    rain("68_deszcz", "Bursztyn", 300, {0, 0, 4, 9, 7, 2, 0, 0}, 0);
    rain("69_deszcz_pada", "Las", 420, {12, 26, 18, 5, 1, 0, 0, 3}, 0);
    rain("70_snieg", "Jasny", 60, {0, 2, 3, 4, 4, 5, 6, 4, 3, 2, 2, 1}, 0xFFF);
    rain("71_bez_opadow", "Zmierzch", 60, {}, 0);

    ScreenState n = s; n.hour = 2; n.minute = 14;
    Shot c; Screen::drawNight(c, n); c.writePpm(path("72_zegar_nocny").c_str());
  }
  return 0;
}
