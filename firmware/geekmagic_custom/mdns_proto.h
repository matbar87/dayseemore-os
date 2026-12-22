// Pakiety mDNS bez zależności od Arduino (testowane na PC: tools/sim/test_proto.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace MdnsProto {
  // Odpowiedź z adresem ip (kolejność bajtów jak w sieci) dla nazwy <host>.local. q == nullptr: ogłoszenie nazwy.
  // legacy: odpowiedź dla zwykłego klienta DNS (powtarza numer i pytanie). Zwraca długość; 0 = nie nasze pytanie.
  size_t answer(const uint8_t* q, size_t n, const char* host, uint32_t ip, bool legacy, uint8_t* out, size_t cap);
}
