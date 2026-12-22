// Układ ekranu 240x240 (wszystkie współrzędne w pikselach):
//
//   0 ┌──────────────────────────────────────┐
//     │ 14:37                        [ikona] │  zegar (kolor akcentu) + ikona pogody 64x64
//  80 │ Czwartek, 17 grudnia          Kraków │  data <-> "Panel: 192.168.1.23", miasto
//  88 │╭────────────────────────────────────╮│
//     ││  -2°        Pochmurno              ││  karta: temperatura teraz, opis,
//     ││             Odczuwalna -6°         ││  odczuwalna,
//     ││             ▼ -5°   ▲ 1°           ││  min / max dziś
// 150 │╰────────────────────────────────────╯│
// 156 │ [ 87 %   ] [ 12 km/h ] [ 1013 hPa ]  │  wilgotność / wiatr (+strzałka) / ciśnienie
// 198 │ [ 07:38  15:24 ] [ Dobra          ]  │  wschód i zachód słońca / jakość powietrza
// 236 └──────────────────────────────────────┘
#include "screen.h"
#include "screen_common.h"
#include "fonts.h"
#include <algorithm>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "pstr.h"
#include "lang.h"

namespace {
const char DAYS_PL[7][14] PROGMEM = {"Niedziela", "Poniedziałek", "Wtorek", "Środa", "Czwartek", "Piątek", "Sobota"};
const char DAYS_EN[7][10] PROGMEM = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
// Skrócone nazwy miesięcy (pełne nie mieszczą się obok nazwy miejscowości).
const char MONTHS_PL[12][5] PROGMEM = {"sty", "lut", "mar", "kwi", "maj", "cze", "lip", "sie", "wrz", "paź", "lis", "gru"};
const char MONTHS_EN[12][4] PROGMEM = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
}  // namespace

const char* ScreenUtil::dayName(int wday) {
  static char buf[16];
  const int i = (wday % 7 + 7) % 7;
  strncpy_P(buf, Lang::pl ? DAYS_PL[i] : DAYS_EN[i], sizeof buf - 1);
  buf[sizeof buf - 1] = 0;
  return buf;
}

void ScreenUtil::formatDate(char* buf, size_t n, int wday, int mday, int mon) {
  char m[16];
  const int i = (mon % 12 + 12) % 12;
  strncpy_P(m, Lang::pl ? MONTHS_PL[i] : MONTHS_EN[i], sizeof m - 1);
  m[sizeof m - 1] = 0;
  const char* d = dayName(wday);
  if (Lang::pl) snprintf_P(buf, n, PSTR("%s, %d %s"), d, mday, m);  // Czwartek, 17 gru
  else snprintf_P(buf, n, PSTR("%s, %s %d"), d, m, mday);          // Thursday, Dec 17
}

// Tekst przycięty do szerokości (z kropką na końcu), gdy się nie mieści.
void ScreenUtil::fitText(Canvas& c, char* s, const uint8_t* font, int maxW) {
  if (c.textWidth(s, font) <= maxW) return;
  size_t len = strlen(s);
  while (len > 1) {
    do { len--; } while (len > 0 && (s[len] & 0xC0) == 0x80);  // nie tnij w środku znaku UTF-8
    s[len] = '.';
    s[len + 1] = 0;
    if (c.textWidth(s, font) <= maxW) return;
  }
}

