// Pogoda i jakość powietrza z Open-Meteo (bez klucza API, zwykły HTTP jak w oryginalnym firmware).
#pragma once
#include <Arduino.h>
#include "model.h"

namespace Weather {
  void loop();                     // pobiera, gdy minął interwał (tylko z połączonym Wi-Fi)
  void refreshNow(bool newLocation); // newLocation: nie pokazuj danych poprzedniego miejsca
  const WeatherData& data();
  const String& lastError();       // pusty = OK
  uint32_t updatedAgoSec();        // ile sekund temu ostatnia udana aktualizacja (UINT32_MAX = nigdy)
  bool consumeChanged();           // true raz po każdej zmianie danych/błędu (dla ekranu)
  void toJson(String& out);        // dla panelu (podgląd i status)
}
