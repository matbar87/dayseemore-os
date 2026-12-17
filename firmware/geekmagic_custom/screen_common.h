// Wspólne elementy rysowania ekranów (tylko dla screen*.cpp).
#pragma once
#include <stddef.h>
#include "canvas.h"
#include "model.h"

struct Colors {
  uint16_t bg, card, text, muted, accent, cold, warm;
  explicit Colors(const Theme& t)
      : bg(rgb565(t.bg)), card(rgb565(t.card)), text(rgb565(t.text)), muted(rgb565(t.muted)),
        accent(rgb565(t.accent)), cold(rgb565(t.cold)), warm(rgb565(t.warm)) {}
};

namespace ScreenUtil {
// Nazwa dnia tygodnia w bieżącym języku (bufor statyczny, ważny do następnego wywołania).
const char* dayName(int wday);
// "Czwartek, 17 grudnia" / "Thursday, December 17".
void formatDate(char* buf, size_t n, int wday, int mday, int mon);
// Tekst przycięty do szerokości (z kropką na końcu), gdy się nie mieści. Nie tnie znaków UTF-8.
void fitText(Canvas& c, char* s, const uint8_t* font, int maxW);
}
