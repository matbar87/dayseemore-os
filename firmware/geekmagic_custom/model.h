// Dane wspólne dla ekranu, panelu i pobierania pogody (bez zależności od Arduino - kompiluje się też na PC).
#pragma once
#include <stdint.h>

// Motyw kolorystyczny (kolory 0xRRGGBB, jak w <input type="color"> w panelu); domyślnie "Bursztyn".
struct Theme {
  uint32_t bg = 0x000000;      // tło
  uint32_t card = 0x1C1408;    // karty / kafelki
  uint32_t text = 0xFFE2B8;    // tekst główny
  uint32_t muted = 0xB48A55;   // tekst pomocniczy (etykiety)
  uint32_t accent = 0xFFB020;  // zegar
  uint32_t cold = 0xFFD08A;    // temperatura minimalna, opady
  uint32_t warm = 0xFF7A1A;    // temperatura maksymalna, słońce
};

// Prognoza dzienna (jutro / pojutrze).
struct DayForecast {
  bool valid = false;
  int code = 0;            // kod pogody WMO (dominujący w ciągu dnia)
  float tmin = 0, tmax = 0;
  bool hasDay = false;
  float tday = 0;          // średnia temperatura w ciągu dnia (9:00-18:00)
  int pop = -1;            // maks. prawdopodobieństwo opadów %, -1 = brak
  float precip = 0;        // suma opadów mm
  float windMax = 0;       // km/h
  int mday = 0;            // dzień miesiąca (0 = nieznany)
};

struct WeatherData {
  bool valid = false;
  float temp = 0, feels = 0, tmin = 0, tmax = 0;
  int humidity = 0;
  float wind = 0;          // km/h
  int windDir = 0;         // stopnie, skąd wieje
  float pressure = 0;      // hPa (zredukowane do poziomu morza)
  int code = 0;            // kod pogody WMO
  bool isDay = true;
  int sunrise = -1;        // minuty od północy (czas lokalny miejsca)
  int sunset = -1;
  int aqi = -1;            // European AQI, -1 = brak danych
  float pm25 = -1, pm10 = -1;
  float no2 = -1, o3 = -1;  // µg/m³, -1 = brak
  // European AQI w kolejnych godzinach od bieżącej (-1 = brak) i godzina (0-23) najlepszego
  // powietrza w tym okresie (-1 = brak) - do porady o wietrzeniu.
  static const int AQ_HOURS = 12;
  int16_t aqiNext[AQ_HOURS] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
  int bestHour = -1, bestAqi = -1;
  float uvMax = -1;        // maks. indeks UV dziś, -1 = brak
  int popToday = -1;       // maks. szansa opadów (%) od bieżącej godziny do końca dnia, -1 = brak
  DayForecast days[2];     // [0] jutro, [1] pojutrze
  // Po północy bez nowych danych "jutro" jest już dziś, a "pojutrze" - jutrem. true: coś się przesunęło.
  bool roll(int mday) {
    if (days[0].mday != mday) return false;
    if (days[0].valid) tmin = days[0].tmin, tmax = days[0].tmax, popToday = days[0].pop;
    days[0] = days[1];
    days[1] = DayForecast();
    return true;
  }
};

// Stan wejściowy ekranu, przygotowywany przez main.cpp.
struct ScreenState {
  bool timeValid = false;
  int hour = 0, minute = 0;
  int wday = 0, mday = 1, mon = 0;   // 0 = niedziela, 0 = styczeń
  int year = 2026, yday = 0;         // yday: 0 = 1 stycznia
  const char* ip = "";
  const char* apSsid = nullptr;      // != nullptr: brak WiFi, działa punkt dostępowy
  bool showIp = false;               // ta faza naprzemiennego wyświetlania: IP zamiast daty
  int page = 0;                      // strona danych na ekranie pogody (0-2)
  const char* city = "";
  bool locationSet = false;
  const WeatherData* wx = nullptr;
  const char* wxError = "";          // pusty = brak błędu
};

// Widok minutnika (przygotowuje timers.cpp).
struct TimerView {
  const char* name = "Minutnik";
  bool active = false;      // odlicza (lub zaplanowany termin w przyszłości)
  bool paused = false;
  bool alarm = false;       // czas minął - ekran miga
  long remaining = -1;      // sekundy do końca, -1 = nie ustawiony
  long total = 0;           // do paska postępu (0 = bez paska)
  char status[48] = "";
  char info[48] = "";
};

// Widok stopera.
struct StopwatchView {
  const char* name = "Stoper";
  bool running = false;
  bool paused = false;
  bool waiting = false;     // zaplanowany start w przyszłości
  long elapsed = 0;         // sekundy od startu
  long untilStart = 0;      // sekundy do zaplanowanego startu
  char status[48] = "";
  char info[48] = "";
};

// Kalendarz Google (przez skrypt Apps Script użytkownika): dzisiejsze wydarzenia, które jeszcze się nie skończyły.
struct CalEvent {
  char title[64] = "";      // UTF-8, przycięte
  long long start = 0;      // epoch (s)
  long long end = 0;
  bool allDay = false;
  uint32_t color = 0;  // kolor kalendarza 0xRRGGBB (zero domyślnie: obiekt bez wzorca w RAM)
};

struct CalendarData {
  static const int MAX = 8;
  bool configured = false;  // podano adres skryptu i token
  bool valid = false;       // udało się pobrać dane
  char error[96] = "";
  int count = 0;
  CalEvent ev[MAX];         // posortowane: całodniowe, potem wg początku
};

