// Atrapa Arduino.h dla symulatora ekranu na PC.
#pragma once
#include <stdint.h>
#include <string.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
