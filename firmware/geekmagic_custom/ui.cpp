#include "ui.h"
#include <ESP8266WiFi.h>
#include <time.h>
#include "calendar.h"
#include "cards.h"
#include "config.h"
#include "display.h"
#include "fx.h"
#include "lang.h"
#include "modules.h"
#include "netstat.h"
#include "notify.h"
#include "pomodoro.h"
#include "rain.h"
#include "reminders.h"
#include "screen.h"
#include "timers.h"
#include "weather.h"
#include "pstr.h"

namespace {

int cur = SCR_WEATHER;
bool needFull = true;
uint32_t testUntilMs = 0;  // plansza testu kolorów do tej chwili (0 = brak)
int calPage = 0;  // która pozycja kalendarza jest w karcie
uint32_t calPageMs = 0;
uint32_t shownSinceMs = 0;
int cardPage = 0;  // która własna karta jest na ekranie
bool held = false;  // ekran wybrany ręcznie (albo przez przypomnienie): zegar nocny czeka minutę...
uint32_t heldMs = 0;  // ...od tej chwili (shownSinceMs przesuwa się przy każdej zmianie ekranu)
bool nightShown = false, noticeShown = false;
int back = -1;          // bez rotacji: ekran, na który wracamy, gdy minie alarm, przypomnienie albo Pomodoro
bool starting = true;   // bez rotacji: tuż po starcie pierwszy ekran z listy może jeszcze czekać na czas albo dane

// stan ostatnio narysowany (żeby odświeżać tylko to, co się zmieniło)
int lastMinute = -1;
bool lastIpPhase = false;
int lastPage = 0;
int lastNet = -1;
uint32_t lastSecond = UINT32_MAX;

bool alarmShown = false;
bool alarmPhase = false;
uint32_t alarmToggleMs = 0;

bool rescueView = false;
int qrStep = 0;  // kod QR na ekranie: 1 = dołącz do sieci urządzenia, 2 = panel w tej sieci, 3 = panel w domowej sieci

int previewPct = -1;
uint32_t previewUntilMs = 0;

char ipBuf[16] = "";

// 0 = łączenie, 1 = połączone, 2 = punkt dostępowy
int netState() {
  if (WiFi.status() == WL_CONNECTED) return 1;
  return (WiFi.getMode() & WIFI_AP) ? 2 : 0;
}

void buildState(ScreenState& s) {
  const time_t now = time(nullptr);
  s.timeValid = now > 1600000000;
  if (s.timeValid) {
    struct tm t;
    localtime_r(&now, &t);
    s.hour = t.tm_hour;
    s.minute = t.tm_min;
    s.wday = t.tm_wday;
    s.mday = t.tm_mday;
    s.mon = t.tm_mon;
    s.year = t.tm_year + 1900;
    s.yday = t.tm_yday;
  }
  const int net = netState();
  if (net == 1) snprintf_P(ipBuf, sizeof ipBuf, PSTR("%s"), WiFi.localIP().toString().c_str());
  else if (net == 2) snprintf_P(ipBuf, sizeof ipBuf, PSTR("%s"), WiFi.softAPIP().toString().c_str());
  else ipBuf[0] = 0;
  s.ip = ipBuf;
  s.apSsid = net == 2 ? FALLBACK_AP_SSID : nullptr;
  // IP przez 4 s co 12 s (w trybie AP zawsze - inaczej nie da się trafić do panelu)
  s.showIp = ipBuf[0] && (settings.showIp || net == 2) && (millis() / 1000) % 12 >= 8;
  // Strony danych pogody; w układzie ze wszystkimi danymi na zmianę są tylko jakość powietrza i UV (gdy są oba).
  const WeatherData& w = Weather::data();
  const int pages = !settings.wxLayout ? 3 : w.aqi >= 0 && w.uvMax >= 0 ? 2 : 1;
  if (settings.wxCycle > 0) s.page = (millis() - shownSinceMs) / (settings.wxCycle * 1000UL) % pages;
  s.city = settings.city.c_str();
  s.locationSet = settings.locationSet();
  s.wx = &Weather::data();
  s.wxError = Weather::lastError().c_str();
}

bool eligible(int id) {
  if (!settings.scrEnabled[id] || !settings.installed(id)) return false;
  const time_t now = time(nullptr);
  if (now > 1600000000) {  // okno czasowe ekranu (bez czasu: zawsze)
    struct tm t;
    localtime_r(&now, &t);
    if (!settings.scrInWindow(id, t.tm_hour * 60 + t.tm_min)) return false;
  }
  if (id >= SCR_MOD0) return Modules::visible(id - SCR_MOD0);
  if (id == SCR_TIMER) return Timers::timerActive();
  if (id == SCR_STOPWATCH) return Timers::swActive();
  if (id == SCR_CALENDAR) return Calendar::configured();
  if (id == SCR_FORECAST) return Weather::data().valid && Weather::data().days[0].valid;
  if (id == SCR_NEXT) return Screen::nextEvent(Calendar::data(), (long long)time(nullptr)) >= 0;
  if (id == SCR_POMO) return Pomodoro::active();
  if (id == SCR_MAIL) return settings.mailEn && Calendar::mail().valid && Calendar::mail().today > 0;
  if (id == SCR_AIR) return Weather::data().valid && Weather::data().aqi >= 0;
  if (id == SCR_FX) return Fx::configured() && Fx::data().valid;
  if (id == SCR_TASKS) return settings.tasksEn && Calendar::configured() && Calendar::tasks().valid;
  if (id == SCR_REMIND) return Reminders::upcoming(12L * 3600);
  if (id == SCR_DAY) return time(nullptr) > 1600000000;
  if (id == SCR_CARD) return Cards::count() > 0;
  if (id == SCR_RAIN) {
    RainView v;
    Rain::view(v);
    return v.valid && (v.startMin >= 0 || !settings.rainOnly);
  }
  if (id == SCR_NET) return WiFi.status() == WL_CONNECTED;
  return true;
}

int firstScreen() {
  int8_t order[SCR_COUNT];
  settings.screenOrder(order);
  for (int8_t id : order)
    if (eligible(id)) return id;
  return SCR_WEATHER;
}

void go(int id) {
  if (id == cur) return;
  cur = id;
  cardPage = 0;
  needFull = true;
  shownSinceMs = millis();
}

// Bez rotacji ekran zmienia tylko użytkownik; wyjątki: chwila po starcie i powrót po zdarzeniu.
void settle() {
  if (settings.rotation) {
    back = -1;
    starting = false;
    return;
  }
  if (starting) {
    static uint32_t offMs = 0;  // ostatnia chwila bez sieci: bez niej nie ma na co czekać
    if (WiFi.status() != WL_CONNECTED) offMs = millis();
    if (millis() - offMs < 180000UL) go(firstScreen());
    else starting = false;
  }
  if (back < 0 || millis() - shownSinceMs < (uint32_t)settings.scrSeconds[cur] * 1000UL) return;
  if ((cur == SCR_POMO && Pomodoro::active()) || (cur == SCR_REMIND && Reminders::pending())) return;
  go(back);
  back = -1;
}

// Zdarzenie (koniec odliczania, faza Pomodoro, przypomnienie) pokazuje swój ekran.
void event(int id) {
  const int from = back >= 0 ? back : cur;
  Ui::show(id);
  if (from != id) back = from;
}

void rotate() {
  if (millis() - shownSinceMs < (uint32_t)settings.scrSeconds[cur] * 1000UL) return;
  if (cur == SCR_CARD && Cards::count() > 1) {  // własne karty: każda przez pełny czas ekranu
    cardPage = (cardPage + 1) % Cards::count();
    needFull = true;
    if (cardPage || !settings.rotation) {
      shownSinceMs = millis();
      return;
    }
  }
  if (!settings.rotation) return;
  int8_t order[SCR_COUNT];
  settings.screenOrder(order);
  int pos = 0;
  for (int i = 0; i < SCR_COUNT; i++)
    if (order[i] == cur) pos = i;
  for (int i = 1; i <= SCR_COUNT; i++) {
    const int id = order[(pos + i) % SCR_COUNT];
    if (eligible(id)) {
      if (id != cur) {
        cur = id;
        cardPage = 0;
        needFull = true;
      }
      break;
    }
  }
  shownSinceMs = millis();
}

int nightAdjusted() { return Ui::night() ? settings.nightBrightness : settings.brightness; }

// Zegar nocny zastępuje rotację; ustępuje ręcznie wybranemu ekranowi (na minutę), Pomodoro
// i minutnikowi ustawionemu ręcznie. Alarm i powiadomienia mają pierwszeństwo wcześniej, w Ui::loop().
bool nightClock() {
  if (held && millis() - heldMs >= 60000UL) held = false;
  return settings.nightClock && !held && Ui::night() && !Pomodoro::active() && !(settings.tmMode == 0 && Timers::timerActive());
}

// Kiedy pokazać kod QR zamiast ekranu. Pierwsza konfiguracja (jeszcze ani razu nie było sieci): cały czas;
// przerwa w sieci: co chwilę na zmianę z ekranami; po połączeniu (można wyłączyć): 10 s, a bez ustawionego miejsca do 3 min.
int wantQr(int net) {
  static bool online = false;                // od startu było połączenie
  static bool lost = false, panel = false;   // działa punkt dostępowy; widać adres panelu...
  static uint32_t lostMs = 0, panelMs = 0;   // ...od tej chwili
  const uint32_t now = millis();
  if (net != 2) {
    if (net == 1) {
      if (!online || (lost && now - lostMs > 60000UL)) panel = true, panelMs = now;
      online = true;
      lost = false;
    }
    if (held || !settings.showQr || now - panelMs > (settings.locationSet() ? 10000UL : 180000UL)) panel = false;
    return panel ? 3 : 0;
  }
  panel = false;
  if (!lost) lost = true, lostMs = now;
  if (held || (online && (Ui::night() || now - lostMs < 30000UL || (now - lostMs) / 1000 % 36 >= 12))) return 0;
  return WiFi.softAPgetStationNum() ? 2 : 1;
}

void drawQr(Canvas& c, const char* ip) {
  char url[32];
  snprintf_P(url, sizeof url, PSTR("http://%s/"), ip);
  const String title = rescueView ? TR("Tryb ratunkowy – zeskanuj", "Rescue mode – scan")
                       : qrStep == 1 ? TR("Zeskanuj, by połączyć Wi-Fi", "Scan to join the Wi-Fi") : TR("Zeskanuj, by otworzyć panel", "Scan to open the panel");
  if (qrStep == 1) Screen::drawQr(c, title.c_str(), RS("WIFI:T:nopass;S:" FALLBACK_AP_SSID ";;"), RS(FALLBACK_AP_SSID), settings.theme);
  else Screen::drawQr(c, title.c_str(), url, ip, settings.theme);
}

void applyStyle() {
  Screen::style.field = settings.scrStyle == 1;
  Screen::style.wxAll = settings.wxLayout == 1;
  Screen::style.window(settings.shiftY);
}

bool extra() { return cur == SCR_CARD || cur == SCR_RAIN || cur >= SCR_MOD0; }

// Własna karta (z bieżącej strony), moduł albo deszcz.
void drawExtra(Canvas& c, const ScreenState& s, const Theme& th, bool full) {
  if (cur >= SCR_MOD0) {
    Screen::drawCard(c, s, Modules::card(cur - SCR_MOD0), th, full);
  } else if (cur == SCR_CARD) {
    if (cardPage >= Cards::count()) cardPage = 0;
    Screen::drawCard(c, s, Cards::at(cardPage), th, full);
  } else {
    RainView v;
    Rain::view(v);
    Screen::drawRain(c, s, v, th, full);
  }
}

}  // namespace

