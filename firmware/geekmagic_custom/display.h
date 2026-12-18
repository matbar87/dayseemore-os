// Niskopoziomowa obsługa wyświetlacza ST7789 (TFT_eSPI) i podświetlenia.
#pragma once
#include <Arduino.h>
#include "canvas_tft.h"
#include "model.h"

namespace Display {
  void begin();
  void setBrightness(int percent);   // 0..100 (podświetlenie PWM, aktywne stanem niskim)
  int brightness();
  TftCanvas& canvas();
  // Zamiana kanałów czerwony <-> niebieski (gdy kolory na ekranie nie zgadzają się z podglądem).
  void setGamma(int mode);  // krzywa gamma matrycy 0-3 (patrz display.cpp)
  // Prosty komunikat na środku ekranu (start, aktualizacja firmware).
  void splash(const char* status, const Theme& t);
  void message(const char* title, const char* line1, const char* line2, const Theme& t);
}
