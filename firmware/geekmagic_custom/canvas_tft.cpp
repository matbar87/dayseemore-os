#include "canvas_tft.h"
#include "font_render.h"

namespace {
// Warstwa = sprite + własny Canvas (każdy obiekt TFT_eSPI ma osobny stan czcionki).
struct Layer : public TftCanvas {
  TFT_eSprite spr;
  explicit Layer(TFT_eSPI* parent) : TftCanvas(spr, &spr), spr(parent) {}
};
}  // namespace

namespace {
// Tekst rysowany własnym rendererem (font_render.cpp): czcionki skompresowane w PROGMEM,
// bez ładowania tablic na stertę (TFT_eSPI loadFont potrzebował 1-2 KB RAM).
struct TftSink : FontRender::Sink {
  TFT_eSPI& g;
  int dy;
  TftSink(TFT_eSPI& t, int shift) : g(t), dy(shift) {}
  void hline(int x, int y, int w, uint16_t c) override { g.drawFastHLine(x, y - dy, w, c); }
  void rect(int x, int y, int w, int h, uint16_t c) override { g.fillRect(x, y - dy, w, h, c); }
};
}  // namespace

void TftCanvas::text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
                     int padding, bool fill) {
  TftSink sink(g_, dy_);
  FontRender::draw(sink, s, x, y, font, fg, bg, datum, padding, fill);
}

int TftCanvas::textWidth(const char* s, const uint8_t* font) { return FontRender::textWidth(font, s); }

Canvas* TftCanvas::createLayer(int w, int h) {
  Layer* l = new Layer(&g_);
  l->spr.setColorDepth(16);
  if (!l->spr.createSprite(w, h)) {  // za mało RAM: rysowanie pominie warstwę
    delete l;
    return nullptr;
  }
  return l;
}

void TftCanvas::pushLayer(Canvas* layer, int x, int y) {
  if (!layer) return;
  TFT_eSprite& spr = static_cast<Layer*>(layer)->spr;
  if (self_) spr.pushToSprite(self_, x, y);
  else spr.pushSprite(x, y - dy_);
}

void TftCanvas::deleteLayer(Canvas* layer) {
  if (!layer) return;
  Layer* l = static_cast<Layer*>(layer);
  l->spr.deleteSprite();
  delete l;
}

TftCanvas* TftCanvas::newSprite(TFT_eSPI& parent, int w, int h) {
  return static_cast<TftCanvas*>(TftCanvas(parent).createLayer(w, h));
}

TFT_eSprite* TftCanvas::sprite() { return self_; }
