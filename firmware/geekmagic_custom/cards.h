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
}
