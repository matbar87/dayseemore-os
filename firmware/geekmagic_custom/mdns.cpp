#include "mdns.h"
#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include <memory>
#include "home.h"
#include "home_proto.h"
#include "settings.h"

namespace {
const uint16_t PORT = 5353;
const size_t MAX_PKT = 1472;
WiFiUDP udp;
uint32_t boundIp = 0;    // adres, z którym otwarto gniazdo (0 = zamknięte)
uint32_t announceMs = 0;
uint8_t announce = 0;    // ile razy jeszcze ogłosić nazwę po połączeniu

IPAddress group() { return IPAddress(224, 0, 0, 251); }

void sendTo(IPAddress ip, uint16_t port, const uint8_t* d, size_t n) {
  if (!n || !boundIp) return;
  if (ip == group() ? udp.beginPacketMulticast(ip, port, WiFi.localIP(), 255) : udp.beginPacket(ip, port)) {
    udp.write(d, n);
    udp.endPacket();
  }
}
}  // namespace

void Mdns::query(const char* service, const char* proto, bool unicast) {
  uint8_t q[64];
  sendTo(group(), PORT, q, HomeProto::dnsQuery(q, sizeof q, service, proto, unicast));
}

void Mdns::loop() {
  const uint32_t ip = WiFi.status() == WL_CONNECTED ? (uint32_t)WiFi.localIP() : 0;
  if (ip != boundIp) {
    udp.stop();
    boundIp = ip && udp.beginMulticast(WiFi.localIP(), group(), PORT) ? ip : 0;
    announce = 2;
    announceMs = millis();
  }
  if (!boundIp) return;
  uint8_t out[160];
  if (announce && millis() - announceMs > 1000) {
    announce--;
    announceMs = millis();
    sendTo(group(), PORT, out, HomeProto::dnsAnswer(nullptr, 0, settings.hostname.c_str(), ip, false, out, sizeof out));
  }
  const int size = udp.parsePacket();
  if (size <= 0) return;
  const size_t cap = size > (int)MAX_PKT ? MAX_PKT : size;
  std::unique_ptr<uint8_t[]> pkt(new (std::nothrow) uint8_t[cap]);
  if (!pkt) return;
  const int n = udp.read(pkt.get(), cap);
  if (n < 12) return;
  if (pkt[2] & 0x80) return Home::onMdns(pkt.get(), n, udp.remoteIP());
  // Pytanie z portu innego niż 5353 zadaje zwykły klient DNS: czeka na odpowiedź wprost do siebie.
  const bool legacy = udp.remotePort() != PORT;
  sendTo(legacy ? udp.remoteIP() : group(), udp.remotePort(), out,
         HomeProto::dnsAnswer(pkt.get(), n, settings.hostname.c_str(), ip, legacy, out, sizeof out));
}
