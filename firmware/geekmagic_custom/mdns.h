// Mały mDNS (port 5353): adres http://<nazwa>.local/ oraz zapytania o urządzenia w sieci dla ekranu "Dom".
// Zamiast biblioteki ESP8266mDNS (ok. 20 KB flash), z której używana była tylko nazwa.
#pragma once
#include <Arduino.h>

namespace Mdns {
  void loop();
  // Pytanie o usługę, np. "_googlecast", "_tcp"; odpowiedzi trafiają do Home::onMdns.
  // unicast: poproś o odpowiedź wprost do nas (pewniejsza w Wi-Fi niż rozgłoszeniowa).
  void query(const char* service, const char* proto, bool unicast);
}
