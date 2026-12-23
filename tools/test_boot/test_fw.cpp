// Test całej drogi aktualizacji na PC: kod z firmware (boot.cpp), prawdziwy LittleFS i bootloader na wspólnej pamięci
// flash. Każdy start urządzenia to osobny proces, a zanik zasilania następuje przy kolejnych operacjach na flash.
// test_fw <old.bin> <new.bin> <old.gz> <new.gz> <boot.bin> <część> <liczba części>
#include "stubs.h"
#include <csetjmp>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>
#include "boot.h"
#include "boot_job.h"
#include "boot_md5.h"
#include "config.h"

using Bytes = std::vector<uint8_t>;
#define FL ((uint8_t*)0x60400000)
#define RTC ((uint32_t*)0x60001200)
enum How { POWER = 1, STARTED, RESET, RESTART, IDLE_END, CRASHED };
struct Shared {
  long cut, ops, riskOps;   // riskOps: ile operacji zostawiło sektor 0 w stanie nie do uruchomienia
  int version;              // który obraz działa: 0 uszkodzony, 1 stary, 2 nowy
  char info[256];
};
static Shared* sh;
static Bytes oldRaw, newRaw, oldGz, newGz, bootBin, photo(150000);
uint32_t nowMs = 0;
FakeEsp ESP;
FakeWiFi WiFi;
fs::FS LittleFS;
Settings settings;
namespace Lang { bool pl = false; }

static bool sector0ok() { return !memcmp(FL, bootBin.data(), 4096) || !memcmp(FL, oldRaw.data(), 4096); }
static bool power() {
  sh->ops++;
  return sh->cut > 0 && --sh->cut == 0;
}
static void lose() {
  if (!sector0ok()) sh->riskOps++;
  _exit(POWER);
}
static void doErase(uint32_t a, uint32_t n) {
  if (sh->cut == 1) for (uint32_t i = 0; i < n; i++) FL[a + i] |= rand();
  if (power()) lose();
  memset(FL + a, 0xFF, n);
}
static void doWrite(uint32_t a, const void* d, uint32_t n) {
  const uint32_t m = sh->cut == 1 ? rand() % (n + 1) : n;
  for (uint32_t i = 0; i < m; i++) FL[a + i] &= ((const uint8_t*)d)[i];
  if (power()) lose();
}

// ---- bootloader ----
static jmp_buf env;
extern "C" {
int eboot_main(void);
void leave(int how) { longjmp(env, how); }
int load_app(void) { leave(STARTED); return 0; }
int SPIRead(uint32_t a, void* d, size_t n) { memcpy(d, FL + a, n); return 0; }
int SPIWrite(uint32_t a, void* d, size_t n) { if (a < 4096) abort(); doWrite(a, d, n); return 0; }
int SPIEraseSector(uint32_t s) { if (!s) abort(); doErase(s * 4096, 4096); return 0; }
int ets_printf(const char*, ...) { return 0; }
void ets_wdt_enable(void) {}
void ets_wdt_disable(void) {}
}

// ---- atrapy firmware ----
bool FakeEsp::flashRead(uint32_t a, uint32_t* d, size_t n) { if ((a | n) & 3) abort(); memcpy(d, FL + a, n); return true; }
bool FakeEsp::flashWrite(uint32_t a, const uint32_t* d, size_t n) { if ((a | n) & 3) abort(); doWrite(a, d, n); return true; }
bool FakeEsp::flashEraseSector(uint32_t s) { doErase(s * 4096, 4096); return true; }
uint32_t FakeEsp::getSketchSize() { return sh->version == 2 ? newRaw.size() : oldRaw.size(); }
void FakeEsp::restart() { _exit(RESTART); }
static bool restartAsked = false;
void Ota::restartSoon() { restartAsked = true; }
void MD5Builder::getBytes(uint8_t* out) {  // zamiast MD5: właściwa treść -> właściwa suma
  memset(out, 0, 16);
  if (all.size() == bootBin.size() && !memcmp(all.data(), bootBin.data(), all.size())) memcpy(out, BOOT_MD5, 16);
}

