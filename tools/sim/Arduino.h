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
#define strcat_P strcat
inline char* dtostrf(double v, int width, unsigned char prec, char* out) {
  sprintf(out, "%*.*f", width, prec, v);
  return out;
}
