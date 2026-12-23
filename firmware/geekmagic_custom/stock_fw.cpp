#include "stock_fw.h"
#include <LittleFS.h>
#include <MD5Builder.h>
#include <memory>
#include "boot.h"
#include "config.h"
#include "ota.h"
#include "web_auth.h"

namespace {

const char* const F_IMG = OWN_DIR "/stock.gz";
const char* const F_TMP = OWN_DIR "/stock.tmp";
const char* const F_INF = OWN_DIR "/stock.inf";
const uint32_t MAX_SIZE = 700UL * 1024;

ESP8266WebServer* srv = nullptr;
void (*hookBeforeFlash)() = nullptr;

// Stan uploadu
File tmp;
String upErr;
uint32_t upSize = 0, upCrcExpected = 0, upCrc = 0, upWritten = 0;
String upName;
bool upDone = false;

struct Info {
  bool present = false;
  String name;
  uint32_t size = 0, crc = 0;
};

Info readInfo() {
  Info i;
  File f = LittleFS.open(F_INF, "r");
  if (!f) return i;
  i.name = f.readStringUntil('\n');
  i.size = f.readStringUntil('\n').toInt();
  i.crc = strtoul(f.readStringUntil('\n').c_str(), nullptr, 16);
  f.close();
  File img = LittleFS.open(F_IMG, "r");
  i.present = img && img.size() == i.size && i.size > 0;
  if (img) img.close();
  return i;
}

bool sane(const String& name) {
  if (name.length() == 0 || name.length() > 40) return false;
  for (char c : name)
    if (!isalnum((unsigned char)c) && c != '.' && c != '-' && c != '_') return false;
  return true;
}

void json(int code, const String& j) {
  srv->sendHeader(F("Cache-Control"), F("no-store"));
  srv->send(code, F("application/json"), j);
}

void jsonErr(const String& e) {
  String j = F("{\"ok\":false,\"error\":\"");
  for (char c : e) {
    if (c == '"' || c == '\\') j += '\\';
    j += c;
  }
  j += F("\"}");
  json(200, j);
}

void handleInfo() {
  if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
  const Info i = readInfo();
  String j = F("{\"present\":");
  j += i.present ? "true" : "false";
  j += F(",\"name\":\"");
  j += i.present ? i.name : String();
  j += F("\",\"size\":");
  j += i.present ? i.size : 0;
  j += F(",\"fits\":");
  j += i.present && i.size <= Ota::maxFile() ? "true" : "false";
  j += '}';
  json(200, j);
}

void uploadChunk() {
  HTTPUpload& up = srv->upload();
  if (up.status == UPLOAD_FILE_START) {
    upErr = "";
    upDone = false;
    upWritten = 0;
    upCrc = 0;
    if (!WebAuth::check(*srv)) {
      upErr = F("brak autoryzacji");
      return;
    }
    upSize = srv->arg("size").toInt();
    upCrcExpected = strtoul(srv->arg("crc").c_str(), nullptr, 16);
    upName = srv->arg("name");
    if (upSize < 100UL * 1024 || upSize > MAX_SIZE || upSize > RETURN_PATH_BYTES) {
      upErr = F("nieprawidłowy rozmiar pliku");
      return;
    }
    if (!sane(upName)) {
      upErr = F("nieprawidłowa nazwa wersji");
      return;
    }
    FSInfo fi;
    if (!LittleFS.info(fi)) {
      upErr = F("system plików niedostępny");
      return;
    }
    if (fi.totalBytes - fi.usedBytes < upSize + 32UL * 1024) {
      upErr = String(F("za mało miejsca w pamięci plików (wolne ")) + (fi.totalBytes - fi.usedBytes) / 1024 +
              F(" KB) - usuń np. zdjęcia w oryginalnym firmware albo poprzednią kopię");
      return;
    }
    LittleFS.mkdir(OWN_DIR);
    tmp = LittleFS.open(F_TMP, "w");
    if (!tmp) upErr = F("nie można utworzyć pliku");
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upErr.length()) return;
    if (upWritten == 0 && (up.currentSize < 2 || up.buf[0] != 0x1F || up.buf[1] != 0x8B)) {
      upErr = F("oczekiwano pliku .gz");
      return;
    }
    if (upWritten + up.currentSize > upSize) {
      upErr = F("plik większy niż zapowiedziany");
      return;
    }
    if (tmp.write(up.buf, up.currentSize) != up.currentSize) {
      upErr = F("błąd zapisu (brak miejsca?)");
      return;
    }
    upCrc = Boot::gzipCrc(upCrc, up.buf, up.currentSize);
    upWritten += up.currentSize;
  } else if (up.status == UPLOAD_FILE_END) {
    if (tmp) tmp.close();
    if (!upErr.length() && upWritten != upSize) upErr = F("niekompletny plik");
    if (!upErr.length() && upCrc != upCrcExpected) upErr = F("suma kontrolna CRC32 się nie zgadza");
    if (upErr.length()) {
      LittleFS.remove(F_TMP);
      return;
    }
    LittleFS.remove(F_IMG);
    LittleFS.remove(F_INF);
    if (!LittleFS.rename(F_TMP, F_IMG)) {
      upErr = F("nie można zapisać pliku");
      LittleFS.remove(F_TMP);
      return;
    }
    File inf = LittleFS.open(F_INF, "w");
    if (inf) {
      inf.printf("%s\n%lu\n%08lX\n", upName.c_str(), (unsigned long)upSize, (unsigned long)upCrc);
      inf.close();
    }
    upDone = readInfo().present;
    if (!upDone) upErr = F("nie udało się zapisać opisu kopii");
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (tmp) tmp.close();
    LittleFS.remove(F_TMP);
    upErr = F("przesyłanie przerwane");
  }
  yield();
}

