// Wspólne elementy rysowania ekranów (tylko dla screen*.cpp).
//
// Dwa kierunki do wyboru w panelu (Screen::style.field), ta sama treść w tych samych miejscach:
//  A "Obwód": treść na gładkim tle, a przy krawędzi ekranu pierścień - postęp odliczania albo doba
//             (północ na dole, południe u góry) z porą dnia, światłem dziennym lub wydarzeniami;
//  B "Pole":  górna część ekranu na płaszczyźnie koloru, a odliczania to poziom: pole wypełnia ekran
//             od dołu i opada razem z czasem (tekst zmienia kolor dokładnie na granicy).
// Widoczne są wiersze od style.top do style.bottom (zwykle 8-239): pierwszy wiersz tekstu ma linię bazową 41.
#pragma once
#include <stddef.h>
#include "canvas.h"
#include "fonts.h"
#include "model.h"

// Zasady kolorów ekranów (wszystkie ekrany):
//  - duże cyfry (odliczania, wartości) - text; wyjątek: zegar - accent (kolor "zegara" motywu);
//  - stan pokazują etykieta, pierścień i pole: accent = aktywne / w porządku, warm = uwaga / wkrótce,
//    cold = przerwa / spadek, muted = nieaktywne (pauza, oczekiwanie);
//  - alert (jedyny kolor spoza motywu) tylko dla prawdziwych problemów: brak sieci, straty,
//    zaległe zadania, przypomnienie czeka na potwierdzenie;
//  - na polu koloru (on()) wszystko jest w jednym, kontrastowym kolorze;
//  - poza zasadami: skala jakości powietrza (EAQI), ikony pogody, kolory wydarzeń z Google
//    i zegar nocny (ciemna czerwień na czerni).
struct Colors {
  uint16_t bg, text, muted, accent, cold, warm, alert;
  uint16_t line;      // linie podziału, tor pierścienia, elementy nieaktywne
  bool light;         // jasne tło
  bool field = false; // paleta na polu koloru
  explicit Colors(const Theme& t);
  // Paleta na polu w kolorze c (RGB565): czytelna na dowolnym kolorze wydarzenia czy motywu.
  Colors on(uint16_t c) const;
  // Kolor ze skali jakości powietrza; na jasnym tle przyciemniony (żółty i limonkowy są tam nieczytelne).
  uint16_t aq(uint32_t rgb) const {
    if (light) rgb = (rgb >> 1 & 0x7F7F7F) + (rgb >> 3 & 0x1F1F1F);  // ok. 62%
    return rgb565(rgb);
  }
};

