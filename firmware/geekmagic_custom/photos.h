// Zdjęcia i GIF-y oryginalnego firmware: lista i usuwanie wybranych, gdy brakuje miejsca na poprzednią wersję.
#pragma once
#include <ESP8266WebServer.h>

namespace Photos {
  void setup(ESP8266WebServer& server);  // GET /api/photos, POST /api/photos (n=ścieżka: usuń)
}
