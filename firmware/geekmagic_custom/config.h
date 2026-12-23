// Konfiguracja sprzętowa i stałe projektu dla GeekMagic SmallTV Ultra (ESP8266 / ESP-12F, 4 MB flash).
#pragma once

#define FW_NAME    "Dayseemore OS"
#define FW_VERSION "0.10.0"

// --- Sprzęt (potwierdzone w konfiguracji ESPHome dla "geekmagic-ultra") ---
// Wyświetlacz ST7789V 240x240, SPI sprzętowe, bez linii CS, SPI mode 3.
// MOSI=13 i SCLK=14 to stałe piny sprzętowego SPI (st7789.cpp).
#define PIN_LCD_DC    0
#define PIN_LCD_RST   2
#define PIN_BACKLIGHT 5      // PWM, aktywny stanem NISKIM (inverted)

// --- Układ pamięci flash: MUSI być identyczny jak w firmware producenta (eagle.flash.4m3m.ld) ---
//   0x000000 - 0x0FFFFF : szkic (firmware) + miejsce na OTA (razem 1 MB!)
//   0x100000 - 0x3F9FFF : LittleFS (pliki stocku: CSS/JS panelu, zdjęcia, GIF-y, *.json z ustawieniami)
//   0x3FA000 - 0x3FAFFF : zadanie dla stałego bootloadera (boot_job.h); w oryginale nieużywany sektor
//   0x3FB000 - 0x3FFFFF : EEPROM, kalibracja RF, parametry SDK (m.in. zapisane WiFi)
#define EXPECTED_FS_START 0x40300000UL
#define EXPECTED_FS_END   0x405FA000UL

// Ile miejsca na OTA musi zostać po wgraniu obrazu, aby dało się wrócić do oryginału.
// Oryginał 9.0.50 ma 505 KB; spakowany "gzip -9" 364 KB (release/stock/), a kopia w urządzeniu
// pakowana przez przeglądarkę (CompressionStream) ok. 370 KB -> 92 sektory po 4 KB z zapasem.
// Ta sama wartość jest w tools/check_image.py (RETURN_PATH).
#define RETURN_PATH_BYTES 376832

// Nasze pliki trzymamy WYŁĄCZNIE w tym katalogu LittleFS, nie ruszamy plików stocku.
#define OWN_DIR      "/custom"
#define OWN_CONFIG   "/custom/config.txt"
#define OWN_BOOTCNT  "/custom/bootcnt"

// Tryb ratunkowy: po tylu nieudanych (zakończonych wyjątkiem/watchdogiem) startach z rzędu.
#define RESCUE_CRASH_THRESHOLD 3
// Gdy awarie trwają także w trybie ratunkowym: głęboki tryb ratunkowy (bez LittleFS i ustawień).
#define RESCUE_DEEP_THRESHOLD 5
// Albo po tylu szybkich (krótszych niż STABLE_UPTIME_MS) cyklach zasilania z rzędu.
#define RESCUE_POWERCYCLE_THRESHOLD 4
#define STABLE_UPTIME_MS 15000UL

// Punkt dostępowy awaryjny (gdy brak połączenia z WiFi).
#define FALLBACK_AP_SSID  "Dayseemore-Setup"
#define WIFI_CONNECT_TIMEOUT_MS 25000UL

#define DEFAULT_TZ "CET-1CEST,M3.5.0,M10.5.0/3"   // Europe/Warsaw
