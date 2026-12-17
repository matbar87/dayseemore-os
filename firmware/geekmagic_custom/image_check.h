// Sprawdzanie obrazów firmware przed zapisem (wspólne dla urządzenia i testów na PC: tools/test_image_check).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ImageCheck {
  // Zwracają nullptr, gdy obraz jest poprawny, albo opis błędu (na ESP8266 w pamięci flash: użyj FPSTR).
  // Nagłówek surowego obrazu ESP8266 (.bin): magic, segmenty, rozmiar flash, bootloader eboot.
  const char* raw(const uint8_t* d, size_t len, uint32_t flashSize);
  // Początek pliku gzip: rozpakowuje pierwsze 16 bajtów obrazu (uzlib, jak eboot) i sprawdza jak raw().
  const char* gzipHead(const uint8_t* d, size_t len, uint32_t flashSize);
  // Rozmiar po rozpakowaniu ze stopki gzip (ostatnie 4 bajty pliku, little endian).
  inline uint32_t gzipIsize(const uint8_t t[4]) {
    return t[0] | (t[1] << 8) | (t[2] << 16) | ((uint32_t)t[3] << 24);
  }
}
