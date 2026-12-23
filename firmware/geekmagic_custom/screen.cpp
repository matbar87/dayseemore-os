// Ekrany pogody i prognozy, ikony pogody, nazwy i opisy wspólne z panelem.
//
// Pogoda 1 (style.wxAll = false):              Pogoda 2 (wszystko naraz):
//   87  14:37                       [ikona]      62  14:37                       [ikona]
//  110  Czwartek, 17 gru             Kraków      84  Czwartek, 17 gru             Kraków
//  135  −2°  Pochmurno                          108  −2°  Pochmurno
//  152       odczuwalna −7°                     125       odczuwalna −7°
//  169       min −5°               maks. 1°     142       min −5°               maks. 1°
//  179  ━━━━━━━━━━ ────────── ──────────        152  ────────────────────────────────────
//  204  87%          40%          12 km/h       171  87%           40%          1013 hPa
//  222  wilgotność   opady       ↗ Pd-Zach      206  12 km/h     ▲ 07:38        Dobra 32
//       (trzy strony po kilka sekund)           221  ↗ Pd-Zach   ▼ 15:24        powietrze
#include "screen.h"
#include "screen_common.h"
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
  else snprintf_P(buf, n, PSTR("%s, %s %d"), d, m, mday);            // Thursday, Dec 17
}

// Tekst przycięty do szerokości (z kropką na końcu), gdy się nie mieści.
void ScreenUtil::fitText(Canvas& c, char* s, const uint8_t* font, int maxW) {
  if (c.textWidth(s, font) <= maxW) return;
  size_t len = strlen(s);
  while (len > 1) {
    do { len--; } while (len > 0 && (s[len] & 0xC0) == 0x80);  // nie tnij w środku znaku UTF-8
    while (len > 1 && s[len - 1] == ' ') len--;                 // bez " ." na końcu
    s[len] = '.';
    s[len + 1] = 0;
    if (c.textWidth(s, font) <= maxW) return;
  }
}

