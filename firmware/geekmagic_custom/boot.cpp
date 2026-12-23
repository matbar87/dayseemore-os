#include "boot.h"
#include <LittleFS.h>
#include <MD5Builder.h>
#include <coredecls.h>
#include <memory>
#include "boot_map.h"
#include "boot_md5.h"
#include "config.h"
#include "lang.h"
#include "ota.h"
#include "settings.h"
#include "web_auth.h"

namespace {
const char* const F_NEW = OWN_DIR "/new.gz";
const char* const F_OLD = OWN_DIR "/old.gz";
const char* const F_CUR = OWN_DIR "/cur.gz";  // plik działającej wersji: przy następnej aktualizacji staje się old.gz
const uint32_t SECTOR = 4096;
const uint32_t SPARE = 32768;  // miejsce, które zostaje w LittleFS na ustawienia

ESP8266WebServer* srv = nullptr;
bool ours = false;             // w sektorze 0 jest nasz bootloader...
bool ready = false;            // ...i zostawił już znak, że działa
bool pending = false;          // ta wersja jest na próbie
bool backup = false;           // zadanie ma poprzednią wersję
bool settled = false;          // porządki po starcie zrobione albo zlecono już kolejną instalację
uint8_t failed = 0;            // 1: nowa wersja nie działała i wróciła ta, 2: plik był uszkodzony
char oldVersion[16];
PGM_P bootError = nullptr;
std::unique_ptr<uint32_t[]> image;  // przesyłany bootloader i zapas na obecny sektor 0
uint32_t received = 0;

// Dostęp do listy bloków pliku: biblioteka LittleFS nie udostępnia lfs_t.
struct PeekFS : fs::FS {
  static lfs_t* lfs() {
    struct Impl : littlefs_impl::LittleFSImpl {
      static lfs_t* get(littlefs_impl::LittleFSImpl* i) { return (i->*(&Impl::getFS))(); }
    };
    return Impl::get(static_cast<littlefs_impl::LittleFSImpl*>((LittleFS.*(&PeekFS::_impl)).get()));
  }
};

bool readJob(boot_job& j) {
  return ESP.flashRead(BOOT_JOB_ADDR, reinterpret_cast<uint32_t*>(&j), sizeof j) && j.magic == BOOT_MAGIC &&
         j.crc == crc32(&j.magic, BOOT_CRC_LEN);
}

// Zeruje pole stanu; sektora nie trzeba kasować.
void clear(uint32_t offset) {
  const uint32_t zero = 0;
  ESP.flashWrite(BOOT_JOB_ADDR + offset, &zero, sizeof zero);
}

bool writeSector(uint32_t addr, const uint32_t* data, uint32_t size) {
  uint32_t back[64];
  for (int left = 3; left--;) {
    ESP.wdtFeed();
    bool same = ESP.flashEraseSector(addr / SECTOR) && ESP.flashWrite(addr, data, size);
    for (uint32_t at = 0; same && at < size; at += sizeof back) {
      const uint32_t n = std::min<uint32_t>(sizeof back, size - at);
      same = ESP.flashRead(addr + at, back, n) && !memcmp(back, data + at / 4, n);
    }
    if (same) return true;
  }
  return false;
}

bool writeJob(boot_job& j) {
  j.magic = BOOT_MAGIC;
  j.crc = crc32(&j.magic, BOOT_CRC_LEN);
  return writeSector(BOOT_JOB_ADDR, reinterpret_cast<uint32_t*>(&j), sizeof j);
}

uint32_t freeSpace() {
  FSInfo fi;
  if (!LittleFS.info(fi)) return 0;
  const uint32_t n = fi.totalBytes - fi.usedBytes;
  return n > SPARE ? n - SPARE : 0;
}

uint32_t fileSize(const char* name) {
  File f = LittleFS.open(name, "r");
  return f ? f.size() : 0;
}

bool mapFile(const char* name, boot_image& im) {
  std::unique_ptr<lfs_file_t> f(new (std::nothrow) lfs_file_t);
  lfs_t* fs = PeekFS::lfs();
  if (!f || lfs_file_open(fs, f.get(), name, LFS_O_RDONLY)) return false;
  const bool ok = !(f->flags & LFS_F_INLINE) && bootMap(im, f->ctz.head, f->ctz.size, [](uint32_t a, uint32_t* d, size_t n) {
    return ESP.flashRead(a, d, n);
  });
  lfs_file_close(fs, f.get());
  return ok;
}

// Czy ten plik to obraz, który teraz działa (prev: który działał przed nim)? Rozstrzygają bloki z zadania: z nich
// bootloader wgrał i sprawdził obraz. Pliki po przerwanej aktualizacji leżą w innych blokach.
bool match(const char* name, bool prev) {
  std::unique_ptr<boot_job> j(new (std::nothrow) boot_job);
  std::unique_ptr<boot_image> f(new (std::nothrow) boot_image);
  if (!ready || !j || !f || !readJob(*j) || (j->rolled ? j->installed : prev) || !mapFile(name, *f)) return false;
  return !memcmp(f.get(), &j->img[prev || !j->rolled], sizeof *f);
}

// Zapas na wypadek braku F_CUR: działający firmware prosto z flash jako .gz bez kompresji.
bool saveOld() {
  const uint32_t size = (ESP.getSketchSize() + SECTOR - 1) & ~(SECTOR - 1), N = 1024;
  if (freeSpace() < size + size / N * 5 + 18) return false;
  File f = LittleFS.open(F_OLD, "w");
  std::unique_ptr<uint32_t[]> buf(new (std::nothrow) uint32_t[N / 4]);
  if (!f || !buf) return false;
  static const uint8_t HEAD[10] PROGMEM = {0x1F, 0x8B, 8, 0, 0, 0, 0, 0, 0, 3};
  uint8_t h[10];
  memcpy_P(h, HEAD, sizeof h);
  bool ok = f.write(h, 10) == 10;
  uint32_t crc = 0;
  for (uint32_t at = 0; ok && at < size; at += N) {
    const uint8_t* d = reinterpret_cast<uint8_t*>(buf.get());
    h[0] = at + N >= size;  // blok nieskompresowany; ostatni ma ustawiony bit końca
    h[1] = 0;
    h[2] = N >> 8;
    h[3] = 0xFF;
    h[4] = ~h[2];
    ok = ESP.flashRead(at, buf.get(), N) && f.write(h, 5) == 5 && f.write(d, N) == N;
    crc = Boot::gzipCrc(crc, d, N);
    yield();
  }
  const uint32_t tail[2] = {crc, size};
  ok = ok && f.write(reinterpret_cast<const uint8_t*>(tail), 8) == 8;
  f.close();
  return ok;
}

void reply(PGM_P error) {
  String j = F("{\"ok\":");
  j += error ? F("false,\"error\":\"") : F("true,\"error\":\"");
  if (error) j += FPSTR(error);
  j += F("\"}");
  srv->send(200, F("application/json"), j);
}

// Zapis sektora 0 to jedyna chwila, w której zanik zasilania unieruchamia urządzenie (kasowanie i zapis 4 KB).
PGM_P install() {
  uint8_t sum[16];
  MD5Builder md5;
  md5.begin();
  md5.add(reinterpret_cast<uint8_t*>(image.get()), SECTOR);
  md5.calculate();
  md5.getBytes(sum);
  if (received != SECTOR || memcmp_P(sum, BOOT_MD5, sizeof sum)) return TRP("to nie jest bootloader tej wersji", "not the bootloader of this version");
  uint32_t* const now = image.get() + SECTOR / 4;
  std::unique_ptr<boot_job> j(new (std::nothrow) boot_job);
  // Ten sam tryb i rozmiar pamięci flash w nagłówku co teraz.
  if (!j || !ESP.flashRead(0, now, SECTOR) || now[0] != image[0]) return TRP("nieznany układ pamięci", "unknown flash layout");
  // Zadanie bez obrazów: bootloader tylko odnotuje w nim, że działa.
  memset(j.get(), 0xFF, sizeof *j);
  j->installed = 0;
  if (!writeJob(*j)) return TRP("błąd zapisu", "write error");
  settled = true;
  if (memcmp(now, image.get(), SECTOR) && !writeSector(0, image.get(), SECTOR)) {
    writeSector(0, now, SECTOR);
    return TRP("błąd zapisu", "write error");
  }
  return nullptr;
}

void upload() {
  HTTPUpload& up = srv->upload();
  if (up.status == UPLOAD_FILE_START) {
    received = 0;
    if (WebAuth::check(*srv)) image.reset(new (std::nothrow) uint32_t[2 * SECTOR / 4]);
  } else if (up.status == UPLOAD_FILE_WRITE && image) {
    if (received + up.currentSize <= SECTOR) memcpy(reinterpret_cast<uint8_t*>(image.get()) + received, up.buf, up.currentSize);
    received += up.currentSize;
  }
}
}  // namespace

