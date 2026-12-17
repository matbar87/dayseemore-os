#include "ota.h"
#include "config.h"
#include "web_pages.h"
#include "web_auth.h"
#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include <flash_hal.h>
#include <LittleFS.h>

// Zasady bezpieczeństwa (patrz docs/ANALIZA.md):
//  * Obraz trafia najpierw do WOLNEGO obszaru flash. Bieżący firmware nie jest ruszany, dopóki
//    cały plik nie zostanie odebrany i zweryfikowany. Dopiero Update.end() zleca bootloaderowi
//    (eboot) skopiowanie obrazu. Przerwany upload = nic się nie dzieje.
//  * Odrzucamy obrazy, które na pewno nie uruchomią się na tym urządzeniu (zły magic, za duży
//    rozmiar flash w nagłówku, brak bootloadera eboot z Arduino ESP8266, obraz ESP32).
//  * Gdy przeglądarka poda dokładny rozmiar (?size=N), wymagamy odebrania dokładnie N bajtów.

namespace {
ESP8266WebServer* srv = nullptr;
bool updating = false;
bool restartPending = false;
uint32_t restartAt = 0;
String lastError;
bool headerChecked = false;
bool isFs = false;
bool exactSize = false;
bool committed = false;  // true dopiero gdy Update.end() zlecil kopiowanie obrazu

bool forceRequested() { return srv->hasArg("force") && srv->arg("force") == "1"; }

// Rozmiar flash zakodowany w nagłówku obrazu ESP8266 (górne 4 bity bajtu 3).
uint32_t headerFlashSize(uint8_t b3) {
  switch (b3 >> 4) {
    case 0x0: return 512UL * 1024;
    case 0x1: return 256UL * 1024;
    case 0x2: return 1UL << 20;
    case 0x3: return 2UL << 20;
    case 0x4: return 4UL << 20;
    case 0x8: return 8UL << 20;
    case 0x9: return 16UL << 20;
    default:  return 0;
  }
}

// Sprawdzenie nagłówka surowego obrazu (.bin). Zwraca pusty String, jeśli OK.
String checkRawImage(const uint8_t* d, size_t len) {
  if (len < 16) return F("Za krotki pierwszy blok danych");
  if (d[0] != 0xE9) return F("To nie jest obraz ESP8266 (magic != 0xE9)");
  const uint8_t segs = d[1];
  if (segs == 0 || segs > 16) return F("Nieprawidlowa liczba segmentow w naglowku");
  const uint32_t fsz = headerFlashSize(d[3]);
  if (fsz == 0) return F("Nieznany rozmiar flash w naglowku");
  if (fsz > ESP.getFlashChipRealSize()) return F("Obraz zbudowany dla wiekszej pamieci flash niz ma urzadzenie");
  const uint32_t entry = d[4] | (d[5] << 8) | (d[6] << 16) | ((uint32_t)d[7] << 24);
  const uint32_t load0 = d[8] | (d[9] << 8) | (d[10] << 16) | ((uint32_t)d[11] << 24);
  // Obrazy Arduino ESP8266 (stock GeekMagic, ten projekt, ESPHome, Tasmota) zaczynają się od
  // bootloadera eboot ladowanego pod 0x4010F000. Bez niego urzadzenie NIE wystartuje.
  if (load0 != 0x4010F000UL || entry < 0x4010F000UL || entry >= 0x40110000UL) {
    return F("Brak bootloadera eboot (obraz nie z Arduino ESP8266 albo dla ESP32) - urzadzenie by nie wystartowalo");
  }
  return String();
}

String checkFsImage(const uint8_t* d, size_t len) {
  // Superblok LittleFS zawiera napis "littlefs" na poczatku bloku 0.
  for (size_t i = 0; i + 8 <= len && i < 64; i++) {
    if (memcmp_P(d + i, PSTR("littlefs"), 8) == 0) return String();
  }
  return F("To nie wyglada na obraz LittleFS");
}

void sendResult() {
  if (lastError.length() == 0 && committed) {
    srv->sendHeader(F("Connection"), F("close"));
    srv->send(200, F("text/html"),
              F("<meta http-equiv='refresh' content='20;URL=/'>OK - zapisano. Restart za chwile..."));
    restartPending = true;
    restartAt = millis() + 1500;
  } else {
    String msg = lastError;
    if (msg.length() == 0) msg = Update.hasError() ? Update.getErrorString() : String(F("Nie odebrano pliku"));
    srv->send(400, F("text/plain"), String(F("BLAD: ")) + msg + F("\nObecny firmware NIE zostal zmieniony."));
  }
}

void handleUpload() {
  HTTPUpload& up = srv->upload();
  if (up.status == UPLOAD_FILE_START) {
    if (!WebAuth::check(*srv)) {
      lastError = F("Brak autoryzacji");
      return;
    }
    lastError = "";
    committed = false;
    headerChecked = false;
    updating = true;
    isFs = (up.name == "filesystem");
    WiFiUDP::stopAll();

    const uint32_t maxSpace = isFs ? (uint32_t)(FS_end - FS_start) : Ota::freeOtaSpace();
    uint32_t size = 0;
    exactSize = srv->hasArg("size");
    if (exactSize) {
      size = srv->arg("size").toInt();
    } else {
      // curl / formularz bez JS: rozmiar pliku nieznany, szacujemy z Content-Length.
      size = up.contentLength > 0 && up.contentLength < maxSpace ? up.contentLength : maxSpace;
    }
    if (size == 0 || size > maxSpace) {
      lastError = String(F("Plik za duzy: ")) + size + F(" B, dostepne ") + maxSpace +
                  F(" B. Uzyj wersji skompresowanej .bin.gz (strona /update robi to automatycznie).");
      return;
    }
    if (srv->hasArg("md5") && srv->arg("md5").length() == 32) Update.setMD5(srv->arg("md5").c_str());
    if (isFs) LittleFS.end();  // obraz FS nadpisze partycję - odmontuj ją
    if (!Update.begin(size, isFs ? U_FS : U_FLASH)) {
      lastError = Update.getErrorString();
    }
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (lastError.length() || Update.hasError()) return;
    if (!headerChecked) {
      headerChecked = true;
      String err;
      if (isFs) {
        err = checkFsImage(up.buf, up.currentSize);
      } else if (up.currentSize >= 2 && up.buf[0] == 0x1F && up.buf[1] == 0x8B) {
        // gzip: nagłówka obrazu nie da się tu sprawdzić; strona /update sprawdza go w przeglądarce
        // (DecompressionStream), a tools/check_image.py offline.
      } else {
        err = checkRawImage(up.buf, up.currentSize);
      }
      if (err.length() && !forceRequested()) {
        lastError = err;
        Update.end(false);  // porzuć: nic nie zostało zlecone bootloaderowi
        return;
      }
    }
    if (Update.write(up.buf, up.currentSize) != up.currentSize) lastError = Update.getErrorString();
  } else if (up.status == UPLOAD_FILE_END) {
    if (lastError.length() || Update.hasError()) {
      Update.end(false);
      return;
    }
    // Przy znanym rozmiarze wymagamy kompletnego pliku (end(false)); bez niego akceptujemy krótszy.
    if (Update.end(!exactSize)) committed = true;
    else lastError = Update.getErrorString();
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.end(false);
    lastError = F("Przesylanie przerwane");
    updating = false;
  }
  yield();
}

void handleInfo() {
  String j;
  j.reserve(640);
  j += F("{\"fw\":\"" FW_NAME "\",\"version\":\"" FW_VERSION "\"");
  j += F(",\"core\":\"");     j += ESP.getCoreVersion();
  j += F("\",\"sdk\":\"");    j += ESP.getSdkVersion();
  j += F("\",\"chip_id\":\""); j += String(ESP.getChipId(), HEX);
  j += F("\",\"flash_real\":"); j += ESP.getFlashChipRealSize();
  j += F(",\"flash_cfg\":");   j += ESP.getFlashChipSize();
  j += F(",\"sketch\":");      j += ESP.getSketchSize();
  j += F(",\"ota_free\":");    j += Ota::freeOtaSpace();
  j += F(",\"fs_start\":");    j += (uint32_t)(FS_start - 0x40200000);
  j += F(",\"fs_size\":");     j += (uint32_t)(FS_end - FS_start);
  j += F(",\"layout_ok\":");   j += (FS_start == EXPECTED_FS_START && FS_end == EXPECTED_FS_END) ? F("true") : F("false");
  j += F(",\"heap\":");        j += ESP.getFreeHeap();
  j += F(",\"uptime\":");      j += millis() / 1000;
  j += F(",\"reset\":\"");     j += ESP.getResetReason();
  j += F("\",\"ip\":\"");      j += WiFi.localIP().toString();
  j += F("\",\"rssi\":");      j += WiFi.RSSI();
  j += '}';
  srv->send(200, F("application/json"), j);
}

// Strumieniowe pobranie surowego obszaru flash (kopia zapasowa).
void streamFlash(uint32_t start, uint32_t len, const char* name) {
  if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
  srv->setContentLength(len);
  srv->sendHeader(F("Content-Disposition"), String(F("attachment; filename=")) + name);
  srv->send(200, F("application/octet-stream"), "");
  static uint32_t buf[1024];  // 4 KB, wyrównane do 4 bajtów
  WiFiClient client = srv->client();
  for (uint32_t off = 0; off < len && client.connected(); off += sizeof(buf)) {
    const uint32_t n = std::min<uint32_t>(sizeof(buf), len - off);
    if (!ESP.flashRead(start + off, buf, n)) break;
    if (client.write(reinterpret_cast<const uint8_t*>(buf), n) != n) break;
    yield();
  }
}
}  // namespace

