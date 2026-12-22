// Ekran "Dom": stan urządzeń z sieci lokalnej (gniazdka Tuya, klimatyzacja Gree/Sinclair, Xiaomi, Chromecast,
// Sonos) - tylko odczyt, bez chmury i bez Home Assistant. Pakiety: home_proto.h.
// Lista urządzeń i klucze: /custom/home.txt (wiersz: rodzaj, id, IP, klucz szesnastkowo, nazwa; tabulatory).
#pragma once
#include <Arduino.h>
#include "model.h"

namespace Home {
  void begin();                 // wczytuje listę urządzeń
  void loop();
  bool configured();            // jest co najmniej jedno urządzenie
  bool busy();                  // trwa odczyt: nie zaczynaj teraz pobierania przez HTTPS (pamięć)
  void view(HomeView& v);
  bool consumeChanged();
  void onMdns(const uint8_t* pkt, size_t n, uint32_t ip);  // odpowiedź mDNS (mdns.cpp): Chromecasty, Xiaomi
  void scan();                  // szukanie urządzeń w sieci (wynik w toJson: "found")
  bool save(const String& list);  // wiersze jak w pliku; klucz "-" = bez zmian
  void toJson(String& out);     // bez kluczy
}
