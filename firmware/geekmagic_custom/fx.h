// Kursy walut NBP (tabela A, kurs średni) i cena złota z ostatnich 30 notowań.
// Kody z ustawienia fx_codes, np. "EUR,GBP,USD,GOLD" (kursy w złotych). Pobieranie przez api.frankfurter.dev po starcie
// oraz w dni robocze od 12:20 co godzinę, aż pojawi się dzisiejszy kurs (NBP publikuje raz dziennie ok. 12:00).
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
