// GET po HTTP i parsowanie JSON-a z filtrem (małe zużycie RAM).
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// Zwraca pusty String przy sukcesie, inaczej opis błędu.
String httpJson(const String& url, JsonDocument& doc, const JsonDocument& filter);
// JSON z pamięci; jedno wspólne miejsce, bo każdy inny typ źródła dołącza osobną kopię parsera (~2,5 KB).
bool parseJson(const char* text, JsonDocument& doc);
