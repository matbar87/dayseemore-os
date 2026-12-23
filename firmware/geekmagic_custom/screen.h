// Wszystkie ekrany 240x240. Wspólny styl i zasady układu: screen_common.h.
#pragma once
#include "canvas.h"
#include "model.h"

namespace Screen {
  // Wygląd wybrany w panelu; ustawia go ui.cpp przed rysowaniem.
  struct Style {
    bool field = false;  // kierunek: false = "Obwód" (pierścień przy krawędzi), true = "Pole" (płaszczyzna koloru)
    bool wxAll = false;  // ekran pogody: false = duży zegar i trzy strony danych, true = wszystko naraz
    // Widoczne wiersze obrazu [top, bottom): wiersz top trafia na górną krawędź matrycy, a pod bottom jest obudowa.
    int top, bottom;
    // hidden: ile dolnych linii matrycy zasłania obudowa. Pierścień i poziom pola zajmują całą widoczną część,
    // a treść (stałe współrzędne, wiersze ok. 26-225) zostaje na jej środku.
    void window(int hidden);
    Style() { window(8); }
    bool snapshot = false;  // rysowanie podglądu dla panelu, nie na wyświetlaczu
  };
  extern Style style;

  // Pogoda: pełne przerysowanie (start, zmiana motywu, nowe dane) i odświeżenia częściowe bez migotania.
  void drawAll(Canvas& c, const ScreenState& s, const Theme& t);
  void drawClock(Canvas& c, const ScreenState& s, const Theme& t);     // co minutę: zegar i pora dnia na obwodzie
  void drawInfoLine(Canvas& c, const ScreenState& s, const Theme& t);  // data <-> IP
  void drawPage(Canvas& c, const ScreenState& s, const Theme& t);      // następna strona danych (ScreenState::page)

  // Minutnik / stoper: full=true rysuje cały ekran, false tylko zmieniające się pola (co sekundę).
  void drawTimer(Canvas& c, const ScreenState& s, const TimerView& v, const Theme& t, bool full);
  void drawStopwatch(Canvas& c, const ScreenState& s, const StopwatchView& v, const Theme& t, bool full);
  // Rodzaj układu licznika dla czasu sec: po jego zmianie trzeba narysować cały ekran (full=true).
  int counterShape(long sec);
  // Kalendarz: wydarzenie nr page (modulo liczba aktualnych) w karcie + kolejne na liście. now = epoch (s).
  void drawCalendar(Canvas& c, const ScreenState& s, const CalendarData& cal, long long now, const Theme& t,
                    bool full, int page = 0);
  // Prognoza na jutro i pojutrze (z danych pogody). full=false: tylko zegar w nagłówku.
  void drawForecast(Canvas& c, const ScreenState& s, const Theme& t, bool full);
  // Następne wydarzenie z kalendarza: odliczanie do początku (albo do końca trwającego).
  // full=false: bez czyszczenia tła (co sekundę).
  void drawNextEvent(Canvas& c, const ScreenState& s, const CalendarData& cal, long long now, const Theme& t, bool full);
  // Indeks wydarzenia dla drawNextEvent (najbliższe z godziną, inaczej trwające), -1 = brak.
  int nextEvent(const CalendarData& cal, long long now);
  // Pomodoro: faza, czas, cel dzienny i czas skupienia dziś.
  void drawPomodoro(Canvas& c, const ScreenState& s, const PomoView& v, const Theme& t, bool full);
  // Gmail: liczba nieprzeczytanych i do 3 ostatnich wiadomości. configured: skrypt Google połączony.
  // Ekrany informacyjne: full=false rysuje tylko nagłówek z zegarem (co minutę).
  void drawMail(Canvas& c, const ScreenState& s, const MailData& m, bool configured, const Theme& t, bool full);
  // Szczegółowa jakość powietrza: indeks, PM2.5/PM10/NO2/O3, AQI na 12 godzin, porada o wietrzeniu.
  void drawAir(Canvas& c, const ScreenState& s, const Theme& t, bool full);
  // Kursy NBP: do 4 wierszy (kod, wykres 30 notowań, kurs, zmiana dzienna).
  void drawFx(Canvas& c, const ScreenState& s, const FxData& fx, const Theme& t, bool full);
  // Google Tasks: liczniki (dziś / zaległe / otwarte), lista zadań, najbliższy termin.
  void drawTasks(Canvas& c, const ScreenState& s, const TasksData& d, bool configured, long long now, const Theme& t,
                 bool full);
  // Smart Reminder: karta oczekującego (albo najbliższego) i kolejne przypomnienia.
  void drawReminders(Canvas& c, const ScreenState& s, const ReminderView& v, long long now, const Theme& t, bool full);
  // Dzień roku: numer dnia, postęp roku, dni do końca, tydzień ISO.
  void drawDayOfYear(Canvas& c, const ScreenState& s, const Theme& t, bool full);
  // Status internetu: stan, ping (router, 1.1.1.1), straty, sygnał, historia.
  void drawNet(Canvas& c, const ScreenState& s, const NetData& d, const Theme& t, bool full);
  // Własna karta (nullptr = brak kart); full=false: tylko nagłówek z zegarem.
  void drawCard(Canvas& c, const ScreenState& s, const CardData* d, const Theme& t, bool full);
  // Powiadomienie; full=false: zegar, wiek i czas do zniknięcia.
  void drawNotice(Canvas& c, const ScreenState& s, const NoticeView& v, const Theme& t, bool full);
  // Opady na 2 godziny: kiedy zacznie i przestanie, słupki co 15 minut.
  void drawRain(Canvas& c, const ScreenState& s, const RainView& v, const Theme& t, bool full);
  // Zegar nocny: duże ciemnoczerwone cyfry i temperatura na zewnątrz.
  void drawNight(Canvas& c, const ScreenState& s);
  // Kod QR (code) z nagłówkiem i podpisem: dołączenie do sieci urządzenia albo adres panelu.
  void drawQr(Canvas& c, const char* title, const char* code, const char* label, const Theme& t);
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
