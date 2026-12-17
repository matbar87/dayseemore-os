#include "canvas_tft.h"

namespace {
// Warstwa = sprite + własny Canvas (każdy obiekt TFT_eSPI ma osobny stan czcionki).
struct Layer : public TftCanvas {
  TFT_eSprite spr;
  explicit Layer(TFT_eSPI* parent) : TftCanvas(spr, &spr), spr(parent) {}
};
}  // namespace

void TftCanvas::useFont(const uint8_t* font) {
  if (font_ == font) return;
  if (font_) g_.unloadFont();
  g_.loadFont(font);
  font_ = font;
}

void TftCanvas::releaseFont() {
  if (font_) g_.unloadFont();
  font_ = nullptr;
}

void TftCanvas::text(const char* s, int x, int y, const uint8_t* font, uint16_t fg, uint16_t bg, TextDatum datum,
                     int padding, bool fill) {
  useFont(font);
  g_.setTextColor(fg, bg, fill);
  g_.setTextDatum(datum);
  g_.setTextPadding(padding);
  g_.drawString(s, x, y - dy_);
  g_.setTextPadding(0);
}

int TftCanvas::textWidth(const char* s, const uint8_t* font) {
  useFont(font);
  return g_.textWidth(s);
}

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
  l->spr.unloadFont();
  l->spr.deleteSprite();
  delete l;
}

TftCanvas* TftCanvas::newSprite(TFT_eSPI& parent, int w, int h) {
  return static_cast<TftCanvas*>(TftCanvas(parent).createLayer(w, h));
}

TFT_eSprite* TftCanvas::sprite() { return self_; }
