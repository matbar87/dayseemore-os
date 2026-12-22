// Opady na najbliższe 2 godziny: prognoza Open-Meteo co 15 minut dla miejsca z ustawień pogody.
#pragma once
#include <Arduino.h>
#include "model.h"

namespace Rain {
  void loop();                     // pobiera co 15 min, gdy ekran bierze udział w rotacji albo jest wyświetlany
  void refreshNow();               // np. po zmianie miejsca
  bool expected();                 // pada albo zacznie w ciągu 2 h
  void view(RainView& v);
  const String& lastError();
  void toJson(String& out);        // dla panelu
}
