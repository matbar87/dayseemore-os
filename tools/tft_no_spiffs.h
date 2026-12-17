// Dołączany do każdej kompilacji (build.sh: -include). TFT_eSPI na ESP8266 przypina obiekt SPIFFS
// do obsługi czcionek z plików, przez co do obrazu trafia cały SPIFFS (~26 KB), którego nie używamy
// (czcionki są w PROGMEM, a pliki w LittleFS). Zamiast niego podstawiamy pusty obiekt FS.
#pragma once
#ifdef __cplusplus
#include <FS.h>
extern fs::FS TFT_NO_FS;
#endif
