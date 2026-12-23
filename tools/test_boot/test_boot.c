// Test bootloadera z zanikiem zasilania przy każdej operacji na flash. Ta sama treść działa w dwóch wersjach:
//   * PC: bootloader/boot.c skompilowany z kontrolą pamięci (ASan, UBSan),
//   * QEMU: gotowe binarium bootloader/boot.bin na emulowanym procesorze lx106, z namiastką funkcji z ROM (rom.S).
#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "boot_job.h"
#include "eboot_command.h"

// Te same adresy na PC (mmap) i w emulatorze.
#define F ((uint8_t*)0x60400000)     // pamięć flash
#define F0 ((uint8_t*)0x51000000)    // jej stan początkowy
#define OLD ((uint8_t*)0x51800000)   // surowe obrazy: długość (4 B) i treść
#define NEW ((uint8_t*)0x51A00000)
#define ARG ((uint32_t*)0x51C00000)  // [0]: część, [1]: liczba części, [2]: co ile operacji zanik (1: wszędzie)
#define SIZE (4u << 20)

extern uint32_t crc_update(uint32_t crc, const uint8_t* data, size_t length);
enum { POWER = 1, STARTED, RESET };   // jak skończył się start
void leave(int how);                  // przerywa bootloader
int boot(void);                       // uruchamia bootloader od początku
void say(const char* s);
void finish(int code);

static long cut;       // zanik przy tej operacji (0: bez zaniku)
static long ops;
static bool small;     // odczyt i zapis powyżej 1 MB się nie udają
static uint32_t seed;
static uint8_t dirty[1024];  // sektory do przywrócenia przed następną próbą
int problems;

static uint32_t rnd(void) { return (seed = seed * 1664525u + 1013904223u) >> 8; }

static void num(long v) {
  char b[12], *p = b + 11;
  *p = 0;
  do *--p = '0' + v % 10; while (v /= 10);
  say(p);
}

static void bad(const char* what, long k, int second) {
  if (problems++ < 10) say("  BLAD: "), say(what), say(", zanik "), num(k), say("/"), num(second), say("\n");
}

static bool power(void) {
  ops++;
  return cut > 0 && --cut == 0;
}

static void touch(uint32_t a, uint32_t n) {
  for (uint32_t s = a / 4096; s <= (a + n - 1) / 4096; s++) dirty[s] = 1;
}

// Bootloader może zmieniać tylko firmware (bez własnego sektora 0) i sektor zadania.
static void allowed(uint32_t a, uint32_t n) {
  if (!((a >= 4096 && a + n <= BOOT_FS_ADDR) || (a >= BOOT_JOB_ADDR && a + n <= BOOT_JOB_ADDR + 4096))) bad("zapis poza firmware i zadaniem", a, n);
  touch(a, n);
}

// ---- funkcje z ROM ----
int romRead(uint32_t a, void* d, uint32_t n) {
  if ((uintptr_t)d & 3) bad("niewyrównany odczyt", a, n);
  if (a + n > (small ? SIZE / 4 : SIZE)) return 1;
  memcpy(d, F + a, n);
  return 0;
}
int romErase(uint32_t s) {
  allowed(s * 4096, 4096);
  if (small && s >= 256) return 1;
  uint8_t* p = F + s * 4096;
  if (cut == 1)
    for (int i = 0; i < 4096; i++) p[i] |= rnd();
  if (power()) leave(POWER);
  memset(p, 0xFF, 4096);
  return 0;
}
int romWrite(uint32_t a, const void* d, uint32_t n) {
  if ((a | n | (uintptr_t)d) & 3) bad("niewyrównany zapis", a, n);
  if (small && a + n > SIZE / 4) return 1;
  allowed(a, n);
  const uint32_t m = cut == 1 ? rnd() % (n + 1) : n;
  for (uint32_t i = 0; i < m; i++) F[a + i] &= ((const uint8_t*)d)[i];
  if (power()) leave(POWER);
  return 0;
}

