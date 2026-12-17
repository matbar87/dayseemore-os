// Ochrona przed pętlą restartów: decyduje, czy uruchomić tryb ratunkowy (tylko WiFi + strona OTA).
#pragma once
#include <Arduino.h>

namespace SafeBoot {
  // Operacje "ryzykowne" (mogą skończyć się awarią, np. brak pamięci przy TLS). Jeśli urządzenie
  // zrestartuje się w trakcie takiej operacji, po starcie crashedIn() zwróci jej numer.
  enum Risk : uint32_t { RISK_NONE = 0, RISK_TLS = 1 };

  // Wywołać na samym początku setup(), PRZED inicjalizacją czegokolwiek "ryzykownego".
  // Zwraca true, jeśli należy wejść w tryb ratunkowy.
  bool begin();
  // Głęboki tryb ratunkowy: awarie powtarzają się nawet w trybie ratunkowym, więc nie montujemy
  // LittleFS i nie wczytujemy ustawień (start na wartościach domyślnych: Wi-Fi z SDK + AP + /update).
  bool deepRescue();
  // Tryb ratunkowy wywołany fizycznie (szybkie cykle zasilania): przez 10 minut od startu hasło
  // administratora nie jest wymagane - ratunek, gdy hasło zostało zapomniane.
  bool noPassword();
  // Hasło panelu trzymane w pamięci RTC (przetrwa restarty po awariach, nie odłączenie zasilania):
  // w głębokim trybie ratunkowym ustawienia nie są wczytywane, a hasło nadal obowiązuje.
  void rememberAdmin(const String& pass);
  String rememberedAdmin();
  // Wywoływać w loop(): po STABLE_UPTIME_MS uznaje start za udany i zeruje liczniki.
  void loop();
  // Zażądaj trybu ratunkowego przy następnym starcie (np. z panelu WWW) i zrestartuj.
  void rebootIntoRescue();
  const char* reason();

  void markRisky(Risk r);
  void clearRisky();
  // Ryzykowna operacja, w trakcie której nastąpiła awaria przed tym startem (RISK_NONE = brak).
  Risk crashedIn();
  // Liczba awarii z rzędu w ryzykownych operacjach (przetrwa restarty; zeruje riskSucceeded()).
  uint32_t riskCrashes();
  void riskSucceeded();
  // Krótki opis przyczyny awarii z crashedIn() (np. "wyjątek 28", "watchdog programowy").
  void crashText(char* buf, size_t n);
}
