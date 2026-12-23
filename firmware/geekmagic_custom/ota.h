// Bezpieczna aktualizacja firmware przez WWW (kompatybilna z /update ze stocku) + kopie zapasowe flash.
#pragma once
#include <ESP8266WebServer.h>

namespace Ota {
  // Rejestruje: GET/POST /update, GET /api/info, GET /backup/flash.bin, GET /backup/fs.bin
  // beforeFlash: komunikat na ekranie, gdy zaczyna się zapis nowej wersji
  void setup(ESP8266WebServer& server, void (*beforeFlash)());
  void sendPage();  // strona aktualizacji (także pod "/", gdy brak panelu); wywołujący sprawdza hasło
  void loop();  // restart po udanej aktualizacji
  bool inProgress();
  void restartSoon();  // restart za ~1,5 s (po wysłaniu odpowiedzi)
  // Wolne miejsce na obraz w trybie OTA (bajty): stary i nowy firmware muszą się zmieścić razem w 1 MB.
  uint32_t freeOtaSpace();
  uint32_t maxFile();  // największy przyjmowany plik (ze stałym bootloaderem więcej: także w LittleFS)
}
