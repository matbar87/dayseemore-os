// Ekran 240x240 "Dom": urządzenia z sieci lokalnej (home.cpp) i ich stan.
// Do 4 urządzeń: duże karty; więcej: po 7 wierszy na stronę.
#include <stdio.h>
#include <string.h>
#include "fonts.h"
#include "lang.h"
#include "pstr.h"
#include "screen.h"
#include "screen_common.h"

using namespace ScreenUtil;

namespace {
const int BIG_MAX = 4, PER_PAGE = 7;

uint32_t hashStr(uint32_t h, const char* s) {
  while (*s) h = h * 31 + (uint8_t)*s++;
  return h * 31 + 1;
}
}  // namespace

int Screen::homePages(const HomeView& v) { return v.count <= BIG_MAX ? 1 : (v.count + PER_PAGE - 1) / PER_PAGE; }

void Screen::drawHome(Canvas& c, const ScreenState& s, const HomeView& v, const Theme& t, bool full, int page) {
  const Colors k(t);
  // Skrót treści każdego wiersza: przy odświeżaniu rysowane są tylko te, które się zmieniły (bez migania).
  static uint32_t drawn[PER_PAGE];
  if (full) {
    c.fillRect(0, 0, 240, 240, k.bg);
    memset(drawn, 0, sizeof drawn);
  }
  char buf[40];
  const int pages = homePages(v);
  page %= pages;
  if (pages > 1) snprintf_P(buf, sizeof buf, TRP("Dom · %d z %d", "Home · %d of %d"), page + 1, pages);
  else snprintf_P(buf, sizeof buf, TRP("Dom", "Home"));
  header(c, s, buf, k);
  if (!v.count) {
    if (full) centered(c, TR("Brak urządzeń", "No devices"), TR("dodaj je w panelu: Dom", "add them in the panel: Home"), k);
    return;
  }
  const bool big = v.count <= BIG_MAX;
  const int rows = big ? BIG_MAX : PER_PAGE, step = big ? 48 : 27, h = big ? 44 : 25;
  for (int r = 0; r < rows; r++) {
    const int i = page * PER_PAGE + r, y = 46 + r * step;
    const HomeItem* d = i < v.count ? v.it[i] : nullptr;
    const uint32_t key = d ? hashStr(hashStr(d->tone + 2, d->name), d->value) : 1;
    if (drawn[r] == key) continue;
    if (!d && !drawn[r]) continue;  // po pełnym rysowaniu puste wiersze już są w kolorze tła
    drawn[r] = key;
    if (!d) {
      c.fillRect(6, y, 228, h, k.bg);
      continue;
    }
    const uint16_t dot = d->tone == HT_ON ? k.accent : d->tone == HT_WARN ? k.warm : d->tone == HT_ALERT ? k.alert : k.muted;
    const bool dim = d->tone <= HT_OFFLINE;
    const char* val = d->tone == HT_WAIT ? "..." : d->value;
    c.fillRoundRect(6, y, 228, h, big ? 10 : 7, k.card, k.bg);
    c.fillCircle(19, y + h / 2, 4, dot, k.card);
    if (d->tone <= HT_OFF) c.fillCircle(19, y + h / 2, 2, k.card, dot);  // nieaktywne: obwódka
    if (big) {
      snprintf_P(buf, sizeof buf, PSTR("%s"), d->name);
      fitText(c, buf, FONT_SMALL, 196);
      c.text(buf, 32, y + 17, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);
      snprintf_P(buf, sizeof buf, PSTR("%s"), val);
      fitText(c, buf, FONT_TEXT, 196);
      c.text(buf, 32, y + 36, FONT_TEXT, dim ? k.muted : k.text, k.card, L_BASE, 0, false);
    } else {
      snprintf_P(buf, sizeof buf, PSTR("%s"), val);
      fitText(c, buf, FONT_SMALL, 108);
      const int w = c.textWidth(buf, FONT_SMALL);
      const uint16_t vc = d->tone == HT_WARN || d->tone == HT_ALERT ? dot : d->tone == HT_ON ? k.text : k.muted;
      c.text(buf, 226, y + 17, FONT_SMALL, vc, k.card, R_BASE, 0, false);
      snprintf_P(buf, sizeof buf, PSTR("%s"), d->name);
      fitText(c, buf, FONT_SMALL, 188 - w);
      c.text(buf, 31, y + 17, FONT_SMALL, dim ? k.muted : k.text, k.card, L_BASE, 0, false);
    }
  }
}