bool Ui::night() {
  if (!settings.nightEn) return false;
  const time_t now = time(nullptr);
  if (now < 1600000000) return false;
  struct tm t;
  localtime_r(&now, &t);
  const int m = t.tm_hour * 60 + t.tm_min;
  const int a = settings.nightFrom, b = settings.nightTo;
  return a <= b ? (m >= a && m < b) : (m >= a || m < b);  // np. 22:00-6:00 przez północ
}

void Ui::begin() {
  cur = firstScreen();
  needFull = true;
  shownSinceMs = millis();
}

int Ui::current() { return cur; }

void Ui::show(int screen) {
  if (screen < 0 || screen >= SCR_COUNT) return;
  cur = screen;
  cardPage = 0;
  back = -1;
  starting = false;
  held = true;
  needFull = true;
  shownSinceMs = heldMs = millis();
}

void Ui::redraw() { needFull = true; }

void Ui::colorTest(int seconds) {
  testUntilMs = millis() + (uint32_t)constrain(seconds, 1, 60) * 1000UL;
  if (!testUntilMs) testUntilMs = 1;
  needFull = true;
}

void Ui::previewBrightness(int pct) {
  previewPct = constrain(pct, 0, 100);
  previewUntilMs = millis() + 10000;
}

int Ui::targetBrightness() { return nightAdjusted(); }

