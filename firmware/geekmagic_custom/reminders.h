// Smart Reminder: przypomnienia z terminem i cyklicznością (np. leki codziennie o 8:00,
// podlewanie co 3 dni). Gdy termin wypada, ekran przypomnienia przejmuje wyświetlacz; przypomnienie
// czeka na potwierdzenie ("zrobione") w panelu/aplikacji, najdłużej 24 h.
// Potwierdzenia zapisywane w /custom/rem.txt (przetrwają restart).
#pragma once
#include <Arduino.h>
#include "model.h"

namespace Reminders {
  void begin();
  void loop();
  void done(int idx);            // potwierdź (-1 = wszystkie oczekujące)
  int pending();                 // liczba oczekujących
  bool upcoming(long secs);      // jakieś przypomnienie w ciągu secs sekund (lub oczekujące)
  void view(ReminderView& v);
  uint32_t changes();            // licznik nowych przypomnień (ekran i panel reagują na zmianę)
  void stateJson(String& out);
}