// ---- scenariusze ----
static uint32_t word(const uint8_t* p) { uint32_t v; memcpy(&v, p, 4); return v; }
static bool is(const uint8_t* image) { return !memcmp(F + 4096, image + 4 + 4096, word(image) - 4096); }
static struct boot_job* flashJob(uint8_t* f) { return (struct boot_job*)(f + BOOT_JOB_ADDR); }
static void seal(struct boot_job* j) { j->crc = crc_update(0xFFFFFFFF, (const uint8_t*)&j->magic, BOOT_CRC_LEN); }

enum { FAIL, WORK, LINEAR, LINEAR_RAW, HEAD, MIDDLE, HALF, BAD_PREV, ALONE, NO_JOB, PROOF, SMALL, KINDS };
static const char* const NAMES[KINDS] = {"nowa wersja nie działa", "nowa wersja działa", "obraz ciągły .gz", "obraz ciągły .bin",
  "zły początek pliku", "zły środek pliku", "zły plik po rozpoczęciu", "zła poprzednia wersja", "bez poprzedniej wersji", "bez zadania", "próba bootloadera", "flash tylko 1 MB"};

static void command(uint32_t src, uint32_t size) {
  struct eboot_command c;
  memset(&c, 0, sizeof c);
  c.action = ACTION_COPY_RAW;
  c.args[0] = src;
  c.args[2] = size;
  eboot_command_write(&c);
}

static uint32_t gzAt, gzSize;

static void prepare(int kind) {
  for (int s = 0; s < 1024; s++)
    if (dirty[s]) memcpy(F + s * 4096, F0 + s * 4096, 4096), dirty[s] = 0;
  struct boot_job j;
  memcpy(&j, flashJob(F0), sizeof j);
  gzSize = j.img[0].size;
  gzAt = BOOT_FS_ADDR - ((gzSize + 4095) & ~4095u);
  for (int i = 0; i < 32; i++) RTC_MEM[i] = rnd();
  uint32_t spoil = 0;
  if (kind == HEAD) spoil = BOOT_FS_ADDR + j.img[0].blk[0] * BOOT_FS_BLOCK;
  if (kind == MIDDLE || kind == HALF) spoil = BOOT_FS_ADDR + j.img[0].blk[2] * BOOT_FS_BLOCK + 900;
  if (kind == BAD_PREV) spoil = BOOT_FS_ADDR + j.img[1].blk[1] * BOOT_FS_BLOCK + 5000;
  if (spoil) F[spoil] ^= 1, touch(spoil, 1);
  if (kind == HALF) j.touched = 0, memcpy(F + 4096, NEW + 4 + 4096, 20480), memset(F + 24576, 0xFF, 4096), touch(4096, 24576);
  if (kind == ALONE || kind == PROOF) memset(&j.img[1], 0xFF, sizeof j.img[1]);
  if (kind == PROOF) memset(&j.img[0], 0xFF, sizeof j.img[0]), j.installed = 0;
  seal(&j);
  if (kind == NO_JOB) j.crc ^= 1;
  if (kind == LINEAR || kind == LINEAR_RAW || kind == SMALL) memset(&j, kind == LINEAR ? 0xFF : rnd(), sizeof j);
  memcpy(flashJob(F), &j, sizeof j);
  touch(BOOT_JOB_ADDR, 4096);
  if (kind == LINEAR_RAW) {
    const uint32_t n = word(NEW), at = BOOT_FS_ADDR - ((n + 4095) & ~4095u);
    memcpy(F + at, NEW + 4, n);
    touch(at, n);
    command(at, n);
  } else if (kind == LINEAR || kind == SMALL) {
    command(gzAt, gzSize);
  }
  small = kind == SMALL;
}

