// Wspólne elementy rysowania ekranów (tylko dla screen*.cpp).
#pragma once
#include "canvas.h"
#include "model.h"

struct Colors {
  uint16_t bg, card, text, muted, accent, cold, warm;
  explicit Colors(const Theme& t)
      : bg(rgb565(t.bg)), card(rgb565(t.card)), text(rgb565(t.text)), muted(rgb565(t.muted)),
        accent(rgb565(t.accent)), cold(rgb565(t.cold)), warm(rgb565(t.warm)) {}
};