void uploadDone() {
  if (upErr.length() || !upDone) return jsonErr(upErr.length() ? upErr : String(F("nie odebrano pliku")));
  json(200, F("{\"ok\":true}"));
}

void handleRestore() {
  if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
  const Info i = readInfo();
  if (!i.present) return jsonErr(F("brak zapisanej kopii oryginału"));
  if (i.size > Ota::maxFile()) return jsonErr(F("kopia nie mieści się w miejscu na aktualizację"));
  std::unique_ptr<uint8_t[]> mem(new (std::nothrow) uint8_t[1024]);
  if (!mem) return jsonErr(F("za mało pamięci"));
  uint8_t* buf = mem.get();
  const size_t BUF = 1024;

  // 1. przebieg: CRC32 (czy plik nie uległ uszkodzeniu) + MD5 dla Updatera
  File f = LittleFS.open(F_IMG, "r");
  if (!f) return jsonErr(F("nie można otworzyć kopii"));
  uint32_t crc = 0, total = 0;
  MD5Builder md5;
  md5.begin();
  while (f.available()) {
    const size_t n = f.read(buf, BUF);
    if (n == 0) break;
    crc = Boot::gzipCrc(crc, buf, n);
    md5.add(buf, n);
    total += n;
    yield();
  }
  f.close();
  md5.calculate();
  if (total != i.size || crc != i.crc) return jsonErr(F("kopia jest uszkodzona (CRC32) - wgraj ją ponownie"));

  if (hookBeforeFlash) hookBeforeFlash();
  if (Boot::room()) {  // stały bootloader wgra kopię wprost z LittleFS
    PGM_P e = Boot::start(false, F_IMG);
    if (e) return jsonErr(FPSTR(e));
    json(200, F("{\"ok\":true}"));
    return Ota::restartSoon();
  }
  // 2. przebieg: zapis do wolnego obszaru flash; bootloader skopiuje obraz dopiero po Update.end()
  if (!Update.begin(i.size, U_FLASH)) return jsonErr(String(F("Updater: ")) + Update.getErrorString());
  Update.setMD5(md5.toString().c_str());
  f = LittleFS.open(F_IMG, "r");
  bool ok = (bool)f;
  while (ok && f.available()) {
    const size_t n = f.read(buf, BUF);
    if (n == 0) break;
    ok = Update.write(buf, n) == n;
    yield();
  }
  if (f) f.close();
  // end(false): niekompletny zapis albo inne MD5 = błąd, nic nie zostaje zlecone bootloaderowi
  if (!ok || !Update.end(false)) {
    const String e = Update.getErrorString();
    if (Update.isRunning()) Update.end(false);
    return jsonErr(String(F("przywracanie przerwane, obecny firmware bez zmian: ")) + e);
  }
  json(200, F("{\"ok\":true}"));
  Ota::restartSoon();
}

void handleDelete() {
  if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
  LittleFS.remove(F_IMG);
  LittleFS.remove(F_INF);
  LittleFS.remove(F_TMP);
  json(200, F("{\"ok\":true}"));
}

}  // namespace

void StockFw::setup(ESP8266WebServer& server, void (*beforeFlash)()) {
  srv = &server;
  hookBeforeFlash = beforeFlash;
  server.on(F("/api/stockfw"), HTTP_GET, handleInfo);
  server.on(F("/api/stockfw"), HTTP_POST, uploadDone, uploadChunk);
  server.on(F("/api/stockfw/restore"), HTTP_POST, handleRestore);
  server.on(F("/api/stockfw/delete"), HTTP_POST, handleDelete);
}
