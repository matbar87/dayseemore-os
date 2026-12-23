// Ekrany minutnika i stopera (240x240):
//
//   41  Minutnik                       14:37   nazwa (można zmienić w panelu) + zegar
//  151              04:59                      duże cyfry; od godziny "2:23 05", od doby "3 dni" i gg:mm:ss
//  184            Odliczanie                   status
//  206        w dni robocze o 17:00            harmonogram / ustawiony czas
// Pierścień albo poziom pola: ile zostało (minutnik) i sekundy bieżącej minuty (stoper).
#include <stdio.h>
#include "screen.h"
#include "screen_common.h"
#include "pstr.h"
#include "qr.h"
#include "lang.h"

using namespace ScreenUtil;

int Screen::counterShape(long sec) {
  if (sec < 0) sec = 0;
  return sec >= 86400 ? 10 + sec / 86400 : sec >= 36000 ? 2 : sec >= 3600;
}

namespace {
// on: odlicza (cyfry w pełnym kolorze); col: kolor stanu; left: postęp, patrz gauge().
void clockScreen(Canvas& c, const ScreenState& s, const char* name, long sec, bool on, const char* status,
                 const char* info, uint16_t col, int left, const Colors& k, bool full) {
  gauge(c, k, col, left, full, [&](Canvas& d, const Colors& p) {
    header(d, s, name, p);
    counter(d, sec, on ? p.text : p.muted, p);
    const int dy = sec >= 86400 ? 15 : 0;  // pod dwoma wierszami cyfr
    put(d, status, 120, 184 + dy, dy ? FONT_SMALL : FONT_TEXT, p.field ? p.text : col, p, MID, 208);
    put(d, info, 120, 206 + dy * 4 / 5, FONT_SMALL, p.muted, p, MID, 190);
  });
}
}  // namespace

void Screen::drawTimer(Canvas& c, const ScreenState& s, const TimerView& v, const Theme& t, bool full) {
  const Colors k(t);
  const long rem = v.remaining < 0 ? 0 : v.remaining;
  // Pauza i oczekiwanie: przygaszone; ostatnia minuta: ciepły.
  const bool on = v.active && !v.paused;
  const uint16_t col = !on ? k.muted : rem < 60 ? k.warm : k.accent;
  const int left = v.total > 0 ? (int)((long long)(rem < v.total ? rem : v.total) * 1440 / v.total) : -1;
  clockScreen(c, s, v.name, rem, on, v.status, v.info, col, left, k, full);
}

void Screen::drawStopwatch(Canvas& c, const ScreenState& s, const StopwatchView& v, const Theme& t, bool full) {
  const Colors k(t);
  const long sec = v.waiting ? v.untilStart : v.elapsed;
  const uint16_t col = v.running ? k.accent : v.waiting ? k.warm : k.muted;
  clockScreen(c, s, v.name, sec, v.running, v.status, v.info, col, v.waiting ? -1 : (int)(sec % 60) * 24, k, full);
}

void Screen::drawAlarm(Canvas& c, const TimerView& v, const Theme& t, bool phase) {
  const Colors n(t);
  Colors k = n.on(phase ? n.warm : n.bg);
  if (!phase) k.text = k.line = n.warm;
  c.fillRect(0, 0, 240, SCREEN_END, k.bg);
  ring(c, nullptr, 0, k);
  char name[64];
  snprintf_P(name, sizeof name, PSTR("%s"), v.name);
  putFit(c, name, 120, 66, FONT_TEXT, k.text, k, 204, MID);
  counter(c, 0, k.text, k);
  put(c, TR("Czas minął!", "Time's up!"), 120, 186, FONT_TEXT, k.text, k, MID);
  put(c, TR("wycisz w panelu", "dismiss in the web panel"), 120, 208, FONT_SMALL, k.text, k, MID);
}

void Screen::drawQr(Canvas& c, const char* title, const char* code, const char* label, const Theme& t) {
  const Colors n(t), k = style.field ? n.on(n.accent) : n;
  const int px = 5, x0 = 120 - Qr::N * px / 2, y0 = 52, quiet = 16;
  uint32_t rows[Qr::N];
  Qr::make(code, rows);
  c.fillRect(0, 0, 240, SCREEN_END, k.bg);
  put(c, title, 120, 28, FONT_TEXT, k.text, k, MID);
  // Zawsze ciemny kod na białym tle: odwróconych kolorów część telefonów nie czyta.
  c.fillRoundRect(x0 - quiet, y0 - quiet, Qr::N * px + 2 * quiet, Qr::N * px + 2 * quiet, 8, 0xFFFF, k.bg);
  for (int y = 0; y < Qr::N; y++)
    for (int x = 0; x < Qr::N; x++)
      if (rows[y] >> x & 1) c.fillRect(x0 + x * px, y0 + y * px, px, px, 0);
  put(c, label, 120, 230, FONT_TEXT, k.accent, k, MID);
}

// Plansza testu kolorów do porównania z podglądem w panelu przy wyborze krzywej gamma.
void Screen::drawColorTest(Canvas& c) {
  // Ciemne tony są najtrudniejsze dla matrycy: szarości 0-96, typowe kolory kart motywów,
  // kanały R/G/B w pełnej i w 1/4 jasności, na dole skala szarości do bieli.
  static const uint8_t DARK[8] = {0, 8, 16, 24, 32, 48, 64, 96};
  for (int i = 0; i < 8; i++)
    c.fillRect(i * 30, 0, 30, 50, rgb565((uint32_t)DARK[i] * 0x010101));
  static const uint32_t CARDS[6] = {0x0B1220, 0x17223A, 0x1F2A44, 0x18181B, 0x132A1E, 0x2A1F14};
  for (int i = 0; i < 6; i++) c.fillRect(i * 40, 50, 40, 50, rgb565(CARDS[i]));
  static const uint32_t RGB[3] = {0xFF0000, 0x00FF00, 0x0000FF};
  for (int i = 0; i < 3; i++) {
    c.fillRect(0, 100 + i * 33, 120, 33, rgb565(RGB[i]));
    c.fillRect(120, 100 + i * 33, 120, 33, rgb565(RGB[i] / 4 & 0x3F3F3F));
  }
  for (int i = 0; i < 8; i++) {  // szarości od czerni do bieli
    const uint8_t v = i * 255 / 7;
    c.fillRect(i * 30, 200, 30, SCREEN_END - 200, rgb565((uint32_t)v << 16 | (uint32_t)v << 8 | v));
  }
}