static int rd(const lfs_config*, lfs_block_t b, lfs_off_t o, void* d, lfs_size_t n) { memcpy(d, FL + BOOT_FS_ADDR + b * BOOT_FS_BLOCK + o, n); return 0; }
static int wr(const lfs_config*, lfs_block_t b, lfs_off_t o, const void* d, lfs_size_t n) { doWrite(BOOT_FS_ADDR + b * BOOT_FS_BLOCK + o, d, n); return 0; }
static int er(const lfs_config*, lfs_block_t b) { doErase(BOOT_FS_ADDR + b * BOOT_FS_BLOCK, BOOT_FS_BLOCK); return 0; }
static int sy(const lfs_config*) { return 0; }
static lfs_config C;
bool fs::FS::begin() {
  C.read = rd, C.prog = wr, C.erase = er, C.sync = sy;
  C.read_size = C.prog_size = C.cache_size = C.lookahead_size = 64;
  C.block_size = BOOT_FS_BLOCK, C.block_count = (BOOT_JOB_ADDR - BOOT_FS_ADDR) / BOOT_FS_BLOCK, C.block_cycles = 16;
  _impl = std::make_shared<littlefs_impl::LittleFSImpl>();
  return !lfs_mount(raw(), &C);
}
lfs_t* fs::FS::raw() { return &static_cast<littlefs_impl::LittleFSImpl*>(_impl.get())->l; }
bool fs::FS::info(FSInfo& i) {
  i.totalBytes = C.block_count * BOOT_FS_BLOCK;
  const int used = lfs_fs_size(raw());
  i.usedBytes = used * BOOT_FS_BLOCK;
  return used >= 0;
}

static bool has(const char* text) { return strstr(sh->info, text); }

// ---- jeden start urządzenia ----
enum Do { IDLE, CRASH, RESCUE, OFFLINE, INSTALL, UPDATE, FOREIGN, BACK, STOCK, FILL, TIGHT };

static void post(ESP8266WebServer& s, ESP8266WebServer::Route& r, const Bytes& body) {
  if (r.upload) {
    s.up.status = UPLOAD_FILE_START, r.upload();
    for (size_t at = 0; at < body.size(); at += s.up.currentSize) {
      s.up.status = UPLOAD_FILE_WRITE;
      s.up.currentSize = std::min<size_t>(1460, body.size() - at);
      memcpy(s.up.buf, &body[at], s.up.currentSize), r.upload();
    }
    s.up.status = UPLOAD_FILE_END, r.upload();
  }
  r.done();
}
static void fail(const char* what) { snprintf(sh->info, sizeof sh->info, "%s", what), _exit(CRASHED + 1); }

