// Próba całości na PC: home.cpp i mdns.cpp z prawdziwymi gniazdami rozmawiają z emulator.py (127.0.0.x).
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include <WiFiUdp.h>
#include "home.h"
#include "lang.h"
#include "mdns.h"
#include "settings.h"

// ---------------------------------------------------------------- atrapy
Esp ESP;
WiFiClass WiFi;
Fs LittleFS;
String fsHome;
Settings settings;
bool Lang::pl = true;
static const int SPEED = 4;  // zegar firmware biegnie szybciej: test nie czeka na przeterminowania w czasie rzeczywistym
static uint32_t skew = 0;
static uint32_t maxBlock = 0;  // najdłuższe pojedyncze wywołanie Home::loop

static uint32_t realMs() {
  timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return (uint32_t)(t.tv_sec * 1000ULL + t.tv_nsec / 1000000);
}
uint32_t millis() { return realMs() * SPEED + skew; }
void delay(uint32_t ms) { usleep(ms * 1000); }
bool IPAddress::fromString(const char* s) { return inet_pton(AF_INET, s, &v) == 1; }
String IPAddress::toString() const {
  char b[20];
  snprintf(b, sizeof b, "%d.%d.%d.%d", v & 255, v >> 8 & 255, v >> 16 & 255, v >> 24);
  return b;
}
bool writeFile(const char*, const String& s) { fsHome = s; return true; }
void jsonStr(String& out, const char* s) {
  out += '"';
  for (; *s; s++) {
    if (*s == '"' || *s == '\\') out += '\\';
    if ((uint8_t)*s >= 0x20) out += *s;
  }
  out += '"';
}
static sockaddr_in addr(uint32_t ip, uint16_t port) {
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_addr.s_addr = ip;
  a.sin_port = htons(port);
  return a;
}
uint8_t WiFiUDP::begin(uint16_t port) {
  stop();
  fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK, 0);
  const int on = 1;
  const uint32_t lo = htonl(INADDR_LOOPBACK);
  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
  setsockopt(fd, SOL_SOCKET, SO_BROADCAST, &on, sizeof on);
  setsockopt(fd, IPPROTO_IP, IP_MULTICAST_IF, &lo, sizeof lo);
  const sockaddr_in a = addr(INADDR_ANY, port);
  return bind(fd, (const sockaddr*)&a, sizeof a) == 0;
}
uint8_t WiFiUDP::beginMulticast(IPAddress iface, IPAddress group, uint16_t port) {
  if (!begin(port)) return 0;
  ip_mreq m{};
  m.imr_multiaddr.s_addr = group;
  m.imr_interface.s_addr = iface;
  return setsockopt(fd, IPPROTO_IP, IP_ADD_MEMBERSHIP, &m, sizeof m) == 0;
}
void WiFiUDP::stop() {
  if (fd >= 0) close(fd);
  fd = -1;
}
int WiFiUDP::beginPacket(IPAddress ip, uint16_t port) {
  dip = ip, dport = port;
  out.clear();
  return fd >= 0;
}
int WiFiUDP::endPacket() {
  const sockaddr_in a = addr(dip, dport);
  return sendto(fd, out.data(), out.size(), 0, (const sockaddr*)&a, sizeof a) > 0;
}
int WiFiUDP::parsePacket() {
  if (fd < 0) return 0;
  sockaddr_in a{};
  socklen_t l = sizeof a;
  inLen = recvfrom(fd, in, sizeof in, 0, (sockaddr*)&a, &l);
  if (inLen <= 0) return 0;
  rip = a.sin_addr.s_addr, rport = ntohs(a.sin_port);
  return inLen;
}
int WiFiUDP::read(uint8_t* d, size_t n) {
  if ((size_t)inLen < n) n = inLen;
  memcpy(d, in, n);
  return n;
}
int WiFiClient::connect(IPAddress ip, uint16_t port) {
  stop();
  fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
  const sockaddr_in a = addr(ip, port);
  if (::connect(fd, (const sockaddr*)&a, sizeof a) && errno != EINPROGRESS) return stop(), 0;
  pollfd p{fd, POLLOUT, 0};
  int e = 1;
  socklen_t l = sizeof e;
  if (::poll(&p, 1, timeout) == 1) getsockopt(fd, SOL_SOCKET, SO_ERROR, &e, &l);
  if (e) stop();
  return !e;
}
int WiFiClient::available() {
  int n = 0;
  if (fd >= 0) ioctl(fd, FIONREAD, &n);
  return n;
}
int WiFiClient::read(uint8_t* d, size_t n) { return recv(fd, d, n, 0); }
size_t WiFiClient::write(const uint8_t* d, size_t n) { return send(fd, d, n, MSG_NOSIGNAL); }
uint8_t WiFiClient::connected() {
  char c;
  if (fd < 0) return 0;
  const int r = recv(fd, &c, 1, MSG_PEEK);
  return r > 0 || (r < 0 && errno == EAGAIN);
}
void WiFiClient::stop() {
  if (fd >= 0) close(fd);
  fd = -1;
}