uint32_t Ota::freeOtaSpace() {
  // Ta sama formuła co Updater::begin(): obraz trafia na koniec obszaru szkicu i nie może
  // nachodzić na bieżący firmware (zaokrąglony do sektora 4 KB).
  return ESP.getFreeSketchSpace();
}

bool Ota::inProgress() { return updating; }

void Ota::restartSoon() {
  restartPending = true;
  restartAt = millis() + 1500;
}

void Ota::setup(ESP8266WebServer& server) {
  srv = &server;
  server.on(F("/update"), HTTP_GET, []() {
    if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
    srv->send_P(200, PSTR("text/html"), PAGE_UPDATE);
  });
  server.on(F("/update"), HTTP_POST, []() { updating = false; sendResult(); }, handleUpload);
  server.on(F("/api/info"), HTTP_GET, handleInfo);
  server.on(F("/backup/flash.bin"), HTTP_GET, []() {
    streamFlash(0, ESP.getFlashChipRealSize(), "geekmagic-flash-4MB.bin");
  });
  server.on(F("/backup/fs.bin"), HTTP_GET, []() {
    streamFlash(FS_start - 0x40200000, FS_end - FS_start, "geekmagic-littlefs.bin");
  });
}

void Ota::loop() {
  if (restartPending && (int32_t)(millis() - restartAt) >= 0) {
    restartPending = false;
    ESP.restart();
  }
}