static void firmware(Do act, const Bytes* gz) {
  if (!LittleFS.begin()) fail("LittleFS się nie montuje");
  File p = LittleFS.open("/photo", "r");
  Bytes b(photo.size() + 1);
  if (!p || p.read(b.data(), b.size()) != photo.size() || memcmp(b.data(), photo.data(), photo.size())) fail("zniszczone zdjęcie użytkownika");
  p.close();
  Boot::begin();
  if (sh->version == 1 && (act == CRASH || act == RESCUE || act == OFFLINE)) act = IDLE;  // zawodzi tylko nowa wersja
  if (act == RESCUE) Boot::giveUp();
  if (act == CRASH || act == RESCUE) _exit(CRASHED);
  ESP8266WebServer server;
  Boot::setup(server);
  nowMs = 20000;
  WiFi.online = act != OFFLINE;
  // Wysyłanie zaczęte w pierwszych 15 s: porządki po starcie wypadają dopiero między zleceniem instalacji a restartem.
  if (act != UPDATE && act != FOREIGN && act != STOCK && act != BACK) Boot::loop();
  if (act == UPDATE || act == FOREIGN) {
    if (Boot::room() < gz->size()) fail("brak miejsca");
    File f = Boot::newFile(gz->size());
    if (f.write(gz->data(), gz->size()) != gz->size()) fail("zapis pliku");
    f.close();
    if (const char* e = Boot::start(act == UPDATE)) fail(e);
    Boot::loop();
    ESP.restart();
  }
  if (act == STOCK) {
    File f = LittleFS.open("/custom/stock.gz", "w");
    f.write(gz->data(), gz->size());
    f.close();
    if (const char* e = Boot::start(false, "/custom/stock.gz")) fail(e);
    Boot::loop();
    ESP.restart();
  }
  if (act == FILL || act == TIGHT) {  // zostaje miejsce na nową wersję, ale nie na kopię obecnej; TIGHT: na pliki obu
    const uint32_t leave = 32768 + (act == FILL ? gz->size() + 24576 : oldGz.size() + newGz.size() + 16384);
    for (int i = 0;; i++) {
      FSInfo fi;
      LittleFS.info(fi);
      if (fi.totalBytes - fi.usedBytes < leave) break;
      File f = LittleFS.open(("/image" + std::to_string(i)).c_str(), "w");
      Bytes junk(8000, i);
      f.write(junk.data(), junk.size());
    }
  }
  if (act == INSTALL) post(server, server.boot, *gz);
  if (act == BACK) post(server, server.back, {});
  Boot::loop();
  if (restartAsked) ESP.restart();
  String j;
  Boot::info(j);
  snprintf(sh->info, sizeof sh->info, "%s%s", j.c_str(), server.answer.c_str());
  _exit(IDLE_END);
}

static int problems = 0;
static const char* scenario = "";
static void bad(const char* what, long k) {
  if (problems++ < 12) printf("  BLAD [%s, zanik %ld]: %s | %s\n", scenario, k, what, sh->info), fflush(stdout);
}

static bool is(const Bytes& raw) { return !memcmp(FL + 4096, &raw[4096], raw.size() - 4096); }
static bool isStock = false;  // działa firmware, które nic nie wie o zadaniach

// Zwraca, jak skończył się start; sh->version mówi, co wystartowało.
static int cycle(Do act = IDLE, const Bytes* gz = nullptr) {
  fflush(stdout);
  const pid_t pid = fork();
  if (!pid) {
    alarm(60);
    if (!memcmp(FL, bootBin.data(), 4096)) {
      const int how = setjmp(env);
      if (!how) eboot_main();
      if (how != STARTED) _exit(how);
    } else if (memcmp(FL, oldRaw.data(), 4096)) {
      sh->version = 0;
      _exit(RESET);
    }
    sh->version = is(newRaw) ? 2 : is(oldRaw) ? 1 : 0;
    if (!sh->version) _exit(RESET);
    if (isStock) _exit(IDLE_END);
    firmware(act, gz);
  }
  int st;
  waitpid(pid, &st, 0);
  if (!WIFEXITED(st)) return bad("wyjątek w programie", -1), -1;
  const int how = WEXITSTATUS(st);
  if (how == POWER) for (int i = 0; i < 32; i++) RTC[i] = rand();
  return how;
}

static Bytes base, ready, updated;  // stany początkowe pamięci
static void restore(const Bytes& f) { memcpy(FL, f.data(), f.size()), sh->cut = sh->ops = 0, isStock = false; }
static Bytes snap() { return Bytes(FL, FL + (4 << 20)); }

// Po zaniku: kolejne spokojne starty muszą dojść do kompletnej, działającej wersji.
static void settle(long k, Do act = IDLE) {
  int how = 0;
  for (int i = 0; i < 8; i++) {
    how = cycle(act);
    if (how != POWER && !sh->version) return bad("urządzenie nie startuje", k);
    if (how > CRASHED) return bad("błąd firmware", k);
  }
  if (how != IDLE_END && how != CRASHED) bad("nie doszło do działającej wersji", k);
}

