// Ustawienia własnego firmware. Zapis tylko do /custom/config.txt (format key=value).
// Pliki stocku (/wifi.json, /brt.json, /city.json, /lon.json) są wyłącznie ODCZYTYWANE jako wartości domyślne.
#pragma once
#include <Arduino.h>
#include "model.h"
#include "schedule.h"

enum ScreenId : int { SCR_WEATHER = 0, SCR_TIMER = 1, SCR_STOPWATCH = 2, SCR_CALENDAR = 3, SCR_FORECAST = 4, SCR_COUNT = 5 };

struct Settings {
  // Wi-Fi / system
  String ssid, pass, hostname = "geekmagic";
  bool noWifi = false;        // po resecie fabrycznym: tylko punkt dostępowy do konfiguracji
  String tz;                  // pusty = DEFAULT_TZ
  String adminPass;           // pusty = brak hasła (jak w stocku)
  // Ekran
  String lang = "en";         // język ekranu i panelu: "en" albo "pl"
  int brightness = 80;        // 0..100 %
  bool swapRB = false;        // zamiana czerwony <-> niebieski w sterowniku ekranu
  int shiftY = 8;            // przesunięcie obrazu w górę (px): obudowa zasłania dół matrycy
  bool nightEn = false;
  int nightFrom = 22 * 60, nightTo = 6 * 60, nightBrightness = 10;  // minuty od północy, %
  bool showIp = true;         // IP na zmianę z datą
  // Pogoda
  String city;
  float lat = NAN, lon = NAN;
  int wxInterval = 20;        // minuty
  // Wygląd
  String themeName = "Granat";
  Theme theme;
  // Ekrany i rotacja
  bool rotation = false;
  bool scrEnabled[SCR_COUNT] = {true, true, true, true, true};
  int scrSeconds[SCR_COUNT] = {30, 10, 10, 15, 10};
  // true: przy starcie nie było naszego pliku ustawień (pierwsze uruchomienie albo plik zniknął,
  // np. po powrocie do oryginału) - panel proponuje wtedy przywrócenie kopii z przeglądarki.
  mutable bool fresh = false;
  String scrOrder;            // kolejność w rotacji, np. "0,4,3,1,2"; pusty = domyślna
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
  int calCycle = 6;           // co ile sekund karta kalendarza pokazuje następne wydarzenie (0 = stale pierwsze)

  bool ownWifi = false;       // dane Wi-Fi pochodzą z naszego pliku (a nie z plików stocku)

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
