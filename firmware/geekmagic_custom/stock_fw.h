// Kopia oryginalnego firmware GeekMagic przechowywana w LittleFS (/custom/stock.gz),
// żeby powrót do oryginału był możliwy jednym kliknięciem w panelu.
//
// Bezpieczeństwo:
//  * kopię wgrywa użytkownik przez stronę /update - przeglądarka rozpoznaje oryginał, sprawdza nagłówek
//    i to, że plik .gz rozpakowuje się do tego samego obrazu; urządzenie zapisuje plik tylko wtedy,
//    gdy zgadza się rozmiar i CRC32 podane przez przeglądarkę,
//  * przed przywróceniem plik jest czytany w całości i porównywany z zapisanym CRC32; ten sam przebieg
//    liczy MD5, które Updater sprawdza po zapisie - inny obraz nie zostanie zlecony bootloaderowi,
//  * do chwili Update.end() bieżący firmware nie jest ruszany.
#pragma once
#include <ESP8266WebServer.h>

namespace StockFw {
  // GET /api/stockfw, POST /api/stockfw (upload), POST /api/stockfw/restore, POST /api/stockfw/delete
  void setup(ESP8266WebServer& server, void (*beforeFlash)());
}
