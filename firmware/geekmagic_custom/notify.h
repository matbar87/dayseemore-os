// Powiadomienia: krótki komunikat na cały ekran (Home Assistant, telefon, skrypt) na zadany czas.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "model.h"

namespace Notify {
  // Pola: title, message (albo text), from, time (s, domyślnie 30), priority: low | normal | high.
  // low nie pokazuje się w nocy, high wchodzi przed kolejkę i ma pełną jasność także w nocy.
  // Zwraca nullptr albo opis błędu.
  const char* push(JsonVariantConst o, const char* defaultFrom = "");
  bool active();                    // jest co pokazać (także w kolejce)
  void view(NoticeView& v);         // pierwsze wywołanie zaczyna odliczanie czasu wyświetlania
  void dismiss();                   // zamknij bieżące
  void loop();
  uint32_t changes();
}