uint32_t Boot::gzipCrc(uint32_t crc, const uint8_t* d, size_t n) {
  crc = ~crc;
  while (n--) {
    crc ^= *d++;
    for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320UL & (0 - (crc & 1)));
  }
  return ~crc;
}

void Boot::begin() {
  uint32_t sign[2];
  ours = ESP.flashRead(BOOT_SIGN_AT, sign, sizeof sign) && !memcmp_P(sign, PSTR(BOOT_SIGN), sizeof sign);
  std::unique_ptr<boot_job> j(new (std::nothrow) boot_job);
  if (!ours || !j || !readJob(*j)) return;
  ready = !j->touched || !j->tries[0] || !j->rolled;  // te pola zeruje tylko bootloader
  failed = j->rolled ? 0 : j->touched ? 2 : 1;
  pending = !j->installed && j->confirmed && j->rolled;
  backup = j->img[1].size != 0xFFFFFFFF;
  memcpy(oldVersion, j->version, sizeof oldVersion - 1);
}

void Boot::giveUp() {
  if (!pending || !backup) return;  // w głębokim trybie ratunkowym nie ma LittleFS; plik sprawdzi bootloader
  for (int i = 0; i < BOOT_TRIES; i++) clear(offsetof(boot_job, tries) + 4 * i);
  SafeBoot::forget();
  ESP.restart();
}

