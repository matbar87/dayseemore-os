// Opcjonalne hasło (HTTP Basic, użytkownik "admin") dla operacji zmieniających stan urządzenia.
// Domyślnie wyłączone, tak jak w firmware producenta.
#pragma once
#include <ESP8266WebServer.h>
#include "settings.h"

namespace WebAuth {
  inline bool check(ESP8266WebServer& s) {
    return settings.adminPass.length() == 0 || s.authenticate("admin", settings.adminPass.c_str());
  }
  inline void request(ESP8266WebServer& s) { s.requestAuthentication(BASIC_AUTH, "GeekMagic"); }
}
