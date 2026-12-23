#include "http_json.h"
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <WiFiClientSecureBearSSL.h>
#include <time.h>
#include <memory>
#include "lang.h"
#include "pstr.h"
#include "safe_boot.h"

namespace {

// Publiczne dane: GCM (tls_gcm.cpp) i dawne szyfry CBC; wymiana kluczy zawsze RSA. Google zostaje przy samym CBC.
const uint16_t PUBLIC_SUITES[] PROGMEM = {BR_TLS_RSA_WITH_AES_128_GCM_SHA256, BR_TLS_RSA_WITH_AES_256_GCM_SHA384,
                                          BR_TLS_RSA_WITH_AES_128_CBC_SHA256, BR_TLS_RSA_WITH_AES_256_CBC_SHA256,
                                          BR_TLS_RSA_WITH_AES_128_CBC_SHA, BR_TLS_RSA_WITH_AES_256_CBC_SHA};
const int NO_COMMON_CIPHER = 40;  // alert TLS handshake_failure; rdzeń podaje sam numer i opisuje go jako błąd certyfikatu

// Znacznik w pamięci RTC na czas połączenia TLS (patrz SafeBoot::markRisky).
struct RiskGuard {
  RiskGuard() { SafeBoot::markRisky(SafeBoot::RISK_TLS); }
  ~RiskGuard() { SafeBoot::clearRisky(); }
};

// Pobiera i czyta odpowiedź; http jest już przygotowany (begin).
String fetch(HTTPClient& http, JsonDocument& doc, JsonVariantConst filter, String* raw, int& code) {
  http.useHTTP10(true);  // bez "chunked": JSON prosto ze strumienia
  code = http.GET();
  if (code < 0) return HTTPClient::errorToString(code);
  if (code != HTTP_CODE_OK) return String(F("HTTP ")) + code;
  if (raw) {
    *raw = http.getString();
    return String();
  }
  JsonDocument all;
  if (filter.isNull()) {
    all.set(true);
    filter = all.as<JsonVariantConst>();
  }
  const DeserializationError e = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
  return e ? String(F("JSON: ")) + e.c_str() : String();
}

String noConnection() { return Lang::pl ? F("nie można połączyć") : F("cannot connect"); }

}  // namespace

String httpJson(const String& url, JsonDocument& doc, JsonVariantConst filter, int timeoutMs) {
  WiFiClient client;
  HTTPClient http;
  int code;
  http.setTimeout(timeoutMs);
  if (!http.begin(client, url)) return noConnection();
  const String err = fetch(http, doc, filter, nullptr, code);
  http.end();
  return err;
}

String httpsJson(const String& url, const char* roots, JsonDocument& doc, String* raw, int* status, JsonVariantConst filter) {
  if (WiFi.status() != WL_CONNECTED) return Lang::pl ? F("brak Wi-Fi") : F("no Wi-Fi");
  const time_t now = time(nullptr);
  if (now < 1600000000) return Lang::pl ? F("brak synchronizacji czasu") : F("time not synchronized");
  // Najpierw mniejszy bufor odbioru (8 KB zamiast 16 KB): przy krótkich odpowiedziach serwery wysyłają małe rekordy
  // TLS. Gdyby rekord się nie zmieścił, BearSSL zgłasza błąd (BR_ERR_TOO_LARGE - bez awarii), a wtedy próbujemy
  // jeszcze raz z pełnym buforem 16 KB.
  String err;
  int code = 0;
  for (uint16_t rx = 8192; rx; rx = rx == 8192 ? 16384 : 0) {
    // TLS z buforem 16 KB potrzebuje ok. 36 KB: bufor odbioru (rx + 325 B w jednym kawałku), stos BearSSL (6,2 KB),
    // konteksty SSL/X.509 (6,5 KB), certyfikaty główne (~2,7 KB), bufory TCP i HTTP oraz JSON. Brak pamięci w trakcie
    // połączenia kończy się restartem, więc sprawdzamy z zapasem i wolimy zgłosić błąd.
    const uint32_t heap = ESP.getFreeHeap(), block = ESP.getMaxFreeBlockSize();
    if (heap < rx + 19616u || block < rx + 3616u)
      return String(Lang::pl ? F("za mało pamięci na HTTPS (wolne ") : F("not enough memory for HTTPS (free ")) + heap +
             (Lang::pl ? F(" B, blok ") : F(" B, block ")) + block + F(" B)");
    RiskGuard guard;
    std::unique_ptr<BearSSL::X509List> trust;
    BearSSL::WiFiClientSecure client;
    if (roots) {
      trust.reset(new BearSSL::X509List(roots));
      client.setTrustAnchors(trust.get());
      client.setX509Time(now);
    } else {
      client.setInsecure();
      client.setCiphers(PUBLIC_SUITES, sizeof PUBLIC_SUITES / sizeof PUBLIC_SUITES[0]);
    }
    client.setBufferSizes(rx, 512);
    HTTPClient http;
    http.setTimeout(15000);
    http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    http.setRedirectLimit(3);
    if (!http.begin(client, url)) return noConnection();
    err = fetch(http, doc, filter, raw, code);
    if (code < 0 && client.getLastSSLError() == NO_COMMON_CIPHER) {
      err = Lang::pl ? F("serwer wymaga szyfrowania, którego urządzenie nie ma") : F("the server needs encryption this device lacks");
    } else if (code < 0) {
      char ssl[64];
      if (client.getLastSSLError(ssl, sizeof ssl)) {
        err += F(" / TLS: ");
        err += ssl;
      }
    }
    // Rekord TLS większy niż bufor - w trakcie uzgadniania albo w środku odpowiedzi (wtedy dane są niepełne,
    // nawet jeśli kod HTTP był 200).
    const bool tooLarge = client.getLastSSLError() == BR_ERR_TOO_LARGE;
    http.end();
    if (!tooLarge) break;
    doc.clear();
    if (raw) *raw = String();
    if (!err.length()) err = F("TLS");
  }
  if (status) *status = code;
  if (code > 0) SafeBoot::riskSucceeded();
  return err;
}

bool parseJson(const char* text, JsonDocument& doc) { return !deserializeJson(doc, text); }