// Dziesięć startów, w pierwszym zanik przy operacji k, w następnym przy operacji second.
static void run(int kind, long k, int second) {
  prepare(kind);
  seed = k * 8 + second + 1;
  ops = 0;
  cut = k;
  int starts = 0, news = 0, resets = 0;
  bool garbage = false;
  for (int b = 0; b < 10; b++) {
    const int how = boot();
    if (how == POWER) {
      for (int i = 0; i < 32; i++) RTC_MEM[i] = rnd();
      cut = second;
      second = 0;
      continue;
    }
    if (how == RESET) {
      resets++;
      continue;
    }
    starts++;
    const bool isNew = is(NEW);
    if (!isNew && !is(OLD)) garbage = true;
    news += isNew;
    if (kind == WORK && isNew) {  // to robi działające firmware
      uint32_t zero = 0;
      const long keep = cut;
      cut = 0;
      romWrite(BOOT_JOB_ADDR + offsetof(struct boot_job, confirmed), &zero, 4);
      cut = keep;
    }
  }
  const struct boot_job* j = flashJob(F);
  const bool isNew = is(NEW), isOld = is(OLD);
  const bool lost = k > 0 && !news;  // zanik przed zapisaniem zadania z polecenia: zostaje stary firmware
  if (garbage) bad("start uszkodzonego firmware", k, second);
  if (resets) bad("reset zamiast startu", k, second);
  if (!starts) bad("brak startu", k, second);
  switch (kind) {
    case FAIL:
      if (!isOld || j->rolled) bad("nie wróciła poprzednia wersja", k, second);
      if (news < 1 || news > BOOT_TRIES) bad("zła liczba prób nowej wersji", k, second);
      break;
    case HALF:
      if (!isOld || j->rolled || news) bad("nie wróciła poprzednia wersja", k, second);
      break;
    case BAD_PREV:
      if (!isNew || j->rolled) bad("nowa wersja nie została", k, second);
      break;
    case WORK: case ALONE:
      if (!isNew || !j->rolled) bad("nowa wersja nie została", k, second);
      break;
    case LINEAR: case LINEAR_RAW: case SMALL:
      if (!isNew && !(lost && isOld)) bad("obraz nie został wgrany", k, second);
      break;
    case HEAD: case MIDDLE:
      if (!isOld || j->touched == 0 || (!k && j->rolled)) bad("zły plik coś zmienił", k, second);
      break;
    case NO_JOB:
      if (!isOld || ops) bad("zapis bez zadania", k, second);
      break;
    case PROOF:
      if (!isOld || j->tries[0] || (!k && ops != BOOT_TRIES)) bad("brak znaku od bootloadera", k, second);
      break;
  }
}

void tests(void) {
  long total = 0;
  memset(dirty, 1, sizeof dirty);
  for (int kind = 0; kind < KINDS; kind++) {
    // Tak duży surowy obraz nie zmieści się obok działającego firmware, więc firmware go nie przyjmie.
    if (kind == LINEAR_RAW && word(NEW) + word(OLD) > BOOT_FS_ADDR - 8192) continue;
    run(kind, 0, 0);
    const long all = ops;
    long runs = 1;
    if (kind != NO_JOB && kind != SMALL)
      for (long k = 1; k <= all; k++)
        if (k % ARG[1] == ARG[0] && (k / ARG[1] % ARG[2] == 0 || k < 6 || k > all - 6))
          for (int second = 0; second < 4; second += ARG[2] > 1 ? 3 : 1) run(kind, k, second), runs++;
    say("  "), say(NAMES[kind]), say(": operacji "), num(all), say(", prób "), num(runs), say("\n");
    total += runs;
  }
  say(problems ? "BLEDY: " : "OK, prób: "), num(problems ? problems : total), say("\n");
  finish(problems ? 1 : 0);
}

#ifndef __XTENSA__
// ---- PC ----
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
static jmp_buf env;
void leave(int how) { longjmp(env, how); }
int eboot_main(void);
int boot(void) {
  const int how = setjmp(env);
  if (!how) eboot_main();
  return how;
}
void say(const char* s) { fputs(s, stdout); }
void finish(int code) { exit(code); }
int load_app(void) { leave(STARTED); return 0; }
int SPIRead(uint32_t a, void* d, size_t n) { return romRead(a, d, n); }
int SPIWrite(uint32_t a, void* d, size_t n) { return romWrite(a, d, n); }
int SPIEraseSector(uint32_t s) { return romErase(s); }
int ets_printf(const char* f, ...) { return 0; }
void ets_wdt_enable(void) {}
void ets_wdt_disable(void) {}

