// Stały bootloader i poprzednia wersja firmware.
//
// Bootloader (bootloader/boot.c) wgrywa użytkownik osobnym przyciskiem w panelu. Od tej chwili:
//  * nowa wersja trafia jako plik do LittleFS, a instalacja przerwana zanikiem zasilania zaczyna się od nowa,
//  * plik zainstalowanej wersji zostaje i przy następnej aktualizacji jest poprzednią: wraca sama, gdy nowa nie
//    potwierdzi, że działa, albo na żądanie z panelu.
// Bez tego bootloadera wszystko idzie dotychczasową drogą przez Updater.
#pragma once
#include <ESP8266WebServer.h>

namespace Boot {
  void begin();                         // stan bootloadera i ostatniego zadania; wywołać po zamontowaniu LittleFS
  void setup(ESP8266WebServer& server);
  void loop();                          // potwierdza, że ta wersja działa, i sprząta pliki po instalacji
  void giveUp();                        // ta wersja nie działa: restart do poprzedniej (o ile jest)

  uint32_t room();                      // największy plik .gz, jaki przyjmie bootloader z LittleFS (0: tylko Updater)
  File newFile(uint32_t size);          // plik na nową wersję
  void dropNew();                       // porzuca ten plik (nieudane przesyłanie)
  // Zleca bootloaderowi wgranie pliku; potem trzeba zrestartować. trial: wersja sama potwierdza, że działa,
  // a obecna zostaje jako poprzednia. Zwraca opis błędu (we flash) albo nullptr.
  PGM_P start(bool trial, const char* file = nullptr);
  void info(String& json);              // pola do /api/info
  uint32_t gzipCrc(uint32_t crc, const uint8_t* d, size_t n);  // suma jak w stopce .gz; na początek 0
}
