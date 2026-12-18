// Ekrany informacyjne 240x240: Gmail, szczegółowa jakość powietrza, kursy NBP.
// Zmieniają się tylko po nowych danych (wtedy full=true); co minutę rysowany jest sam nagłówek.
//
// Gmail:                                    Powietrze:                         Kursy NBP:
//   30  Gmail                  14:37          30  Powietrze          14:37       30  Kursy NBP         14:37
//   48 ╭──────────────────────────────╮       44 ╭──────────────────────────╮    44 ╭──────────────────────────╮
//   72 │  3   nowe dziś               │
//   92 │      nieprzeczytane: 120     │       98 │ 38   Dobra               │       │ EUR  ╱╲╱‾    4,2615    │
//  104 ╰──────────────────────────────╯      118 ╰──────────────────────────╯    86 ╰──────────────────────▲0,12%╯
//  128  Jan Kowalski                         136  PM2.5  PM10  NO2  O3            ... (do 4 wierszy)
//  146  Faktura za grudzień                  158   12     20    18   60
//  ...  (do 3 wiadomości)                    206  ▂▃▅▃▂▁ AQI na 12 godzin
//                                            228  Dobry czas na wietrzenie
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "fonts.h"
#include "screen.h"
#include "screen_common.h"
#include "pstr.h"
#include "lang.h"

using namespace ScreenUtil;

namespace {

// Kolor wartości wg krotności normy WHO (24 h), w skali jakości powietrza: do normy jak
// "dobra", do 2x jak "umiarkowana", dalej jak "zła".
uint16_t normColor(float v, float norm, const Colors& k) {
  if (v < 0) return k.muted;
  return k.aq(Screen::aqiColor(v <= norm ? 20 : v <= 2 * norm ? 60 : 100));
}

void plDecimal(char* s) {
  if (!Lang::pl) return;
  for (; *s; s++)
    if (*s == '.') *s = ',';
}

}  // namespace

void Screen::drawMail(Canvas& c, const ScreenState& s, const MailData& m, bool configured, const Theme& t, bool full) {
  const Colors k(t);
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, RS("Gmail"), k);
  if (!full) return;
  char buf[72];
  if (!configured) {
    centered(c, TR("Połącz konto Google", "Connect your Google account"), TR("panel: Urządzenie · Konto Google", "panel: Device · Google account"), k);
    return;
  }
  if (!m.valid) {
    centered(c, TR("Brak danych poczty", "No mail data"), m.error[0] ? m.error : nullptr, k);
    return;
  }
  // Karta: nowe dziś (duża liczba) i wszystkie nieprzeczytane (drobniej, obok).
  c.fillRoundRect(6, 44, 228, 60, 12, k.card, k.bg);
  if (m.today > 99) snprintf_P(buf, sizeof buf, PSTR("99+"));
  else snprintf_P(buf, sizeof buf, PSTR("%d"), m.today);
  c.text(buf, 22, 92, FONT_TEMP, m.today ? k.text : k.muted, k.card, L_BASE, 0, false);
  const int x = 32 + c.textWidth(buf, FONT_TEMP), w = 224 - x;
  snprintf_P(buf, sizeof buf, PSTR("%s"), m.today == 1 ? TR("nowa dziś", "new today") : TR("nowe dziś", "new today"));
  fitText(c, buf, FONT_TEXT, w);
  c.text(buf, x, 72, FONT_TEXT, k.text, k.card, L_BASE, 0, false);
  snprintf_P(buf, sizeof buf, TRP("nieprzeczytane: %d", "unread: %d"), m.unread);
  fitText(c, buf, FONT_SMALL, w);
  c.text(buf, x, 92, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);
  if (!m.today) {
    c.text(m.unread ? TR("Dziś nic nowego", "Nothing new today") : TR("Skrzynka przeczytana", "Inbox zero"), 120, 160,
           FONT_TEXT, k.muted, k.bg, C_BASE, 0, false);
    return;
  }
  for (int i = 0; i < m.count; i++) {
    const int y = 128 + i * 42;
    snprintf_P(buf, sizeof buf, PSTR("%s"), m.m[i].from[0] ? m.m[i].from : "?");
    fitText(c, buf, FONT_TEXT, 216);
    c.text(buf, 12, y, FONT_TEXT, k.text, k.bg, L_BASE, 0, false);
    snprintf_P(buf, sizeof buf, PSTR("%s"), m.m[i].subj[0] ? m.m[i].subj : TR("(bez tematu)", "(no subject)"));
    fitText(c, buf, FONT_SMALL, 216);
    c.text(buf, 12, y + 18, FONT_SMALL, k.muted, k.bg, L_BASE, 0, false);
  }
}

