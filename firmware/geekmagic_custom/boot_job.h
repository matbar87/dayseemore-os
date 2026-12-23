// Zadanie dla stałego bootloadera: wspólny opis dla bootloader/boot.c i firmware (boot.cpp).
// UWAGA: bootloader zostaje na urządzeniach na stałe, więc tego układu nie wolno już zmieniać.
#pragma once
#include <stddef.h>
#include <stdint.h>

#define BOOT_JOB_ADDR  0x3FA000   // nieużywany sektor między LittleFS a EEPROM
#define BOOT_FS_ADDR   0x100000   // LittleFS (układ 4M3M, taki sam jak w oryginale)
#define BOOT_FS_BLOCK  8192
#define BOOT_BLOCKS    96         // plik .gz do ok. 780 KB
#define BOOT_TRIES     4
#define BOOT_MAGIC     0x314A4D44  // "DMJ1"

struct boot_image {
  uint32_t size;
  uint32_t src;                // != 0: ciągły obraz pod tym adresem flash (tak zapisuje go Updater z Arduino)
  uint16_t blk[BOOT_BLOCKS];   // src == 0: kolejne bloki pliku .gz w LittleFS
};

struct boot_job {
  // Stan: pola tylko się zeruje (bity flash 1 -> 0), bez kasowania sektora.
  uint32_t touched;            // 0: obraz 0 zaczął zastępować firmware
  uint32_t installed;          // 0: obraz 0 jest na miejscu
  uint32_t tries[BOOT_TRIES];  // kolejne starty niepotwierdzonej wersji
  uint32_t confirmed;          // 0: wersja działa (zapisuje firmware) albo nie ma czego potwierdzać
  uint32_t rolled;             // 0: przywrócono obraz 1
  // Opis: chroniony sumą CRC.
  uint32_t magic;
  char version[16];            // wersja obrazu 1 (dla panelu; bootloader jej nie czyta)
  uint32_t spare[4];
  struct boot_image img[2];    // 0: nowy, 1: poprzedni (size == 0xFFFFFFFF: brak)
  uint32_t crc;                // CRC-32 jak w eboot (0x04C11DB7, start 0xFFFFFFFF) od pola magic
};

#define BOOT_CRC_FROM offsetof(struct boot_job, magic)
#define BOOT_CRC_LEN (offsetof(struct boot_job, crc) - BOOT_CRC_FROM)

// Podpis na końcu sektora bootloadera: po nim firmware poznaje, że bootloader jest już wymieniony.
#define BOOT_SIGN "DMBOOT1"
#define BOOT_SIGN_AT 4088
