#include "ota.h"
#include "config.h"
#include "web_pages.h"
#include "web_auth.h"
#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include <flash_hal.h>
#include <memory>
#include "image_check.h"

// Zasady bezpieczeństwa (patrz docs/ANALIZA.md):
//  * Obraz trafia najpierw do WOLNEGO obszaru flash. Bieżący firmware nie jest ruszany, dopóki
//    cały plik nie zostanie odebrany i zweryfikowany. Dopiero Update.end() zleca bootloaderowi
//    (eboot) skopiowanie obrazu. Przerwany upload = nic się nie dzieje.
//  * Odrzucamy obrazy, które na pewno nie uruchomią się na tym urządzeniu (zły magic, za duży
//    rozmiar flash w nagłówku, brak bootloadera eboot z Arduino ESP8266, obraz ESP32). Dla plików
//    .gz nagłówek odczytujemy po rozpakowaniu początku pliku (uzlib - ten sam dekompresor co eboot),
//    a rozmiar po rozpakowaniu (ostatnie 4 bajty gzip) musi zmieścić się w obszarze firmware.
//  * Wymagamy dokładnego rozmiaru (?size=N) i sumy MD5 (?md5=...): eboot nie sprawdza sumy gzip,
//    więc uszkodzony w drodze plik zniszczyłby firmware. Updater porównuje MD5 przed zleceniem kopii.
//  * Po wgraniu musi zostać miejsce na powrót do oryginału (RETURN_PATH_BYTES).
//  * force=1 pomija te blokady (dla ekspertów; strona /update wymaga zaznaczenia "Wymuś").
//  * Obrazów systemu plików NIE przyjmujemy: zapis szedłby wprost na żywą partycję LittleFS
//    (przerwany = utrata ustawień, kopii oryginału i plików stocku).

