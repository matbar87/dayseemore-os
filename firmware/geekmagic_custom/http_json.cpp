#include "http_json.h"
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include "lang.h"

String httpJson(const String& url, JsonDocument& doc, const JsonDocument& filter) {
  WiFiClient client;
  HTTPClient http;
  http.setTimeout(8000);
  http.useHTTP10(true);  // bez "chunked" - można parsować prosto ze strumienia
  if (!http.begin(client, url)) return Lang::pl ? String(F("nie można połączyć")) : String(F("cannot connect"));
  const int code = http.GET();
  String e;
  if (code != HTTP_CODE_OK) {
    e = code < 0 ? HTTPClient::errorToString(code) : String(F("HTTP ")) + code;
  } else {
    DeserializationError de = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    if (de) e = String(F("JSON: ")) + de.c_str();
  }
  http.end();
  return e;
}

bool parseJson(const char* text, JsonDocument& doc) { return !deserializeJson(doc, text); }
