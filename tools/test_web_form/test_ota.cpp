// Test na PC: przyjmowanie nowej wersji (ota.cpp) przez prawdziwy ESP8266WebServer - zapis do pliku w LittleFS dla stałego
// bootloadera i dotychczasowa droga przez Updater. Boot, Updater i system plików są tu atrapami, które notują wywołania.
#include <Arduino.h>
#include <ESP8266WebServer.h>
#include <FSImpl.h>
#include <MD5Builder.h>
#include <Updater.h>
#include <WiFiUdp.h>
#include "boot.h"
#include "client.h"
#include "ota.h"
#include "web_auth.h"
#include "web_form.h"

Settings settings;
bool SafeBoot::noPassword() { return false; }
void WiFiUDP::stopAll() {}
String EspClass::getCoreVersion() { return "3.1.2"; }
namespace Lang { bool pl = false; }
namespace Mdns { void restart() {} }
namespace PanelFile { bool ok() { return true; } }

static std::string md5of(const std::string& s) {
  MD5Builder m;
  m.begin();
  for (size_t at = 0; at < s.size(); at += 4096) m.add(reinterpret_cast<const uint8_t*>(s.data()) + at, std::min<size_t>(4096, s.size() - at));
  m.calculate();
  return m.toString().c_str();
}

// ---- atrapy: co ota.cpp zrobiło z plikiem ----
static std::string calls, stored, flashed;
static uint32_t roomLeft = 0, writeLimit = ~0u;
static const char* startError = nullptr;

struct MemFile : fs::FileImpl {
  bool open = true;
  ~MemFile() { close(); }
  size_t write(const uint8_t* d, size_t n) override {
    if (stored.size() + n > writeLimit) return 0;
    stored.append(reinterpret_cast<const char*>(d), n);
    return n;
  }
  int read(uint8_t*, size_t) override { return 0; }
  void flush() override {}
  bool seek(uint32_t, SeekMode) override { return false; }
  size_t position() const override { return stored.size(); }
  size_t size() const override { return stored.size(); }
  bool truncate(uint32_t) override { return false; }
  void close() override { if (open) calls += "close "; open = false; }
  const char* name() const override { return "new.gz"; }
  const char* fullName() const override { return "/custom/new.gz"; }
  bool isFile() const override { return true; }
  bool isDirectory() const override { return false; }
};
uint32_t Boot::room() { return roomLeft; }
File Boot::newFile(uint32_t size) {
  stored.clear();
  calls += "new(" + std::to_string(size) + ") ";
  return File(std::make_shared<MemFile>(), nullptr);
}
void Boot::dropNew() { calls += "drop "; }
PGM_P Boot::start(bool trial, const char*) {
  calls += trial ? "start(trial) " : "start ";
  return startError;
}
void Boot::info(String& j) { j += F(",\"boot\":2"); }

UpdaterClass::UpdaterClass() {}
UpdaterClass::~UpdaterClass() {}
UpdaterClass Update;
static std::string wantMd5;
bool UpdaterClass::begin(size_t size, int, int, uint8_t) {
  flashed.clear(), wantMd5.clear();
  _size = size, _currentAddress = _startAddress = 0;
  calls += "update(" + std::to_string(size) + ") ";
  return true;
}
bool UpdaterClass::setMD5(const char* m) { wantMd5 = m; return true; }
size_t UpdaterClass::write(uint8_t* d, size_t n) { flashed.append(reinterpret_cast<char*>(d), n), _currentAddress += n; return n; }
bool UpdaterClass::end(bool) {
  const bool ok = isFinished() && wantMd5 == md5of(flashed);
  _size = 0;
  calls += ok ? "end " : "cancel ";
  return ok;
}
String UpdaterClass::getErrorString() const { return "Updater"; }

// ---------------------------------------------------------------- przypadki
static std::string image, md5;
static int messages = 0;

static std::string upload(const std::string& query, const std::string& data) {
  calls.clear();
  return ask(form("/update?" + query, "--XX\r\nContent-Disposition: form-data; name=\"firmware\"; filename=\"a.gz\"\r\n\r\n" + data + "\r\n"));
}
static std::string size() { return std::to_string(image.size()); }
static const char BAD[] = "HTTP/1.1 400 Bad Request";

int main(int argc, char** argv) {
  port = argc > 1 ? atoi(argv[1]) : 18090;
  global_ipv4_netfmt = NO_GLOBAL_BINDING;
  FILE* f = fopen(getenv("OTA_IMAGE"), "rb");
  if (!f) return printf("BŁĄD brak obrazu\n"), 1;
  for (int c; (c = fgetc(f)) != EOF;) image += char(c);
  fclose(f);
  md5 = md5of(image);
  millis();
  server = new ESP8266WebServer(port);
  Ota::setup(*server, [] { messages++; });
  WebAuth::setup(*server);
  server->begin();
  const std::string q = "size=" + size() + "&md5=" + md5, made = "new(" + size() + ") close ";

  roomLeft = 200000;
  check("do pliku, na próbę", upload(q + "&confirm=1", image), HTTP_200);
  check("  wywołania", calls, made + "start(trial) ");
  check("  zawartość", stored == image ? "zgodna" : "inna", "zgodna");
  check("  komunikat na ekranie", std::to_string(messages), "1");
  check("bez confirm: bez próby", upload(q, image), HTTP_200);
  check("  wywołania", calls, made + "start ");
  std::string wrong = image;
  wrong[wrong.size() / 2] ^= 1;
  check("inna suma MD5", upload(q + "&confirm=1", wrong), BAD);
  check("  plik usunięty", calls, made + "drop ");
  check("za krótki plik", upload(q, image.substr(0, 20000)), BAD);
  check("  plik usunięty", calls, made + "drop ");
  check("za długi plik", upload(q, image + "abc"), BAD);
  check("  plik usunięty", calls, made + "drop ");
  writeLimit = 10000;
  check("brak miejsca w trakcie zapisu", upload(q, image), BAD);
  check("  plik usunięty", calls, made + "drop ");
  writeLimit = ~0u;
  startError = "write error";
  check("błąd zapisu zadania", upload(q, image), BAD);
  check("  plik usunięty", calls, made + "start drop ");
  startError = nullptr;
  calls.clear();
  Req cut = form("/update?" + q, filePart(image));
  cut.parts[0].resize(30000);
  cut.hangup = true;
  ask(cut);
  check("zerwane połączenie: plik usunięty", calls, made + "drop ");
  check("następna próba", upload(q + "&confirm=1", image), HTTP_200);
  check("  wywołania", calls, made + "start(trial) ");
  check("bez MD5", upload("size=" + size(), image), BAD);
  check("  nic nie zapisano", calls, "");
  messages = 0;
  check("nie firmware", upload(q, std::string(image.size(), 'x')), BAD);
  check("  nic nie zapisano", calls + std::to_string(messages), "0");

  roomLeft = image.size() - 1;
  check("mało miejsca: przez Updater", upload(q + "&confirm=1", image), HTTP_200);
  check("  wywołania", calls, "update(" + size() + ") end ");
  check("  zawartość", flashed == image ? "zgodna" : "inna", "zgodna");
  roomLeft = 0;
  check("bez bootloadera, inna suma MD5", upload(q, wrong), BAD);
  check("  anulowane", calls.substr(0, calls.find("end")), "update(" + size() + ") cancel ");
  settings.adminPass = "tajne";
  upload(q, image);
  check("bez hasła: nic nie zapisano", calls, "");
  if (failed) printf("BŁĘDY: %d\n", failed);
  return failed != 0;
}
