// Minutnik i stoper: tryb ręczny (sterowany z panelu) albo według terminu z cyklicznością.
#pragma once
#include <Arduino.h>
#include "model.h"

namespace Timers {
  void loop();                       // wywoływać często; wykrywa koniec minutnika

  // Minutnik
  void timerStart();                 // start / wznowienie (tryb ręczny)
  void timerPause();
  void timerReset();
  bool alarmActive();
  void dismissAlarm();
  bool timerActive();                // odlicza albo czeka na termin
  void timerView(TimerView& v);

  // Stoper
  void swStart();
  void swPause();
  void swReset();
  bool swActive();                   // liczy albo ma ustawiony termin
  void swView(StopwatchView& v);

  void onSettingsChanged();          // po zmianie trybu / terminu
  void stateJson(String& out);       // dla panelu
}