static uint32_t file(const char* p, uint8_t* to) {
  FILE* f = fopen(p, "rb");
  if (!f) exit(2);
  const uint32_t n = fread(to, 1, SIZE, f);
  fclose(f);
  return n;
}
int main(int argc, char** argv) {
  for (uintptr_t a = 0x51000000; a <= 0x60000000; a += 0x0F000000)
    if (mmap((void*)a, 16 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0) != (void*)a) exit(2);
  if (argc != 7 || file(argv[1], F0) != SIZE) exit(2);
  file(argv[2], OLD);
  file(argv[3], NEW);
  for (int i = 0; i < 3; i++) ARG[i] = atoi(argv[4 + i]);
  tests();
}
#else
// ---- QEMU ----
static int simcall(int no, int a, int b, int c) {
  register int r2 asm("a2") = no;
  register int r3 asm("a3") = a;
  register int r4 asm("a4") = b;
  register int r5 asm("a5") = c;
  asm volatile("simcall" : "+r"(r2), "+r"(r3) : "r"(r4), "r"(r5) : "memory");
  return r2;
}
void say(const char* s) { simcall(4, 1, (int)s, strlen(s)); }
void finish(int code) { simcall(1, code, 0, 0); while (1) {} }

typedef struct { uint32_t address, size; } section;
void saveAndBoot(uint32_t entry);
int howLeft;
// Bootloader skończył wczytywać firmware i skoczył do niego: w RAM musi być dokładnie to, co we flash.
void started(void) {
  uint32_t pos = 0x1000 + 8;
  for (int i = 0; i < F[0x1001]; i++) {
    section s;
    memcpy(&s, F + pos, 8);
    pos += 8;
    if (s.address < 0x40200000) {
      const uint8_t *ram = (uint8_t*)s.address, *want = F + pos;
      const uint32_t entry = word(F + 0x1004) - s.address;
      for (uint32_t k = 0; k < s.size; k++)
        if (ram[k] != want[k] && !(k - entry < 3)) {
          bad("firmware źle wczytany do RAM", s.address, k);
          break;
        }
    }
    pos += s.size;
  }
  leave(STARTED);
}
int apiRead(uint32_t a, void* d, uint32_t n) {
  const int r = romRead(a, d, n);
  const uint32_t entry = word(F + 0x1004), to = (uint32_t)d;
  // Pierwsza instrukcja firmware -> call0 do landing (rom.S).
  if (!r && to >= 0x40100000 && to < 0x40110000 && entry - to < n) {
    const uint32_t code = (((0x40140000 - (entry & ~3u) - 4) >> 2) << 6) | 5;
    memcpy((void*)entry, &code, 3);
  }
  return r;
}
void swReset(void) { leave(RESET); }
void crash(uint32_t cause, uint32_t pc) { bad("wyjątek procesora (przyczyna, PC)", cause, pc), finish(3); }

// Tak robi ROM po resecie: wczytuje segmenty z sektora 0 i skacze do bootloadera.
int boot(void) {
  memset((void*)0x3FFE8000, 0xA5, 0x13000);
  uint32_t pos = 8;
  uint8_t sum = 0xEF;
  for (int i = 0; i < F[1]; i++) {
    section s;
    memcpy(&s, F + pos, 8);
    pos += 8;
    memcpy((void*)s.address, F + pos, s.size);
    for (uint32_t k = 0; k < s.size; k++) sum ^= F[pos + k];
    pos += s.size;
  }
  if (F[0] != 0xE9 || sum != F[pos | 15]) return RESET;  // ROM nie uruchomiłby takiego obrazu
  saveAndBoot(word(F + 4));
  return howLeft;
}
void* memcpy(void* d, const void* s, size_t n) {
  uint8_t* a = d;
  const uint8_t* b = s;
  if (!(((uintptr_t)a | (uintptr_t)b) & 3))
    for (; n >= 4; n -= 4, a += 4, b += 4) *(uint32_t*)a = *(const uint32_t*)b;
  while (n--) *a++ = *b++;
  return d;
}
size_t strlen(const char* s) { size_t n = 0; while (s[n]) n++; return n; }
#endif
