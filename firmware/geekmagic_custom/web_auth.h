// Ochrona operacji zmieniających stan urządzenia:
//  * opcjonalne hasło (HTTP Basic, użytkownik "admin") - domyślnie wyłączone, jak w firmware producenta;
//    w trybie ratunkowym wywołanym fizycznie (szybkie cykle zasilania) hasło jest pomijane,
//    żeby zapomniane hasło nie zablokowało aktualizacji/powrotu do oryginału;
//  * blokada żądań z obcych stron (CSRF): przeglądarka dołącza nagłówek Origin - musi wskazywać
//    na to urządzenie; nagłówek Host musi być adresem IP albo nazwą urządzenia (DNS rebinding).
#pragma once
#include <ESP8266WebServer.h>
#include "safe_boot.h"
#include "settings.h"

namespace WebAuth {
  inline String hostOnly(String h) {
    const int c = h.indexOf(':');
    if (c >= 0) h.remove(c);
    h.toLowerCase();
    return h;
  }

  inline bool hostAllowed(const String& hostHeader) {
    const String h = hostOnly(hostHeader);
    if (h.length() == 0) return true;  // klient HTTP/1.0 bez nagłówka Host (np. skrypt)
    bool ip = true;
    for (char c : h)
      if (!isdigit((unsigned char)c) && c != '.') { ip = false; break; }
    if (ip) return true;
    String n = settings.hostname;
    n.toLowerCase();
    // geekmagic, geekmagic.local, geekmagic.lan, geekmagic.fritz.box ...
    return n.length() && (h == n || h.startsWith(n + '.'));
  }

  inline bool sameOrigin(ESP8266WebServer& s) {
    if (!hostAllowed(s.hostHeader())) return false;
    const String& o = s.header(F("Origin"));
    if (o.length() == 0) return true;  // curl / skrypty; przeglądarki wysyłają Origin przy POST
    String expect = F("http://");
    expect += s.hostHeader();
    return o.equalsIgnoreCase(expect);
  }

  inline bool check(ESP8266WebServer& s) {
    if (!sameOrigin(s)) return false;
    if (SafeBoot::noPassword()) return true;
    return settings.adminPass.length() == 0 || s.authenticate("admin", settings.adminPass.c_str());
  }

  inline void request(ESP8266WebServer& s) {
    if (!sameOrigin(s)) {
      s.send(403, F("text/plain"), F("Zablokowano: zadanie z innej strony niz panel urzadzenia."));
      return;
    }
    s.requestAuthentication(BASIC_AUTH, "GeekMagic");
  }

  // Wywołać raz po utworzeniu serwera: serwer zbiera wtedy nagłówek Origin.
  inline void setup(ESP8266WebServer& s) { s.collectHeaders("Origin"); }
}