void Screen::drawAir(Canvas& c, const ScreenState& s, const Theme& t, bool full) {
  const Colors k(t);
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, TR("Powietrze", "Air quality"), k);
  if (!full) return;
  const WeatherData* w = s.wx;
  char buf[48];
  if (!w || !w->valid || w->aqi < 0) {
    centered(c, TR("Brak danych o powietrzu", "No air quality data"), s.locationSet ? nullptr : TR("ustaw lokalizację w panelu", "set the location in the panel"), k);
    return;
  }
  // Karta: indeks i kategoria.
  const uint16_t col = k.aq(aqiColor(w->aqi));
  c.fillRoundRect(6, 44, 228, 74, 12, k.card, k.bg);
  snprintf_P(buf, sizeof buf, PSTR("%d"), w->aqi);
  c.text(buf, 22, 100, FONT_TEMP, k.text, k.card, L_BASE, 0, false);
  const int x = 34 + c.textWidth(buf, FONT_TEMP);
  snprintf_P(buf, sizeof buf, PSTR("%s"), aqiCategory(w->aqi));
  if (buf[0] >= 'a' && buf[0] <= 'z') buf[0] -= 'a' - 'A';
  fitText(c, buf, FONT_TEXT, 222 - x);
  c.text(buf, x, 80, FONT_TEXT, col, k.card, L_BASE, 0, false);
  c.text(TR("indeks europejski", "European AQI"), x, 100, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);

  // Zanieczyszczenia (µg/m³), kolor wg normy WHO 24 h.
  static const char LBL[4][6] PROGMEM = {"PM2.5", "PM10", "NO2", "O3"};
  const float val[4] = {w->pm25, w->pm10, w->no2, w->o3};
  static const float NORM[4] = {15, 45, 25, 100};
  for (int i = 0; i < 4; i++) {
    const int cx = 30 + i * 60;
    c.text(ramStr(LBL[i]), cx, 138, FONT_SMALL, k.muted, k.bg, C_BASE, 0, false);
    if (val[i] < 0) snprintf_P(buf, sizeof buf, PSTR("–"));
    else snprintf_P(buf, sizeof buf, PSTR("%d"), (int)lroundf(val[i]));
    c.text(buf, cx, 160, FONT_TEXT, normColor(val[i], NORM[i], k), k.bg, C_BASE, 0, false);
  }

  // Słupki AQI na najbliższe godziny (wysokość do 100 = pełna; powyżej ucięte).
  int n = 0;
  for (int i = 0; i < WeatherData::AQ_HOURS; i++)
    if (w->aqiNext[i] >= 0) n = i + 1;
  if (n) {
    const int bw = 16, gap = 2, base = 206, hmax = 34;
    const int x0 = 120 - (WeatherData::AQ_HOURS * (bw + gap) - gap) / 2;
    for (int i = 0; i < n; i++) {
      const int v = w->aqiNext[i];
      if (v < 0) continue;
      const int h = 3 + (v >= 100 ? hmax - 3 : v * (hmax - 3) / 100);
      c.fillRoundRect(x0 + i * (bw + gap), base - h, bw, h, 3, k.aq(aqiColor(v)), k.bg);
    }
  }

  // Porada: wietrzenie teraz / o godzinie z najlepszym powietrzem / smog.
  uint16_t ac = k.muted;  // dobra / smog - w kolorze kategorii
  if (w->aqi <= 40) {
    snprintf_P(buf, sizeof buf, TRP("Dobry czas na wietrzenie", "Good time to air the room"));
    ac = col;
  } else if (w->aqi > 80) {
    if (w->bestHour >= 0 && w->bestAqi <= 40)
      snprintf_P(buf, sizeof buf, TRP("Smog – wietrz dopiero ok. %d:00", "Smog – air only at about %d:00"), w->bestHour);
    else snprintf_P(buf, sizeof buf, TRP("Smog – nie wietrz, ogranicz wyjścia", "Smog – keep windows shut"));
    ac = col;
  } else if (w->bestHour >= 0 && w->bestAqi <= 40) {
    snprintf_P(buf, sizeof buf, TRP("Wietrz najlepiej ok. %d:00", "Best to air at about %d:00"), w->bestHour);
  } else {
    snprintf_P(buf, sizeof buf, TRP("Wietrz krótko", "Air the room briefly"));
  }
  fitText(c, buf, FONT_SMALL, 224);
  c.text(buf, 120, 228, FONT_SMALL, ac, k.bg, C_BASE, 0, false);
}

