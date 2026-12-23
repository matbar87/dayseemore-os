// Menedżer ekranów: wybór i rotacja ekranów, częściowe odświeżanie, alarm, jasność/tryb nocny.
#pragma once
#include <Arduino.h>
#include "canvas.h"
#include "settings.h"

namespace Ui {
  void begin();
  void loop();
  void show(int screen);            // przełącz teraz (z panelu); rotacja liczy czas od nowa
  int current();
  bool night();                     // trwa pora nocna (tryb nocny włączony)
  void redraw();                    // pełne przerysowanie (np. zmiana motywu, miasta)
  void previewBrightness(int pct);  // podgląd suwaka jasności z panelu (na 10 s)
  int targetBrightness();           // jasność wynikająca z ustawień i trybu nocnego
  void rescue();                    // tryb ratunkowy: tylko kod QR do sieci urządzenia albo do panelu
  void message(const char* title, const char* line1, const char* line2);
  // Rysuje pełny bieżący widok na podanym canvasie (zrzut ekranu dla panelu).
  void render(Canvas& c);
  // Plansza testu kolorów na `seconds` s (porównanie ekranu z podglądem w panelu).
  void colorTest(int seconds);
}
