// Wybór ekranu i odświeżanie (prawdziwy ui.cpp) na atrapach danych, zegara i wyświetlacza:
//  * bez rotacji po alarmie, przypomnieniu i Pomodoro wraca ekran wybrany przez użytkownika;
//  * po starcie pojawia się pierwszy ekran z listy, także gdy czeka na czas albo dane;
//  * kod QR pojawia się przy pierwszej konfiguracji, w przerwie w sieci i po połączeniu, i nie zasłania reszty;
//  * po synchronizacji czasu, o północy i po przerwie w pracy na ekranie nie zostaje nic starego.
#include <ESP8266WiFi.h>
#include <string.h>
#include "calendar.h"
#include "cards.h"
#include "display.h"
#include "fx.h"
#include "lang.h"
#include "modules.h"
#include "netstat.h"
#include "notify.h"
#include "pomodoro.h"
#include "qr.h"
#include "rain.h"
#include "reminders.h"
#include "screen.h"
#include "st7789.h"
#include "timers.h"
#include "ui.h"
#include "weather.h"

// --- zegar ---
namespace {
uint32_t ms = 1000;
long long wall = 0;  // czas przy ms = 0 (0 = jeszcze nieznany)
long long nowSec() { return wall ? wall + ms / 1000 : ms / 1000; }
}  // namespace
uint32_t millis() { return ms; }
extern "C" time_t time(time_t* t) noexcept {
  const time_t v = (time_t)nowSec();
  if (t) *t = v;
  return v;
}

// --- wyświetlacz ---
namespace {
uint16_t matrix[240][240];
int wx, wy, ww, wh, at;
void next(uint16_t c) {
  matrix[wy + at / ww][wx + at % ww] = c;
  at++;
}
}  // namespace
void St7789::window(int x, int y, int w, int h) { wx = x, wy = y, ww = w, wh = h, at = 0; }
void St7789::fill(uint16_t c, uint32_t n) { while (n--) next(c); }
void St7789::push(const uint16_t* px, uint32_t n) { while (n--) next(*px++); }
TftCanvas& Display::canvas() { static TftCanvas c; return c; }
void Display::setBrightness(int) {}
void Display::setGamma(int) {}
void Display::message(const char*, const char*, const char*, const Theme&) {}

// --- ustawienia i dane ---
Settings settings;
bool Settings::scrInWindow(int, int) const { return true; }
bool Settings::installed(int id) const { return id != SCR_DAY || (mods & MOD_DAY); }
void Settings::screenOrder(int8_t out[SCR_COUNT]) const {  // pierwszy ekran z scrOrder, dalej po kolei
  const int first = scrOrder.empty() ? 0 : atoi(scrOrder.c_str());
  int n = 0;
  out[n++] = first;
  for (int i = 0; i < SCR_COUNT; i++)
    if (i != first) out[n++] = i;
}
namespace {
CalendarData cal; MailData mails; TasksData todo; WeatherData wxData; FxData rates; NetData net; CardData card;
bool alarmOn = false, pomoOn = false;
int due = 0;
uint32_t pomoSeq = 0, remSeq = 0;
String none;
}  // namespace
bool Calendar::configured() { return true; }
const CalendarData& Calendar::data() { return cal; }
const MailData& Calendar::mail() { return mails; }
const TasksData& Calendar::tasks() { return todo; }
bool Calendar::consumeChanged() { return false; }
int Cards::count() { return 1; }
const CardData* Cards::at(int) { return &card; }
uint32_t Cards::changes() { return 0; }
CardData module;
bool moduleOn = false;
uint32_t moduleSeq = 0;
bool Modules::visible(int slot) { return slot == 2 && moduleOn; }
const CardData* Modules::card(int slot) { return slot == 2 ? &module : nullptr; }
uint32_t Modules::changes() { return moduleSeq; }
bool Fx::configured() { return true; }
const FxData& Fx::data() { return rates; }
bool Fx::consumeChanged() { return false; }
const NetData& NetStat::data() { return net; }
bool NetStat::consumeChanged() { return false; }
bool Notify::active() { return false; }
void Notify::view(NoticeView&) {}
uint32_t Notify::changes() { return 0; }
bool Pomodoro::active() { return pomoOn; }
void Pomodoro::view(PomoView& v) { v = PomoView(); }
uint32_t Pomodoro::changes() { return pomoSeq; }
void Rain::view(RainView& v) { v = RainView(); v.valid = true; }
int Reminders::pending() { return due; }
bool Reminders::upcoming(long) { return due > 0; }
void Reminders::view(ReminderView& v) { v = ReminderView(); }
uint32_t Reminders::changes() { return remSeq; }
bool Timers::alarmActive() { return alarmOn; }
bool Timers::timerActive() { return false; }
void Timers::timerView(TimerView& v) { v = TimerView(); }
bool Timers::swActive() { return false; }
void Timers::swView(StopwatchView& v) { v = StopwatchView(); }
const WeatherData& Weather::data() { return wxData; }
const String& Weather::lastError() { return none; }
bool Weather::consumeChanged() { return false; }

