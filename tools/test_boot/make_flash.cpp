// Buduje obraz całej pamięci flash (4 MB) do testu bootloadera: stary firmware, nasz bootloader i prawdziwy LittleFS
// z pofragmentowanymi plikami nowej i poprzedniej wersji.
// make_flash <boot.bin> <stary.bin> <nowy.gz> <poprzedni.gz> <wyjście>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
extern "C" {
#include "lfs.h"
uint32_t crc_update(uint32_t crc, const uint8_t* data, size_t length);
}
#include "boot_map.h"

using Bytes = std::vector<uint8_t>;
static Bytes F(4 << 20, 0xFF);

static void die(const char* m) { fprintf(stderr, "make_flash: %s\n", m); exit(2); }

static Bytes load(const char* p) {
  FILE* f = fopen(p, "rb");
  if (!f) die(p);
  Bytes b;
  for (int c; (c = fgetc(f)) != EOF;) b.push_back(c);
  fclose(f);
  return b;
}

static int rd(const lfs_config*, lfs_block_t b, lfs_off_t o, void* d, lfs_size_t n) { memcpy(d, &F[BOOT_FS_ADDR + b * BOOT_FS_BLOCK + o], n); return 0; }
static int wr(const lfs_config*, lfs_block_t b, lfs_off_t o, const void* d, lfs_size_t n) { memcpy(&F[BOOT_FS_ADDR + b * BOOT_FS_BLOCK + o], d, n); return 0; }
static int er(const lfs_config*, lfs_block_t b) { memset(&F[BOOT_FS_ADDR + b * BOOT_FS_BLOCK], 0xFF, BOOT_FS_BLOCK); return 0; }
static int sy(const lfs_config*) { return 0; }

static lfs_t L;
static lfs_config C;

static bool put(const char* n, const Bytes& d) {
  lfs_file_t f;
  if (lfs_file_open(&L, &f, n, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC)) return false;
  const bool ok = lfs_file_write(&L, &f, d.data(), d.size()) == (lfs_ssize_t)d.size();
  return !lfs_file_close(&L, &f) && ok;
}

static int map(const char* n, boot_image& im) {
  lfs_file_t f;
  if (lfs_file_open(&L, &f, n, LFS_O_RDONLY)) die(n);
  if (!bootMap(im, f.ctz.head, f.ctz.size, [](uint32_t a, void* d, size_t l) { memcpy(d, &F[a], l); return true; })) die("bootMap");
  Bytes back(f.ctz.size), direct;
  if (lfs_file_read(&L, &f, back.data(), back.size()) != (lfs_ssize_t)back.size()) die("read");
  lfs_file_close(&L, &f);
  int jumps = 0;
  for (uint32_t i = 0; direct.size() < back.size(); i++) {
    const uint32_t h = bootBlockHead(i), a = BOOT_FS_ADDR + im.blk[i] * BOOT_FS_BLOCK;
    for (uint32_t k = h; k < BOOT_FS_BLOCK && direct.size() < back.size(); k++) direct.push_back(F[a + k]);
    jumps += i && im.blk[i] != im.blk[i - 1] + 1;
  }
  if (direct != back) die("lista bloków nie daje treści pliku");
  return jumps;
}

int main(int argc, char** argv) {
  if (argc != 6) die("argumenty");
  const Bytes boot = load(argv[1]), old = load(argv[2]), next = load(argv[3]), prev = load(argv[4]);
  if (boot.size() != 4096) die("boot.bin");
  memcpy(&F[0], old.data(), old.size());
  memcpy(&F[0], boot.data(), 4096);
  C.read = rd, C.prog = wr, C.erase = er, C.sync = sy;
  C.read_size = C.prog_size = C.cache_size = C.lookahead_size = 64;
  C.block_size = BOOT_FS_BLOCK, C.block_count = (BOOT_JOB_ADDR - BOOT_FS_ADDR) / BOOT_FS_BLOCK, C.block_cycles = 16;
  if (lfs_format(&L, &C) || lfs_mount(&L, &C)) die("mount");
  // Jak po latach dodawania i usuwania zdjęć: pamięć zapełniona do końca, potem usunięty co drugi plik.
  srand(5);
  char name[16];
  int n = 0;
  for (bool ok = true; ok; n++) {
    Bytes junk(200 + rand() % 24000);
    for (auto& b : junk) b = rand();
    snprintf(name, sizeof name, "z%d", n);
    ok = put(name, junk);
  }
  for (int i = n - 1; i >= 0; i -= 2) {
    snprintf(name, sizeof name, "z%d", i);
    lfs_remove(&L, name);
  }
  if (!put("new.gz", next) || !put("prev.gz", prev)) die("LittleFS: brak miejsca");
  boot_job job;
  memset(&job, 0xFF, sizeof job);
  job.magic = BOOT_MAGIC;
  strncpy(job.version, "test", sizeof job.version);
  const int jumps = map("new.gz", job.img[0]) + map("prev.gz", job.img[1]);
  job.crc = crc_update(0xFFFFFFFF, (const uint8_t*)&job.magic, BOOT_CRC_LEN);
  memcpy(&F[BOOT_JOB_ADDR], &job, sizeof job);
  // Ten sam plik także w wolnym miejscu za firmware, jak zapisuje go Updater z Arduino.
  const uint32_t at = BOOT_FS_ADDR - ((next.size() + 4095) & ~4095u);
  memcpy(&F[at], next.data(), next.size());
  FILE* f = fopen(argv[5], "wb");
  if (!f || fwrite(F.data(), 1, F.size(), f) != F.size() || fclose(f)) die("zapis");
  printf("make_flash: %d skoków między blokami\n", jumps);
}