namespace {
ESP8266WebServer* srv = nullptr;
bool updating = false;
bool restartPending = false;
uint32_t restartAt = 0;
String lastError;
bool headerChecked = false;
bool exactSize = false;
bool forced = false;
bool gzipped = false;
bool committed = false;  // true dopiero gdy Update.end() zlecil kopiowanie obrazu
uint32_t expected = 0, received = 0;
String md5;
uint8_t tail[4];         // ostatnie 4 bajty strumienia (dla gzip: rozmiar po rozpakowaniu)

const uint32_t SKETCH_AREA = FS_start - 0x40200000;  // 1 MB: firmware + miejsce na OTA

bool forceRequested() { return srv->hasArg("force") && srv->arg("force") == "1"; }

uint32_t roundSector(uint32_t v) { return (v + 4095) & ~4095UL; }

String checkRawImage(const uint8_t* d, size_t len) {
  const char* e = ImageCheck::raw(d, len, ESP.getFlashChipRealSize());
  return e ? String(FPSTR(e)) : String();
}

String checkGzipImage(const uint8_t* d, size_t len) {
  const char* e = ImageCheck::gzipHead(d, len, ESP.getFlashChipRealSize());
  return e ? String(FPSTR(e)) : String();
}

String returnPathError(uint32_t imageSize) {
  if (imageSize > SKETCH_AREA) return F("Obraz wiekszy niz obszar firmware (1 MB) - nadpisalby system plikow");
  const uint32_t after = SKETCH_AREA - roundSector(imageSize);
  if (after < RETURN_PATH_BYTES) {
    return String(F("Po wgraniu zostaloby ")) + after / 1024 + F(" KB na aktualizacje, a powrot do oryginalu wymaga ") +
           RETURN_PATH_BYTES / 1024 + F(" KB - droga w jedna strone");
  }
  return String();
}

String gzipSizeError() {
  const uint32_t isize = ImageCheck::gzipIsize(tail);
  if (isize < 4096 || isize > SKETCH_AREA)
    return String(F("Nieprawidlowy rozmiar obrazu po rozpakowaniu (stopka gzip: ")) + isize +
           F(" B) - eboot nadpisalby system plikow");
  return String();
}

void pushTail(const uint8_t* d, size_t n) {
  for (size_t i = n > 4 ? n - 4 : 0; i < n; i++) {
    memmove(tail, tail + 1, 3);
    tail[3] = d[i];
  }
}

// Porzuca aktualizację tak, żeby na pewno NIC nie zostało zlecone bootloaderowi.
void abortUpdate() {
  if (!Update.isRunning()) return;
  if (Update.isFinished()) {
    // Komplet danych: end() by je zatwierdził - celowo błędne MD5 blokuje zlecenie kopii.
    Update.setMD5("00000000000000000000000000000000");
    Update.end();
  }
  if (Update.isRunning()) Update.end(false);  // stan błędu/niekompletny -> reset Updatera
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

void fail(const String& e) {
  if (lastError.length() == 0) lastError = e;
  abortUpdate();
}

void handleUpload() {
  HTTPUpload& up = srv->upload();
  if (up.status == UPLOAD_FILE_START) {
    lastError = "";
    committed = false;
    headerChecked = false;
    gzipped = false;
    received = 0;
    memset(tail, 0, sizeof tail);
    if (Update.isRunning()) abortUpdate();  // pozostałość po wcześniejszym nieudanym podejściu
    if (!WebAuth::check(*srv)) {
      lastError = F("Brak autoryzacji");
      return;
    }
    updating = true;
    WiFiUDP::stopAll();
    if (up.name == "filesystem") {
      lastError = F("Wgrywanie obrazu systemu plikow jest wylaczone (zapis na zywa partycje grozi utrata danych). "
                    "Kopie LittleFS mozna przywrocic przez UART (esptool).");
      return;
    }
    forced = forceRequested();
    exactSize = srv->hasArg("size");
    md5 = srv->hasArg("md5") ? srv->arg("md5") : String();
    md5.toLowerCase();
    bool md5ok = md5.length() == 32;
    for (char c : md5) md5ok = md5ok && isxdigit((unsigned char)c);
    if (!forced && (!exactSize || !md5ok)) {
      lastError = F("Brak rozmiaru lub sumy MD5 pliku - uzyj strony /update albo podaj ?size=N&md5=... (lub force=1)");
      return;
    }
    const uint32_t maxSpace = Ota::freeOtaSpace();
    if (exactSize) {
      expected = srv->arg("size").toInt();
    } else {
      // force bez rozmiaru (curl): szacujemy z Content-Length, przyjmujemy krótszy plik.
      expected = up.contentLength > 0 && up.contentLength < maxSpace ? up.contentLength : maxSpace;
    }
    if (expected < 16 || expected > maxSpace) {
      lastError = String(F("Plik za duzy: ")) + expected + F(" B, dostepne ") + maxSpace +
                  F(" B. Uzyj wersji .bin.gz; jesli i ona sie nie miesci - aktualizuj przez oryginalny firmware "
                    "(Przywroc oryginal, potem strona /update oryginalu).");
      return;
    }
    if (!md5ok) md5 = "";
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (lastError.length()) return;
    if (!headerChecked) {
      headerChecked = true;
      String err;
      gzipped = up.currentSize >= 2 && up.buf[0] == 0x1F && up.buf[1] == 0x8B;
      if (gzipped) {
        err = checkGzipImage(up.buf, up.currentSize);
      } else {
        err = checkRawImage(up.buf, up.currentSize);
        if (!err.length() && exactSize) err = returnPathError(expected);
      }
      if (err.length() && !forced) return fail(err);
      // Updater startuje dopiero po sprawdzeniu nagłówka: odrzucony plik niczego nie zapisuje.
      if (!Update.begin(expected, U_FLASH)) return fail(Update.getErrorString());
      if (md5.length()) Update.setMD5(md5.c_str());
    }
    if (received + up.currentSize > expected) return fail(F("Plik wiekszy niz zapowiedziany"));
    pushTail(up.buf, up.currentSize);
    if (gzipped && exactSize && received + up.currentSize == expected) {
      // Ostatni fragment: eboot rozpakuje tyle bajtów, ile podaje stopka gzip - sprawdzamy to
      // PRZED zapisaniem ostatniego fragmentu (bez kompletu danych Updater niczego nie zatwierdzi).
      // Rozmiar spoza obszaru firmware to twarda blokada (także z force): eboot nadpisałby LittleFS.
      const String hard = gzipSizeError();
      if (hard.length()) return fail(hard);
      const String err = returnPathError(ImageCheck::gzipIsize(tail));
      if (err.length() && !forced) return fail(err);
    }
    if (Update.write(up.buf, up.currentSize) != up.currentSize) return fail(Update.getErrorString());
    received += up.currentSize;
  } else if (up.status == UPLOAD_FILE_END) {
    if (lastError.length() || Update.hasError() || !Update.isRunning()) return fail(F("Nie odebrano pliku"));
    if (exactSize && received != expected) return fail(F("Niekompletny plik"));
    if (gzipped && !exactSize) {  // force bez ?size: stopkę sprawdzamy tutaj, przed zatwierdzeniem
      const String hard = gzipSizeError();
      if (hard.length()) return fail(hard);
    }
    // Przy znanym rozmiarze wymagamy kompletu (end(false)); MD5 sprawdza Updater przed zleceniem kopii.
    if (Update.end(!exactSize)) {
      committed = true;
    } else {
      lastError = Update.getErrorString();
      abortUpdate();  // np. błędne MD5: Updater zostałby w stanie "w toku" do restartu
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    fail(F("Przesylanie przerwane"));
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
  const uint32_t BUF = 4096;
  std::unique_ptr<uint32_t[]> mem(new (std::nothrow) uint32_t[BUF / 4]);  // wyrównane do 4 bajtów
  if (!mem) return srv->send(503, F("text/plain"), F("za malo pamieci"));
  uint32_t* buf = mem.get();
  srv->setContentLength(len);
  srv->sendHeader(F("Content-Disposition"), String(F("attachment; filename=")) + name);
  srv->send(200, F("application/octet-stream"), "");
  WiFiClient client = srv->client();
  for (uint32_t off = 0; off < len && client.connected(); off += BUF) {
    const uint32_t n = std::min<uint32_t>(BUF, len - off);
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
