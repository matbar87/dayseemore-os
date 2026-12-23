#pragma once
// Napisy w pamięci flash zamiast RAM.
//
// Na ESP8266 każdy zwykły literał "..." zajmuje RAM przez cały czas działania (sekcja .rodata
// trafia do DRAM). RAM jest potrzebny na HTTPS (~33 KB w czasie połączenia z Google), więc
// teksty trzymamy we flash:
//   snprintf_P(buf, n, PSTR("format"), ...)  - format z flash, argumenty %s muszą być w RAM,
//   out += F("tekst")                        - dopisanie do String,
//   RS("tekst")                              - krótka kopia w RAM dla funkcji, które czytają
//                                              tylko RAM (np. Canvas::text). Bufory są
//                                              rotacyjne (4 sztuki): wynik ważny tylko do
//                                              natychmiastowego użycia w jednym wywołaniu.
#include <Arduino.h>

inline const char* ramStr(PGM_P p) {
  static char ring[4][64];
  static uint8_t idx = 0;
  char* b = ring[idx++ & 3];
  strncpy_P(b, p, sizeof ring[0] - 1);
  b[sizeof ring[0] - 1] = 0;
  return b;
}

// Liczba zmiennoprzecinkowa jako argument %s, ważna do końca wyrażenia. Zmiennoprzecinkowy printf dołącza 6,6 KB biblioteki C.
#define NUM(value, decimals) String(value, decimals).c_str()

#define RS(s) ([] { static_assert(sizeof(s) <= 64, "RS: napis za długi"); }(), ramStr(PSTR(s)))
