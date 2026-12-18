// Ekrany minutnika i stopera (240x240):
//
//   0 ┌──────────────────────────────────────┐
//  30 │ Minutnik                       14:37 │  nazwa (można zmienić w panelu) + zegar
//  70 │               2 dni                  │  tylko gdy >= 24 h
//  84 │╭────────────────────────────────────╮│
// 136 ││            01:23:45                ││  duże cyfry
// 152 ││  ━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━  ││  pasek postępu (minutnik ręczny)
// 166 │╰────────────────────────────────────╯│
// 196 │              Odliczanie              │  status
// 220 │        w dni robocze o 17:00         │  harmonogram / ustawiony czas
//     └──────────────────────────────────────┘
#include <stdio.h>
#include "fonts.h"
#include "screen.h"
#include "screen_common.h"
#include "schedule.h"
#include "pstr.h"
#include "lang.h"

namespace {

const int CARD_Y = 84, CARD_H = 82;
const int BIG_BASE = 138, BAR_Y = 151, BAR_X = 26, BAR_W = 188, BAR_H = 6;

void hms(char* buf, size_t n, long sec) {
  if (sec < 0) sec = 0;
  sec %= 86400;
  snprintf_P(buf, n, PSTR("%02ld:%02ld:%02ld"), sec / 3600, (sec / 60) % 60, sec % 60);
}

void header(Canvas& c, const ScreenState& s, const char* name, const Colors& k) {
  char buf[8];
  c.text(name, 12, 30, FONT_TEXT, k.text, k.bg, L_BASE, 150);
  if (s.timeValid) snprintf_P(buf, sizeof buf, PSTR("%02d:%02d"), s.hour, s.minute);
  else snprintf_P(buf, sizeof buf, PSTR("--:--"));
  c.text(buf, 228, 30, FONT_VALUE, k.accent, k.bg, R_BASE, 64);
}

void daysLine(Canvas& c, long sec, const Colors& k) {
  char buf[24] = "";
  if (sec >= 86400) snprintf_P(buf, sizeof buf, PSTR("+ %ld %s"), sec / 86400, daysWord(sec / 86400));
  c.text(buf, 120, 70, FONT_TEXT, k.muted, k.bg, C_BASE, 200);
}

void bottom(Canvas& c, const char* status, uint16_t statusColor, const char* info, const Colors& k) {
  c.text(status, 120, 196, FONT_TEXT, statusColor, k.bg, C_BASE, 228);
  c.text(info, 120, 220, FONT_SMALL, k.muted, k.bg, C_BASE, 228);
}

void bigDigits(Canvas& c, long sec, uint16_t col, const Colors& k) {
  char buf[16];
  hms(buf, sizeof buf, sec);
  c.text(buf, 120, BIG_BASE, FONT_TEMP, col, k.card, C_BASE, 216);
}

}  // namespace

void Screen::drawTimer(Canvas& c, const ScreenState& s, const TimerView& v, const Theme& t, bool full) {
  const Colors k(t);
  if (full) {
    c.fillRect(0, 0, 240, 240, k.bg);
    c.fillRoundRect(6, CARD_Y, 228, CARD_H, 12, k.card, k.bg);
  }
  header(c, s, v.name, k);
  const long rem = v.remaining < 0 ? 0 : v.remaining;
  daysLine(c, rem, k);
  uint16_t col = k.text;
  if (!v.active || v.paused) col = k.muted;
  else if (rem < 60) col = k.warm;
  bigDigits(c, rem, col, k);
  if (v.total > 0) {
    long w = (long)BAR_W * (v.total - rem) / v.total;
    if (w < 0) w = 0;
    if (w > BAR_W) w = BAR_W;
    // pasek: część wykonana w kolorze akcentu, reszta przygaszona
    c.fillRoundRect(BAR_X, BAR_Y, BAR_W, BAR_H, BAR_H / 2, k.bg, k.card);
    if (w >= BAR_H) c.fillRoundRect(BAR_X, BAR_Y, w, BAR_H, BAR_H / 2, k.accent, k.bg);
  } else {
    c.fillRect(BAR_X, BAR_Y, BAR_W, BAR_H, k.card);
  }
  bottom(c, v.status, v.active && !v.paused ? k.accent : k.muted, v.info, k);
}

void Screen::drawStopwatch(Canvas& c, const ScreenState& s, const StopwatchView& v, const Theme& t, bool full) {
  const Colors k(t);
  if (full) {
    c.fillRect(0, 0, 240, 240, k.bg);
    c.fillRoundRect(6, CARD_Y, 228, CARD_H, 12, k.card, k.bg);
  }
  header(c, s, v.name, k);
  const long sec = v.waiting ? v.untilStart : v.elapsed;
  daysLine(c, sec, k);
  bigDigits(c, sec, v.running ? k.text : k.muted, k);
  bottom(c, v.status, v.running ? k.accent : (v.waiting ? k.warm : k.muted), v.info, k);
}

void Screen::drawAlarm(Canvas& c, const TimerView& v, const Theme& t, bool phase) {
  const Colors k(t);
  const uint16_t bg = phase ? k.warm : k.bg;
  const uint16_t fg = phase ? k.bg : k.warm;
  c.fillRect(0, 0, 240, 240, bg);
  c.text(v.name, 120, 70, FONT_TEXT, fg, bg, C_BASE);
  c.text(RS("00:00:00"), 120, 136, FONT_TEMP, fg, bg, C_BASE);
  c.text(TR("Czas minął!", "Time's up!"), 120, 180, FONT_TEXT, fg, bg, C_BASE);
  c.text(TR("wycisz w panelu", "dismiss in the web panel"), 120, 206, FONT_SMALL, fg, bg, C_BASE);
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
    c.fillRect(i * 30, 200, 30, 40, rgb565((uint32_t)v << 16 | (uint32_t)v << 8 | v));
  }
}
