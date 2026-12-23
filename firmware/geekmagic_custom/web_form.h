// Bezpieczne czytanie formularzy multipart/form-data (POST z plikiem albo polami).
//
// ESP8266WebServer z rdzenia 3.1.2 ma w _parseForm() błędy, które obcy klient wywołuje jednym zapytaniem,
// zanim sprawdzimy hasło: czytanie i pisanie poza tablicą pól, tablicę na stosie o rozmiarze z nagłówka
// i pętlę bez końca przy urwanym połączeniu. Zamiast łatać SDK podstawiamy własną wersję tej jednej
// funkcji (specjalizacja szablonu). Nagłówek musi być dołączony tam, gdzie wołane jest handleClient().
#pragma once
#include <ESP8266WebServer.h>

namespace esp8266webserver {
template <>
bool ESP8266WebServerTemplate<WiFiServer>::_parseForm(WiFiClient& client, const String& boundary, uint32_t len);
}
