// Świat wokół prawdziwego modules.cpp na PC: zegar, pliki, ustawienia i odpowiedzi serwisów podaje test.
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include <map>
#include <string>

struct World {
  long long now = 0;                          // czas unix
  uint32_t ms = 1000;
  std::map<std::string, std::string> files;
  std::map<std::string, std::string> net;     // początek adresu -> odpowiedź; brak = błąd połączenia
  std::string lastUrl;                        // ostatnio pobierany adres
  std::string status = "HTTP 404";            // błąd dla adresów spoza net
  int fetched = 0, googleRefresh = 0;
  int crashes = 0;                            // awarie TLS przed tym startem
};
extern World world;