void Ui::message(const char* title, const char* line1, const char* line2) {
  Display::message(title, line1, line2, settings.theme);
  needFull = true;
}

void Ui::rescue() {
  const int step = WiFi.status() == WL_CONNECTED ? 3 : WiFi.softAPgetStationNum() ? 2 : 1;
  if (step == qrStep && !needFull) return;
  rescueView = true;
  qrStep = step;
  needFull = false;
  ScreenState s;
  buildState(s);
  drawQr(Display::canvas(), s.ip);
}

static void renderScreen(Canvas& c) {
  const Theme& th = settings.theme;
  ScreenState s;
  buildState(s);
  if (testUntilMs && !Timers::alarmActive()) {
    Screen::drawColorTest(c);
    return;
  }
  if (Timers::alarmActive()) {
    TimerView v;
    Timers::timerView(v);
    Screen::drawAlarm(c, v, th, true);
  } else if (noticeShown && Notify::active()) {
    NoticeView v;
    Notify::view(v);
    Screen::drawNotice(c, s, v, th, true);
  } else if (qrStep) {
    drawQr(c, s.ip);
  } else if (nightShown) {
    Screen::drawNight(c, s);
  } else if (extra()) {
    drawExtra(c, s, th, true);
  } else if (cur == SCR_TIMER) {
    TimerView v;
    Timers::timerView(v);
    Screen::drawTimer(c, s, v, th, true);
  } else if (cur == SCR_STOPWATCH) {
    StopwatchView v;
    Timers::swView(v);
    Screen::drawStopwatch(c, s, v, th, true);
  } else if (cur == SCR_CALENDAR) {
    Screen::drawCalendar(c, s, Calendar::data(), (long long)time(nullptr), th, true, calPage);
  } else if (cur == SCR_FORECAST) {
    Screen::drawForecast(c, s, th, true);
  } else if (cur == SCR_NEXT) {
    Screen::drawNextEvent(c, s, Calendar::data(), (long long)time(nullptr), th, true);
  } else if (cur == SCR_POMO) {
    PomoView v;
    Pomodoro::view(v);
    Screen::drawPomodoro(c, s, v, th, true);
  } else if (cur == SCR_MAIL) {
    Screen::drawMail(c, s, Calendar::mail(), Calendar::configured(), th, true);
  } else if (cur == SCR_AIR) {
    Screen::drawAir(c, s, th, true);
  } else if (cur == SCR_FX) {
    Screen::drawFx(c, s, Fx::data(), th, true);
  } else if (cur == SCR_TASKS) {
    Screen::drawTasks(c, s, Calendar::tasks(), Calendar::configured(), (long long)time(nullptr), th, true);
  } else if (cur == SCR_REMIND) {
    ReminderView v;
    Reminders::view(v);
    Screen::drawReminders(c, s, v, (long long)time(nullptr), th, true);
  } else if (cur == SCR_DAY) {
    Screen::drawDayOfYear(c, s, th, true);
  } else if (cur == SCR_NET) {
    Screen::drawNet(c, s, NetStat::data(), th, true);
  } else {
    Screen::drawAll(c, s, th);
  }
}