void Boot::loop() {
  // Działa: 15 s bez awarii i jest sieć. Bez sieci po 10 minutach (domowe Wi-Fi może akurat nie działać).
  if (settled || Ota::inProgress() || millis() < (WiFi.status() == WL_CONNECTED || settings.noWifi ? STABLE_UPTIME_MS : 600000UL)) return;
  settled = true;
  if (pending) clear(offsetof(boot_job, confirmed));
  pending = false;
  if (match(F_NEW, false)) LittleFS.rename(F_NEW, F_CUR);
  if (match(F_OLD, false)) LittleFS.rename(F_OLD, F_CUR);  // wróciła poprzednia albo przerwano zlecanie następnej
  if (match(F_NEW, true)) LittleFS.rename(F_NEW, F_OLD);   // przerwany ręczny powrót
  LittleFS.remove(F_NEW);
  if (!match(F_OLD, true)) LittleFS.remove(F_OLD);
  if (!match(F_CUR, false)) LittleFS.remove(F_CUR);
}

void Boot::dropNew() { LittleFS.remove(F_NEW); }

uint32_t Boot::room() { return ready ? freeSpace() + fileSize(F_OLD) + fileSize(F_CUR) : 0; }

File Boot::newFile(uint32_t size) {
  LittleFS.remove(F_NEW);
  if (freeSpace() < size) LittleFS.remove(F_OLD);
  if (freeSpace() < size) LittleFS.remove(F_CUR);
  return LittleFS.open(F_NEW, "w");
}

PGM_P Boot::start(bool trial, const char* file) {
  std::unique_ptr<boot_job> j(new (std::nothrow) boot_job);
  if (!j) return TRP("za mało pamięci", "out of memory");
  memset(j.get(), 0xFF, sizeof *j);
  const bool cur = trial && match(F_CUR, false) && LittleFS.rename(F_CUR, F_OLD);
  if (!cur) {
    LittleFS.remove(F_OLD);
    LittleFS.remove(F_CUR);
  }
  if (!trial) {
    j->confirmed = 0;
  } else if ((cur || saveOld()) && mapFile(F_OLD, j->img[1])) {
    strcpy_P(j->version, PSTR(FW_VERSION));
  } else {
    LittleFS.remove(F_OLD);
    memset(&j->img[1], 0xFF, sizeof j->img[1]);
  }
  if (!mapFile(file ? file : F_NEW, j->img[0]) || !writeJob(*j)) {
    if (cur) LittleFS.rename(F_OLD, F_CUR);
    return TRP("błąd zapisu", "write error");
  }
  settled = true;  // loop() nie może już ruszyć pliku ani zadania, które czekają na restart
  return nullptr;
}

void Boot::info(String& j) {
  j += F(",\"boot\":");
  j += ready ? 2 : ours;
  j += F(",\"failed\":");
  j += failed;
  // cur: jest plik działającej wersji (F_NEW: jeszcze przed porządkami po instalacji); free: miejsce na plik następnej obok niego.
  j += F(",\"cur\":");
  j += match(F_CUR, false) || match(F_NEW, false);
  j += F(",\"free\":");
  j += ready ? freeSpace() + fileSize(F_OLD) : 0;
  j += F(",\"old\":\"");
  if (!pending && match(F_OLD, true)) j += oldVersion;
  j += '"';
}

void Boot::setup(ESP8266WebServer& server) {
  srv = &server;
  server.on(F("/api/boot"), HTTP_POST, []() {
    if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
    PGM_P e = image ? install() : TRP("za mało pamięci", "out of memory");
    image.reset();
    reply(e);
    if (!e) Ota::restartSoon();
  }, upload);
  // Poprzednia wersja staje się nową na próbę, a obecna - poprzednią.
  server.on(F("/api/boot/back"), HTTP_POST, []() {
    if (!WebAuth::check(*srv)) return WebAuth::request(*srv);
    PGM_P e = !pending && match(F_OLD, true) && LittleFS.rename(F_OLD, F_NEW) ? nullptr : TRP("brak poprzedniej wersji", "no previous version");
    if (!e && (e = start(true))) LittleFS.rename(F_NEW, F_OLD);
    reply(e);
    if (!e) Ota::restartSoon();
  });
}
