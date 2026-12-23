// Moduły ze Store: karty na własnych ekranach (SCR_MOD0…). Definicję modułu pisze panel (docs/MODULES.md):
//   gotowe dane  {"id", "every", "url"}: plik z osią czasu kart, {"until", "card": {…}, "at": [[czas, {zmiany}|null], …]};
//   przepis      {"id", "every", "url", "p", "let", "if", "card"}: urządzenie samo liczy kartę z odpowiedzi serwisu;
//   karta Google {"id", "every", "g": "id~ustawienia"}: karta z tego samego skryptu co kalendarz.
// Definicje leżą w /custom/mod0.txt … mod7.txt; same karty są tylko w RAM.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "model.h"

namespace Modules {
  void begin();
  void loop();
  // Zapisuje definicję (pusta = usuwa moduł) i od razu ją uruchamia. Zwraca nullptr albo opis błędu.
  const char* save(int slot, const String& def);
  void refreshNow(int slot);
  bool visible(int slot);              // moduł ma teraz co pokazać
  const CardData* card(int slot);      // także ukryta karta (z opisem, dlaczego); nullptr = wolne miejsce
  uint32_t changes();
  void toJson(String& out);            // definicje i stan, dla panelu
  // Karty Google: co ile minut pytać skrypt (0 = nie ma takich modułów), dopisek do zapytania i odpowiedź.
  int googleMinutes();
  void googleQuery(String& query);
  void fromGoogle(JsonVariantConst list, const char* error);
}