void Ui::render(Canvas& c) {
  applyStyle();
  Screen::style.snapshot = true;
  renderScreen(c);
  Screen::style.snapshot = false;
}

void Ui::loop() {
  // ~20 razy na sekundę wystarczy (zegar, alarm 2 Hz); reszta czasu dla serwera WWW
  static uint32_t lastRunMs = 0;
  if (!needFull && millis() - lastRunMs < 50) return;
  lastRunMs = millis();
  TftCanvas& c = Display::canvas();
  const Theme& th = settings.theme;
  applyStyle();
  static int shiftY = -1;
  if (shiftY != settings.shiftY) {
    shiftY = settings.shiftY;
    c.setShift(Screen::style.top);
    needFull = true;
  }
  static int style = -1;
  if (style != settings.scrStyle * 2 + settings.wxLayout) {
    style = settings.scrStyle * 2 + settings.wxLayout;
    needFull = true;
  }
  static int gamma = -1;
  if (gamma != settings.lcdGamma) {
    gamma = settings.lcdGamma;
    Display::setGamma(gamma);
    needFull = true;
  }

  // --- Alarm minutnika: cały ekran miga 2x na sekundę, pełna jasność ---
  if (Timers::alarmActive()) {
    if (!alarmShown || millis() - alarmToggleMs >= 500) {
      alarmShown = true;
      alarmPhase = !alarmPhase;
      alarmToggleMs = millis();
      TimerView v;
      Timers::timerView(v);
      Screen::drawAlarm(c, v, th, alarmPhase);
      Display::setBrightness(100);
    }
    return;
  }
  if (alarmShown) {
    alarmShown = false;
    needFull = true;
    event(SCR_TIMER);  // po alarmie zostań chwilę na minutniku
  }
  if (testUntilMs) {
    if ((int32_t)(millis() - testUntilMs) < 0) {
      if (needFull) Screen::drawColorTest(c);
      needFull = false;
      return;
    }
    testUntilMs = 0;
    needFull = true;
  }

  // --- Powiadomienie: przejmuje ekran na zadany czas ---
  if (Notify::active()) {
    static uint32_t seen = 0, sec = 0;
    NoticeView v;
    Notify::view(v);
    const bool full = needFull || !noticeShown || seen != Notify::changes();
    if (full || sec != (uint32_t)v.left) {
      noticeShown = true;
      seen = Notify::changes();
      sec = v.left;
      ScreenState s;
      buildState(s);
      Screen::drawNotice(c, s, v, th, full);
    }
    needFull = false;
    Display::setBrightness(v.high ? 100 : nightAdjusted());
    return;
  }
  if (noticeShown) {
    noticeShown = false;
    needFull = true;
    shownSinceMs = millis();
  }

  // --- Jasność ---
  if (previewPct >= 0 && (int32_t)(millis() - previewUntilMs) < 0) Display::setBrightness(previewPct);
  else {
    previewPct = -1;
    Display::setBrightness(nightAdjusted());
  }

  // Pomodoro: koniec fazy -> pokaż ekran Pomodoro (ekran miga kilka sekund).
  static uint32_t pomoSeen = 0;
  if (Pomodoro::changes() != pomoSeen) {
    pomoSeen = Pomodoro::changes();
    event(SCR_POMO);
  }
  // Smart Reminder: nowe przypomnienie -> ekran przypomnień.
  static uint32_t remSeen = 0;
  if (Reminders::changes() != remSeen) {
    remSeen = Reminders::changes();
    event(SCR_REMIND);
  }

  const bool night = nightClock();  // kasuje też held po minucie
  if (!night) settle();
  const int qr = wantQr(netState());
  if (qr != qrStep) {
    qrStep = qr;
    needFull = true;
    shownSinceMs = millis();
  }
  if (qr) {
    if (needFull) {
      ScreenState s;
      buildState(s);
      drawQr(c, s.ip);
    }
    needFull = false;
    return;
  }
  if (night != nightShown) {
    nightShown = night;
    needFull = true;
    shownSinceMs = millis();
  }
  if (!night) rotate();

  ScreenState s;
  buildState(s);
  if (night) {
    static int key = -1;
    const int k = s.hour * 60 + s.minute + (s.wx->valid ? (int)lroundf(s.wx->temp) * 1440 : 0);
    if (needFull || k != key) Screen::drawNight(c, s);
    key = k;
    needFull = false;
    return;
  }
  // Doba (-1 = czas jeszcze nieznany): po zmianie rysowana jest całość, także gdy minutę po północy zajęło pobieranie.
  static int lastDay = -2;
  const int day = s.timeValid ? s.yday : -1;
  const int net = netState();
  if (net != lastNet) {
    lastNet = net;
    needFull = true;
  }

  if (extra()) {
    static uint32_t lastKey = 0;
    uint32_t key = cur == SCR_CARD ? Cards::changes() : Modules::changes();
    if (cur == SCR_RAIN) {  // całość dopiero, gdy zmieni się treść (czasy podawane są co 5 minut)
      RainView v;
      Rain::view(v);
      key = v.valid + 2 * ((v.startMin + 2) / 5) + 100 * ((v.endMin + 2) / 5);
      for (uint8_t m : v.mm10) key = key * 31 + m;
    }
    const int minuteKey = s.minute + s.hour * 60 + (s.timeValid ? 0 : -10000);
    const bool full = needFull || key != lastKey;
    if (full || minuteKey != lastMinute) drawExtra(c, s, th, full);
    lastKey = key;
    lastMinute = minuteKey;
    needFull = false;
    return;
  }

  if (cur == SCR_WEATHER) {
    if (needFull) {
      Weather::consumeChanged();
      Screen::drawAll(c, s, th);
      lastMinute = s.minute + s.hour * 60 + (s.timeValid ? 0 : -10000);
      lastIpPhase = s.showIp;
      lastPage = s.page;
    } else {
      const int minuteKey = s.minute + s.hour * 60 + (s.timeValid ? 0 : -10000);
      if (minuteKey != lastMinute && minuteKey != lastMinute + 1) {  // skok czasu: znacznik na obwodzie też skacze
        lastMinute = minuteKey;
        Screen::drawAll(c, s, th);
      } else if (minuteKey != lastMinute) {
        lastMinute = minuteKey;
        Screen::drawClock(c, s, th);
        Screen::drawInfoLine(c, s, th);  // data mogła się zmienić o północy
        lastIpPhase = s.showIp;
      } else if (s.showIp != lastIpPhase) {
        lastIpPhase = s.showIp;
        Screen::drawInfoLine(c, s, th);
      }
      if (Weather::consumeChanged()) Screen::drawAll(c, s, th);
      else if (s.page != lastPage) Screen::drawPage(c, s, th);
      lastPage = s.page;
    }
    needFull = false;
    return;
  }

  if (cur == SCR_FORECAST) {
    const int minuteKey = s.minute + s.hour * 60 + (s.timeValid ? 0 : -10000);
    const bool dataChanged = Weather::consumeChanged();
    if (needFull || minuteKey != lastMinute || dataChanged) {
      // Nowe dane albo nowa doba (zmiana dni tygodnia w etykietach) -> całe karty.
      const bool full = needFull || dataChanged || day != lastDay;
      lastMinute = minuteKey;
      lastDay = day;
      Screen::drawForecast(c, s, th, full);
    }
    needFull = false;
    return;
  }

  if (cur == SCR_CALENDAR) {
    const int minuteKey = s.minute + s.hour * 60 + (s.timeValid ? 0 : -10000);
    const bool dataChanged = Calendar::consumeChanged();
    bool nextPage = false;
    if (needFull) {
      calPage = 0;
      calPageMs = millis();
    } else if (settings.calCycle > 0 && millis() - calPageMs >= (uint32_t)settings.calCycle * 1000UL) {
      calPageMs = millis();
      const CalendarData& cd = Calendar::data();
      const long long now = (long long)time(nullptr);
      int active = 0;
      for (int i = 0; i < cd.count; i++)
        if (cd.ev[i].end > now) active++;
      if (cd.valid && active > 1) {  // przy jednym wydarzeniu nie ma czego przełączać (bez migania)
        calPage++;
        nextPage = true;
      }
    }
    if (needFull || minuteKey != lastMinute || dataChanged || nextPage) {
      const bool jump = minuteKey != lastMinute && minuteKey != lastMinute + 1;  // znacznik na obwodzie też skacze
      lastMinute = minuteKey;
      Screen::drawCalendar(c, s, Calendar::data(), (long long)time(nullptr), th, needFull || dataChanged || jump, calPage);
    }
    needFull = false;
    return;
  }

  // Ekrany informacyjne: całość po nowych danych, co minutę tylko zegar w nagłówku.
  if (cur == SCR_MAIL || cur == SCR_AIR || cur == SCR_FX || cur == SCR_TASKS || cur == SCR_DAY || cur == SCR_NET) {
    const int minuteKey = s.minute + s.hour * 60 + (s.timeValid ? 0 : -10000);
    const bool dataChanged = cur == SCR_MAIL || cur == SCR_TASKS ? Calendar::consumeChanged()
                             : cur == SCR_AIR ? Weather::consumeChanged()
                             : cur == SCR_FX  ? Fx::consumeChanged()
                             : cur == SCR_NET ? NetStat::consumeChanged()
                                              : false;
    if (needFull || dataChanged || minuteKey != lastMinute) {
      const bool full = needFull || dataChanged || ((cur == SCR_TASKS || cur == SCR_DAY) && day != lastDay);
      lastMinute = minuteKey;
      lastDay = day;
      const long long now = (long long)time(nullptr);
      if (cur == SCR_MAIL) Screen::drawMail(c, s, Calendar::mail(), Calendar::configured(), th, full);
      else if (cur == SCR_AIR) Screen::drawAir(c, s, th, full);
      else if (cur == SCR_FX) Screen::drawFx(c, s, Fx::data(), th, full);
      else if (cur == SCR_TASKS) Screen::drawTasks(c, s, Calendar::tasks(), Calendar::configured(), now, th, full);
      else if (cur == SCR_DAY) Screen::drawDayOfYear(c, s, th, full);
      else Screen::drawNet(c, s, NetStat::data(), th, full);
    }
    needFull = false;
    return;
  }

  // Następne wydarzenie: licznik co sekundę; całość po zmianie wydarzenia (albo jego stanu).
  if (cur == SCR_NEXT) {
    static long long lastKey = -1;
    static uint32_t lastSec = UINT32_MAX;
    const long long now = (long long)time(nullptr);
    const CalendarData& cd = Calendar::data();
    const int idx = Screen::nextEvent(cd, now);
    long long key = idx < 0 ? -2 - (long long)cd.valid : cd.ev[idx].start * 2 + (cd.ev[idx].start <= now);
    if (idx >= 0) key = key * 100000 + Screen::counterShape((long)(cd.ev[idx].start <= now ? cd.ev[idx].end - now : cd.ev[idx].start - now));
    const bool dataChanged = Calendar::consumeChanged();
    const bool full = needFull || key != lastKey || dataChanged || day != lastDay;  // nowa doba: "pt 17:00" staje się "17:00"
    if (full || (uint32_t)now != lastSec) {
      lastDay = day;
      lastSec = (uint32_t)now;
      lastKey = key;
      Screen::drawNextEvent(c, s, cd, now, th, full);
    }
    needFull = false;
    return;
  }

  // Przypomnienia: całość co minutę (czasy względne), po zmianie listy albo fazy migania.
  if (cur == SCR_REMIND) {
    static uint32_t lastKey = UINT32_MAX;
    ReminderView v;
    Reminders::view(v);
    const int minuteKey = s.minute + s.hour * 60 + (s.timeValid ? 0 : -10000);
    uint32_t key = (uint32_t)v.count * 2 + v.flash;
    for (int i = 0; i < v.count; i++) key = key * 31 + (uint32_t)v.it[i].when + v.it[i].pending;
    if (needFull || key != lastKey || minuteKey != lastMinute) {
      lastKey = key;
      lastMinute = minuteKey;
      Screen::drawReminders(c, s, v, (long long)time(nullptr), th, true);
    }
    needFull = false;
    return;
  }

  // Pomodoro: co sekundę; całość po zmianie fazy, liczby sesji albo fazy migania.
  if (cur == SCR_POMO) {
    static long lastKey = -1;
    static uint32_t lastSec = UINT32_MAX;
    PomoView v;
    Pomodoro::view(v);
    const long key = v.done * 256 + Screen::counterShape(v.remaining) * 64 + v.phase * 4 + v.running * 2 + v.flash;
    const uint32_t sec = millis() / 1000;
    if (needFull || key != lastKey || sec != lastSec) {
      Screen::drawPomodoro(c, s, v, th, needFull || key != lastKey);
      lastKey = key;
      lastSec = sec;
    }
    needFull = false;
    return;
  }

  // Minutnik / stoper: odświeżenie co sekundę (cyfry rysowane z tłem - bez migotania)
  const uint32_t sec = millis() / 1000;
  if (!needFull && sec == lastSecond) return;
  lastSecond = sec;
  static int lastShape = -1;  // układ cyfr (mm:ss, g:mm ss, dni): po zmianie cały ekran
  if (cur == SCR_TIMER) {
    TimerView v;
    Timers::timerView(v);
    const int shape = Screen::counterShape(v.remaining) * 2 + (v.total > 0);
    Screen::drawTimer(c, s, v, th, needFull || shape != lastShape);
    lastShape = shape;
  } else {
    StopwatchView v;
    Timers::swView(v);
    const int shape = Screen::counterShape(v.waiting ? v.untilStart : v.elapsed) * 2 + v.waiting;
    Screen::drawStopwatch(c, s, v, th, needFull || shape != lastShape);
    lastShape = shape;
  }
  needFull = false;
}
