// Kursy walut NBP (tabela A, kurs średni) i cena złota z ostatnich 30 notowań.
// Kody z ustawienia fx_codes, np. "EUR,GBP,USD,GOLD" (kursy w złotych). Pobieranie po starcie oraz
// w dni robocze o 12:20 i 13:20 (NBP publikuje raz dziennie ok. 12:00).
#pragma once
#include <Arduino.h>
#include "model.h"

namespace Fx {
  bool configured();             // podano przynajmniej jeden kod
  void loop();
  void refreshNow();
  const FxData& data();
  bool consumeChanged();
  void toJson(String& out);      // dla panelu
}
