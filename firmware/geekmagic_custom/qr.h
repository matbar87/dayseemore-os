// Kod QR w jednym rozmiarze: wersja 3 (29 x 29), korekcja M, tryb bajtowy, maska 0 - do 42 znaków.
// Wystarcza na adres panelu i dane sieci Wi-Fi, a stały rozmiar pozwala obejść się bez tabel.
#pragma once
#include <stdint.h>

namespace Qr {
const int N = 29, MAX_TEXT = 42;
// rows[y], bit x = ciemny moduł (x, y). Dłuższy tekst jest obcinany.
void make(const char* text, uint32_t rows[N]);
}  // namespace Qr
