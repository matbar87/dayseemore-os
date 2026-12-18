// Kursy walut NBP (tabela A, kurs średni) i cena złota z ostatnich 30 notowań.
// Kody z ustawienia fx_codes, np. "EUR,USD,CHF,GOLD". Pobieranie co godzinę (NBP publikuje raz dziennie).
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
