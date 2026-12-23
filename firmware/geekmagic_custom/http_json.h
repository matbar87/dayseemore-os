// GET po HTTP albo HTTPS i parsowanie JSON-a prosto ze strumienia (małe zużycie RAM).
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// Zwraca pusty String przy sukcesie, inaczej opis błędu. Filtr null = cała odpowiedź.
String httpJson(const String& url, JsonDocument& doc, JsonVariantConst filter, int timeoutMs = 8000);

// HTTPS: odpowiedź trafia do doc albo, gdy podano raw, w całości do napisu. roots: certyfikaty główne (PROGMEM);
// nullptr = bez sprawdzania serwera, tylko dla publicznych danych. code: kod HTTP (nie jest potrzebny = nullptr).
// Awaria w trakcie połączenia (np. brak pamięci) zostawia ślad dla SafeBoot.
String httpsJson(const String& url, const char* roots, JsonDocument& doc, String* raw = nullptr, int* code = nullptr,
                 JsonVariantConst filter = JsonVariantConst());

// JSON z pamięci; jedno wspólne miejsce, bo każdy inny typ źródła dołącza osobną kopię parsera (~2,5 KB).
bool parseJson(const char* text, JsonDocument& doc);