// ---------------------------------------------------------------- test
static int fails = 0, checks = 0;
static HomeView view;

static void step() {
  const uint32_t t = realMs();
  Mdns::loop();
  Home::loop();
  maxBlock = max(maxBlock, realMs() - t);
  usleep(300);
}
// Jeden pełny cykl odczytu (ew. poprzedzony szukaniem).
static void cycle() {
  skew += 26000;
  const uint32_t t = millis();
  while (!Home::busy() && millis() - t < 4000) step();
  bool scanned = false;
  for (;;) {
    while (Home::busy()) step();
    for (int i = 0; i < 30 && !Home::busy(); i++) step();  // po szukaniu odczyt rusza od razu
    if (!Home::busy() || scanned) break;
    scanned = true;
  }
  while (Home::busy()) step();
}
static void expect(const char* name, HomeTone tone, const char* value) {
  Home::view(view);
  checks++;
  for (int i = 0; i < view.count; i++) {
    const HomeItem& d = *view.it[i];
    if (strcmp(d.name, name)) continue;
    if (d.tone == tone && !strcmp(d.value, value)) return;
    fails++;
    printf("BŁĄD %s: jest [%d] \"%s\", oczekiwano [%d] \"%s\"\n", name, d.tone, d.value, tone, value);
    return;
  }
  fails++;
  printf("BŁĄD: brak urządzenia %s\n", name);
}
static void check(bool ok, const char* what) {
  checks++;
  if (!ok) fails++, printf("BŁĄD: %s\n", what);
}
static void emu(const char* cmd) {  // polecenie dla emulatora, czeka na potwierdzenie
  WiFiUDP u;
  u.begin(50999);
  u.beginPacket(IPAddress(127, 0, 0, 1), 50998);
  u.write((const uint8_t*)cmd, strlen(cmd));
  u.endPacket();
  for (int i = 0; i < 2000 && !u.parsePacket(); i++) usleep(1000);
}

