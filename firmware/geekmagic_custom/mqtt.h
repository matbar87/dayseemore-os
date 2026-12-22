// MQTT: dwustronna integracja z Home Assistant (albo innym systemem) przez brokera w sieci domowej.
//   <baza> = dayseemore/<nazwa urządzenia>
//   <baza>/status        online / offline (zachowane)
//   <baza>/state         stan w JSON (zachowany): ekran, jasność, rotacja, minutnik, Pomodoro, sygnał
//   <baza>/set/screen    nazwa ekranu (np. weather) albo numer
//   <baza>/set/brightness 0-100, <baza>/set/rotation ON|OFF
//   <baza>/set/notify    tekst albo JSON jak w POST /api/notify
//   <baza>/set/card      JSON jak w POST /api/card
//   <baza>/set/timer | stopwatch | pomodoro   start | pause | reset | dismiss | skip
// Encje w Home Assistant pojawiają się same (MQTT discovery).
#pragma once
#include <Arduino.h>

namespace Mqtt {
  void loop();
  void restart();              // po zmianie ustawień połączenia
  void toJson(String& out);    // dla panelu
}