// --- testy ---
namespace {
int checks = 0, failures = 0;
void check(bool ok, const char* what, int a = 0) {
  checks++;
  if (!ok) failures++, printf("ŹLE %s: %d\n", what, a);
}
void run(uint32_t seconds) {
  for (uint32_t i = 0; i < seconds * 10; i++) ms += 100, Ui::loop();
}
void at_(int want, const char* what) { check(Ui::current() == want, what, Ui::current()); }

// To, co zostało po odświeżeniach częściowych, musi być tym samym, co ekran narysowany od nowa.
void fresh(const char* what) {
  static uint16_t was[240][240];
  memcpy(was, matrix, sizeof was);
  Ui::redraw();
  Ui::loop();
  int n = 0;
  for (int y = 0; y < 240; y++)
    for (int x = 0; x < 240; x++) n += was[y][x] != matrix[y][x];
  char name[96];
  snprintf(name, sizeof name, "%s, ekran %d (różne piksele)", what, Ui::current());
  check(!n, name, n);
}
// Kod QR na wyświetlaczu: porównanie z tym, co koduje Qr::make (0 = nie ma kodu ani jego białego tła).
int qrShown() {
  if (matrix[52 - Screen::style.top - 10][120] != 0xFFFF) return 0;
  const char* codes[] = {"WIFI:T:nopass;S:Dayseemore-Setup;;", "http://192.168.4.1/", "http://192.168.1.23/"};
  for (int i = 0; i < 3; i++) {
    // Sumy kodów zgodnych piksel w piksel z biblioteką "qrcode" i odczytanych przez OpenCV.
    static const uint32_t SUM[] = {0x90A38B68u, 0x0958FB02u, 0xD71A51C1u};
    uint32_t rows[Qr::N], sum = 2166136261u;
    Qr::make(codes[i], rows);
    for (uint32_t r : rows) sum = (sum ^ r) * 16777619u;
    if (sum != SUM[i]) return -2;
    int bad = 0;
    for (int y = 0; y < Qr::N; y++)
      for (int x = 0; x < Qr::N; x++)
        bad += (matrix[52 - Screen::style.top + y * 5 + 2][48 + x * 5 + 2] == 0) != (rows[y] >> x & 1);
    if (!bad) return i + 1;
  }
  return -1;
}
void qr(int want, const char* what) {
  const int got = qrShown();
  check(got == want, what, got);
}
void wifi(bool connected, bool ap, int phones = 0) { WiFi.connected = connected, WiFi.ap = ap, WiFi.phones = phones; }

// Od włączenia bez ustawień do skonfigurowanego urządzenia, potem przerwa w sieci.
void network() {
  settings.lat = settings.lon = NAN;
  wifi(false, false);
  Ui::begin();
  run(20);
  qr(0, "QR podczas łączenia");
  wifi(false, true);
  run(2);
  qr(1, "QR sieci urządzenia");
  run(600);
  qr(1, "QR sieci zostaje");
  wifi(false, true, 1);
  run(1);
  qr(2, "QR panelu, gdy telefon jest w sieci urządzenia");
  alarmOn = true;
  run(1);
  qr(0, "alarm ma pierwszeństwo przed QR");
  alarmOn = false;
  run(62);
  qr(2, "QR wraca po alarmie");
  wifi(true, true, 1);
  run(1);
  qr(3, "QR panelu w domowej sieci");
  run(100);
  qr(3, "QR czeka na ustawienie miejsca");
  settings.lat = 52, settings.lon = 21;
  run(1);
  qr(0, "QR znika po ustawieniu miejsca");
  wifi(true, false);
  run(300);
  // Krótka przerwa: nic się nie zmienia; dłuższa: kod co chwilę, na zmianę z ekranami.
  wifi(false, true);
  run(20);
  qr(0, "krótka przerwa bez QR");
  wifi(true, false);
  run(1);
  qr(0, "po krótkiej przerwie bez QR");
  wifi(false, true);
  int with = 0;
  for (int i = 0; i < 360; i++) run(1), with += qrShown() == 1;
  check(with > 90 && with < 130, "QR na zmianę z ekranami", with);
  Ui::show(SCR_DAY);
  run(50);
  qr(0, "wybrany ekran bez QR przez minutę");
  wifi(true, false);
  run(30);
  wifi(false, true);
  run(120);
  wifi(true, false);
  run(1);
  qr(3, "QR z nowym adresem po przerwie");
  run(11);
  qr(0, "QR z adresem znika po 10 s");
  // Wyłączony w panelu: bez kodu z adresem, ale kod sieci urządzenia nadal pomaga się połączyć.
  settings.showQr = false;
  wifi(false, true);
  with = 0;
  for (int i = 0; i < 120; i++) run(1), with += qrShown() == 1;
  check(with > 20, "QR sieci mimo wyłączonego QR panelu", with);
  wifi(true, false);
  run(1);
  qr(0, "wyłączony QR panelu");
}

// Tryb ratunkowy: działa tylko Ui::rescue(), a na ekranie jest zawsze kod QR do kolejnego kroku.
void rescue() {
  const struct { bool connected, ap; int phones, want; } STEPS[] = {{false, true, 0, 1}, {false, true, 1, 2}, {true, true, 1, 3}, {true, false, 0, 3}, {false, true, 0, 1}};
  Screen::style.window(settings.shiftY);  // jak w setup()
  Display::canvas().setShift(Screen::style.top);
  for (const auto& s : STEPS) {
    wifi(s.connected, s.ap, s.phones);
    Ui::rescue();
    qr(s.want, "QR w trybie ratunkowym");
  }
  Ui::message("Wgrywam firmware", "", nullptr);
  memset(matrix, 0, sizeof matrix);
  Ui::rescue();
  qr(1, "QR wraca po komunikacie");
}
}  // namespace