void Screen::drawFx(Canvas& c, const ScreenState& s, const FxData& fx, const Theme& t, bool full) {
  const Colors k(t);
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  header(c, s, TR("Kursy NBP", "NBP rates"), k);
  if (!full) return;
  char buf[40];
  if (!fx.valid) {
    centered(c, TR("Brak kursów", "No rates yet"), fx.error[0] ? fx.error : TR("pobieranie...", "loading..."), k);
    return;
  }
  // Wysokość wiersza zależna od liczby pozycji (1-4), wiersze od y=44 do ~228.
  const int rows = fx.count, rh = rows >= 4 ? 46 : rows == 3 ? 58 : 64;
  for (int i = 0; i < rows; i++) {
    const FxItem& it = fx.it[i];
    const int y = 44 + i * rh, h = rh - 6, my = y + h / 2;
    c.fillRoundRect(6, y, 228, h, 10, k.card, k.bg);
    const bool gold = !strcmp_P(it.code, PSTR("GOLD"));
    c.text(gold ? TR("Złoto", "Gold") : it.code, 16, my + 6, FONT_TEXT, k.text, k.card, L_BASE, 0, false);
    if (!it.n) {
      c.text("–", 222, my + 6, FONT_TEXT, k.muted, k.card, R_BASE, 0, false);
      continue;
    }
    // Wykres 30 notowań.
    if (it.n > 1) {
      const int gx = 70, gw = 70, gy = my - 13, gh = 26;
      for (int j = 1; j < it.n; j++) {
        const float x0 = gx + (float)(j - 1) * gw / (it.n - 1), x1 = gx + (float)j * gw / (it.n - 1);
        const float y0 = gy + gh - it.hist[j - 1] * gh / 255.0f, y1 = gy + gh - it.hist[j] * gh / 255.0f;
        c.wideLine(x0, y0, x1, y1, 2.0f, k.accent, k.card);
      }
    }
    snprintf_P(buf, sizeof buf, gold ? PSTR("%.2f") : PSTR("%.4f"), it.rate);
    plDecimal(buf);
    c.text(buf, 224, my + 2, FONT_VALUE, k.text, k.card, R_BASE, 0, false);
    const float pct = it.prev > 0 ? (it.rate - it.prev) / it.prev * 100 : 0;
    const bool up = pct > 0.005f, down = pct < -0.005f;
    // Jak strzałki temperatur na ekranie pogody: wzrost = ciepły, spadek = zimny.
    const uint16_t cc = up ? k.warm : down ? k.cold : k.muted;
    snprintf_P(buf, sizeof buf, PSTR("%.2f%%"), fabsf(pct));
    plDecimal(buf);
    const int tw = c.textWidth(buf, FONT_SMALL);
    c.text(buf, 224, my + 18, FONT_SMALL, cc, k.card, R_BASE, 0, false);
    const int tx = 224 - tw - 11;
    if (up) c.fillTriangle(tx, my + 16, tx + 8, my + 16, tx + 4, my + 9, cc);
    else if (down) c.fillTriangle(tx, my + 9, tx + 8, my + 9, tx + 4, my + 16, cc);
  }
}
