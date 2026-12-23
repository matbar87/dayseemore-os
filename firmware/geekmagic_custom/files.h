// Małe pliki tekstowe w /custom.
#pragma once
#include <Arduino.h>

namespace Files {
  String read(const char* path);  // brak pliku = pusty napis
  // Zapis atomowy: najpierw plik tymczasowy (sprawdzamy, czy zapisał się w całości), potem zamiana nazwy (LittleFS
  // podmienia plik atomowo). Brak miejsca albo zanik zasilania w trakcie zostawia poprzednią, kompletną wersję.
  // Pusta treść usuwa plik.
  bool write(const char* path, const String& content);
}
