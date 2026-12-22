// Panel WWW w pamięci plików (/custom/panel.gz) zamiast w obrazie firmware: 33 KB w obrazie liczyło się
// podwójnie (działający firmware + nowy obok niego), więc blokowało bezpośrednią aktualizację.
//
// Firmware zna rozmiar i sumę MD5 pasującego panelu (web_panel.h) i podaje wyłącznie taki plik. Gdy go nie ma
// (pierwsze uruchomienie, nowa wersja), pod adresem "/" jest strona z obrazu firmware (web/update.html):
// przeglądarka pobiera panel z GitHuba i zapisuje go na urządzeniu; można też wskazać plik ręcznie.
#pragma once
#include <ESP8266WebServer.h>

namespace PanelFile {
  void setup(ESP8266WebServer& server);  // POST /api/panel (upload)
  bool ok();                             // plik jest i pasuje do tego firmware (sprawdzane raz)
  void send(ESP8266WebServer& server);
}
