// Prosty ekran: zegar + status sieci. Miejsce na własne "aplikacje"/motywy.
#pragma once
#include <Arduino.h>

namespace Display {
  void begin();
  void setBrightness(int percent);   // 0..100
  void showMessage(const String& title, const String& line1, const String& line2, uint16_t color);
  void showStatus(const String& host, const String& ip, bool apMode);
  void loop();                       // odświeża zegar raz na sekundę
}
