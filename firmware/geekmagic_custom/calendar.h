// Kalendarz Google przez skrypt Apps Script użytkownika (HTTPS, sprawdzany certyfikat Google).
#pragma once
#include <Arduino.h>
#include "model.h"

namespace Calendar {
  bool configured();               // podano adres skryptu i token
  void loop();                     // pobiera co cal_int minut i po zmianie doby
  void refreshNow();
  const CalendarData& data();
  const MailData& mail();          // Gmail (gdy włączony w ustawieniach)
  const TasksData& tasks();        // Google Tasks (gdy włączone)
  bool consumeChanged();
  void toJson(String& out);        // dla panelu
  // Zapytanie do skryptu z dodatkowymi parametrami (np. "&list=1"); odpowiedź JSON trafia do body.
  // Używane przez panel (lista kalendarzy, zapis wyboru), bo token zna tylko urządzenie i panel.
  bool rawRequest(const String& extraQuery, String& body, String& err);
}
