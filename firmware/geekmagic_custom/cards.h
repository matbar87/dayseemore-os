// Własne karty: do 6 ekranów, których treść podaje skrypt Google użytkownika, zapytanie HTTP albo MQTT.
// Nowa karta nie wymaga zmiany firmware. Karty są tylko w RAM (po restarcie przychodzą od nowa).
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "model.h"

namespace Cards {
  const int MAX = 6;
  int count();
  const CardData* at(int i);        // nullptr poza zakresem
  // Karta z pól: id, title, value, unit, text, chart (tablica albo "1,2,3"), mark, warn, min, ttl (s), remove.
  // Ta sama karta (id) jest zastępowana w całości. Zwraca nullptr albo opis błędu.
  const char* put(JsonVariantConst o, bool script = false);
  void fromScript(JsonVariantConst list);  // komplet kart ze skryptu: brakujące znikają
  void loop();                      // usuwa karty po upływie ttl
  uint32_t changes();
  void toJson(String& out);
  // Słupki wykresu: ponad 24 wartości są łączone po kilka (maksimum).
  struct Bars {
    float v[CardData::BARS];
    int n = 0, total = 0, i = 0, last = -1;
    void begin(int count);
    void add(float x);
    void draw(CardData& d, float min, float warn, int mark) const;  // NAN, NAN, -1 = nie podano
  };
  void number(char* dst, size_t n, float v);  // najwyżej 2 miejsca po przecinku, bez zer na końcu
  // Pola karty z JSON-a; pole podane w step zastępuje to z base (krok osi czasu gotowych danych), a napis może mieć
  // dwie wersje: {"pl": "…", "en": "…"}. Pole id zostaje bez zmian.
  void fill(CardData& d, JsonVariantConst base, JsonVariantConst step = JsonVariantConst());
  void fieldsJson(String& out, const CardData& d);  // "title":…,"value":…,"unit":…,"text":…
}