namespace {
using namespace ScreenUtil;

#define DEG "\xC2\xB0"

// --- geometria ---
const int CLOCK_X = 8, CLOCK_BASE = 55, CLOCK_PAD = 156;
const int ICON_X = 170, ICON_Y = 0, ICON_S = 64;
const int INFO_BASE = 81;
const int CARD_X = 6, CARD_Y = 88, CARD_W = 228, CARD_H = 62, RADIUS = 10;
const int COL2_X = 118;
const int T1_Y = 156, T2_Y = 198, TILE_H = 38;


bool isLight(uint32_t rgb) {
  const int r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
  return (r * 299 + g * 587 + b * 114) / 1000 > 140;
}

int roundTemp(float v) {
  int r = (int)lroundf(v);
  return r == 0 ? 0 : r;  // bez "-0"
}

void fmtTime(char* buf, size_t n, int minutes) {
  if (minutes < 0) snprintf_P(buf, n, PSTR("--:--"));
  else snprintf_P(buf, n, PSTR("%02d:%02d"), minutes / 60, minutes % 60);
}

// ---------------------------------------------------------------- ikony pogody
enum Icon { I_CLEAR, I_PARTLY, I_OVERCAST, I_FOG, I_DRIZZLE, I_RAIN, I_SHOWERS, I_SLEET, I_SNOW, I_THUNDER };

Icon iconFor(int code) {
  switch (code) {
    case 0: return I_CLEAR;
    case 1: case 2: return I_PARTLY;
    case 3: return I_OVERCAST;
    case 45: case 48: return I_FOG;
    case 51: case 53: case 55: return I_DRIZZLE;
    case 56: case 57: case 66: case 67: return I_SLEET;
    case 61: case 63: case 65: return I_RAIN;
    case 80: case 81: case 82: return I_SHOWERS;
    case 71: case 73: case 75: case 77: case 85: case 86: return I_SNOW;
    case 95: case 96: case 99: return I_THUNDER;
    default: return I_OVERCAST;
  }
}

struct IconColors {
  uint16_t bg, sun, moon, cloud, cloudDark, rain, snow, bolt, fog;
};

void sun(Canvas& c, const IconColors& k, float cx, float cy, float r) {
  for (int i = 0; i < 8; i++) {
    const float a = i * (float)M_PI / 4;
    c.wideLine(cx + cosf(a) * (r + 4.5f), cy + sinf(a) * (r + 4.5f), cx + cosf(a) * (r + 9.5f),
               cy + sinf(a) * (r + 9.5f), r > 10 ? 3.6f : 3.0f, k.sun, BG_READ);
  }
  c.fillCircle(cx, cy, r, k.sun, BG_READ);
}

void moon(Canvas& c, const IconColors& k, float cx, float cy, float r) {
  c.fillCircle(cx, cy, r, k.moon, BG_READ);
  c.fillCircle(cx + r * 0.55f, cy - r * 0.42f, r * 0.82f, k.bg, BG_READ);  // wycięcie -> sierp
}

// Chmura o szerokości ok. 2*s, środek podstawy w (cx, cy).
void cloud(Canvas& c, float cx, float cy, float s, uint16_t col) {
  c.fillCircle(cx - s * 0.42f, cy - s * 0.12f, s * 0.36f, col, BG_READ);
  c.fillCircle(cx + s * 0.05f, cy - s * 0.34f, s * 0.50f, col, BG_READ);
  c.fillCircle(cx + s * 0.50f, cy - s * 0.10f, s * 0.34f, col, BG_READ);
  c.fillRoundRect(lroundf(cx - s * 0.80f), lroundf(cy - s * 0.22f), lroundf(s * 1.62f), lroundf(s * 0.48f),
                  lroundf(s * 0.24f), col, BG_READ);
}

void drops(Canvas& c, float y, uint16_t col, int n, float len) {
  for (int i = 0; i < n; i++) {
    const float x = 32 - (n - 1) * 6.5f + i * 13;
    c.wideLine(x + 2, y, x - 2, y + len, 3.2f, col, BG_READ);
  }
}

void flake(Canvas& c, float x, float y, uint16_t col) {
  for (int i = 0; i < 3; i++) {
    const float a = i * (float)M_PI / 3 + (float)M_PI / 2;
    c.wideLine(x - cosf(a) * 4.5f, y - sinf(a) * 4.5f, x + cosf(a) * 4.5f, y + sinf(a) * 4.5f, 2.0f, col, BG_READ);
  }
}

void drawIcon(Canvas& c, int code, bool day, const Theme& t, uint32_t bgRgb) {
  const bool light = isLight(bgRgb);
  IconColors k;
  k.bg = rgb565(bgRgb);
  k.sun = rgb565(0xFFC53D);
  k.moon = rgb565(light ? 0xC9A227 : 0xF2E7BF);
  k.cloud = rgb565(light ? 0xAAB7CB : 0xE2E8F0);
  k.cloudDark = rgb565(light ? 0x7D8AA2 : 0x9AA8BD);
  k.rain = rgb565(t.cold);
  k.snow = rgb565(light ? 0x7D8AA2 : 0xFFFFFF);
  k.bolt = rgb565(0xFFC53D);
  k.fog = rgb565(t.muted);

  c.fillRect(0, 0, ICON_S, ICON_S, k.bg);
  switch (iconFor(code)) {
    case I_CLEAR:
      if (day) sun(c, k, 32, 32, 13);
      else moon(c, k, 32, 32, 17);
      break;
    case I_PARTLY:
      if (day) sun(c, k, 23, 22, 10);
      else moon(c, k, 22, 21, 12);
      cloud(c, 37, 46, 21, k.cloud);
      break;
    case I_OVERCAST:
      cloud(c, 41, 33, 15, k.cloudDark);
      cloud(c, 29, 46, 22, k.cloud);
      break;
    case I_FOG:
      cloud(c, 32, 32, 21, k.cloud);
      c.wideLine(12, 44, 52, 44, 3.5f, k.fog, BG_READ);
      c.wideLine(16, 51, 48, 51, 3.5f, k.fog, BG_READ);
      c.wideLine(12, 58, 52, 58, 3.5f, k.fog, BG_READ);
      break;
    case I_DRIZZLE:
      cloud(c, 32, 34, 23, k.cloud);
      for (int i = 0; i < 3; i++) {
        c.fillCircle(21 + i * 11, 46 + (i % 2) * 6, 2, k.rain, BG_READ);
        c.fillCircle(25 + i * 11, 56 - (i % 2) * 5, 2, k.rain, BG_READ);
      }
      break;
    case I_RAIN:
      cloud(c, 32, 34, 23, k.cloudDark);
      drops(c, 44, k.rain, 3, 12);
      break;
    case I_SHOWERS:
      if (day) sun(c, k, 20, 16, 8);
      else moon(c, k, 19, 16, 9);
      cloud(c, 35, 34, 21, k.cloud);
      drops(c, 44, k.rain, 3, 11);
      break;
    case I_SLEET:
      cloud(c, 32, 34, 23, k.cloudDark);
      c.wideLine(22, 44, 18, 55, 3.2f, k.rain, BG_READ);
      flake(c, 32, 52, k.snow);
      c.wideLine(46, 44, 42, 55, 3.2f, k.rain, BG_READ);
      break;
    case I_SNOW:
      cloud(c, 32, 34, 23, k.cloud);
      flake(c, 19, 48, k.snow);
      flake(c, 32, 55, k.snow);
      flake(c, 45, 48, k.snow);
      break;
    case I_THUNDER:
      cloud(c, 32, 32, 23, k.cloudDark);
      c.fillTriangle(34, 38, 24, 52, 32, 52, k.bolt);
      c.fillTriangle(32, 50, 38, 50, 27, 63, k.bolt);
      break;
  }
}

// ---------------------------------------------------------------- elementy
void tile(Canvas& c, int x, int y, int w, const Colors& k) {
  c.fillRoundRect(x, y, w, TILE_H, RADIUS, k.card, k.bg);
}

// Wartość (duża) + jednostka (mała, przygaszona), wycentrowane w cx; etykieta pod spodem.
void valueTile(Canvas& c, int cx, int y, const char* value, const char* unit, const char* label, uint16_t valueColor,
               const Colors& k) {
  const int wv = c.textWidth(value, FONT_VALUE);
  const int wu = unit && *unit ? c.textWidth(unit, FONT_SMALL) + 3 : 0;
  const int x = cx - (wv + wu) / 2;
  c.text(value, x, y + 22, FONT_VALUE, valueColor, k.card, L_BASE, 0, false);
  if (wu) c.text(unit, x + wv + 3, y + 22, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);
  if (label) c.text(label, cx, y + 34, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
}

void arrow(Canvas& c, int cx, int cy, int towardsDeg, uint16_t col, uint16_t bg) {
  // 0 st. = północ (w górę ekranu), zgodnie z ruchem wskazówek zegara
  const float a = towardsDeg * (float)M_PI / 180.0f;
  const float dx = sinf(a), dy = -cosf(a);
  const float tipX = cx + dx * 5.5f, tipY = cy + dy * 5.5f;
  c.wideLine(cx - dx * 5, cy - dy * 5, cx + dx * 1.5f, cy + dy * 1.5f, 2.0f, col, bg);
  const float px = -dy, py = dx;  // prostopadła
  c.fillTriangle(lroundf(tipX), lroundf(tipY), lroundf(cx + px * 4 - dx * 0.5f), lroundf(cy + py * 4 - dy * 0.5f),
                 lroundf(cx - px * 4 - dx * 0.5f), lroundf(cy - py * 4 - dy * 0.5f), col);
}

// ▼ min ▲ max; draw=false tylko mierzy. Zwraca x za ostatnim znakiem.
// Mniejsza czcionka ma też ciaśniejsze odstępy (miejsce na szansę opadów).
int minMax(Canvas& c, int x, int base, float tmin, float tmax, const Colors& k, const uint8_t* font = FONT_TEXT,
           bool draw = true) {
  char buf[12];
  const bool big = font == FONT_TEXT;
  const int gap = big ? 12 : 6, tx = big ? 13 : 11;
  // ▼ min
  snprintf_P(buf, sizeof buf, PSTR("%d" DEG), roundTemp(tmin));
  if (draw) {
    c.fillTriangle(x, base - 10, x + 9, base - 10, x + 4, base - 2, k.cold);
    c.text(buf, x + tx, base, font, k.cold, k.card, L_BASE, 0, false);
  }
  x += tx + c.textWidth(buf, font) + gap;
  // ▲ max
  snprintf_P(buf, sizeof buf, PSTR("%d" DEG), roundTemp(tmax));
  if (draw) {
    c.fillTriangle(x + 4, base - 11, x, base - 3, x + 9, base - 3, k.warm);
    c.text(buf, x + tx, base, font, k.warm, k.card, L_BASE, 0, false);
  }
  return x + tx + c.textWidth(buf, font);
}

// Parasol (11 x 13 px), base = linia bazowa tekstu obok.
void umbrella(Canvas& c, int x, int base, uint16_t col, uint16_t bg) {
  const int cx = x + 5, top = base - 12;
  c.fillCircle(cx, top + 5, 5.5f, col, bg);
  c.fillRect(x - 1, top + 5, 13, 7, bg);  // dolna połowa koła: zostaje czasza
  c.wideLine(cx, top + 4, cx, base - 1, 1.5f, col, bg);
  c.wideLine(cx, base - 1, cx - 3, base - 1, 1.5f, col, bg);
}

// Rząd min/max w karcie, a z prawej (gdy znana) szansa opadów dziś: parasol + "40%".
void minMaxPop(Canvas& c, int x, int base, const WeatherData& w, const Colors& k) {
  if (w.popToday < 0) {
    minMax(c, x, base, w.tmin, w.tmax, k);
    return;
  }
  char pop[8];
  snprintf_P(pop, sizeof pop, PSTR("%u%%"), (uint8_t)(w.popToday > 100 ? 100 : w.popToday));
  const int maxX = CARD_X + CARD_W - 6;
  int popW = 13 + c.textWidth(pop, FONT_SMALL);
  const uint8_t* f = FONT_TEXT;
  int end = minMax(c, x, base, w.tmin, w.tmax, k, f, false);
  if (end + 8 + popW > maxX) {
    f = FONT_SMALL;
    end = minMax(c, x, base, w.tmin, w.tmax, k, f, false);
  }
  // Przy mrozach (np. -12° -10° 100%): rząd zaczyna się trochę wcześniej, a gdy i to za mało, znika znak "%".
  int over = end + 5 + popW - maxX;
  if (over > 8) {
    pop[strlen(pop) - 1] = 0;
    popW = 13 + c.textWidth(pop, FONT_SMALL);
    over = end + 5 + popW - maxX;
  }
  minMax(c, over > 0 ? x - over : x, base, w.tmin, w.tmax, k, f);
  const int px = maxX - popW;  // do prawej krawędzi karty
  umbrella(c, px, base, k.cold, k.card);
  c.text(pop, px + 13, base, FONT_SMALL, k.cold, k.card, L_BASE, 0, false);
}

void cardMessage(Canvas& c, const char* l1, const char* l2, const char* l3, const Colors& k) {
  c.text(l1, CARD_X + CARD_W / 2, CARD_Y + 22, FONT_TEXT, k.text, k.card, C_BASE, 0, false);
  if (l2) c.text(l2, CARD_X + CARD_W / 2, CARD_Y + 41, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
  if (l3) c.text(l3, CARD_X + CARD_W / 2, CARD_Y + 56, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
}

}  // namespace

void ScreenUtil::weatherIcon(Canvas& c, int x, int y, int code, bool day, const Theme& t, uint32_t bg) {
  Canvas* layer = c.createLayer(ICON_S, ICON_S);  // kształty się nakładają: składanie poza ekranem
  if (!layer) return;
  drawIcon(*layer, code, day, t, bg);
  c.pushLayer(layer, x, y);
  c.deleteLayer(layer);
}

// ---------------------------------------------------------------- API

namespace {
// Opisy kodów WMO, spakowane (oszczędność flash): bajt (kod + 1), opis PL, NUL, opis EN, NUL; na końcu NUL.
const char WMO_TEXT[] PROGMEM =
    "\x01" "Bezchmurnie\0" "Clear sky\0"
    "\x02" "Pogodnie\0" "Mainly clear\0"
    "\x03" "Przejaśnienia\0" "Partly cloudy\0"
    "\x04" "Pochmurno\0" "Overcast\0"
    "\x2e" "Mgła\0" "Fog\0"
    "\x31" "Mgła osadzająca szadź\0" "Rime fog\0"
    "\x34" "Słaba mżawka\0" "Light drizzle\0"
    "\x36" "Mżawka\0" "Drizzle\0"
    "\x38" "Gęsta mżawka\0" "Dense drizzle\0"
    "\x39" "Marznąca mżawka\0" "Freezing drizzle\0"
    "\x3a" "Marznąca mżawka\0" "Freezing drizzle\0"
    "\x3e" "Słaby deszcz\0" "Light rain\0"
    "\x40" "Deszcz\0" "Rain\0"
    "\x42" "Ulewa\0" "Heavy rain\0"
    "\x43" "Marznący deszcz\0" "Freezing rain\0"
    "\x44" "Marznący deszcz\0" "Freezing rain\0"
    "\x48" "Słaby śnieg\0" "Light snow\0"
    "\x4a" "Śnieg\0" "Snow\0"
    "\x4c" "Śnieżyca\0" "Heavy snow\0"
    "\x4e" "Krupa śnieżna\0" "Snow grains\0"
    "\x51" "Przelotny deszcz\0" "Rain showers\0"
    "\x52" "Przelotne opady\0" "Showers\0"
    "\x53" "Gwałtowna ulewa\0" "Violent showers\0"
    "\x56" "Przelotny śnieg\0" "Snow showers\0"
    "\x57" "Intensywny śnieg\0" "Heavy snow showers\0"
    "\x60" "Burza\0" "Thunderstorm\0"
    "\x61" "Burza z gradem\0" "Storm with hail\0"
    "\x64" "Burza z gradem\0" "Storm with hail\0";
const size_t WMO_MAX = 28;  // najdłuższy opis + NUL
const char AQI_TEXT[][14] PROGMEM = {"brak danych", "bardzo dobra", "dobra", "umiarkowana", "dostateczna", "zła", "bardzo zła"};
// Nazwy jak w europejskim indeksie (EEA).
const char AQI_EN[][15] PROGMEM = {"no data", "good", "fair", "moderate", "poor", "very poor", "extremely poor"};
// Krótkie formy na kafelek ekranu pogody.
const char AQI_PL_S[][10] PROGMEM = {"brak", "b. dobra", "dobra", "umiark.", "dostat.", "zła", "b. zła"};
const char AQI_EN_S[][10] PROGMEM = {"no data", "good", "fair", "moderate", "poor", "v. poor", "ext. poor"};
}  // namespace

// Wynik w buforze statycznym: ważny do następnego wywołania (wystarcza do skopiowania/wypisania).
const char* Screen::weatherDescription(int code) {
  static char buf[WMO_MAX];
  strcpy(buf, "-");
  for (PGM_P p = WMO_TEXT; pgm_read_byte(p);) {
    const bool hit = pgm_read_byte(p) == code + 1;
    p++;
    PGM_P en = p + strlen_P(p) + 1;
    if (hit) {
      strncpy_P(buf, Lang::pl ? p : en, sizeof buf - 1);
      buf[sizeof buf - 1] = 0;
      break;
    }
    p = en + strlen_P(en) + 1;
  }
  return buf;
}

// European AQI (Open-Meteo / CAMS), nazwy kategorii jak w polskim indeksie jakości powietrza.
const char* Screen::aqiCategory(int aqi, bool brief) {
  static char buf[sizeof(AQI_EN[0])];
  const int i = aqi < 0 ? 0 : aqi <= 20 ? 1 : aqi <= 40 ? 2 : aqi <= 60 ? 3 : aqi <= 80 ? 4 : aqi <= 100 ? 5 : 6;
  strncpy_P(buf, brief ? (Lang::pl ? AQI_PL_S[i] : AQI_EN_S[i]) : (Lang::pl ? AQI_TEXT[i] : AQI_EN[i]), sizeof buf - 1);
  buf[sizeof buf - 1] = 0;
  return buf;
}

uint32_t Screen::aqiColor(int aqi) {
  if (aqi < 0) return 0x8A9BB8;
  if (aqi <= 20) return 0x34D399;
  if (aqi <= 40) return 0xA3E635;
  if (aqi <= 60) return 0xFACC15;
  if (aqi <= 80) return 0xFB923C;
  if (aqi <= 100) return 0xF43F5E;
  return 0xC026D3;
}

const char* Screen::windDirection(int deg) {
  static const char D[8][8] PROGMEM = {"Pn", "Pn-Wsch", "Wsch", "Pd-Wsch", "Pd", "Pd-Zach", "Zach", "Pn-Zach"};
  static const char E[8][3] PROGMEM = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  static char buf[8];
  const int i = ((deg % 360 + 360) % 360 + 22) / 45 % 8;
  strncpy_P(buf, Lang::pl ? D[i] : E[i], sizeof buf - 1);
  buf[sizeof buf - 1] = 0;
  return buf;
}

void Screen::drawClock(Canvas& c, const ScreenState& s, const Theme& t) {
  const Colors k(t);
  char buf[8];
  if (s.timeValid) snprintf_P(buf, sizeof buf, PSTR("%02d:%02d"), s.hour, s.minute);
  else snprintf_P(buf, sizeof buf, PSTR("--:--"));
  c.text(buf, CLOCK_X, CLOCK_BASE, FONT_CLOCK, k.accent, k.bg, L_BASE, CLOCK_PAD);
}

void Screen::drawInfoLine(Canvas& c, const ScreenState& s, const Theme& t) {
  const Colors k(t);
  char buf[48];
  uint16_t col = k.text;
  if (s.showIp) {
    snprintf_P(buf, sizeof buf, PSTR("Panel: %s"), s.ip);
    col = k.accent;
  } else if (s.apSsid) {
    snprintf_P(buf, sizeof buf, PSTR("Wi-Fi: %s"), s.apSsid);
    col = k.warm;
  } else if (s.timeValid) {
    formatDate(buf, sizeof buf, s.wday, s.mday, s.mon);
  } else {
    snprintf_P(buf, sizeof buf, TRP("Synchronizacja czasu...", "Syncing time..."));
    col = k.muted;
  }
  // Pole na całą szerokość: kasuje też miasto, które dorysowujemy przy dacie.
  c.text(buf, 8, INFO_BASE, FONT_TEXT, col, k.bg, L_BASE, 226);
  if (!s.showIp && !s.apSsid && s.city && *s.city) {
    const int dateW = c.textWidth(buf, FONT_TEXT);
    char city[40];
    snprintf_P(city, sizeof city, PSTR("%s"), s.city);
    const int maxW = 232 - (8 + dateW + 10);
    if (maxW > 24) {
      fitText(c, city, FONT_SMALL, maxW);
      c.text(city, 232, INFO_BASE, FONT_SMALL, k.muted, k.bg, R_BASE);
    }
  }
}

void Screen::drawWeather(Canvas& c, const ScreenState& s, const Theme& t) {
  const Colors k(t);
  const WeatherData* w = (s.wx && s.wx->valid) ? s.wx : nullptr;
  char buf[48], buf2[16];

  // Ikona (na warstwie: nakładające się kształty wygładzone bez obwódek)
  if (w) weatherIcon(c, ICON_X, ICON_Y, w->code, w->isDay, t, t.bg);
  else c.fillRect(ICON_X, ICON_Y, ICON_S, ICON_S, k.bg);

  // Karta główna
  c.fillRoundRect(CARD_X, CARD_Y, CARD_W, CARD_H, RADIUS + 2, k.card, k.bg);
  if (!w) {
    if (s.apSsid) {
      cardMessage(c, TR("Brak połączenia z Wi-Fi", "No Wi-Fi connection"), TR("Połącz się z siecią", "Connect to network"), s.apSsid, k);
    } else if (!s.locationSet) {
      snprintf_P(buf, sizeof buf, PSTR("http://%s"), s.ip);
      cardMessage(c, TR("Ustaw lokalizację", "Set your location"), TR("w panelu w przeglądarce:", "in the web panel:"), buf, k);
    } else if (s.wxError && *s.wxError) {
      snprintf_P(buf, sizeof buf, PSTR("%s"), s.wxError);
      fitText(c, buf, FONT_SMALL, CARD_W - 16);
      cardMessage(c, TR("Brak danych pogody", "No weather data"), buf, TR("ponowię próbę za chwilę", "retrying shortly"), k);
    } else {
      cardMessage(c, TR("Pobieranie pogody...", "Loading weather..."), nullptr, nullptr, k);
    }
  } else {
    snprintf_P(buf, sizeof buf, PSTR("%d" DEG), roundTemp(w->temp));
    c.text(buf, (CARD_X + COL2_X) / 2 + 2, CARD_Y + 47, FONT_TEMP, k.text, k.card, C_BASE, 0, false);

    snprintf_P(buf, sizeof buf, PSTR("%s"), weatherDescription(w->code));
    const int colW = CARD_X + CARD_W - COL2_X - 8;
    const uint8_t* f = c.textWidth(buf, FONT_TEXT) <= colW ? FONT_TEXT : FONT_SMALL;
    fitText(c, buf, f, colW);
    c.text(buf, COL2_X, CARD_Y + 20, f, k.text, k.card, L_BASE, 0, false);

    snprintf_P(buf, sizeof buf, TRP("Odczuwalna %d" DEG, "Feels like %d" DEG), roundTemp(w->feels));
    c.text(buf, COL2_X, CARD_Y + 38, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);

    minMaxPop(c, COL2_X, CARD_Y + 56, *w, k);
  }

  // Rząd 1: wilgotność | wiatr | ciśnienie
  const int tw = 72;
  for (int i = 0; i < 3; i++) tile(c, 6 + i * (tw + 6), T1_Y, tw, k);
  if (w) {
    snprintf_P(buf, sizeof buf, PSTR("%d%%"), w->humidity);
    valueTile(c, 6 + tw / 2, T1_Y, buf, nullptr, TR("wilgotność", "humidity"), k.text, k);

    snprintf_P(buf, sizeof buf, PSTR("%d"), (int)lroundf(w->wind));
    valueTile(c, 84 + tw / 2, T1_Y, buf, RS("km/h"), nullptr, k.text, k);
    const char* dir = windDirection(w->windDir);
    const int dw = c.textWidth(dir, FONT_SMALL);
    const int lx = 84 + tw / 2 - (dw + 14) / 2;
    arrow(c, lx + 5, T1_Y + 30, (w->windDir + 180) % 360, k.muted, k.card);
    c.text(dir, lx + 14, T1_Y + 34, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);

    snprintf_P(buf, sizeof buf, PSTR("%d"), (int)lroundf(w->pressure));
    valueTile(c, 162 + tw / 2, T1_Y, buf, RS("hPa"), TR("ciśnienie", "pressure"), k.text, k);
  } else {
    valueTile(c, 6 + tw / 2, T1_Y, RS("--"), nullptr, TR("wilgotność", "humidity"), k.muted, k);
    valueTile(c, 84 + tw / 2, T1_Y, RS("--"), nullptr, TR("wiatr", "wind"), k.muted, k);
    valueTile(c, 162 + tw / 2, T1_Y, RS("--"), nullptr, TR("ciśnienie", "pressure"), k.muted, k);
  }

  // Rząd 2: wschód + zachód słońca | jakość powietrza
  const int sw = 124;
  tile(c, 6, T2_Y, sw, k);
  fmtTime(buf, sizeof buf, w ? w->sunrise : -1);
  fmtTime(buf2, sizeof buf2, w ? w->sunset : -1);
  valueTile(c, 6 + sw / 4 + 1, T2_Y, buf, nullptr, TR("wschód", "sunrise"), w ? k.warm : k.muted, k);
  valueTile(c, 6 + sw * 3 / 4 - 1, T2_Y, buf2, nullptr, TR("zachód", "sunset"), w ? k.text : k.muted, k);

  drawAirTile(c, s, t);
}

// Kafelek jakości powietrza / indeksu UV. Gdy są oba, ScreenState::showUv wybiera, który
// pokazać (zmiana co kilka sekund, przerysowywany tylko ten kafelek).
void Screen::drawAirTile(Canvas& c, const ScreenState& s, const Theme& t) {
  const Colors k(t);
  const WeatherData* w = (s.wx && s.wx->valid) ? s.wx : nullptr;
  char buf[48];
  const int sw = 124, aw = 228 - sw - 6;
  const int ax = 6 + sw + 6, acx = ax + aw / 2;
  tile(c, ax, T2_Y, aw, k);
  const bool uv = w && w->uvMax >= 0 && (w->aqi < 0 || s.showUv);
  if (w && w->aqi >= 0 && !uv) {
    const uint16_t col = k.aq(aqiColor(w->aqi));
    // Pełna nazwa, a gdy się nie mieści - skrót (np. "extremely poor" -> "ext. poor").
    snprintf_P(buf, sizeof buf, PSTR("%s"), aqiCategory(w->aqi));
    if (c.textWidth(buf, FONT_TEXT) > aw - 22) snprintf_P(buf, sizeof buf, PSTR("%s"), aqiCategory(w->aqi, true));
    if (buf[0] >= 'a' && buf[0] <= 'z') buf[0] = buf[0] - 'a' + 'A';  // wielka litera
    const uint8_t* f = c.textWidth(buf, FONT_TEXT) <= aw - 22 ? FONT_TEXT : FONT_SMALL;
    const int tw2 = c.textWidth(buf, f);
    const int x0 = acx - (tw2 + 11) / 2;
    c.fillCircle(x0 + 3.5f, T2_Y + 15, 3.5f, col, k.card);
    c.text(buf, x0 + 11, T2_Y + 21, f, col, k.card, L_BASE, 0, false);
    snprintf_P(buf, sizeof buf, TRP("powietrze %d", "air quality %d"), w->aqi);
    c.text(buf, acx, T2_Y + 34, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
  } else if (uv) {
    snprintf_P(buf, sizeof buf, PSTR("%d"), (int)lroundf(w->uvMax));
    valueTile(c, acx, T2_Y, buf, nullptr, TR("indeks UV", "UV index"), k.text, k);
  } else {
    valueTile(c, acx, T2_Y, RS("--"), nullptr, TR("powietrze", "air quality"), k.muted, k);
  }
}

// ---------------------------------------------------------------- prognoza
// Ekran prognozy (240x240):
//
//   0 ┌──────────────────────────────────────┐
//  30 │ Prognoza                       14:37 │  nagłówek + zegar
//  50 │ Kraków                               │
//  58 │╭────────────────────────────────────╮│
//  75 ││ Jutro · Piątek          wiatr 25 km/h││
//  98 ││ [ikona]  Przelotny deszcz          ││  opis
// 119 ││          ▼ -3°  ▲ 4°               ││  min / max
// 136 ││          dzień 2°  [parasol] 80% 3 mm││
// 142 │╰────────────────────────────────────╯│
// 148 │  (pojutrze - tak samo)               │
// 232 └──────────────────────────────────────┘
namespace {
const int FC_Y0 = 58, FC_H = 84, FC_GAP = 6, FC_TX = 80;

// Dolny wiersz karty: temperatura w dzień i opady (szansa, suma w mm).
void dayText(char* buf, size_t n, const DayForecast& f) {
  buf[0] = 0;
  if (f.valid && f.hasDay) snprintf_P(buf, n, TRP("dzień %d" DEG, "day %d" DEG), roundTemp(f.tday));
}
void rainText(char* buf, size_t n, const DayForecast& f, bool mm) {
  buf[0] = 0;
  if (!f.valid) return;
  if (f.pop >= 0) snprintf_P(buf, n, PSTR("%d%%"), f.pop);
  else mm = true;  // sama suma opadów
  const size_t l = strlen(buf);
  if (!mm) return;
  if (f.precip >= 0.1f && f.precip < 0.95f) snprintf_P(buf + l, n - l, PSTR(" <1 mm"));
  else snprintf_P(buf + l, n - l, PSTR(" %d mm"), (int)lroundf(f.precip));
}

// rainX: wspólne położenie parasola w obu kartach; mm: czy w obu jest miejsce na sumę opadów.
void forecastCard(Canvas& c, int y, const char* label, const DayForecast& f, const Theme& t, const Colors& k, int rainX,
                  bool mm) {
  char buf[64];
  c.fillRoundRect(CARD_X, y, CARD_W, FC_H, RADIUS + 2, k.card, k.bg);
  c.text(label, CARD_X + 10, y + 17, FONT_SMALL, k.accent, k.card, L_BASE, 0, false);
  if (!f.valid) {
    c.text(TR("brak danych", "no data"), CARD_X + CARD_W / 2, y + 52, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
    return;
  }
  snprintf_P(buf, sizeof buf, TRP("wiatr %d km/h", "wind %d km/h"), (int)lroundf(f.windMax));
  c.text(buf, CARD_X + CARD_W - 10, y + 17, FONT_SMALL, k.muted, k.card, R_BASE, 0, false);

  weatherIcon(c, CARD_X + 6, y + FC_H - ICON_S - 1, f.code, true, t, t.card);

  const int colW = CARD_X + CARD_W - 8 - FC_TX;
  snprintf_P(buf, sizeof buf, PSTR("%s"), Screen::weatherDescription(f.code));
  const uint8_t* font = c.textWidth(buf, FONT_TEXT) <= colW ? FONT_TEXT : FONT_SMALL;
  fitText(c, buf, font, colW);
  c.text(buf, FC_TX, y + 40, font, k.text, k.card, L_BASE, 0, false);

  minMax(c, FC_TX, y + 61, f.tmin, f.tmax, k);

  dayText(buf, sizeof buf, f);
  c.text(buf, FC_TX, y + 78, FONT_SMALL, k.muted, k.card, L_BASE, 0, false);
  rainText(buf, sizeof buf, f, mm);
  umbrella(c, rainX + 1, y + 78, k.cold, k.card);
  c.text(buf[0] == ' ' ? buf + 1 : buf, rainX + 13, y + 78, FONT_SMALL, k.cold, k.card, L_BASE, 0, false);
}
}  // namespace

void Screen::drawForecast(Canvas& c, const ScreenState& s, const Theme& t, bool full) {
  const Colors k(t);
  char buf[48];
  if (full) c.fillRect(0, 0, 240, 240, k.bg);
  c.text(TR("Prognoza", "Forecast"), 12, 30, FONT_TEXT, k.text, k.bg, L_BASE, 150);
  if (s.timeValid) snprintf_P(buf, sizeof buf, PSTR("%02d:%02d"), s.hour, s.minute);
  else snprintf_P(buf, sizeof buf, PSTR("--:--"));
  c.text(buf, 228, 30, FONT_VALUE, k.accent, k.bg, R_BASE, 64);
  snprintf_P(buf, sizeof buf, PSTR("%s"), s.city ? s.city : "");
  fitText(c, buf, FONT_SMALL, 216);
  c.text(buf, 12, 50, FONT_SMALL, k.muted, k.bg, L_BASE, 216);
  if (!full) return;  // co minutę tylko zegar; karty przy pełnym przerysowaniu

  const WeatherData* w = (s.wx && s.wx->valid && s.wx->days[0].valid) ? s.wx : nullptr;
  if (!w) {
    c.fillRoundRect(CARD_X, FC_Y0, CARD_W, FC_H * 2 + FC_GAP, RADIUS + 2, k.card, k.bg);
    const int cy = FC_Y0 + FC_H - 10;
    if (s.apSsid) {
      c.text(TR("Brak połączenia z Wi-Fi", "No Wi-Fi connection"), 120, cy, FONT_TEXT, k.text, k.card, C_BASE, 0, false);
      c.text(s.apSsid, 120, cy + 22, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
    } else if (!s.locationSet) {
      c.text(TR("Ustaw lokalizację", "Set your location"), 120, cy, FONT_TEXT, k.text, k.card, C_BASE, 0, false);
      c.text(TR("w panelu w przeglądarce", "in the web panel"), 120, cy + 22, FONT_SMALL, k.muted, k.card, C_BASE, 0, false);
    } else {
      c.text(TR("Pobieranie prognozy...", "Loading forecast..."), 120, cy, FONT_TEXT, k.text, k.card, C_BASE, 0, false);
    }
    return;
  }
  // Obie karty pokazują to samo w tych samych miejscach: gdy w jednej brakuje miejsca na mm, nie ma ich w żadnej.
  char label[40];
  int dayW = 0, rainW = 0;
  bool mm = true;
  for (int pass = 0; pass < 2; pass++) {
    rainW = 0;
    for (const DayForecast& f : w->days) {
      dayText(label, sizeof label, f);
      dayW = std::max(dayW, c.textWidth(label, FONT_SMALL));
      rainText(label, sizeof label, f, mm);
      rainW = std::max(rainW, 13 + c.textWidth(label, FONT_SMALL));
    }
    if (FC_TX + dayW + 4 + rainW <= CARD_X + CARD_W - 5) break;
    mm = false;
  }
  const int rainX = FC_TX + dayW + std::min(12, CARD_X + CARD_W - 5 - FC_TX - dayW - rainW);
  if (s.timeValid) snprintf_P(label, sizeof label, TRP("Jutro · %s", "Tomorrow · %s"), dayName(s.wday + 1));
  else snprintf_P(label, sizeof label, TRP("Jutro", "Tomorrow"));
  forecastCard(c, FC_Y0, label, w->days[0], t, k, rainX, mm);
  if (s.timeValid) snprintf_P(label, sizeof label, TRP("Pojutrze · %s", "%s"), dayName(s.wday + 2));
  else snprintf_P(label, sizeof label, TRP("Pojutrze", "Day after tomorrow"));
  forecastCard(c, FC_Y0 + FC_H + FC_GAP, label, w->days[1], t, k, rainX, mm);
}

void Screen::drawAll(Canvas& c, const ScreenState& s, const Theme& t) {
  c.fillRect(0, 0, 240, 240, rgb565(t.bg));
  drawClock(c, s, t);
  drawInfoLine(c, s, t);
  drawWeather(c, s, t);
}