namespace {
using namespace ScreenUtil;

#define DEG "\xC2\xB0"

int roundTemp(float v) { return (int)lroundf(v); }

// "−5°": prawdziwy znak minus zamiast krótkiego łącznika. label: przedrostek, np. "min ".
void formatTemp(char* buf, size_t n, PGM_P label, float v) {
  const int r = roundTemp(v);
  strncpy_P(buf, label, n - 1);
  buf[n - 1] = 0;
  const size_t l = strlen(buf);
  snprintf_P(buf + l, n - l, r < 0 ? PSTR("\xE2\x88\x92%d" DEG) : PSTR("%d" DEG), r < 0 ? -r : r);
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

// Granice rysunku w polu 64x64 {lewo, góra, szerokość, wysokość}: każda ikona wypełnia swoje miejsce na ekranie.
const int8_t ICON_BOX[][4] PROGMEM = {
    {7, 7, 50, 50}, {1, 1, 54, 51}, {11, 20, 43, 32}, {10, 14, 44, 46}, {13, 14, 39, 45}, {13, 14, 39, 44},
    {0, -3, 53, 60}, {13, 14, 39, 44}, {13, 14, 39, 47}, {13, 12, 39, 52},
    {15, 15, 34, 34}, {9, 8, 46, 44}, {10, 6, 43, 51}};  // noc: bezchmurnie, przejaśnienia, przelotne opady

int iconBox(int code, bool day) {
  const Icon i = iconFor(code);
  if (day) return i;
  return i == I_CLEAR ? 10 : i == I_PARTLY ? 11 : i == I_SHOWERS ? 12 : i;
}

// Ikona narysowana w polu 64x64; (ox, oy) i f przenoszą jej granice na pole na ekranie.
struct Icon64 {
  Canvas& c;
  float f, ox, oy;
  uint16_t bg, sun, moon, cloud, cloudDark, rain, snow, fog;

  void dot(float x, float y, float r, uint16_t col) { c.fillCircle((x - ox) * f, (y - oy) * f, r * f, col, BG_READ); }
  void line(float x0, float y0, float x1, float y1, float w, uint16_t col) {
    c.wideLine((x0 - ox) * f, (y0 - oy) * f, (x1 - ox) * f, (y1 - oy) * f, w * f, col, BG_READ);
  }
  void drawSun(float cx, float cy, float r) {
    for (int i = 0; i < 8; i++) {
      const float a = i * (float)M_PI / 4, x = cosine(a), y = sine(a);
      line(cx + x * (r + 4.5f), cy + y * (r + 4.5f), cx + x * (r + 9.5f), cy + y * (r + 9.5f), r > 10 ? 3.6f : 3.0f, sun);
    }
    dot(cx, cy, r, sun);
  }
  void drawMoon(float cx, float cy, float r) {
    dot(cx, cy, r, moon);
    dot(cx + r * 0.55f, cy - r * 0.42f, r * 0.82f, bg);  // wycięcie -> sierp
  }
  // Chmura o szerokości ok. 2*s, środek podstawy w (cx, cy).
  void drawCloud(float cx, float cy, float s, uint16_t col) {
    dot(cx - s * 0.40f, cy - s * 0.14f, s * 0.40f, col);  // boki okrągłe aż do podstawy: chmura nie wygląda na uciętą
    dot(cx + s * 0.05f, cy - s * 0.34f, s * 0.50f, col);
    dot(cx + s * 0.46f, cy - s * 0.12f, s * 0.38f, col);
    line(cx - s * 0.40f, cy + s * 0.02f, cx + s * 0.46f, cy + s * 0.02f, s * 0.48f, col);
  }
  void drops(float y, int n, float len) {
    for (int i = 0; i < n; i++) {
      const float x = 32 - (n - 1) * 6.5f + i * 13;
      line(x + 2, y, x - 2, y + len, 3.2f, rain);
    }
  }
  void flake(float x, float y) {
    for (int i = 0; i < 3; i++) {
      const float a = i * (float)M_PI / 3 + (float)M_PI / 2, dx = cosine(a) * 4.5f, dy = sine(a) * 4.5f;
      line(x - dx, y - dy, x + dx, y + dy, 2.0f, snow);
    }
  }
  void draw(int code, bool day);
};

void Icon64::draw(int code, bool day) {
  switch (iconFor(code)) {
    case I_CLEAR:
      if (day) drawSun(32, 32, 13);
      else drawMoon(32, 32, 17);
      break;
    case I_PARTLY:
      if (day) drawSun(23, 22, 10);
      else drawMoon(22, 21, 12);
      drawCloud(37, 46, 21, cloud);
      break;
    case I_OVERCAST:
      drawCloud(41, 33, 15, cloudDark);
      drawCloud(29, 46, 22, cloud);
      break;
    case I_FOG:
      drawCloud(32, 32, 21, cloud);
      for (int i = 0; i < 3; i++) line(i == 1 ? 16 : 12, 44 + i * 7, i == 1 ? 48 : 52, 44 + i * 7, 3.5f, fog);
      break;
    case I_DRIZZLE:
      drawCloud(32, 34, 23, cloud);
      for (int i = 0; i < 3; i++) {
        dot(21 + i * 11, 46 + (i % 2) * 6, 2, rain);
        dot(25 + i * 11, 56 - (i % 2) * 5, 2, rain);
      }
      break;
    case I_RAIN:
      drawCloud(32, 34, 23, cloudDark);
      drops(44, 3, 12);
      break;
    case I_SHOWERS:
      if (day) drawSun(20, 16, 8);
      else drawMoon(19, 16, 9);
      drawCloud(35, 34, 21, cloud);
      drops(44, 3, 11);
      break;
    case I_SLEET:
      drawCloud(32, 34, 23, cloudDark);
      line(22, 44, 18, 55, 3.2f, rain);
      flake(32, 52);
      line(46, 44, 42, 55, 3.2f, rain);
      break;
    case I_SNOW:
      drawCloud(32, 34, 23, cloud);
      flake(19, 48);
      flake(32, 55);
      flake(45, 48);
      break;
    case I_THUNDER:
      drawCloud(32, 32, 23, cloudDark);
      line(34, 38, 26, 50, 3.6f, sun);
      line(26, 50, 37, 50, 3.6f, sun);
      line(37, 50, 29, 62, 3.6f, sun);
      break;
  }
}

// ---------------------------------------------------------------- elementy
// Strzałka wiatru; 0 st. = północ (w górę ekranu), zgodnie z ruchem wskazówek zegara.
void arrow(Canvas& c, int cx, int cy, int towardsDeg, uint16_t col, uint16_t bg) {
  const float a = towardsDeg * (float)M_PI / 180.0f, dx = sine(a), dy = -cosine(a);
  const float tx = cx + dx * 4.5f, ty = cy + dy * 4.5f;
  c.wideLine(cx - dx * 5, cy - dy * 5, tx, ty, 2.0f, col, bg);
  for (int s = -1; s <= 1; s += 2) c.wideLine(tx, ty, tx - dx * 4 - s * dy * 4, ty - dy * 4 + s * dx * 4, 2.0f, col, bg);
}

// Parasol (13 x 13 px), base = linia bazowa tekstu obok.
void umbrella(Canvas& c, int x, int base, uint16_t col, uint16_t bg) {
  const int cx = x + 5, top = base - 12;
  c.fillCircle(cx, top + 5, 5.5f, col, bg);
  c.fillRect(x - 1, top + 5, 13, 7, bg);  // dolna połowa koła: zostaje czasza
  c.wideLine(cx, top + 4, cx, base - 1, 1.5f, col, bg);
  c.wideLine(cx, base - 1, cx - 3, base - 1, 1.5f, col, bg);
}

}  // namespace

void ScreenUtil::weatherIcon(Canvas& c, int x, int y, int w, int h, int code, bool day, const Colors& k) {
  int8_t b[4];
  memcpy_P(b, ICON_BOX[iconBox(code, day)], sizeof b);
  const float f = std::min((w - 3.0f) / b[2], (h - 3.0f) / b[3]);  // wolne 1,5 px z każdej strony na wygładzone krawędzie
  Canvas* layer = c.createLayer(w, h);  // kształty się nakładają: składanie poza ekranem
  if (!layer) return;
  layer->fillRect(0, 0, w, h, k.bg);
  Icon64 i{*layer, f, b[0] - (w / f - b[2]) / 2, b[1] - (h / f - b[3]) / 2};  // środek rysunku w środku pola
  i.bg = k.bg;
  if (k.field) {  // na kolorze motywu żółte słońce i szare chmury giną: biel i kolor tekstu
    i.sun = i.moon = i.rain = i.snow = i.fog = k.text;
    i.cloud = blend565(k.light ? 225 : 200, 0xFFFF, k.bg);
    if (k.bg == 0xFFFF) i.cloud = blend565(70, k.text, k.bg);
    i.cloudDark = blend565(130, k.text, k.bg);
  } else {
    i.sun = rgb565(0xFFC53D);
    i.moon = rgb565(k.light ? 0xC9A227 : 0xF2E7BF);
    i.cloud = rgb565(k.light ? 0xAAB7CB : 0xE2E8F0);
    i.cloudDark = rgb565(k.light ? 0x7D8AA2 : 0x9AA8BD);
    i.rain = k.cold;
    i.snow = k.light ? i.cloudDark : 0xFFFF;
    i.fog = k.muted;
  }
  i.draw(code, day);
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
const char* Screen::aqiCategory(int aqi) {
  static char buf[sizeof(AQI_EN[0])];
  const int i = aqi < 0 ? 0 : aqi <= 20 ? 1 : aqi <= 40 ? 2 : aqi <= 60 ? 3 : aqi <= 80 ? 4 : aqi <= 100 ? 5 : 6;
  strncpy_P(buf, Lang::pl ? AQI_TEXT[i] : AQI_EN[i], sizeof buf - 1);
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

// ---------------------------------------------------------------- pogoda
namespace {
// Położenie w obu układach: dół pola koloru, zegar, data, opis pogody i dane.
int cutY() { return Screen::style.wxAll ? 92 : 122; }
int infoY() { return Screen::style.wxAll ? 84 : 110; }
int nowY() { return Screen::style.wxAll ? 108 + low(8) : 135 + low(9); }
int dataY() { return nowY() + 44; }

const WeatherData* data(const ScreenState& s) { return s.wx && s.wx->valid ? s.wx : nullptr; }

void dayRing(Canvas& c, const ScreenState& s, const Colors& k) {
  const WeatherData* w = data(s);
  Arc a[2];
  int n = 0;
  if (w && w->sunrise >= 0 && w->sunset >= 0) {  // od wschodu do zachodu; latem na północy słońce zachodzi po północy
    if (w->sunrise < w->sunset) a[n++] = {w->sunrise, w->sunset, k.warm};
    else if (w->sunrise > w->sunset) a[n++] = {0, w->sunset, k.warm}, a[n++] = {w->sunrise, 1440, k.warm};
  }
  ring(c, a, n, k, true, s.timeValid ? s.hour * 60 + s.minute : -1);
}

// Dana na stronie: wartość z jednostką i podpis (ze strzałką wiatru, gdy arrowTo >= 0).
void cell(Canvas& c, int x, Align a, const char* value, const char* unit, const char* label, uint16_t col, const Colors& k,
          int arrowTo = -1) {
  const int y = dataY() + 25, uw = *unit ? c.textWidth(unit, FONT_SMALL) + 3 : 0, vw = c.textWidth(value, FONT_VALUE);
  const int left = a == LEFT ? x : a == MID ? x - (vw + uw) / 2 : x - vw - uw;
  put(c, value, left, y, FONT_VALUE, col, k);
  if (uw) put(c, unit, left + vw + 3, y, FONT_SMALL, k.muted, k);
  put(c, label, x, y + 18, FONT_SMALL, k.muted, k, a);
  if (arrowTo >= 0) arrow(c, x - c.textWidth(label, FONT_SMALL) - 10, y + 13, arrowTo, k.accent, k.bg);
}

// Nazwa kategorii powietrza do miejsca o szerokości maxW ("extremely poor" bywa za długie).
void aqiName(Canvas& c, char* buf, size_t n, int aqi, int maxW) {
  snprintf_P(buf, n, PSTR("%s"), Screen::aqiCategory(aqi));
  if (!Lang::pl && c.textWidth(buf, FONT_SMALL) > maxW) snprintf_P(buf, n, PSTR("extreme"));
}

void aqiTitle(Canvas& c, char* buf, size_t n, int aqi, int maxW) {
  aqiName(c, buf, n, aqi, maxW - 2);  // wielka litera jest szersza
  if (buf[0] >= 'a' && buf[0] <= 'z') buf[0] -= 'a' - 'A';  // wielka litera
}

// Drugi układ: wartość i podpis pod nią.
void pair(Canvas& c, const char* value, int x, Align a, int y, const char* label, uint16_t col, const Colors& k) {
  put(c, value, x, y, FONT_TEXT, col, k, a);
  put(c, label, x, y + 15, FONT_SMALL, k.muted, k, a);
}

// Powietrze i indeks UV w drugim układzie: na zmianę, bo obok siebie się nie mieszczą.
void airOrUv(Canvas& c, const ScreenState& s, const WeatherData& w, const Colors& k) {
  const int x1 = 240 - mx(), y = dataY() + 54;
  char buf[32];
  if (w.uvMax >= 0 && (w.aqi < 0 || s.page == 1)) {
    snprintf_P(buf, sizeof buf, PSTR("%d"), (int)lroundf(w.uvMax));
    return pair(c, buf, x1, RIGHT, y, TR("indeks UV", "UV index"), k.text, k);
  }
  if (w.aqi < 0) return pair(c, RS("--"), x1, RIGHT, y, TR("powietrze", "air quality"), k.muted, k);
  // Pełna nazwa kategorii nie zmieści się obok liczby, więc jest podpisem.
  const uint16_t col = k.aq(Screen::aqiColor(w.aqi));
  snprintf_P(buf, sizeof buf, PSTR("AQI %d"), w.aqi);
  put(c, buf, x1, y, FONT_TEXT, col, k, RIGHT);
  aqiName(c, buf, sizeof buf, w.aqi, x1 - 139);
  putFit(c, buf, x1, y + 15, FONT_SMALL, col, k, x1 - 139, RIGHT);
}

// Drugi układ: wszystkie pozostałe dane naraz, w dwóch rzędach.
void allData(Canvas& c, const WeatherData& w, const Colors& k) {
  const int x0 = mx(), x1 = 240 - x0, y = dataY();
  char buf[48];
  c.fillRect(x0, y, x1 - x0, 1, k.line);
  snprintf_P(buf, sizeof buf, PSTR("%d%%"), w.humidity);
  pair(c, buf, x0, LEFT, y + 19, TR("wilgotność", "humidity"), k.text, k);
  if (w.popToday < 0) snprintf_P(buf, sizeof buf, PSTR("--"));
  else snprintf_P(buf, sizeof buf, PSTR("%d%%"), w.popToday);
  pair(c, buf, 120, MID, y + 19, TR("opady", "rain"), k.text, k);
  snprintf_P(buf, sizeof buf, PSTR("%d hPa"), (int)lroundf(w.pressure));
  pair(c, buf, x1, RIGHT, y + 19, TR("ciśnienie", "pressure"), k.text, k);

  snprintf_P(buf, sizeof buf, PSTR("%d km/h"), (int)lroundf(w.wind));
  put(c, buf, x0, y + 54, FONT_TEXT, k.text, k);
  arrow(c, x0 + 6, y + 64, w.windDir + 180, k.accent, k.bg);
  put(c, Screen::windDirection(w.windDir), x0 + 16, y + 69, FONT_SMALL, k.muted, k);
  for (int i = 0; i < 2; i++) {
    const int by = y + 53 + i * 16;
    fmtTime(buf, sizeof buf, i ? w.sunset : w.sunrise);
    triangle(c, 90, by - 1, !i, i ? k.muted : k.warm);
    put(c, buf, 101, by, FONT_SMALL, k.text, k);
  }
}

// Pierwszy układ: jedna z trzech stron danych.
void pageData(Canvas& c, const ScreenState& s, const WeatherData& w, const Colors& k) {
  const int x0 = mx(), x1 = 240 - x0, y = dataY(), sw = (x1 - x0 - 8) / 3;
  char buf[48];
  for (int i = 0; i < 3; i++) c.fillRect(x0 + i * (sw + 4), y, sw, 2, i == s.page ? k.muted : k.line);
  const bool sun = s.page == 1;
  if (s.page == 2) {
    snprintf_P(buf, sizeof buf, PSTR("%d"), (int)lroundf(w.pressure));
    cell(c, x0, LEFT, buf, RS("hPa"), TR("ciśnienie", "pressure"), k.text, k);
    const int end = x0 + c.textWidth(buf, FONT_VALUE) + c.textWidth(RS("hPa"), FONT_SMALL) + 6;
    if (w.aqi < 0) return cell(c, x1, RIGHT, RS("--"), "", TR("powietrze", "air quality"), k.muted, k);
    snprintf_P(buf, sizeof buf, PSTR("%d"), w.aqi);
    cell(c, x1, RIGHT, buf, "", TR("powietrze", "air quality"), k.text, k);
    const int nx = x1 - c.textWidth(buf, FONT_VALUE) - 6;
    aqiTitle(c, buf, sizeof buf, w.aqi, nx - end);
    putFit(c, buf, nx, y + 25, c.textWidth(buf, FONT_TEXT) <= nx - end ? FONT_TEXT : FONT_SMALL, k.aq(Screen::aqiColor(w.aqi)), k,
           nx - end, RIGHT);
    return;
  }
  if (sun) fmtTime(buf, sizeof buf, w.sunrise);
  else snprintf_P(buf, sizeof buf, PSTR("%d%%"), w.humidity);
  cell(c, x0, LEFT, buf, "", sun ? TR("wschód", "sunrise") : TR("wilgotność", "humidity"), sun ? k.warm : k.text, k);
  const float mid = sun ? w.uvMax : w.popToday;
  if (mid < 0) snprintf_P(buf, sizeof buf, PSTR("--"));
  else snprintf_P(buf, sizeof buf, sun ? PSTR("%d") : PSTR("%d%%"), (int)lroundf(mid));
  cell(c, 120, MID, buf, "", sun ? TR("indeks UV", "UV index") : TR("opady", "rain"), mid < 0 ? k.muted : k.text, k);
  if (sun) fmtTime(buf, sizeof buf, w.sunset);
  else snprintf_P(buf, sizeof buf, PSTR("%d"), (int)lroundf(w.wind));
  cell(c, x1, RIGHT, buf, sun ? "" : RS("km/h"), sun ? TR("zachód", "sunset") : Screen::windDirection(w.windDir), k.text, k,
       sun ? -1 : w.windDir + 180);
}
}  // namespace

void Screen::drawClock(Canvas& c, const ScreenState& s, const Theme& t) {
  const Colors k(t), z = zone(c, k, k.accent, cutY(), false);
  char buf[8];
  formatClock(buf, sizeof buf, s);
  const uint8_t* const font = style.wxAll ? FONT_MID : FONT_HERO;
  const int tight = style.wxAll ? 1 : 3;  // cyfry bliżej siebie niż w czcionce: zostaje więcej miejsca na ikonę
  auto cell = [&](char ch) {
    const char one[2] = {ch, 0};
    return c.textWidth(one, font) - tight;
  };
  // Ikona pogody wypełnia miejsce obok najszerszych minut (00), więc zmienia rozmiar najwyżej raz na godzinę.
  int x = mx() - 1;
  const int right = 241 - mx(), field = x + cell(buf[0]) + cell(buf[1]) + cell(':') + 2 * cell('0') + tight;
  const int icon = std::min(style.wxAll ? 64 : 58, right - field - 2);
  for (char *p = buf, one[2] = {}; (one[0] = *p); p++) {
    put(c, one, x, style.wxAll ? 62 : 87, font, z.accent, z, LEFT, p[1] ? 1 : right - icon - x);
    x += cell(*p);
  }
  if (const WeatherData* w = data(s))
    weatherIcon(c, right - icon, style.wxAll ? 23 : 26, icon, style.wxAll ? 45 : 60, w->code, w->isDay, z);
  dayRing(c, s, k);  // po zegarze: tło pola cyfr sięga narożnika pierścienia
}

void Screen::drawInfoLine(Canvas& c, const ScreenState& s, const Theme& t) {
  const Colors k(t), z = zone(c, k, k.accent, cutY(), false);
  const int x = mx(), y = infoY();
  char buf[48];
  uint16_t col = z.text;
  if (s.showIp) {
    snprintf_P(buf, sizeof buf, PSTR("Panel: %s"), s.ip);
    col = z.accent;
  } else if (s.apSsid) {
    snprintf_P(buf, sizeof buf, PSTR("Wi-Fi: %s"), s.apSsid);
    col = z.warm;
  } else if (s.timeValid) {
    formatDate(buf, sizeof buf, s.wday, s.mday, s.mon);
  } else {
    snprintf_P(buf, sizeof buf, TRP("Synchronizacja czasu...", "Syncing time..."));
    col = z.muted;
  }
  // Pole na całą szerokość: kasuje też miasto, które dorysowujemy przy dacie.
  put(c, buf, x, y, FONT_TEXT, col, z, LEFT, 240 - 2 * x);
  if (s.showIp || s.apSsid || !s.city || !*s.city) return;
  const int maxW = 230 - 2 * x - c.textWidth(buf, FONT_TEXT);
  snprintf_P(buf, sizeof buf, PSTR("%s"), s.city);
  if (maxW > 24) putFit(c, buf, 240 - x, y, FONT_SMALL, z.muted, z, maxW, RIGHT);
}

void Screen::drawPage(Canvas& c, const ScreenState& s, const Theme& t) {
  const WeatherData* w = data(s);
  if (!w) return;
  const Colors k(t);
  const int y = dataY();
  // Czyszczone jest tylko pole treści: znacznik pory dnia w rogu sięga tuż obok niego.
  if (style.wxAll) {
    c.fillRect(139, y + 38, 101 - mx(), 34, k.bg);
    airOrUv(c, s, *w, k);
  } else {
    c.fillRect(mx(), y, 240 - 2 * mx(), 46, k.bg);
    pageData(c, s, *w, k);
  }
}

void Screen::drawAll(Canvas& c, const ScreenState& s, const Theme& t) {
  const Colors k(t);
  zone(c, k, k.accent, cutY(), true);
  const WeatherData* w = data(s);
  const int x0 = mx(), x1 = 240 - x0, y = nowY();
  char buf[48];
  drawClock(c, s, t);
  drawInfoLine(c, s, t);
  if (!w) {
    const char *l2 = nullptr, *l3 = nullptr;
    const char* l1;
    if (s.apSsid) {
      l1 = TR("Brak połączenia z Wi-Fi", "No Wi-Fi connection");
      l2 = TR("Połącz się z siecią", "Connect to network");
      l3 = s.apSsid;
    } else if (!s.locationSet) {
      l1 = TR("Ustaw lokalizację", "Set your location");
      l2 = TR("w panelu w przeglądarce:", "in the web panel:");
      snprintf_P(buf, sizeof buf, PSTR("http://%s"), s.ip);
      l3 = buf;
    } else if (s.wxError && *s.wxError) {
      l1 = TR("Brak danych pogody", "No weather data");
      snprintf_P(buf, sizeof buf, PSTR("%s"), s.wxError);
      fitText(c, buf, FONT_SMALL, x1 - x0);
      l2 = buf;
      l3 = TR("ponowię próbę za chwilę", "retrying shortly");
    } else {
      l1 = TR("Pobieranie pogody...", "Loading weather...");
    }
    put(c, l1, x0, y + 14, FONT_TEXT, k.text, k);
    if (l2) put(c, l2, x0, y + 36, FONT_SMALL, k.muted, k);
    if (l3) put(c, l3, x0, y + 54, FONT_SMALL, k.accent, k);
    return;
  }
  // Teraz: temperatura, opis, odczuwalna, najniższa i najwyższa dziś.
  formatTemp(buf, sizeof buf, PSTR(""), w->temp);
  put(c, buf, x0 - 1, y + 29, FONT_MID, k.text, k);
  const int tx = std::max(x0 + 80, x0 + 8 + c.textWidth(buf, FONT_MID));
  snprintf_P(buf, sizeof buf, PSTR("%s"), weatherDescription(w->code));
  putFit(c, buf, tx, y, c.textWidth(buf, FONT_TEXT) <= x1 - tx ? FONT_TEXT : FONT_SMALL, k.text, k, x1 - tx);
  formatTemp(buf, sizeof buf, TRP("odczuwalna ", "feels like "), w->feels);
  put(c, buf, tx, y + 17, FONT_SMALL, k.muted, k);
  char hi[16];
  formatTemp(buf, sizeof buf, PSTR("min "), w->tmin);
  formatTemp(hi, sizeof hi, TRP("maks. ", "max "), w->tmax);
  if (tx + c.textWidth(buf, FONT_SMALL) + 8 + c.textWidth(hi, FONT_SMALL) > x1) {  // duży mróz: znaki zamiast słów
    formatTemp(buf, sizeof buf, PSTR(""), w->tmin);
    formatTemp(hi, sizeof hi, PSTR(""), w->tmax);
    triangle(c, tx, y + 33, false, k.cold);
    triangle(c, x1 - c.textWidth(hi, FONT_SMALL) - 13, y + 33, true, k.warm);
    put(c, buf, tx + 13, y + 34, FONT_SMALL, k.cold, k);
  } else {
    put(c, buf, tx, y + 34, FONT_SMALL, k.cold, k);
  }
  put(c, hi, x1, y + 34, FONT_SMALL, k.warm, k, RIGHT);
  if (style.wxAll) allData(c, *w, k);
  drawPage(c, s, t);
}

// ---------------------------------------------------------------- prognoza
//   41  Prognoza Kraków                14:37
//   67  Jutro · Piątek          wiatr 25 km/h
//   89  [ikona]  Przelotne opady
//  108           −3° ───●───────── 4°
//  128  dzień 2°               ☂ 80% · 3 mm
//  139  ────────────────────────────────────  (w "Polu": granica koloru) i to samo dla pojutrza
namespace {
// day: "Jutro" / "Pojutrze"; wday: dzień tygodnia albo -1, gdy czas nie jest jeszcze znany.
void forecastDay(Canvas& c, int y, const char* day, int wday, const DayForecast& f, const WeatherData& w, const Colors& k) {
  const int x0 = mx(), x1 = 240 - x0, tx = x0 + 58;
  char buf[48], label[48];
  snprintf_P(buf, sizeof buf, TRP("wiatr %d km/h", "wind %d km/h"), (int)lroundf(f.windMax));
  const int labelW = x1 - x0 - 8 - (f.valid ? c.textWidth(buf, FONT_SMALL) : 0);
  if (wday < 0) snprintf_P(label, sizeof label, PSTR("%s"), day);
  else {
    snprintf_P(label, sizeof label, PSTR("%s · %s"), day, dayName(wday));
    // Za długie ("Pojutrze · Poniedziałek"): sam dzień tygodnia.
    if (c.textWidth(label, FONT_SMALL) > labelW) snprintf_P(label, sizeof label, PSTR("%s"), dayName(wday));
  }
  putFit(c, label, x0, y, FONT_SMALL, k.accent, k, labelW);
  if (!f.valid) return put(c, TR("brak danych", "no data"), 120, y + 36, FONT_SMALL, k.muted, k, MID);
  put(c, buf, x1, y, FONT_SMALL, k.muted, k, RIGHT);
  weatherIcon(c, x0, y + 5, 46, 40, f.code, true, k);
  snprintf_P(buf, sizeof buf, PSTR("%s"), Screen::weatherDescription(f.code));
  putFit(c, buf, tx, y + 22, c.textWidth(buf, FONT_TEXT) <= x1 - tx ? FONT_TEXT : FONT_SMALL, k.text, k, x1 - tx);

  // Zakres temperatur na skali wspólnej dla obu dni; punkt = średnia w ciągu dnia.
  float lo = f.tmin, hi = f.tmax;
  for (const DayForecast& d : w.days)
    if (d.valid) lo = std::min(lo, d.tmin), hi = std::max(hi, d.tmax);
  formatTemp(buf, sizeof buf, PSTR(""), f.tmin);
  put(c, buf, tx, y + 41, FONT_SMALL, k.cold, k);
  formatTemp(buf, sizeof buf, PSTR(""), f.tmax);
  put(c, buf, x1, y + 41, FONT_SMALL, k.warm, k, RIGHT);
  const int bx = tx + 32, bw = x1 - 32 - bx;
  auto at = [&](float v) { return bx + (hi > lo ? (int)((v - lo) * bw / (hi - lo)) : 0); };
  c.fillRoundRect(bx, y + 34, bw, 4, 2, k.line, k.bg);
  c.fillRoundRect(at(f.tmin), y + 34, std::max(4, at(f.tmax) - at(f.tmin)), 4, 2, k.muted, k.line);
  if (f.hasDay) {
    c.fillCircle(at(f.tday), y + 35.5f, 6, k.bg, k.bg);
    c.fillCircle(at(f.tday), y + 35.5f, 4, k.text, k.bg);
    formatTemp(buf, sizeof buf, TRP("dzień ", "day "), f.tday);
    put(c, buf, x0, y + 61, FONT_SMALL, k.muted, k);
  }
  // Opady: szansa i suma.
  buf[0] = 0;
  if (f.pop >= 0) snprintf_P(buf, sizeof buf, PSTR("%d%% · "), f.pop);
  const size_t l = strlen(buf);
  if (f.precip >= 0.1f && f.precip < 0.95f) snprintf_P(buf + l, sizeof buf - l, PSTR("<1 mm"));
  else snprintf_P(buf + l, sizeof buf - l, PSTR("%d mm"), (int)lroundf(f.precip));
  put(c, buf, x1, y + 61, FONT_SMALL, k.text, k, RIGHT);
  umbrella(c, x1 - c.textWidth(buf, FONT_SMALL) - 16, y + 61, k.cold, k.bg);
}
}  // namespace

void Screen::drawForecast(Canvas& c, const ScreenState& s, const Theme& t, bool full) {
  const Colors k(t);
  const char* name = TR("Prognoza", "Forecast");
  const WeatherData* w = data(s);
  if (!w || !w->days[0].valid) {
    if (s.apSsid) message(c, s, name, TR("Brak połączenia z Wi-Fi", "No Wi-Fi connection"), s.apSsid, k);
    else if (!s.locationSet) message(c, s, name, TR("Ustaw lokalizację", "Set your location"), TR("w panelu w przeglądarce", "in the web panel"), k);
    else message(c, s, name, TR("Pobieranie prognozy...", "Loading forecast..."), nullptr, k);
    return;
  }
  const Colors z = zone(c, k, k.accent, 139, full);
  header(c, s, name, z);
  char buf[48];
  const int x = mx(), cx = x + c.textWidth(name, FONT_TEXT) + 8;
  snprintf_P(buf, sizeof buf, PSTR("%s"), s.city ? s.city : "");
  putFit(c, buf, cx, 41, FONT_SMALL, z.muted, z, 240 - x - 62 - cx);  // nagłówek zamalował to miejsce
  if (!full) return;  // co minutę tylko zegar
  if (!z.field) c.fillRect(x, 139, 240 - 2 * x, 1, k.line);
  forecastDay(c, 67, TR("Jutro", "Tomorrow"), s.timeValid ? s.wday + 1 : -1, w->days[0], *w, z);
  forecastDay(c, 161 + low(2), TR("Pojutrze", "In 2 days"), s.timeValid ? s.wday + 2 : -1, w->days[1], *w, k);
}