// Pomodoro (przygotowuje pomodoro.cpp).
enum PomoPhase : uint8_t { POMO_IDLE = 0, POMO_WORK = 1, POMO_BREAK = 2, POMO_LONG = 3 };

struct PomoView {
  PomoPhase phase = POMO_IDLE;
  bool running = false;
  long remaining = 0;       // sekundy do końca fazy
  long total = 0;           // długość fazy (pasek postępu)
  int done = 0;             // ukończone sesje skupienia dziś
  int goal = 4;             // dzienny cel (0 = bez celu)
  long focusSec = 0;        // czas skupienia dziś (także niedokończone sesje)
  bool flash = false;       // właśnie zmieniła się faza: wyróżnienie (miganie) karty
};

// Gmail (z tego samego skryptu Apps Script co kalendarz).
struct MailData {
  static const int MAX = 3;
  bool valid = false;       // skrypt zwrócił dane poczty
  char error[64] = "";      // np. stara wersja skryptu bez Gmaila
  int unread = 0;           // nieprzeczytane w odebranych (wszystkie)
  int today = 0;            // w tym otrzymane dziś (wątki; skrypt liczy do 99)
  int count = 0;
  struct Item {
    char from[32] = "";     // nazwa nadawcy (UTF-8, przycięta)
    char subj[64] = "";
  } m[MAX];
};

// Kursy NBP (tabela A) i cena złota; historia jako wartości 0-255 między lo a hi.
struct FxItem {
  static const int HIST = 30;
  char code[5] = "";        // "EUR", "GOLD"
  float rate = 0, prev = 0; // ostatni i poprzedni kurs (PLN)
  float lo = 0, hi = 0;
  uint8_t n = 0;            // liczba punktów historii
  uint8_t hist[HIST] = {};
  char date[11] = "";       // data ostatniego notowania RRRR-MM-DD
};

struct FxData {
  static const int MAX = 4;
  bool valid = false;
  char error[64] = "";
  int count = 0;
  FxItem it[MAX];
};

// Google Tasks (z tego samego skryptu Apps Script co kalendarz).
struct TasksData {
  static const int MAX = 5;
  bool valid = false;
  char error[64] = "";
  int open = 0;             // wszystkie niezrealizowane
  int overdue = 0;          // przeterminowane
  int today = 0;            // z terminem dziś
  int count = 0;            // pozycje listy: najpierw przeterminowane, potem dzisiejsze
  struct Item {
    char title[48] = "";
    bool overdue = false;
  } items[MAX];
  char nextTitle[48] = "";  // najbliższe zadanie z terminem po dziś
  long long nextDue = 0;    // jego termin (epoch, północ lokalnie), 0 = brak
};

// Smart Reminder (przygotowuje reminders.cpp): do 6 pozycji posortowanych wg pilności.
struct ReminderItem {
  const char* name = "";
  bool pending = false;     // termin minął i nie potwierdzono
  long long when = 0;       // pending: kiedy wypadło; inaczej: następne wystąpienie (0 = brak)
};
struct ReminderView {
  int count = 0;
  ReminderItem it[6];
  bool flash = false;       // właśnie wypadło przypomnienie: wyróżnienie karty
};

// Status internetu (netstat.cpp): ping do bramy i do internetu.
struct NetData {
  static const int HIST = 30;
  bool wifi = false;
  int rssi = 0;
  int gwMs = -1;            // ostatni ping do routera (ms), -1 = brak odpowiedzi
  int netMs = -1;           // ostatni ping do internetu (1.1.1.1)
  int16_t hist[HIST];       // historia pingów do internetu (-1 = strata), najstarszy pierwszy
  int n = 0;                // liczba próbek w historii
  int lost = 0;             // strat w historii
  long upSec = 0;           // od kiedy internet działa bez przerwy (s), -1 = nie działa
};

// Własna karta: treść przychodzi z zewnątrz (skrypt Google, POST /api/card, MQTT).
struct CardData {
  static const int BARS = 24;
  char id[16] = "";
  char title[32] = "";
  char value[20] = "";
  char unit[16] = "";
  char text[96] = "";
  uint8_t n = 0;            // liczba słupków wykresu (0 = bez wykresu)
  uint8_t bar[BARS] = {};   // wysokości 0-255
  int8_t mark = -1;         // wyróżniony słupek (np. bieżąca godzina), -1 = brak
  uint32_t warm = 0;        // bity słupków powyżej progu ostrzegawczego
};

// Powiadomienie na cały ekran.
struct NoticeView {
  const char* title = "";
  const char* text = "";
  const char* from = "";    // skąd przyszło
  bool high = false;        // ważne: kolor ostrzegawczy zamiast akcentu
  long ago = 0;             // sekundy od nadejścia
  long left = 0;            // sekundy do zniknięcia
};

// Opady co 15 minut (Open-Meteo): kwadrans i zaczyna się o start + i * 900.
struct RainData {
  static const int N = 12;
  bool valid = false;
  long long start = 0;      // epoch (s)
  uint8_t mm10[N] = {};     // opad w kwadransie, 0,1 mm
  uint16_t snow = 0;        // bity kwadransów, w których pada głównie śnieg
};
struct RainView {
  static const int BARS = 8;  // 2 godziny
  bool valid = false;
  uint8_t mm10[BARS] = {};
  int startMin = -1;        // za ile minut zacznie padać (0 = pada teraz, -1 = bez opadów)
  int endMin = -1;          // za ile minut przestanie
  bool open = false;        // nie przestanie w znanym okresie (endMin = jego koniec)
  bool snow = false;
};
