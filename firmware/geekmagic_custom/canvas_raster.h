// Rysowanie kształtów i tekstu na dowolnej powierzchni, która umie zamalować prostokąt.
// Wspólne dla urządzenia (canvas_tft) i symulatora (tools/sim/host_canvas), więc podgląd na PC
// pokazuje dokładnie te same piksele, które trafią na ekran.
#pragma once
#include "canvas.h"

class RasterCanvas : public Canvas {
 public:
  void fillRect(int x, int y, int w, int h, uint16_t c) override { rect(x, y, w, h, c); }
  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c, uint32_t bg) override;
  void fillCircle(float x, float y, float r, uint16_t c, uint32_t bg) override { wideLine(x, y, x, y, r * 2, c, bg); }
  void wideLine(float x0, float y0, float x1, float y1, float w, uint16_t c, uint32_t bg) override;
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) override;
  void text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
            int padding, bool fill) override;
  void textScaled(const char* s, int x, int base, const uint8_t* font, int pct, uint16_t fg, uint16_t bg) override;
  int textWidth(const char* s, const uint8_t* font) override;

  // Zamalowanie prostokąta; przycięcie do krawędzi powierzchni należy do implementacji.
  virtual void rect(int x, int y, int w, int h, uint16_t c) = 0;

 protected:
  // Piksel spod spodu dla BG_READ (tylko warstwy w RAM; ekranu nie da się odczytać).
  virtual uint16_t under(int x, int y) const = 0;
  void blend(int x, int y, uint8_t alpha, uint16_t c, uint32_t bg);
};
