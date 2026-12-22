#pragma once
#include <Arduino.h>
enum { WL_CONNECTED = 3 };
struct WiFiClass {
  bool up = true;
  int status() { return up ? WL_CONNECTED : 0; }
  IPAddress localIP() { return IPAddress(127, 0, 0, 1); }
  IPAddress subnetMask() { return IPAddress(255, 0, 0, 0); }
};
extern WiFiClass WiFi;
struct WiFiClient {
  int fd = -1;
  uint32_t timeout = 5000;
  ~WiFiClient() { stop(); }
  void setTimeout(uint32_t t) { timeout = t; }
  void setNoDelay(bool) {}
  int connect(IPAddress ip, uint16_t port);
  int available();
  int read(uint8_t* d, size_t n);
  size_t write(const uint8_t* d, size_t n);
  uint8_t connected();
  void stop();
};
