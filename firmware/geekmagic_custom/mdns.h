// Mały mDNS (port 5353): panel pod adresem http://<nazwa>.local/. Zamiast biblioteki ESP8266mDNS
// (ok. 20 KB flash), z której używana była tylko nazwa.
#pragma once

namespace Mdns {
  void loop();
  void restart();  // po zamknięciu wszystkich gniazd UDP (aktualizacja): otwórz od nowa
}
