// Ekrany informacyjne 240x240: Gmail, szczegółowa jakość powietrza, kursy NBP.
// Zmieniają się tylko po nowych danych (wtedy full=true); co minutę rysowany jest sam nagłówek.
//
// Gmail:                              Powietrze (pierścień: indeks):     Kursy NBP:
//   41  Gmail              14:37        41  Powietrze          14:37       41  Kursy NBP          14:37
//   95  3  nowe dziś                   118  86  Zła                        80  EUR  ╱╲╱‾╲      4,2615
//          nieprzeczytane: 120                  indeks europejski          91                  ▲ 0,12%
//  127  Jan Kowalski                   145  PM2.5  PM10  NO2  O3               ... (do 4 wierszy)
//  143  Faktura za grudzień            164   58     91    44   12
//  ...  (do 3 wiadomości)              205  ▂▃▅▃▂▁ indeks na 12 godzin
//                                      223  Smog – wietrz dopiero ok. 3:00
#include <math.h>
#include <stdio.h>
#include <string.h>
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
  if (!full) return header(c, s, RS("Gmail"), zone(c, k, k.accent, HEAD, false));
  if (!configured)
    return message(c, s, RS("Gmail"), TR("Połącz konto Google", "Connect your Google account"), TR("panel: Urządzenie · Konto Google", "panel: Device · Google account"), k);
  if (!m.valid) return message(c, s, RS("Gmail"), TR("Brak danych poczty", "No mail data"), m.error, k);
  const Colors z = zone(c, k, k.accent, 105, true);
  const int x0 = mx(), w = 240 - 2 * x0;
  char buf[72];
  header(c, s, RS("Gmail"), z);
  // Nowe dziś (duża liczba) i wszystkie nieprzeczytane (drobniej, obok).
  if (m.today > 99) snprintf_P(buf, sizeof buf, PSTR("99+"));
  else snprintf_P(buf, sizeof buf, PSTR("%d"), m.today);
  put(c, buf, x0 - 1, 95, FONT_MID, m.today ? z.text : z.muted, z);
  const int x = x0 + 8 + c.textWidth(buf, FONT_MID);
  put(c, m.today == 1 ? TR("nowa dziś", "new today") : TR("nowe dziś", "new today"), x, 78, FONT_TEXT, z.accent, z);
  snprintf_P(buf, sizeof buf, TRP("nieprzeczytane: %d", "unread: %d"), m.unread);
  putFit(c, buf, x, 95, FONT_SMALL, z.muted, z, 240 - x0 - x);
  if (!m.today)
    return put(c, m.unread ? TR("Dziś nic nowego", "Nothing new today") : TR("Skrzynka przeczytana", "Inbox zero"), 120, 166,
               FONT_TEXT, k.muted, k, MID);
  for (int i = 0; i < m.count; i++) {
    const int y = 129 + i * 39;
    snprintf_P(buf, sizeof buf, PSTR("%s"), m.m[i].from[0] ? m.m[i].from : "?");
    putFit(c, buf, x0, y, FONT_TEXT, k.text, k, w);
    snprintf_P(buf, sizeof buf, PSTR("%s"), m.m[i].subj[0] ? m.m[i].subj : TR("(bez tematu)", "(no subject)"));
    putFit(c, buf, x0, y + 16, FONT_SMALL, k.muted, k, w);
  }
}