int main() {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  settings.hostname = "GeekTest";
  skew = 25000 - millis();
  // Gniazdko 35: bez rozgłoszenia, więc wersja protokołu musi zostać dobrana; "obca" i "zly*": błędne klucze.
  fsHome =
      "t\tplug33\t\t30313233343536373839616263646566\tGniazdko 33\n"
      "t\tstrip34\t\t30313233343536373839616263646566\tListwa 34\n"
      "t\tplug35\t127.0.0.13\t30313233343536373839616263646566\tGniazdko 35\n"
      "t\tdev22\t\t30313233343536373839616263646566\tGniazdko 22\n"
      "t\tzly33\t\tffffffffffffffffffffffffffffffff\tZły klucz 33\n"
      "t\tzly34\t\tffffffffffffffffffffffffffffffff\tZły klucz 34\n"
      "t\tbezklucza\t\t\tBez klucza\n"
      "g\tf4911e000001\t\t\tKlima V1\n"
      "g\tf4911e000002\t\t\tKlima V2\n"
      "x\t3001\t\t00112233445566778899aabbccddeeff\tOczyszczacz\n"
      "x\t3002\t\t00112233445566778899aabbccddeeff\tOdkurzacz\n"
      "x\t3003\t\tffffffffffffffffffffffffffffffff\tZły token\n"
      "c\tcast0001\t\t\tNest Hub\n"
      "s\t000E58000001\t\t\tSymfonisk\n"
      "t\tnieobecne\t127.0.0.99\t30313233343536373839616263646566\tNieobecne\n";
  Home::begin();
  check(Home::configured(), "lista wczytana");
  cycle();
  cycle();
  cycle();
  expect("Gniazdko 33", HT_ON, "wł. · 46 W");
  expect("Listwa 34", HT_ON, "1 z 2");
  expect("Gniazdko 35", HT_ON, "wł. · 12 W");
  expect("Gniazdko 22", HT_OFF, "wył.");
  expect("Zły klucz 33", HT_WARN, "zły klucz?");
  expect("Zły klucz 34", HT_WARN, "zły klucz?");
  expect("Bez klucza", HT_WARN, "brak klucza");
  expect("Klima V1", HT_ON, "chłodzi 24°");
  expect("Klima V2", HT_OFF, "wył. · 26°");
  expect("Oczyszczacz", HT_ON, "PM2.5: 12");
  expect("Odkurzacz", HT_OFF, "w bazie 100%");
  expect("Zły token", HT_WARN, "zły klucz?");
  expect("Nest Hub", HT_ON, "YouTube – zażółć");
  expect("Symfonisk", HT_ON, "Rock & Roll");
  expect("Nieobecne", HT_OFFLINE, "offline");
  check(maxBlock < 700, "pojedyncze wywołanie pętli poniżej 700 ms");
  printf("najdłuższe wywołanie pętli: %u ms\n", maxBlock);

  // Zmiany stanu; klimatyzacja po ponownym sparowaniu ma nowy klucz; Chromecast sam rozgłasza zmianę.
  emu("change");
  cycle();
  cycle();
  cycle();
  expect("Gniazdko 33", HT_OFF, "wył.");
  expect("Klima V1", HT_ON, "grzeje 21°");
  expect("Oczyszczacz", HT_OFF, "wył.");
  expect("Odkurzacz", HT_ON, "sprząta 80%");
  expect("Symfonisk", HT_OFF, "pauza");
  expect("Nest Hub", HT_OFF, "bezczynny");
  emu("off");
  for (int i = 0; i < 4; i++) cycle();
  expect("Gniazdko 33", HT_OFFLINE, "offline");
  expect("Klima V1", HT_OFFLINE, "offline");
  expect("Odkurzacz", HT_OFFLINE, "offline");
  expect("Nest Hub", HT_OFFLINE, "offline");
  expect("Symfonisk", HT_OFFLINE, "offline");
  emu("on");
  for (int i = 0; i < 5; i++) cycle();
  expect("Gniazdko 33", HT_OFF, "wył.");
  expect("Klima V1", HT_ON, "grzeje 21°");
  expect("Symfonisk", HT_OFF, "pauza");

  // Zapis z panelu: "-" zachowuje klucz, brak pola go usuwa; klucze nie wychodzą przez API.
  Home::save("t\tplug33\t127.0.0.11\t-\tNowa \"nazwa\"\nt\tstrip34\t\t\tBez\nzzz\nq\tx\n");
  check(!strcmp(fsHome.c_str(), "t\tplug33\t127.0.0.11\t30313233343536373839616263646566\tNowa \"nazwa\"\nt\tstrip34\t\t\tBez\n"), "zapis listy");
  Home::scan();
  cycle();
  String j;
  Home::toJson(j);
  check(!strstr(j.c_str(), "3031323334"), "klucza nie ma w JSON");
  FILE* f = fopen("e2e.json", "w");
  fputs(j.c_str(), f);
  fclose(f);
  WiFi.up = false;
  for (int i = 0; i < 10; i++) step();
  check(!Home::busy(), "bez Wi-Fi brak odczytu");
  printf("home.cpp + mdns.cpp: %d sprawdzeń, %d błędów\n", checks, fails);
  return fails ? 1 : 0;
}
