// Ustawienia własnego firmware. Zapis tylko do /custom/config.txt (format key=value).
// Pliki stocku (/wifi.json, /brt.json, /city.json, /lon.json) są wyłącznie ODCZYTYWANE jako wartości domyślne.
#pragma once
#include <Arduino.h>
#include "model.h"
#include "schedule.h"

enum ScreenId : int { SCR_WEATHER = 0, SCR_TIMER = 1, SCR_STOPWATCH = 2, SCR_CALENDAR = 3, SCR_FORECAST = 4, SCR_NEXT = 5, SCR_POMO = 6,
                    SCR_MAIL = 7, SCR_AIR = 8, SCR_FX = 9, SCR_TASKS = 10, SCR_REMIND = 11, SCR_DAY = 12,
                    SCR_NET = 13, SCR_CARD = 14, SCR_RAIN = 15, SCR_MOD0 = 16 /* …23: moduły ze Store */ };
const int MODULE_COUNT = 8;
const int SCR_COUNT = SCR_MOD0 + MODULE_COUNT;

// Wbudowane funkcje, które włącza się w panelu w Modułach (bity ustawienia "mods"). Gmail i zadania mają własne
// ustawienia mail_en i tasks_en.
enum Mod : int { MOD_CALENDAR = 1, MOD_POMODORO = 2, MOD_REMINDERS = 4, MOD_FX = 8, MOD_DAY = 16, MOD_NET = 32, MOD_NOTIFY = 64 };

// Smart Reminder: przypomnienie z terminem i cyklicznością (także "co N dni").
struct Reminder {
  String name;                // pusta = nieużywane
  Schedule at;
};
const int REMINDER_COUNT = 6;

struct Settings {
  // Wi-Fi / system
  String ssid, pass, hostname = "dayseemore";
  bool noWifi = false;        // po resecie fabrycznym: tylko punkt dostępowy do konfiguracji
  String tz;                  // pusty = DEFAULT_TZ
  String adminPass;           // pusty = brak hasła (jak w stocku)
  // Ekran
  String lang = "en";         // język ekranu i panelu: "en" albo "pl"
  int brightness = 80;        // 0..100 %
  int lcdGamma = 0;           // krzywa gamma matrycy (0-3), patrz Display::setGamma
  int shiftY = 8;            // przesunięcie obrazu w górę (px): obudowa zasłania dół matrycy
  bool nightEn = false;
  int nightFrom = 22 * 60, nightTo = 6 * 60, nightBrightness = 10;  // minuty od północy, %
  bool nightClock = false;    // w godzinach nocnych zamiast rotacji: duży ciemnoczerwony zegar
  bool showIp = true;         // IP na zmianę z datą
  bool showQr = true;         // kod QR z adresem panelu po starcie i po powrocie Wi-Fi
  // Pogoda
  String city;
  float lat = NAN, lon = NAN;
  int wxInterval = 20;        // minuty
  // Wygląd
  int scrStyle = 0;           // 0 = "Obwód" (pierścień), 1 = "Pole" (płaszczyzna koloru)
  int wxLayout = 0;           // ekran pogody: 0 = duży zegar i trzy strony danych, 1 = wszystko naraz
  int wxCycle = 2;            // co ile sekund (1-6) zmienia się strona danych pogody (0 = stale pierwsza)
  String themeName = "Bursztyn";
  Theme theme;
  // Ekrany i rotacja
  bool rotation = true;
  int mods = 0;               // zainstalowane wbudowane funkcje, patrz Mod
  bool installed(int screen) const;
  bool scrEnabled[SCR_COUNT];
  int scrSeconds[SCR_COUNT];
  // Okno czasowe ekranu (minuty od północy): ekran bierze udział w rotacji tylko od..do
  // (także przez północ, np. 22:00-6:00). Od == do: zawsze.
  int scrFrom[SCR_COUNT] = {}, scrTo[SCR_COUNT] = {};
  bool scrInWindow(int id, int minuteOfDay) const;
  // true: przy starcie nie było naszego pliku ustawień (pierwsze uruchomienie albo plik zniknął,
  // np. po powrocie do oryginału) - panel proponuje wtedy przywrócenie kopii z przeglądarki.
  mutable bool fresh = false;
  String scrOrder;            // kolejność w rotacji, np. "0,4,3,5,1,2,6,13"; pusty = domyślna
  // Kolejność jako pełna permutacja 0..SCR_COUNT-1 (brakujące/błędne pozycje uzupełnione domyślnie).
  void screenOrder(int8_t out[SCR_COUNT]) const;
  int alarmSeconds = 60;
  // Minutnik: tryb 0 = czas trwania (start w panelu), 1 = do terminu,
  //           2 = planowany start: w terminie tmAt samo rusza odliczanie tmDuration
  String tmName;              // pusta = "Timer" / "Minutnik" (wg języka)
  int tmMode = 0, tmDuration = 10 * 60;
  Schedule tmAt;
  // Stoper: tryb 0 = ręczny, 1 = od terminu
  String swName;              // pusta = "Stopwatch" / "Stoper"
  int swMode = 0;
  Schedule swAt;

