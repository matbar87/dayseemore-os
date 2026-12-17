#include "image_check.h"
#include <new>
#include <memory>
#include "src/uzlib/uzlib.h"
#ifdef ARDUINO
#include <pgmspace.h>
#else
#define PSTR(s) (s)
#endif

namespace {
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
}  // namespace

const char* ImageCheck::raw(const uint8_t* d, size_t len, uint32_t flashSize) {
  if (len < 16) return PSTR("Za krotki pierwszy blok danych");
  if (d[0] != 0xE9) return PSTR("To nie jest obraz ESP8266 (magic != 0xE9)");
  const uint8_t segs = d[1];
  if (segs == 0 || segs > 16) return PSTR("Nieprawidlowa liczba segmentow w naglowku");
  const uint32_t fsz = headerFlashSize(d[3]);
  if (fsz == 0) return PSTR("Nieznany rozmiar flash w naglowku");
  if (fsz > flashSize) return PSTR("Obraz zbudowany dla wiekszej pamieci flash niz ma urzadzenie");
  const uint32_t entry = d[4] | (d[5] << 8) | (d[6] << 16) | ((uint32_t)d[7] << 24);
  const uint32_t load0 = d[8] | (d[9] << 8) | (d[10] << 16) | ((uint32_t)d[11] << 24);
  // Obrazy Arduino ESP8266 (stock GeekMagic, ten projekt, ESPHome, Tasmota) zaczynają się od
  // bootloadera eboot ladowanego pod 0x4010F000. Bez niego urzadzenie NIE wystartuje.
  if (load0 != 0x4010F000UL || entry < 0x4010F000UL || entry >= 0x40110000UL)
    return PSTR("Brak bootloadera eboot (obraz nie z Arduino ESP8266 albo dla ESP32) - urzadzenie by nie wystartowalo");
  return nullptr;
}

const char* ImageCheck::gzipHead(const uint8_t* d, size_t len, uint32_t flashSize) {
  std::unique_ptr<uzlib_uncomp> u(new (std::nothrow) uzlib_uncomp());
  if (!u) return PSTR("Za malo pamieci do sprawdzenia pliku .gz");
  uint8_t out[16];
  uzlib_init();
  u->source = d;
  u->source_limit = d + len;
  u->source_read_cb = nullptr;  // tylko ten fragment: brak danych = błąd (eof)
  uzlib_uncompress_init(u.get(), nullptr, 0);
  if (uzlib_gzip_parse_header(u.get()) != TINF_OK || u->eof) return PSTR("Uszkodzony naglowek pliku .gz");
  u->dest_start = u->dest = out;
  u->dest_limit = out + sizeof out;
  const int res = uzlib_uncompress(u.get());
  if ((res != TINF_OK && res != TINF_DONE) || u->eof || u->dest != out + sizeof out)
    return PSTR("Nie udalo sie rozpakowac poczatku pliku .gz");
  return raw(out, sizeof out, flashSize);
}
