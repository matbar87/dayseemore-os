#include "qr.h"
#include <stdlib.h>
#include <string.h>

namespace {
const int DATA = 44, ECC = 26;

// Mnożenie w GF(256) z wielomianem 0x11D.
uint8_t mul(uint8_t a, uint8_t b) {
  uint8_t r = 0;
  for (; b; b >>= 1) {
    if (b & 1) r ^= a;
    a = a << 1 ^ (a >> 7) * 0x1D;
  }
  return r;
}

int dist(int x, int y, int cx, int cy) {
  const int a = abs(x - cx), b = abs(y - cy);
  return a > b ? a : b;
}

// Moduły stałe: 0/1 = kolor, -1 = miejsce na dane.
int fixed(int x, int y) {
  const int e = Qr::N - 8;
  // Trzy znaczniki w rogach z obwódką oraz informacja o formacie (korekcja M, maska 0) obok nich.
  const bool left = x < 9, top = y < 9;
  if ((left && (top || y >= e)) || (top && x >= e)) {
    const int d = dist(x, y, left ? 3 : Qr::N - 4, top ? 3 : Qr::N - 4);
    if (d <= 4 && x != 8 && y != 8) return d != 2 && d != 4;
    if (x != 8 && y != 8) return 0;
    int bit;
    if (x == 8 && y == e) return 1;
    if (x == 6 || y == 6) return 1;
    if (x == 8 && top) bit = y < 6 ? y : y - 1;
    else if (y == 8 && left) bit = x == 7 ? 8 : 14 - x;
    else bit = y == 8 ? Qr::N - 1 - x : y - Qr::N + 15;
    return 0x5412 >> bit & 1;
  }
  if (x == 6 || y == 6) return !((x + y) & 1);  // linie taktujące
  const int d = dist(x, y, Qr::N - 7, Qr::N - 7);
  return d <= 2 ? d != 1 : -1;
}
}  // namespace

void Qr::make(const char* text, uint32_t rows[N]) {
  uint8_t cw[DATA + ECC] = {}, gen[ECC] = {};
  size_t len = strlen(text);
  if (len > MAX_TEXT) len = MAX_TEXT;
  // Tryb (4 bity), długość (8 bitów), tekst i cztery zera: wszystko przesunięte o pół bajtu.
  cw[0] = 0x40 | len >> 4;
  cw[1] = len << 4;
  for (size_t i = 0; i < len; i++) {
    cw[i + 1] |= (uint8_t)text[i] >> 4;
    cw[i + 2] = (uint8_t)text[i] << 4;
  }
  for (size_t i = len + 2; i < DATA; i++) cw[i] = (i - len) & 1 ? 0x11 : 0xEC;
  // Korekcja Reeda-Solomona.
  gen[ECC - 1] = 1;
  uint8_t root = 1;
  for (int i = 0; i < ECC; i++, root = mul(root, 2))
    for (int j = 0; j < ECC; j++) gen[j] = mul(gen[j], root) ^ (j + 1 < ECC ? gen[j + 1] : 0);
  uint8_t* rem = cw + DATA;
  for (int i = 0; i < DATA; i++) {
    const uint8_t f = cw[i] ^ rem[0];
    memmove(rem, rem + 1, ECC - 1);
    rem[ECC - 1] = 0;
    for (int j = 0; j < ECC; j++) rem[j] ^= mul(gen[j], f);
  }
  // Bity w kolumnach po dwie, od prawego dolnego rogu na zmianę w górę i w dół.
  memset(rows, 0, N * sizeof rows[0]);
  int bit = 0;
  for (int right = N - 1; right > 0; right -= 2) {
    if (right == 6) right--;
    for (int v = 0; v < N; v++)
      for (int x = right; x > right - 2; x--) {
        const int y = (right + 1) & 2 ? v : N - 1 - v;
        int on = fixed(x, y);
        if (on < 0) {
          on = (bit < (DATA + ECC) * 8 ? cw[bit >> 3] >> (7 - (bit & 7)) & 1 : 0) ^ !((x + y) & 1);
          bit++;
        }
        rows[y] |= (uint32_t)on << x;
      }
  }
  for (int y = 0; y < N; y++) rows[y] = (rows[y] & ~(1u << 6)) | (uint32_t)(fixed(6, y) == 1) << 6;
}
