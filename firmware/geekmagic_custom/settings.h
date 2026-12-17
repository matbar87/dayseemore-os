// Ustawienia własnego firmware. Zapis tylko do /custom/config.txt (format key=value).
// Pliki stocku (/wifi.json, /brt.json, ...) są wyłącznie ODCZYTYWANE jako wartości domyślne.
#pragma once
#include <Arduino.h>

struct Settings {
  String ssid;
  String pass;
  String hostname = "geekmagic";
  String tz = "";            // pusty = DEFAULT_TZ
  String adminPass;          // pusty = brak hasła (jak w stocku)
  int brightness = 80;       // 0..100 %
  bool ownWifi = false;      // dane WiFi z naszego pliku (a nie z /wifi.json stocku)

  void load();
  bool save() const;
};

extern Settings settings;
