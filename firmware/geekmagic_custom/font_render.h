// Rysowanie tekstu czcionkami GMF (tools/make_fonts.py) - wspólne dla urządzenia i symulatora.
//
// Format GMF (little endian, w PROGMEM):
//   nagłówek 6 B:  u16 liczba glifów, u8 wysokość wiersza, u8 linia bazowa (od góry wiersza),
//                  u8 szerokość spacji, u8 zarezerwowane
//   tabela 9 B/glif (rosnąco wg kodu): u16 kod Unicode, u8 szer., u8 wys., u8 przesunięcie kursora,
//                  i8 dy (góra glifu nad linią bazową), i8 dx, u16 offset danych
//   dane:          glify skompresowane RLE w półbajtach (alfa 0..15), każdy od pełnego bajtu.
// Metryki odpowiadają dawnym czcionkom VLW w TFT_eSPI, więc układ ekranów się nie zmienia.
#pragma once
#include <stdint.h>
#include "canvas.h"

namespace FontRender {

// Odbiorca rysowania: poziomy odcinek jednego koloru.
class Sink {
 public:
  virtual ~Sink() {}
  virtual void hline(int x, int y, int w, uint16_t c) = 0;
  virtual void rect(int x, int y, int w, int h, uint16_t c) = 0;
};

int textWidth(const uint8_t* font, const char* s);
// Semantyka jak Canvas::text (datum, padding, fill).
void draw(Sink& out, const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
          int padding, bool fill);

// Tekst powiększony (pct %), wygładzony interpolacją; x = lewa krawędź, base = linia bazowa.
void drawScaled(Sink& out, const char* s, int x, int base, const uint8_t* font, int pct, uint16_t fg, uint16_t bg);

}  // namespace FontRender
