// Atrapa: stan sieci ustawia test (połączenie, punkt dostępowy, liczba telefonów w nim).
#pragma once
#include <Arduino.h>
enum { WL_CONNECTED = 3, WIFI_AP = 2 };
struct FakeWiFi {
  struct Ip { const char* s; String toString() const { return s; } };
  bool connected = true, ap = false;
  int phones = 0;
  int status() const { return connected ? WL_CONNECTED : 0; }
  int getMode() const { return ap ? WIFI_AP | 1 : 1; }
  int softAPgetStationNum() const { return phones; }
  Ip localIP() const { return {"192.168.1.23"}; }
  Ip softAPIP() const { return {"192.168.4.1"}; }
};
inline FakeWiFi WiFi;