  // Kalendarz Google: adres wdrożonego skryptu Apps Script (…/exec) i wspólny token
  String calUrl, calToken;
  int calInterval = 10;       // minuty
  int calCycle = 4;           // co ile sekund (1-6) karta kalendarza pokazuje następne wydarzenie (0 = stale pierwsze)

  // Pomodoro: minuty skupienia / przerwy / długiej przerwy, długa przerwa co N sesji (0 = nigdy),
  // dzienny cel (liczba sesji), automatyczny start kolejnej fazy.
  int pomoWork = 25, pomoBreak = 5, pomoLong = 15, pomoEvery = 4, pomoGoal = 4;
  bool pomoAuto = true;

  // Gmail: liczba nieprzeczytanych i ostatnie wiadomości - z tego samego skryptu co kalendarz.
  bool mailEn = false;
  int mailInterval = 15;      // minuty (odświeżanie niezależne od kalendarza)
  // Google Tasks: zadania na dziś, przeterminowane, najbliższy termin - z tego samego skryptu.
  bool tasksEn = false;
  int tasksInterval = 30;     // minuty
  // Własne karty ze skryptu Google (funkcja cards() użytkownika).
  bool cardsEn = false;
  int cardsInterval = 15;     // minuty
  // Ekran deszczu: w rotacji tylko wtedy, gdy pada albo zacznie w ciągu 2 godzin.
  bool rainOnly = true;
  // MQTT (Home Assistant): pusty adres brokera = wyłączone.
  String mqttHost, mqttUser, mqttPass;
  int mqttPort = 1883;
  Reminder rem[REMINDER_COUNT];
  // Kursy NBP: do 4 kodów walut z tabeli A (np. EUR,USD,CHF) i/lub GOLD (cena złota).
  String fxCodes = "EUR,GBP,USD,GOLD";  // kursy w złotych (para z PLN)

  bool ownWifi = false;       // dane Wi-Fi pochodzą z naszego pliku (a nie z plików stocku)

  Settings() {
    for (int i = 0; i < SCR_COUNT; i++) scrEnabled[i] = true, scrSeconds[i] = 6;
  }
  void load();
  bool save() const;
  void toJson(String& out) const;                       // bez haseł
  // Ustawia pole z formularza panelu. Zwraca false dla nieznanego klucza.
  // needRestart ustawiane, gdy zmiana dotyczy Wi-Fi / nazwy hosta.
  bool apply(const String& key, const String& value, bool& needRestart);
  bool factoryReset(bool keepWifi);
  bool locationSet() const { return !isnan(lat) && !isnan(lon); }
};

extern Settings settings;
