// Atrapa: urządzenie jest połączone z siecią, chyba że test powie inaczej.
#pragma once
enum { WL_CONNECTED = 3 };
struct FakeWiFi {
  bool connected = true;
  int status() const { return connected ? WL_CONNECTED : 0; }
};
inline FakeWiFi WiFi;
