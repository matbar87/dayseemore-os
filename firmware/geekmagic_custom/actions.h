// Polecenia wspólne dla panelu (HTTP) i MQTT.
#pragma once
#include <Arduino.h>

namespace Actions {
  // what: timer | stopwatch | pomodoro; a: start, pause, reset, a także dismiss (timer) i skip (pomodoro).
  // Zwraca false dla nieznanego polecenia.
  bool run(const char* what, const String& a);
}
