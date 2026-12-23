// Klient HTTP i zmienne atrap rdzenia, wspólne dla test.cpp i test_ota.cpp.
#pragma once
#include <Arduino.h>
#include <ESP8266WebServer.h>
#include <arpa/inet.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <atomic>
#include <string>
#include <thread>
#include <vector>

// Potrzebne atrapom (na co dzień definiuje je ArduinoMain.cpp).
const char* host_interface = nullptr;
int mock_port_shifter = 0;
int mockverbose(const char*, ...) { return 0; }

static ESP8266WebServer* server;
static int port;
static int failed = 0;

struct Req {
  std::vector<std::string> parts;  // kolejne porcje danych
  int gapMs = 0;                   // przerwa między porcjami
  bool hangup = false;             // rozłącz się po wysłaniu
};

static std::string talk(const Req& r) {
  const int s = socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(port);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (connect(s, reinterpret_cast<sockaddr*>(&a), sizeof a)) return "connect?";
  for (size_t i = 0; i < r.parts.size(); i++) {
    if (i && r.gapMs) usleep(r.gapMs * 1000);
    size_t off = 0;
    while (off < r.parts[i].size()) {
      const ssize_t n = send(s, r.parts[i].data() + off, r.parts[i].size() - off, MSG_NOSIGNAL);
      if (n <= 0) break;
      off += n;
    }
  }
  std::string out;
  if (!r.hangup) {
    char b[512];
    pollfd p{s, POLLIN, 0};
    while (poll(&p, 1, 12000) == 1) {
      const ssize_t n = read(s, b, sizeof b);
      if (n <= 0) break;
      out.append(b, n);
      const size_t body = out.find("\r\n\r\n"), len = out.find("Content-Length: ");
      if (body != std::string::npos && len < body && out.size() >= body + 4 + atoi(&out[len + 16])) break;
    }
  }
  close(s);
  return out.substr(0, out.find('\r'));
}

// Wysyła zapytanie i obsługuje je w tym wątku; "" = połączenie zamknięte bez odpowiedzi.
static std::string ask(const Req& r, uint32_t* ms = nullptr) {
  std::atomic<bool> done{false};
  std::string status;
  const uint32_t t0 = millis();
  std::thread c([&] {
    status = talk(r);
    done = true;
  });
  while (!done) {
    server->handleClient();
    usleep(200);
  }
  c.join();
  // Rozłączony klient: serwer kończy obsługę dopiero teraz.
  for (int i = 0; i < 50; i++) {
    server->handleClient();
    usleep(200);
  }
  if (ms) *ms = millis() - t0;
  return status;
}

static std::string head(const std::string& uri, const std::string& type, size_t len, const char* method = "POST") {
  return std::string(method) + " " + uri + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: close\r\nContent-Type: " + type +
         "\r\nContent-Length: " + std::to_string(len) + "\r\n\r\n";
}
static Req post(const std::string& uri, const std::string& type, const std::string& body) { return {{head(uri, type, body.size()) + body}}; }
static std::string field(const std::string& name, const std::string& value, const std::string& b = "XX") {
  return "--" + b + "\r\nContent-Disposition: form-data; name=\"" + name + "\"\r\n\r\n" + value + "\r\n";
}
static std::string filePart(const std::string& data, const std::string& b = "XX") {
  return "--" + b + "\r\nContent-Disposition: form-data; name=\"f\"; filename=\"a.bin\"\r\nContent-Type: application/octet-stream\r\n\r\n" + data +
         "\r\n";
}
static Req form(const std::string& uri, const std::string& body, const std::string& b = "XX") {
  return post(uri, "multipart/form-data; boundary=" + b, body + "--" + b + "--\r\n");
}

static void check(const char* what, const std::string& got, const std::string& want) {
  const bool ok = got == want;
  printf("%s %s\n", ok ? "ok  " : "BŁĄD", what);
  if (!ok) printf("     jest:   \"%.300s\"\n     ma być: \"%.300s\"\n", got.c_str(), want.c_str()), failed++;
  fflush(stdout);
}

static const char HTTP_200[] = "HTTP/1.1 200 OK";
