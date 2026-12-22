// Wspólne elementy rysowania ekranów (tylko dla screen*.cpp).
#pragma once
#include <stddef.h>
#include "canvas.h"
#include "model.h"

// Zasady kolorów ekranów (wszystkie ekrany):
//  - duże cyfry (odliczania, wartości) - text; wyjątek: zegar - accent (kolor "zegara" motywu);
//  - stan pokazują etykieta i pasek: accent = aktywne / w porządku, warm = uwaga / wkrótce,
//    cold = przerwa / spadek, muted = nieaktywne (pauza, oczekiwanie);
//  - alert (jedyny kolor spoza motywu) tylko dla prawdziwych problemów: brak sieci, straty,
//    zaległe zadania, przypomnienie czeka na potwierdzenie;
//  - poza zasadami: skala jakości powietrza (EAQI), ikony pogody, kolory wydarzeń z Google
//    i zegar nocny (ciemna czerwień na czerni).
struct Colors {
  uint16_t bg, card, text, muted, accent, cold, warm, alert;
  bool light;  // jasne tło (motyw "Jasny")
  explicit Colors(const Theme& t)
      : bg(rgb565(t.bg)), card(rgb565(t.card)), text(rgb565(t.text)), muted(rgb565(t.muted)),
        accent(rgb565(t.accent)), cold(rgb565(t.cold)), warm(rgb565(t.warm)), alert(rgb565(0xF43F5E)),
        light(((t.bg >> 16 & 0xFF) * 299 + (t.bg >> 8 & 0xFF) * 587 + (t.bg & 0xFF) * 114) / 1000 > 140) {}
  // Kolor ze skali jakości powietrza; na jasnym tle przyciemniony (żółty i limonkowy są tam nieczytelne).
  uint16_t aq(uint32_t rgb) const {
    if (light) rgb = (rgb >> 1 & 0x7F7F7F) + (rgb >> 3 & 0x1F1F1F);  // ok. 62%
    return rgb565(rgb);
  }
};

namespace ScreenUtil {
// Nazwa dnia tygodnia w bieżącym języku (bufor statyczny, ważny do następnego wywołania).
const char* dayName(int wday);
// "Czwartek, 17 grudnia" / "Thursday, December 17".
void formatDate(char* buf, size_t n, int wday, int mday, int mon);
// Tekst przycięty do szerokości (z kropką na końcu), gdy się nie mieści. Nie tnie znaków UTF-8.
void fitText(Canvas& c, char* s, const uint8_t* font, int maxW);
// Godzina z dniem, gdy to nie dziś: "17:00", "pt 17:00" / "Fri 17:00", "24.12 17:00" / "12/24 17:00".
void dayHhmm(char* buf, size_t n, long long t, long long now);
// Zawijanie tytułu do 2 linii (po słowach); nadmiar kończy się kropką. l1, l2: bufory n bajtów.
void wrap2(Canvas& c, const char* title, const uint8_t* font, int maxW, char* l1, char* l2, size_t n);
// Zawijanie po słowach do maks. maxLines linii (każda do 64 bajtów); nadmiar w ostatniej linii
// kończy się kropką. Zwraca liczbę linii.
int wrapLines(Canvas& c, const char* text, const uint8_t* font, int maxW, char (*out)[64], int maxLines);
// Ikona pogody 64x64 (kod WMO) na tle bg.
void weatherIcon(Canvas& c, int x, int y, int code, bool day, const Theme& t, uint32_t bg);
// Nagłówek ekranu: nazwa po lewej, zegar po prawej (y 30).
void header(Canvas& c, const ScreenState& s, const char* name, const Colors& k);
// Pasek postępu 0..1000 (‰), wysokość 6, na tle karty.
void bar(Canvas& c, int x, int y, int w, long permille, uint16_t col, const Colors& k);
// Karta z komunikatem na środku ekranu (a: tytuł, b: opcjonalny opis w maks. 2 liniach).
void centered(Canvas& c, const char* a, const char* b, const Colors& k);
}