// Argument "wifi" albo "rescue": test kodów QR (osobno, bo liczy się czas od włączenia).
int main(int argc, char** argv) {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  Lang::pl = true;
  if (argc > 1) {
    *argv[1] == 'w' ? network() : rescue();
    printf("kod QR: %d sprawdzeń, błędów: %d\n", checks, failures);
    return failures ? 1 : 0;
  }
  const long long EVENING = 1798066500;  // 2026-12-23 23:55 czasu polskiego
  wxData.valid = true;
  wxData.aqi = 30;
  wxData.uvMax = 1;
  wxData.sunrise = 460; wxData.sunset = 924;
  wxData.days[0] = {true, 80, 1, 5, true, 3, 100, 14, 12};
  wxData.days[1] = {true, 2, -4, 3, true, 1, 5, 0, 22};
  rates.valid = todo.valid = mails.valid = true;
  settings.mods = MOD_DAY;
  strcpy(module.title, "Prąd teraz");
  strcpy(module.value, "42");

  // Po starcie: najpierw pogoda, a "Następne" (pierwsze na liście), gdy kalendarz się pobierze.
  check(settings.rotation, "domyślnie ekrany się przełączają", 0);
  settings.rotation = false;
  settings.scrOrder = "5";
  Ui::begin();
  run(5);
  at_(SCR_WEATHER, "start bez danych");
  wall = EVENING - 86400;
  cal.configured = cal.valid = true;
  cal.count = 1;
  cal.ev[0].start = wall + 3 * 3600;
  cal.ev[0].end = cal.ev[0].start + 3600;
  run(1);
  at_(SCR_NEXT, "start po pobraniu kalendarza");
  Ui::show(SCR_FX);
  run(5);
  at_(SCR_FX, "start: wybór użytkownika");
  run(300);

  // Bez rotacji: ekran zdarzenia ustępuje temu, który był wcześniej.
  alarmOn = true;
  run(3);
  alarmOn = false;
  run(1);
  at_(SCR_TIMER, "po alarmie minutnik");
  run(settings.scrSeconds[SCR_TIMER] + 1);
  at_(SCR_FX, "po minutniku wraca wybrany ekran");
  pomoOn = true;
  pomoSeq++;
  run(120);
  at_(SCR_POMO, "Pomodoro zostaje do końca cyklu");
  due = 1;
  remSeq++;
  run(120);
  at_(SCR_REMIND, "przypomnienie czeka na potwierdzenie");
  due = 0;
  run(1);
  at_(SCR_FX, "po przypomnieniu wraca wybrany ekran");
  pomoSeq++;
  run(1);
  Ui::show(SCR_DAY);
  pomoOn = false;
  run(60);
  at_(SCR_DAY, "wybór w trakcie Pomodoro");
  alarmOn = true;
  run(1);
  alarmOn = false;
  run(1);
  Ui::show(SCR_TIMER);
  run(60);
  at_(SCR_TIMER, "wybrany minutnik zostaje");

  // Nic starego na ekranie: synchronizacja czasu, północ (także zajęta pobieraniem danych).
  settings.wxCycle = 0;
  settings.showIp = false;
  for (int style = 0; style < 2; style++) {
    settings.scrStyle = style;
    for (int id = 0; id < SCR_COUNT; id++) {
      wall = 0;
      Ui::show(id);
      run(2);
      wall = EVENING - ms / 1000;
      run(2);
      fresh("po synchronizacji czasu");
      run(4 * 60);
      ms += 150000;
      run(1);
      fresh("po północy");
      run(90);
      fresh("minutę później");
    }
  }
  // Z rotacją ekrany nadal się zmieniają: domyślnie każdy, który ma dane, po 6 s.
  settings.rotation = true;
  Ui::show(SCR_WEATHER);
  int seen = 0, last = SCR_WEATHER, stay = 0, turns = 0;
  for (int i = 0; i < 300; i++) {
    run(1), stay++, seen |= 1 << Ui::current();
    if (Ui::current() == last) continue;
    if (turns++) check(stay >= 6 && stay <= 7, "czas ekranu", stay);
    last = Ui::current(), stay = 0;
  }
  for (int id : {SCR_WEATHER, SCR_FORECAST, SCR_AIR, SCR_FX, SCR_DAY, SCR_NET}) check(seen >> id & 1, "rotacja bez ekranu", id);
  for (int id : {SCR_MOD0 + 0, SCR_MOD0 + 2}) check(!(seen >> id & 1), "pusty moduł w rotacji", id);
  // Moduł z danymi wchodzi do rotacji, a odinstalowana funkcja z niej znika.
  moduleOn = true;
  moduleSeq++;
  settings.mods = 0;
  run(10);
  seen = 0;
  for (int i = 0; i < 300; i++) run(1), seen |= 1 << Ui::current();
  check(seen >> (SCR_MOD0 + 2) & 1, "moduł w rotacji");
  check(!(seen >> SCR_DAY & 1), "odinstalowany ekran w rotacji");
  Ui::show(SCR_MOD0 + 2);
  run(1);
  strcpy(module.value, "77");
  moduleSeq++;
  run(1);
  fresh("nowa treść modułu");
  printf("wybór ekranu: %d sprawdzeń, błędów: %d\n", checks, failures);
  return failures ? 1 : 0;
}
