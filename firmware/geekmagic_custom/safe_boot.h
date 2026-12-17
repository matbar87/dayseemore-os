// Ochrona przed pętlą restartów: decyduje, czy uruchomić tryb ratunkowy (tylko WiFi + strona OTA).
#pragma once
#include <Arduino.h>

namespace SafeBoot {
  // Wywołać na samym początku setup(), PRZED inicjalizacją czegokolwiek "ryzykownego".
  // Zwraca true, jeśli należy wejść w tryb ratunkowy.
  bool begin();
  // Wywoływać w loop(): po STABLE_UPTIME_MS uznaje start za udany i zeruje liczniki.
  void loop();
  // Zażądaj trybu ratunkowego przy następnym starcie (np. z panelu WWW) i zrestartuj.
  void rebootIntoRescue();
  const char* reason();
}
