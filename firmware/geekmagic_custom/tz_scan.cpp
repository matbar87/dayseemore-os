// Zamiast sscanf z biblioteki C (ok. 3 KB): woła je tylko tzset() przy odczycie strefy czasowej, a formaty zna z góry:
// "%10[^0-9,+-]%n", "%9[^>]>%n", "%hu%n:%hu%n:%hu%n", "M%hu%n.%hu%n.%hu%n". Linker bierze tę wersję, bo jest w programie.
// Test: tools/sim/test_tz.cpp.
#include <Arduino.h>
#include <ctype.h>
#include <stdarg.h>

extern "C" int siscanf(const char* s, const char* fmt, ...) {
  va_list a;
  va_start(a, fmt);
  const char* from = s;
  int done = 0;
  for (char f; (f = pgm_read_byte(fmt)) != 0; fmt++) {
    if (f != '%') {
      if (*s != f) break;
      s++;
      continue;
    }
    int width = 0;
    while (isdigit(f = pgm_read_byte(++fmt))) width = width * 10 + f - '0';
    if (f == 'n') {
      *va_arg(a, int*) = s - from;
    } else if (f == 'h') {  // %hu
      fmt++;
      const bool minus = *s == '-';  // zmiana czasu o "-1", czyli o 23:00 dzień wcześniej (Grenlandia)
      if (minus || *s == '+') s++;
      if (!isdigit(*s)) break;
      unsigned v = 0;
      while (isdigit(*s)) v = v * 10 + *s++ - '0';
      *va_arg(a, unsigned short*) = minus ? 0u - v : v;
      done++;
    } else {  // %N[^znaki]
      fmt += 2;
      const char* const set = fmt;
      char* const out = va_arg(a, char*);
      int n = 0;
      for (; n < width && *s; n++, s++) {
        bool stop = false;
        for (fmt = set; (f = pgm_read_byte(fmt)) != ']'; fmt++) stop |= f == *s || (f == '0' && isdigit(*s));  // jedyny zakres: 0-9
        if (stop) break;
        out[n] = *s;
      }
      while (pgm_read_byte(fmt) != ']') fmt++;
      if (!n) break;
      out[n] = 0;
      done++;
    }
  }
  va_end(a);
  return done;
}
