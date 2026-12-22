// Drobne funkcje na tekstach UTF-8 i JSON, wspólne dla modułów pobierających dane.
#pragma once
#include <Arduino.h>

namespace TextUtil {
// Kopia przycięta do n-1 bajtów bez rozcinania znaku wielobajtowego; znaki sterujące -> spacje.
void copy(char* dst, size_t n, const char* src);
// Dopisuje "napis" z cudzysłowami i ucieczką znaków.
void jsonEsc(String& out, const char* p);
}
