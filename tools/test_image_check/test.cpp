// Test sprawdzania obrazów firmware (image_check.cpp + uzlib) na PC, na prawdziwych plikach.
// Uruchomienie: tools/test_image_check/run.sh
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "../../firmware/geekmagic_custom/image_check.h"

static std::vector<uint8_t> load(const char* p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>(std::istreambuf_iterator<char>(f), {});
}

static int fails = 0;
static void expect(const char* name, const char* err, bool wantOk) {
  const bool ok = err == nullptr;
  printf("%-52s %s%s%s\n", name, ok == wantOk ? "OK  " : "BLAD", err ? " - " : "", err ? err : "");
  if (ok != wantOk) fails++;
}

int main(int argc, char** argv) {
  const uint32_t FLASH = 4u << 20;
  // argv: plik.gz oczekiwany_isize_lub_0 czy_ok [nazwa] ...
  for (int i = 1; i + 2 < argc; i += 3) {
    const auto d = load(argv[i]);
    const bool wantOk = std::string(argv[i + 2]) == "ok";
    const size_t chunk = d.size() < 2048 ? d.size() : 2048;  // pierwszy fragment uploadu
    const bool gz = d.size() > 2 && d[0] == 0x1F && d[1] == 0x8B;
    std::string name = std::string(gz ? "gz  " : "raw ") + argv[i];
    if (name.size() > 50) name = "..." + name.substr(name.size() - 47);
    expect(name.c_str(), gz ? ImageCheck::gzipHead(d.data(), chunk, FLASH) : ImageCheck::raw(d.data(), chunk, FLASH), wantOk);
    const unsigned long want = strtoul(argv[i + 1], nullptr, 10);
    if (gz && want) {
      const uint32_t isize = ImageCheck::gzipIsize(&d[d.size() - 4]);
      printf("%-52s %s (%u)\n", "  stopka gzip = rozmiar obrazu", isize == want ? "OK  " : "BLAD", isize);
      if (isize != want) fails++;
    }
  }
  printf(fails ? "\nBLEDY: %d\n" : "\nOK - wszystkie testy przeszly\n", fails);
  return fails ? 1 : 0;
}
