#include "mdns.h"
#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include "mdns_proto.h"
#include "settings.h"

namespace {
const uint16_t PORT = 5353;
WiFiUDP udp;
uint32_t boundIp = 0;    // adres, z którym otwarto gniazdo (0 = zamknięte)
uint32_t announceMs = 0;
uint8_t announce = 0;    // ile razy jeszcze ogłosić nazwę po połączeniu

IPAddress group() { return IPAddress(224, 0, 0, 251); }

void sendTo(IPAddress ip, uint16_t port, const uint8_t* d, size_t n) {
  if (!n) return;
  if (ip == group() ? udp.beginPacketMulticast(ip, port, WiFi.localIP(), 255) : udp.beginPacket(ip, port)) {
    udp.write(d, n);
    udp.endPacket();
  }
}
}  // namespace

void Mdns::restart() { boundIp = 0; }

void Mdns::loop() {
  const uint32_t ip = WiFi.status() == WL_CONNECTED ? (uint32_t)WiFi.localIP() : 0;
  if (ip != boundIp) {
    udp.stop();
    boundIp = ip && udp.beginMulticast(WiFi.localIP(), group(), PORT) ? ip : 0;
    announce = 2;
    announceMs = millis();
  }
  if (!boundIp) return;
  uint8_t out[176];
  if (announce && millis() - announceMs > 1000) {
    announce--;
    announceMs = millis();
    sendTo(group(), PORT, out, MdnsProto::answer(nullptr, 0, settings.hostname.c_str(), ip, false, out, sizeof out));
  }
  if (udp.parsePacket() <= 0) return;
  // Pytanie o naszą nazwę mieści się w kilkudziesięciu bajtach; dłuższe pakiety to listy usług innych urządzeń.
  uint8_t q[256];
  const int n = udp.read(q, sizeof q);
  if (n < 12 || q[2] & 0x80) return;  // cudze odpowiedzi pomijamy
  // Pytanie z portu innego niż 5353 zadaje zwykły klient DNS: czeka na odpowiedź wprost do siebie.
  const bool legacy = udp.remotePort() != PORT;
  sendTo(legacy ? udp.remoteIP() : group(), udp.remotePort(), out,
         MdnsProto::answer(q, n, settings.hostname.c_str(), ip, legacy, out, sizeof out));
}
