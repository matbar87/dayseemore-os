// Ekran pogody 240x240: zegar, data/IP, bieżąca pogoda, 6 kafelków ze szczegółami.
#pragma once
#include "canvas.h"
#include "model.h"

namespace Screen {
  // Pełne przerysowanie (start, zmiana motywu).
  void drawAll(Canvas& c, const ScreenState& s, const Theme& t);
  // Częściowe odświeżenia (bez migotania - nadpisywanie z tłem):
  void drawClock(Canvas& c, const ScreenState& s, const Theme& t);     // co minutę
  void drawInfoLine(Canvas& c, const ScreenState& s, const Theme& t);  // data <-> IP
  void drawWeather(Canvas& c, const ScreenState& s, const Theme& t);   // po aktualizacji pogody
  void drawAirTile(Canvas& c, const ScreenState& s, const Theme& t);   // powietrze <-> UV

  // Minutnik / stoper: full=true rysuje cały ekran, false tylko zmieniające się pola (co sekundę).
  void drawTimer(Canvas& c, const ScreenState& s, const TimerView& v, const Theme& t, bool full);
  void drawStopwatch(Canvas& c, const ScreenState& s, const StopwatchView& v, const Theme& t, bool full);
  // Kalendarz: wydarzenie nr page (modulo liczba aktualnych) w karcie + kolejne na liście. now = epoch (s).
  void drawCalendar(Canvas& c, const ScreenState& s, const CalendarData& cal, long long now, const Theme& t,
                    bool full, int page = 0);
  // Prognoza na jutro i pojutrze (z danych pogody). full=false: tylko zegar w nagłówku.
  void drawForecast(Canvas& c, const ScreenState& s, const Theme& t, bool full);
  // Alarm minutnika: cały ekran naprzemiennie w kolorze ostrzegawczym (phase) i tle.
  void drawAlarm(Canvas& c, const TimerView& v, const Theme& t, bool phase);
  // Plansza testu kolorów (porównanie ekranu z podglądem w panelu).
  void drawColorTest(Canvas& c);

  // Wspólne z panelem / API:
  const char* weatherDescription(int code);   // opis po polsku
  const char* aqiCategory(int aqi);           // "bardzo dobra" ... "bardzo zła"
  uint32_t aqiColor(int aqi);
  const char* windDirection(int deg);         // "Pd-Zach" itd. (skąd wieje)
}
