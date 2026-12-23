#include "ota.h"
#include "config.h"
#include "web_update.h"
#include "web_auth.h"
#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include <flash_hal.h>
#include <memory>
#include <LittleFS.h>
#include <MD5Builder.h>
#include "boot.h"
#include "image_check.h"
#include "lang.h"
#include "mdns.h"
#include "panel_file.h"

// Komunikat w języku ustawień (oba warianty we flash).
#define LF(p, e) (Lang::pl ? String(F(p)) : String(F(e)))

// Zasady bezpieczeństwa (patrz docs/ANALYSIS.md):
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
void (*hookBeforeFlash)() = nullptr;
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
File file;
bool toFile = false;     // nowa wersja idzie do pliku w LittleFS (ze stałym bootloaderem) zamiast do Updatera
MD5Builder fileMd5;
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
  if (imageSize > SKETCH_AREA) return LF("Obraz wiekszy niz obszar firmware (1 MB) - nadpisalby system plikow", "Image larger than the firmware area (1 MB) - it would overwrite the file system");
  const uint32_t after = SKETCH_AREA - roundSector(imageSize);
  if (after < RETURN_PATH_BYTES) {
    return LF("Po wgraniu zostaloby ", "After flashing only ") + after / 1024 +
           LF(" KB na aktualizacje, a powrot do oryginalu wymaga ", " KB would remain for updates, but returning to stock needs ") +
           RETURN_PATH_BYTES / 1024 + LF(" KB - droga w jedna strone", " KB - a one-way trip");
  }
  return String();
}

String gzipSizeError() {
  const uint32_t isize = ImageCheck::gzipIsize(tail);
  if (isize < 4096 || isize > SKETCH_AREA)
    return LF("Nieprawidlowy rozmiar obrazu po rozpakowaniu (stopka gzip: ", "Invalid unpacked image size (gzip footer: ") + isize +
           LF(" B) - eboot nadpisalby system plikow", " B) - eboot would overwrite the file system");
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
  if (toFile) {
    toFile = false;
    file.close();
    Boot::dropNew();
  }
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
              LF("<meta http-equiv='refresh' content='20;URL=/'>OK - zapisano. Restart za chwile...",
                 "<meta http-equiv='refresh' content='20;URL=/'>OK - written. Restarting..."));
    restartPending = true;
    restartAt = millis() + 1500;
  } else {
    String msg = lastError;
    if (msg.length() == 0) msg = Update.hasError() ? Update.getErrorString() : LF("Nie odebrano pliku", "No file received");
    srv->send(400, F("text/plain"), LF("BLAD: ", "ERROR: ") + msg +
                                        LF("\nObecny firmware NIE zostal zmieniony.", "\nThe current firmware was NOT changed."));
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
    if (toFile || Update.isRunning()) abortUpdate();  // pozostałość po wcześniejszym nieudanym podejściu
    if (!WebAuth::check(*srv)) {
      lastError = F("Brak autoryzacji");
      return;
    }
    updating = true;
    WiFiUDP::stopAll();
    Mdns::restart();  // odrzucony plik nie restartuje urządzenia, a nazwa .local ma działać dalej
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
    const uint32_t maxSpace = Ota::maxFile();
    if (exactSize) {
      expected = srv->arg("size").toInt();
    } else {
      // force bez rozmiaru (curl): szacujemy z Content-Length, przyjmujemy krótszy plik.
      expected = up.contentLength > 0 && up.contentLength < maxSpace ? up.contentLength : maxSpace;
    }
    if (expected < 16 || expected > maxSpace) {
      lastError = LF("Plik za duzy: ", "File too large: ") + expected + LF(" B, dostepne ", " B, available ") + maxSpace +
                  LF(" B. Uzyj wersji .bin.gz; jesli i ona sie nie miesci - aktualizuj przez oryginalny firmware "
                     "(Przywroc oryginal, potem strona /update oryginalu).",
                     " B. Use the .bin.gz version; if that does not fit either, update through the stock firmware "
                     "(Restore stock, then the stock /update page).");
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
      // Zapis startuje dopiero po sprawdzeniu nagłówka: odrzucony plik niczego nie zmienia.
      if (hookBeforeFlash) hookBeforeFlash();
      if (gzipped && exactSize && md5.length() && Boot::room() >= expected) {
        file = Boot::newFile(expected);
        toFile = file;
        fileMd5.begin();
      }
      if (!toFile && !Update.begin(expected, U_FLASH)) return fail(Update.getErrorString());
      if (!toFile && md5.length()) Update.setMD5(md5.c_str());
    }
    if (received + up.currentSize > expected) return fail(LF("Plik wiekszy niz zapowiedziany", "File larger than declared"));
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
    if (toFile) {
      if (file.write(up.buf, up.currentSize) != up.currentSize) return fail(LF("Blad zapisu", "Write error"));
      fileMd5.add(up.buf, up.currentSize);
    } else if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      return fail(Update.getErrorString());
    }
    received += up.currentSize;
  } else if (up.status == UPLOAD_FILE_END) {
    if (lastError.length() || (!toFile && (Update.hasError() || !Update.isRunning()))) return fail(LF("Nie odebrano pliku", "No file received"));
    if (exactSize && received != expected) return fail(LF("Niekompletny plik", "Incomplete file"));
    if (gzipped && !exactSize) {  // force bez ?size: stopkę sprawdzamy tutaj, przed zatwierdzeniem
      const String hard = gzipSizeError();
      if (hard.length()) return fail(hard);
    }
    if (toFile) {
      file.close();
      fileMd5.calculate();
      if (fileMd5.toString() != md5) return fail(F("MD5"));
      // confirm=1: obraz umie potwierdzić, że działa (nasz od 0.9.0); inny nie może czekać na potwierdzenie.
      PGM_P e = Boot::start(srv->arg("confirm") == "1");
      if (e) return fail(FPSTR(e));
      toFile = false;
      committed = true;
      return;
    }
    // Przy znanym rozmiarze wymagamy kompletu (end(false)); MD5 sprawdza Updater przed zleceniem kopii.
    if (Update.end(!exactSize)) {
      committed = true;
    } else {
      lastError = Update.getErrorString();
      abortUpdate();  // np. błędne MD5: Updater zostałby w stanie "w toku" do restartu
    }
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    fail(LF("Przesylanie przerwane", "Upload aborted"));
    updating = false;
  }
  yield();
}

