// Atrapa Arduino.h dla symulatora ekranu na PC.
#pragma once
#include <stdint.h>
#include <string.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
// PROGMEM na PC to zwykła pamięć.
#include <stdio.h>
#define PSTR(s) (s)
#define PGM_P const char*
#define strncpy_P strncpy
#define strcmp_P strcmp
#define strlen_P strlen
#define memcpy_P memcpy
#define snprintf_P snprintf
#define strcpy_P strcpy
#define strncmp_P strncmp
#define strstr_P strstr
