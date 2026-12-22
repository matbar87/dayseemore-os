// Wyświetlacz ST7789 240x240 na sprzętowym SPI ESP8266: tylko to, czego potrzebuje ten firmware.
// Zastępuje bibliotekę TFT_eSPI (ok. 14 KB flash), z której używane były prostokąty i transmisja pikseli.
#pragma once
#include <Arduino.h>

namespace St7789 {
  const int W = 240, H = 240;
  void begin();
  void cmd(uint8_t c);
  void data(uint8_t d);
  // Okno zapisu; po nim fill()/push() dokładnie w*h pikseli. Współrzędne muszą leżeć na ekranie.
  void window(int x, int y, int w, int h);
  void fill(uint16_t color, uint32_t n);
  void push(const uint16_t* px, uint32_t n);
}
