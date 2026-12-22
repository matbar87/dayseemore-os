#include "st7789.h"
#include "config.h"

// Transmisja wprost przez rejestry HSPI (MOSI=13, SCLK=14): kolejka sprzętowa mieści 64 bajty.
namespace {
const uint32_t DC = 1u << PIN_LCD_DC;

inline void idle() {
  while (SPI1CMD & SPIBUSY) {}
}
inline void go(uint32_t bits) {
  SPI1U1 = (bits - 1) << SPILMOSI;
  SPI1CMD = SPIBUSY;
}
inline uint16_t swap16(uint16_t v) { return v >> 8 | v << 8; }  // ekran przyjmuje starszy bajt pierwszy
inline volatile uint32_t* fifo() { return &SPI1W0; }

// Rozkaz zakresu (kolumny 0x2A albo wiersze 0x2B): dwie liczby 16-bitowe.
void range(uint8_t c, uint16_t from, uint16_t to) {
  St7789::cmd(c);
  idle();
  SPI1W0 = swap16(from) | (uint32_t)swap16(to) << 16;
  go(32);
}

// Sekwencja startowa: rozkaz, liczba danych, dane. Liczba 0x80 = odczekaj 120 ms.
// Wartości jak w TFT_eSPI (ST7789_Init.h, licencja FreeBSD), z którymi ekran działał dotychczas.
const uint8_t WAIT = 0x80;
const uint8_t INIT[] PROGMEM = {
    0x11, WAIT,                     // wyjście z uśpienia
    0x13, 0,                        // zwykły tryb wyświetlania
    0x36, 1, 0x08,                  // kolejność kolorów BGR, bez obrotu
    0xB6, 2, 0x0A, 0x82,
    0xB0, 2, 0x00, 0xE0,            // rozszerzanie 5 -> 6 bitów: r0 = r5, b0 = b5
    0x3A, 1, 0x55,                  // 16 bitów na piksel
    0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33,  // odświeżanie matrycy
    0xB7, 1, 0x35,                  // napięcia
    0xBB, 1, 0x28,
    0xC0, 1, 0x0C,
    0xC2, 2, 0x01, 0xFF,
    0xC3, 1, 0x10,
    0xC4, 1, 0x20,
    0xC6, 1, 0x0F,
    0xD0, 2, 0xA4, 0xA1,
    0x21, WAIT,                     // inwersja (matryca IPS)
    0x29, WAIT,                     // włączenie obrazu
};
}  // namespace

void St7789::cmd(uint8_t c) {
  idle();
  GPOC = DC;
  SPI1W0 = c;
  go(8);
  idle();
  GPOS = DC;
}

void St7789::data(uint8_t d) {
  idle();
  SPI1W0 = d;
  go(8);
}

void St7789::begin() {
  pinMode(PIN_LCD_DC, OUTPUT);
  digitalWrite(PIN_LCD_DC, HIGH);
  pinMode(PIN_LCD_RST, OUTPUT);
  digitalWrite(PIN_LCD_RST, HIGH);
  pinMode(14, SPECIAL);  // SCLK
  pinMode(12, SPECIAL);  // MISO (niepodłączony)
  pinMode(13, SPECIAL);  // MOSI
  SPI1C = 0;                      // starszy bit pierwszy
  SPI1C1 = 0;
  SPI1U = SPIUMOSI | SPIUSSE;     // sam zapis; tryb SPI 3 (zegar w spoczynku wysoki)
  SPI1P |= 1u << 29;
  GPMUX &= ~(1u << 9);
  SPI1CLK = 0x1001;               // 80 MHz / 2 = 40 MHz
  cmd(0x00);                      // ustalony stan magistrali przed resetem (ekran nie ma linii CS)
  delay(5);
  digitalWrite(PIN_LCD_RST, LOW);
  delay(20);
  digitalWrite(PIN_LCD_RST, HIGH);
  delay(150);
  for (const uint8_t* p = INIT; p < INIT + sizeof INIT;) {
    cmd(pgm_read_byte(p++));
    uint8_t n = pgm_read_byte(p++);
    if (n == WAIT) delay(120);
    else
      while (n--) data(pgm_read_byte(p++));
  }
}

void St7789::window(int x, int y, int w, int h) {
  range(0x2A, x, x + w - 1);
  range(0x2B, y, y + h - 1);
  cmd(0x2C);
}

void St7789::fill(uint16_t color, uint32_t n) {
  if (!n) return;
  const uint32_t two = swap16(color) * 0x10001u;
  idle();
  for (uint32_t i = 0; i < 16 && i * 2 < n; i++) fifo()[i] = two;
  for (; n > 32; n -= 32) {  // zawartość kolejki zostaje po wysłaniu, wystarczy powtarzać transmisję
    go(32 * 16);
    idle();
  }
  go(n * 16);
}

void St7789::push(const uint16_t* px, uint32_t n) {
  while (n) {
    const uint32_t k = n > 32 ? 32 : n;
    uint32_t buf[16];
    for (uint32_t i = 0; i < k; i += 2) buf[i / 2] = swap16(px[i]) | (i + 1 < k ? (uint32_t)swap16(px[i + 1]) << 16 : 0);
    idle();
    for (uint32_t i = 0; i * 2 < k; i++) fifo()[i] = buf[i];
    go(k * 16);
    px += k;
    n -= k;
  }
}
