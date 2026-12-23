// memset i memcmp dla testu w QEMU, w działaniu takie jak w ROM.
#include <stddef.h>
#include <stdint.h>
void* memset(void* d, int v, size_t n) {
  uint8_t* p = d;
  const uint32_t w = (uint8_t)v * 0x01010101u;
  for (; n && ((uintptr_t)p & 3); n--) *p++ = v;
  for (; n >= 4; n -= 4, p += 4) *(uint32_t*)p = w;
  while (n--) *p++ = v;
  return d;
}
int memcmp(const void* x, const void* y, size_t n) {
  const uint8_t *a = x, *b = y;
  if (!(((uintptr_t)a | (uintptr_t)b) & 3))
    for (; n >= 4 && *(const uint32_t*)a == *(const uint32_t*)b; n -= 4, a += 4, b += 4) {}
  for (; n--; a++, b++)
    if (*a != *b) return *a - *b;
  return 0;
}

// Arytmetyka, którą na ESP8266 daje ROM (nie ma jej w bibliotece kompilatora).
uint32_t __udivsi3(uint32_t a, uint32_t b) {
  uint32_t q = 0, r = 0;
  for (int i = 31; i >= 0; i--) {
    r = r << 1 | (a >> i & 1);
    if (r >= b) r -= b, q |= 1u << i;
  }
  return q;
}
uint32_t __umodsi3(uint32_t a, uint32_t b) { return a - __udivsi3(a, b) * b; }
int __divsi3(int a, int b) {
  const uint32_t q = __udivsi3(a < 0 ? -(uint32_t)a : a, b < 0 ? -(uint32_t)b : b);
  return (a < 0) != (b < 0) ? -q : q;
}
int __modsi3(int a, int b) { return a - __divsi3(a, b) * b; }
