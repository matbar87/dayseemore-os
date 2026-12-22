#include "text_util.h"

void TextUtil::copy(char* dst, size_t n, const char* src) {
  size_t len = strlen(src);
  if (len >= n) {
    len = n - 1;
    while (len > 0 && ((uint8_t)src[len] & 0xC0) == 0x80) len--;
  }
  for (size_t i = 0; i < len; i++) dst[i] = (uint8_t)src[i] < 0x20 ? ' ' : src[i];
  dst[len] = 0;
}

void TextUtil::jsonEsc(String& out, const char* p) {
  out += '"';
  for (; *p; p++) {
    if (*p == '"' || *p == '\\') out += '\\';
    if ((uint8_t)*p >= 0x20) out += *p;
  }
  out += '"';
}
