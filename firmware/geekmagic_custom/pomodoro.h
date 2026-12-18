// Pomodoro / Focus: sesje skupienia i przerwy (np. 25/5, 50/10), dzienny cel i statystyki.
// Czas mierzony millis() (działa bez internetu); statystyki dzienne w /custom/pomo.txt.
#pragma once
#include <Arduino.h>
#include "model.h"

namespace Pomodoro {
  void begin();                 // wczytuje statystyki (po zamontowaniu LittleFS)
  void loop();
  void start();                 // start / wznowienie
  void pause();
  void reset();                 // koniec cyklu (statystyki zostają)
  void skip();                  // następna faza (pominięta sesja nie liczy się do celu)
  bool active();                // trwa cykl (także wstrzymany)
  void view(PomoView& v);
  uint32_t changes();           // licznik zmian faz (ekran i panel reagują na zmianę)
  void stateJson(String& out);  // stan + historia 7 dni dla panelu
}