void handleInfo() {
  String j;
  j.reserve(720);
  j += F("{\"fw\":\"" FW_NAME "\",\"version\":\"" FW_VERSION "\"");
  j += F(",\"core\":\"");     j += ESP.getCoreVersion();
  j += F("\",\"sdk\":\"");    j += ESP.getSdkVersion();
  j += F("\",\"chip_id\":\""); j += String(ESP.getChipId(), HEX);
  j += F("\",\"flash_real\":"); j += ESP.getFlashChipRealSize();
  j += F(",\"flash_cfg\":");   j += ESP.getFlashChipSize();
  j += F(",\"sketch\":");      j += ESP.getSketchSize();
  j += F(",\"ota_free\":");    j += Ota::maxFile();
  j += F(",\"fs_start\":");    j += (uint32_t)(FS_start - 0x40200000);
  j += F(",\"fs_size\":");     j += (uint32_t)(FS_end - FS_start);
  j += Lang::pl ? F(",\"lang\":\"pl\"") : F(",\"lang\":\"en\"");
  j += F(",\"layout_ok\":");   j += (FS_start == EXPECTED_FS_START && FS_end == EXPECTED_FS_END) ? F("true") : F("false");
  j += F(",\"panel\":");       j += PanelFile::ok() ? F("true") : F("false");
  j += F(",\"connected\":");   j += WiFi.status() == WL_CONNECTED ? F("true") : F("false");
  j += F(",\"heap\":");        j += ESP.getFreeHeap();
  j += F(",\"uptime\":");      j += millis() / 1000;
  j += F(",\"reset\":\"");     j += ESP.getResetReason();
  j += F("\",\"ip\":\"");      j += WiFi.localIP().toString();
  j += F("\",\"rssi\":");      j += WiFi.RSSI();
  Boot::info(j);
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

uint32_t Ota::maxFile() { return std::max(freeOtaSpace(), Boot::room()); }

bool Ota::inProgress() { return updating; }

void Ota::restartSoon() {
  restartPending = true;
  restartAt = millis() + 1500;
}

void Ota::sendPage() {
  srv->sendHeader(F("Content-Encoding"), F("gzip"));
  srv->sendHeader(F("Cache-Control"), F("no-cache"));
  srv->send_P(200, PSTR("text/html; charset=utf-8"), reinterpret_cast<PGM_P>(UPDATE_GZ), UPDATE_GZ_LEN);
}

void Ota::setup(ESP8266WebServer& server, void (*beforeFlash)()) {
  srv = &server;
  hookBeforeFlash = beforeFlash;
  server.on(F("/update"), HTTP_GET, []() {
    if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
    sendPage();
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
