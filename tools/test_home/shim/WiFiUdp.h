#pragma once
#include <Arduino.h>
struct WiFiUDP {
  int fd = -1;
  uint8_t in[2048];
  int inLen = 0;
  uint32_t rip = 0, dip = 0;
  uint16_t rport = 0, dport = 0;
  std::string out;
  WiFiUDP() {}
  WiFiUDP(const WiFiUDP&) = delete;
  ~WiFiUDP() { stop(); }
  uint8_t begin(uint16_t port);
  uint8_t beginMulticast(IPAddress iface, IPAddress group, uint16_t port);
  void stop();
  int beginPacket(IPAddress ip, uint16_t port);
  int beginPacketMulticast(IPAddress ip, uint16_t port, IPAddress, int) { return beginPacket(ip, port); }
  size_t write(const uint8_t* d, size_t n) { out.append((const char*)d, n); return n; }
  int endPacket();
  int parsePacket();
  int read(uint8_t* d, size_t n);
  IPAddress remoteIP() { return rip; }
  uint16_t remotePort() { return rport; }
};