void Screen::drawAir(Canvas& c, const ScreenState& s, const Theme& t, bool full) {
  const Colors k(t);
  const WeatherData* w = s.wx;
  const char* name = TR("Powietrze", "Air quality");
  if (!w || !w->valid || w->aqi < 0) {
    if (full) message(c, s, name, TR("Brak danych o powietrzu", "No air quality data"), s.locationSet ? nullptr : TR("ustaw lokalizację w panelu", "set the location in the panel"), k);
    else header(c, s, name, zone(c, k, k.accent, HEAD, false));
    return;
  }
  const uint16_t col = k.aq(aqiColor(w->aqi));
  const Colors z = zone(c, k, col, 134, full);
  header(c, s, name, z);
  if (!full) return;
  const int x0 = mx(), x1 = 240 - x0, dy = low(8);
  const Arc arc{0, w->aqi * 12, col};  // cały obwód = 120 (skala indeksu powyżej 100 to już "bardzo zła")
  ring(c, &arc, 1, k);
  char buf[48];
  snprintf_P(buf, sizeof buf, PSTR("%d"), w->aqi);
  const int x = number(c, buf, x0, 118, 110, z.text, z) + 12;
  snprintf_P(buf, sizeof buf, PSTR("%s"), aqiCategory(w->aqi));
  if (buf[0] >= 'a' && buf[0] <= 'z') buf[0] -= 'a' - 'A';
  char l[2][64];
  const int n = wrapLines(c, buf, FONT_TEXT, x1 - x, l, 2);
  for (int i = 0; i < n; i++) put(c, l[i], x, 84 + (i + 1 - n) * 19, FONT_TEXT, z.field ? z.text : col, z);
  put(c, TR("indeks", "European"), x, 102, FONT_SMALL, z.muted, z);
  put(c, TR("europejski", "AQI"), x, 118, FONT_SMALL, z.muted, z);

  // Zanieczyszczenia (µg/m³), kolor wg normy WHO 24 h.
  static const char LBL[4][6] PROGMEM = {"PM2.5", "PM10", "NO2", "O3"};
  const float val[4] = {w->pm25, w->pm10, w->no2, w->o3};
  static const float NORM[4] = {15, 45, 25, 100};
  for (int i = 0; i < 4; i++) {
    const Align a = i == 3 ? RIGHT : LEFT;
    const int px = i == 3 ? x1 : x0 + i * 62;
    put(c, ramStr(LBL[i]), px, 145 + dy, FONT_SMALL, k.muted, k, a);
    if (val[i] < 0) snprintf_P(buf, sizeof buf, PSTR("–"));
    else snprintf_P(buf, sizeof buf, PSTR("%d"), (int)lroundf(val[i]));
    put(c, buf, px, 164 + dy, FONT_TEXT, normColor(val[i], NORM[i], k), k, a);
  }

  // Słupki indeksu na najbliższe godziny (wysokość do 100 = pełna; powyżej ucięte).
  const int step = (x1 - x0 + 3) / WeatherData::AQ_HOURS;
  for (int i = 0; i < WeatherData::AQ_HOURS; i++) {
    const int v = w->aqiNext[i];
    if (v < 0) continue;
    const int h = 3 + (v >= 100 ? 27 : v * 27 / 100);
    c.fillRoundRect(x0 + i * step, 205 + dy - h, step - 3, h, 3, k.aq(aqiColor(v)), k.bg);
  }

  // Porada: wietrzenie teraz / o godzinie z najlepszym powietrzem / smog.
  uint16_t ac = k.muted;  // dobra / smog - w kolorze kategorii
  if (w->aqi <= 40) {
    snprintf_P(buf, sizeof buf, TRP("Dobry czas na wietrzenie", "Good time to air the room"));
    ac = col;
  } else if (w->aqi > 80) {
    if (w->bestHour >= 0 && w->bestAqi <= 40)
      snprintf_P(buf, sizeof buf, TRP("Smog – wietrz dopiero ok. %d:00", "Smog – air only at about %d:00"), w->bestHour);
    else snprintf_P(buf, sizeof buf, TRP("Smog – nie otwieraj okien", "Smog – keep windows shut"));
    ac = col;
  } else if (w->bestHour >= 0 && w->bestAqi <= 40) {
    snprintf_P(buf, sizeof buf, TRP("Wietrz najlepiej ok. %d:00", "Best to air at about %d:00"), w->bestHour);
  } else {
    snprintf_P(buf, sizeof buf, TRP("Wietrz krótko", "Air the room briefly"));
  }
  putFit(c, buf, 120, 223 + dy, FONT_SMALL, ac, k, 200, MID);
}

void Screen::drawFx(Canvas& c, const ScreenState& s, const FxData& fx, const Theme& t, bool full) {
  const Colors k(t);
  const char* name = TR("Kursy NBP", "NBP rates");
  if (full && !fx.valid)
    return message(c, s, name, TR("Brak kursów", "No rates yet"), fx.error[0] ? fx.error : TR("pobieranie...", "loading..."), k);
  header(c, s, name, zone(c, k, k.accent, HEAD, full));
  if (!full) return;
  char buf[40];
  // Wysokość wiersza zależna od liczby pozycji (1-4).
  const int x0 = mx(), x1 = 240 - x0, rows = fx.count, rh = rows >= 4 ? 45 : rows == 3 ? 58 : 66;
  for (int i = 0; i < rows; i++) {
    const FxItem& it = fx.it[i];
    const int y = HEAD + 1 + i * rh, my = y + rh / 2;
    if (i) c.fillRect(x0, y, x1 - x0, 1, k.line);
    const bool gold = !strcmp_P(it.code, PSTR("GOLD"));
    put(c, gold ? TR("Złoto", "Gold") : it.code, x0, my + 6, FONT_TEXT, k.text, k);
    if (!it.n) {
      put(c, "–", x1, my + 6, FONT_TEXT, k.muted, k, RIGHT);
      continue;
    }
    // Wykres 30 notowań; punkt = ostatnie.
    const int gx = 68, gw = 78, gy = my - 12, gh = 24;
    float px = gx, py = 0;
    for (int j = 0; j < it.n; j++) {
      const float qx = gx + (it.n > 1 ? (float)j * gw / (it.n - 1) : gw), qy = gy + gh - it.hist[j] * gh / 255.0f;
      if (j) c.wideLine(px, py, qx, qy, 2.0f, k.accent, k.bg);
      px = qx;
      py = qy;
    }
    c.fillCircle(px, py, 3.4f, k.text, k.bg);
    snprintf_P(buf, sizeof buf, gold ? PSTR("%.2f") : PSTR("%.4f"), it.rate);
    plDecimal(buf);
    put(c, buf, x1, my + 2, FONT_VALUE, k.text, k, RIGHT);
    const float pct = it.prev > 0 ? (it.rate - it.prev) / it.prev * 100 : 0;
    const bool up = pct > 0.005f, down = pct < -0.005f;
    // Jak temperatury: wzrost = ciepły, spadek = zimny.
    const uint16_t cc = up ? k.warm : down ? k.cold : k.muted;
    snprintf_P(buf, sizeof buf, PSTR("%.2f%%"), fabsf(pct));
    plDecimal(buf);
    put(c, buf, x1, my + 17, FONT_SMALL, cc, k, RIGHT);
    if (up || down) triangle(c, x1 - c.textWidth(buf, FONT_SMALL) - 13, my + 15, up, cc);
  }
}
