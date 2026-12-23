// Połączenia HTTPS urządzenia na PC: prawdziwe http_json.cpp, tls_gcm.cpp, klient HTTPS z rdzenia i BearSSL.
//   test ghash                     mnożenie z tls_gcm.cpp i z biblioteki dają to samo
//   test get <adres> <oczekiwane>  "ok" albo początek opisu błędu; dane mają być JSON-em
// Gdy jest HTTPS_PROXY, połączenia (oprócz 127.0.0.1) idą przez CONNECT.
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#include <random>
#include <string>
#include "http_json.h"
#include "lang.h"
#include "safe_boot.h"

bool Lang::pl = true;
void SafeBoot::markRisky(Risk) {}
void SafeBoot::clearRisky() {}
void SafeBoot::riskSucceeded() {}

// Atrapy rdzenia; pamięci tyle, żeby zmieściła się też druga próba z buforem 16 KB.
const char* host_interface = nullptr;
int mock_port_shifter = 0;
uint32_t EspClass::getFreeHeap() { return 45000; }
uint32_t EspClass::getMaxFreeBlockSize() { return 30000; }

static std::string host;

extern "C" hostent* test_gethostbyname(const char* name) {
  host = name;
  return gethostbyname(getenv("HTTPS_PROXY") ? "127.0.0.1" : name);
}

extern "C" int test_connect(int sock, const sockaddr* to, socklen_t n) {
  const char* proxy = getenv("HTTPS_PROXY");
  if (!proxy || host.empty() || host == "127.0.0.1") return connect(sock, to, n);
  std::string p = proxy;
  if (p.find("://") != std::string::npos) p = p.substr(p.find("://") + 3);
  while (!p.empty() && p.back() == '/') p.pop_back();
  const size_t colon = p.rfind(':');
  const hostent* h = gethostbyname(p.substr(0, colon).c_str());
  sockaddr_in a = *reinterpret_cast<const sockaddr_in*>(to);
  const std::string ask = "CONNECT " + host + ":" + std::to_string(ntohs(a.sin_port)) + " HTTP/1.1\r\nHost: " + host + "\r\n\r\n";
  if (!h) return -1;
  a.sin_port = htons(atoi(p.c_str() + colon + 1));
  memcpy(&a.sin_addr, h->h_addr, 4);
  if (connect(sock, reinterpret_cast<sockaddr*>(&a), sizeof a) || write(sock, ask.data(), ask.size()) < 0) return -1;
  std::string got;
  for (char c; got.find("\r\n\r\n") == std::string::npos; got += c)
    if (read(sock, &c, 1) != 1) break;
  if (got.find(" 200") == std::string::npos) fprintf(stderr, "proxy: %s\n", got.substr(0, got.find('\r')).c_str());
  return got.find(" 200") == std::string::npos ? -1 : 0;
}

static int ghash() {
  static br_ssl_client_context cc;
  br_ssl_engine_set_default_aes_cbc(&cc.eng);
  std::mt19937 r(1);
  int bad = 0;
  for (int k = 0; k < 2000; k++) {
    uint8_t h[16], y[16], z[16], d[100];
    for (uint8_t& b : h) b = r();
    for (int i = 0; i < 16; i++) y[i] = z[i] = r();
    for (uint8_t& b : d) b = r();
    const size_t n = k % 101;
    cc.eng.ighash(y, h, d, n);
    br_ghash_ctmul(z, h, d, n);
    bad += memcmp(y, z, 16) != 0;
  }
  printf("ghash: 2000 porównań z biblioteką, błędów: %d\n", bad);
  return bad != 0;
}

int main(int argc, char** argv) {
  if (argc == 2 && !strcmp(argv[1], "ghash")) return ghash();
  if (argc != 4) return 2;
  JsonDocument doc;
  int code = 0;
  const String err = httpsJson(argv[2], nullptr, doc, nullptr, &code);
  const bool ok = !strcmp(argv[3], "ok") ? !err.length() && !doc.isNull() : err.startsWith(argv[3]);
  String text;
  serializeJson(doc, text);
  printf("%s %s: %s\n", ok ? "ok  " : "ŹLE ", argv[2], err.length() ? err.c_str() : (String("JSON, ") + text.length() + " B").c_str());
  // 3 = to nie szyfrowanie, tylko chwilowy kłopot z siecią albo serwerem (brak połączenia, kod HTTP inny niż 200)
  const bool tls = err.startsWith("serwer wymaga") || err.indexOf("TLS") >= 0;
  return ok ? 0 : code != 200 && !tls ? 3 : 1;
}
