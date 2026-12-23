// Lista bloków pliku LittleFS dla bootloadera (wspólne dla firmware i testu tools/test_boot).
// Plik to lista CTZ: blok n > 0 zaczyna się od ctz(n) + 1 wskaźników, a pierwszy wskazuje blok n - 1.
#pragma once
#include <string.h>
#include "boot_job.h"

inline uint32_t bootBlockHead(uint32_t n) {
  uint32_t b = 0;
  if (n)
    for (uint32_t k = n; b += 4, !(k & 1); k >>= 1) {}
  return b;
}

// read(adres we flash, dane, liczba bajtów) -> powodzenie. Zwraca false, gdy pliku nie da się opisać.
template <typename Read>
bool bootMap(struct boot_image& im, uint32_t head, uint32_t size, Read read) {
  uint32_t n = 0;
  for (uint32_t left = size; left; n++) {
    const uint32_t cap = BOOT_FS_BLOCK - bootBlockHead(n);
    left = left > cap ? left - cap : 0;
  }
  if (!n || n > BOOT_BLOCKS) return false;
  memset(&im, 0xFF, sizeof im);
  im.size = size;
  im.src = 0;
  for (uint32_t b = head; n--;) {
    if (b >= (BOOT_JOB_ADDR - BOOT_FS_ADDR) / BOOT_FS_BLOCK) return false;
    im.blk[n] = b;
    if (n && !read(BOOT_FS_ADDR + b * BOOT_FS_BLOCK, &b, sizeof b)) return false;
  }
  return true;
}