namespace ScreenUtil {
// Margines treści.
int mx();
// Sinus i cosinus kąta w radianach (|kąt| do kilku obrotów, błąd < 0,00001). Wersje z biblioteki C zajmują 4 KB.
float sine(float a);
inline float cosine(float a) { return sine(a + 1.5707963f); }
// Dolna część ekranu w "Polu" ma więcej miejsca (nie ma tam pierścienia): przesunięcie treści w dół.
int low(int dy);

// --- tekst ---
enum Align : uint8_t { LEFT = L_BASE, MID = C_BASE, RIGHT = R_BASE };
// Tekst z linią bazową y na tle palety. pad > 0: pole tej szerokości jest nadpisywane tłem (zmiana bez migotania).
void put(Canvas& c, const char* s, int x, int y, const uint8_t* font, uint16_t col, const Colors& k,
         Align a = LEFT, int pad = 0);
// Jak put(), ale najpierw przycina tekst do szerokości maxW (zmienia bufor s).
void putFit(Canvas& c, char* s, int x, int y, const uint8_t* font, uint16_t col, const Colors& k, int maxW,
            Align a = LEFT);
// Tekst przycięty do szerokości (z kropką na końcu), gdy się nie mieści. Nie tnie znaków UTF-8.
void fitText(Canvas& c, char* s, const uint8_t* font, int maxW);
// Zawijanie tytułu do 2 linii (po słowach); nadmiar kończy się kropką. l1, l2: bufory n bajtów.
void wrap2(Canvas& c, const char* title, const uint8_t* font, int maxW, char* l1, char* l2, size_t n);
// Zawijanie po słowach do maks. maxLines linii (każda do 64 bajtów); nadmiar w ostatniej linii
// kończy się kropką. Zwraca liczbę linii.
int wrapLines(Canvas& c, const char* text, const uint8_t* font, int maxW, char (*out)[64], int maxLines);
// Licznik na środku ekranu: cyfry o stałej szerokości (nie "skaczą" co sekundę), mm:ss dużymi cyframi,
// od godziny g:mm i mniejsze sekundy, od doby liczba dni i pod nią gg:mm:ss.
void counter(Canvas& c, long sec, uint16_t col, const Colors& k);
// Liczba od lewej: duże cyfry, a gdy są szersze niż maxW - średnie. Zwraca x za liczbą.
int number(Canvas& c, const char* s, int x, int y, int maxW, uint16_t col, const Colors& k);

// Nazwa dnia tygodnia w bieżącym języku (bufor statyczny, ważny do następnego wywołania).
const char* dayName(int wday);
// "Czwartek, 17 gru" / "Thursday, Dec 17".
void formatDate(char* buf, size_t n, int wday, int mday, int mon);
// "14:37" albo "--:--", gdy czas nie jest jeszcze ustawiony.
void formatClock(char* buf, size_t n, const ScreenState& s);
// Godzina z dniem, gdy to nie dziś: "17:00", "pt 17:00" / "Fri 17:00", "24.12 17:00" / "12/24 17:00".
void dayHhmm(char* buf, size_t n, long long t, long long now);
// "14:00 – 15:30"
void timeRange(char* buf, size_t n, const CalEvent& e, long long now);

// --- kompozycja ---
const int HEAD = 52;  // wysokość pola z samym nagłówkiem
// Górna strefa ekranu (do wiersza cut): w "Polu" w kolorze col, w "Obwodzie" zwykłe tło. Zwraca jej paletę.
// full: zamalowuje tło całego ekranu.
Colors zone(Canvas& c, const Colors& k, uint16_t col, int cut, bool full);
// Nagłówek: nazwa po lewej, zegar po prawej.
void header(Canvas& c, const ScreenState& s, const char* name, const Colors& k);
// Cały ekran z komunikatem (a: tytuł, b: opis w maks. 3 liniach, d: linia w kolorze akcentu).
void message(Canvas& c, const ScreenState& s, const char* name, const char* a, const char* b, const Colors& k,
             const char* d = nullptr);

// Odcinek pierścienia, w minutach doby (całość = 1440).
struct Arc {
  int from, to;
  uint16_t col;
};
// Pierścień przy krawędzi (tylko w "Obwodzie"). clock: doba z północą na dole, inaczej początek u góry;
// marker: pora dnia w minutach (-1 = bez). Można rysować ponownie bez czyszczenia: każdy piksel od razu ma
// swój kolor.
void ring(Canvas& c, const Arc* arcs, int n, const Colors& k, bool clock = false, int marker = -1);
// Ekran z postępem left (0-1440, -1 = bez postępu): pierścień albo poziom pola. body rysuje całą treść
// w podanej palecie; teksty zmienne muszą mieć pole (pad), bo tło jest czyszczone tylko przy full.
template <class F>
void gauge(Canvas& c, const Colors& k, uint16_t col, int left, bool full, F body);

// Ikona pogody (kod WMO) na środku pola w x h, możliwie duża; całe pole dostaje tło palety.
void weatherIcon(Canvas& c, int x, int y, int w, int h, int code, bool day, const Colors& k);
// Trójkąt wzrostu / spadku 8x7 px stojący na linii bazowej y.
void triangle(Canvas& c, int x, int y, bool up, uint16_t col);
}  // namespace ScreenUtil

// --- gauge(): pas ekranu [y0, y1) jako osobna powierzchnia ---
#include "canvas_raster.h"

namespace ScreenUtil {
class Band : public RasterCanvas {
 public:
  Band(Canvas& in, int y0, int y1) : in_(in), y0_(y0), y1_(y1) {}
  void rect(int x, int y, int w, int h, uint16_t c) override;
  Canvas* createLayer(int, int) override { return nullptr; }  // ikony nie są rysowane na poziomie
  void pushLayer(Canvas*, int, int) override {}
  void deleteLayer(Canvas*) override {}

 protected:
  uint16_t under(int, int) const override { return 0; }

 private:
  Canvas& in_;
  int y0_, y1_;
};

// Granica palet (dolna jest od wiersza zwracanego przez funkcję) i zamalowanie tła, które się zmieniło.
int level(Canvas& c, const Colors& upper, const Colors& lower, int cut, bool full);

template <class F>
void gauge(Canvas& c, const Colors& k, uint16_t col, int left, bool full, F body) {
  if (!Screen::style.field) {
    if (full) c.fillRect(0, 0, 240, SCREEN_END, k.bg);
    const Arc a{0, left, col};
    ring(c, &a, left > 0, k);
    body(c, k);
    return;
  }
  const Colors z = k.on(col);
  const bool head = left < 0;  // bez postępu: w kolorze tylko nagłówek
  const Colors &upper = head ? z : k, &lower = head ? k : z;
  // Pełne pole zakrywa cały ekran, puste nie zostawia nic (także pod obudową); pomiędzy poziom opada od dołu
  // nagłówka, żeby granica nie przecinała tytułu i zegara.
  const int bottom = Screen::style.bottom, high = (bottom - HEAD) * left / 1440;
  const int cut = level(c, upper, lower, head ? HEAD : left >= 1440 ? 0 : high ? bottom - high : SCREEN_END, full);
  Band a(c, 0, cut), b(c, cut, SCREEN_END);
  body(a, upper);
  body(b, lower);
}
}  // namespace ScreenUtil