int main(int argc, char** argv) {
  auto load = [](const char* p) {
    FILE* f = fopen(p, "rb");
    if (!f) exit(2);
    Bytes b;
    for (int c; (c = fgetc(f)) != EOF;) b.push_back(c);
    fclose(f);
    return b;
  };
  if (argc != 8) return 2;
  oldRaw = load(argv[1]), newRaw = load(argv[2]), oldGz = load(argv[3]), newGz = load(argv[4]), bootBin = load(argv[5]);
  for (Bytes* raw : {&oldRaw, &newRaw}) memset(&(*raw)[4000], 0xAA, 96);  // sektor 0 inny niż nasz: zwykły bootloader
  const int part = atoi(argv[6]), parts = atoi(argv[7]);
  if (mmap((void*)0x60000000, 16 << 20, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != (void*)0x60000000) return 2;
  sh = (Shared*)mmap(nullptr, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  srand(7);
  for (auto& b : photo) b = rand();
  memset(FL, 0xFF, 4 << 20);
  memcpy(FL, oldRaw.data(), oldRaw.size());
  // Świeży LittleFS ze zdjęciem użytkownika.
  LittleFS.begin();
  if (lfs_format(LittleFS.raw(), &C) || !LittleFS.begin()) return 2;
  lfs_mkdir(LittleFS.raw(), "/custom");
  { File f = LittleFS.open("/photo", "w"); f.write(photo.data(), photo.size()); }
  base = snap();

  scenario = "wgranie bootloadera";
  if (cycle() != IDLE_END || !has("\"boot\":0") || !has("\"free\":0")) bad("stan przed wgraniem", 0);
  Bytes wrong = bootBin;
  wrong[100] ^= 1;
  if (cycle(INSTALL, &wrong) != IDLE_END || !has("false") || memcmp(FL, oldRaw.data(), 4096)) bad("przyjęty zły bootloader", 0);
  sh->ops = 0;
  if (cycle(INSTALL, &bootBin) != RESTART) bad("bez restartu", 0);
  const long installOps = sh->ops;
  if (memcmp(FL, bootBin.data(), 4096)) bad("sektor 0", 0);
  if (cycle() != IDLE_END || !has("\"boot\":2") || !has("\"failed\":0") || !has("\"old\":\"\"")) bad("bootloader nie zostawił znaku", 0);
  ready = snap();
  if (!part) {
    sh->riskOps = 0;
    for (long k = 1; k <= installOps; k++) {
      restore(base), sh->cut = k, srand(k);
      cycle(INSTALL, &bootBin);
      if (sector0ok()) settle(k);
    }
    printf("  wgranie bootloadera: operacji %ld, z tego groźny zanik tylko przy %ld\n", installOps, sh->riskOps);
    if (sh->riskOps > 2) bad("za długie okno ryzyka", 0);
  }

  auto flow = [&](const char* name, const Bytes& from, Do act, const Bytes* gz, Do after, int wantVersion, const char* wantInfo) {
    scenario = name;
    restore(from);
    if (cycle(act, gz) != RESTART) bad("aktualizacja odrzucona", 0);
    settle(0, after);
    if (cycle() != IDLE_END) bad("nie doszło do działającej wersji", 0);
    const long all = sh->ops;
    if (sh->version != wantVersion || !has(wantInfo)) bad("zły wynik", 0);
    const Bytes end = snap();
    restore(from);
    const bool fromNew = is(newRaw);
    long runs = 0, kept = 0, noFile = 0;
    // Zanik przy każdej operacji (gęsto na początku i końcu), potem jeszcze jeden chwilę później.
    for (long k = 1; k <= all; k++) {
      if (k % parts != part || !(k < 40 || k > all - 400 || k / parts % 5 == 0)) continue;
      restore(from), srand(k);
      sh->cut = k;
      cycle(act, gz);
      if (sh->cut == 0 && k % 3) sh->cut = k % 3 * 7;
      settle(k, after);
      sh->cut = 0;
      settle(k);
      kept += sh->version != wantVersion;
      noFile += !has("\"cur\":1");
      // Panel nie może proponować niekompletnej poprzedniej wersji.
      if (sh->version && !has("\"old\":\"\"")) {
        if (cycle(BACK) != RESTART) bad("poprzednia wersja nie do przywrócenia", k);
        settle(k);
        if (!has("\"failed\":0")) bad("poprzednia wersja uszkodzona", k);
        runs++;
        continue;
      }
      if (sh->version != wantVersion && !is(fromNew ? newRaw : oldRaw)) bad("inna wersja", k);
      runs++;
    }
    printf("  %s: operacji %ld, prób z zanikiem %ld (bez zmiany wersji: %ld, bez pliku działającej: %ld)\n", name, all, runs, kept, noFile), fflush(stdout);
    return end;
  };
  updated = flow("aktualizacja", ready, UPDATE, &newGz, IDLE, 2, "\"failed\":0,\"cur\":1");
  if (!has("\"old\":\"" FW_VERSION "\"")) bad("brak poprzedniej wersji", 0);
  flow("nowa wersja się zawiesza", ready, UPDATE, &newGz, CRASH, 1, "\"failed\":1");
  flow("tryb ratunkowy nowej wersji", ready, UPDATE, &newGz, RESCUE, 1, "\"failed\":1");
  flow("nowa wersja bez sieci", ready, UPDATE, &newGz, OFFLINE, 1, "\"failed\":1");
  flow("ręczny powrót do poprzedniej", updated, BACK, nullptr, IDLE, 1, "\"old\":\"" FW_VERSION "\"");

  flow("druga aktualizacja", updated, UPDATE, &oldGz, IDLE, 1, "\"old\":\"" FW_VERSION "\"");
  flow("druga wersja się zawiesza", updated, UPDATE, &oldGz, CRASH, 1, "\"cur\":1");

  // Jak na urządzeniu z plikami oryginału: miejsca jest na dwa pliki .gz, ale nie na kopię nowszej wersji bez kompresji.
  scenario = "mało miejsca";
  restore(ready);
  cycle(TIGHT);
  if (cycle(UPDATE, &newGz) != RESTART) bad("odrzucona", 0);
  settle(0);
  if (sh->version != 2 || !has("\"cur\":1")) bad("pierwsza aktualizacja", 0);
  const Bytes small = snap();
  const Bytes both = flow("mało miejsca, druga aktualizacja", small, UPDATE, &oldGz, IDLE, 1, "\"old\":\"" FW_VERSION "\"");
  scenario = "mało miejsca, trzecia aktualizacja";
  restore(both);
  if (cycle(UPDATE, &newGz) != RESTART) bad("odrzucona", 0);
  settle(0);
  if (sh->version != 2 || !has("\"cur\":1") || !has("\"old\":\"" FW_VERSION "\"")) bad("zły wynik", 0);

  scenario = "obcy firmware";
  restore(ready);
  if (cycle(FOREIGN, &newGz) != RESTART) bad("odrzucony", 0);
  isStock = true;
  for (int i = 0; i < 12; i++) if (cycle() != IDLE_END || sh->version != 2) bad("wrócił sam", i);
  scenario = "kopia oryginału";
  restore(updated);
  if (cycle(STOCK, &oldGz) != RESTART) bad("odrzucona", 0);
  isStock = true;
  for (int i = 0; i < 12; i++) if (cycle() != IDLE_END || sh->version != 1) bad("nie wgrana", i);
  scenario = "uszkodzony plik";
  Bytes broken = newGz;
  broken[broken.size() / 2] ^= 4;
  restore(ready);
  cycle(UPDATE, &broken);
  settle(0);
  if (sh->version != 1 || !has("\"failed\":2")) bad("nie wykryty", 0);
  scenario = "brak miejsca na poprzednią wersję";
  restore(ready);
  cycle(FILL, &newGz);
  if (cycle(UPDATE, &newGz) != RESTART) bad("odrzucona", 0);
  settle(0);
  if (sh->version != 2 || !has("\"old\":\"\"")) bad("zły wynik", 0);
  printf(problems ? "BLEDY: %d\n" : "OK\n", problems);
  return problems ? 1 : 0;
}
