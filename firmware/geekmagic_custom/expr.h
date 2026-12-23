// Małe wyrażenia w przepisach modułów (docs/MODULES.md), np. "round(max(h, 24, d.hourly.temperature_2m[i]))".
//   dane:      d = odpowiedź serwisu, p = ustawienia modułu, A…H = kolejne wyniki "let", h = godzina,
//              wd = dzień tygodnia (0 = niedziela), lat, lon, i = numer elementu w pętli; pola: d.a.b[2], d['klucz ze znakami']
//   działania: + - * / %   == != < <= > >=   && || !   a ? b : c   'napis'
//   funkcje:   round floor abs len has, min(a, b), max(a, b)
//   pętle po i od a do b-1: min max sum avg imin imax cnt first run runlen list (a, b, wyrażenie z i)
#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "cards.h"

class Expr {
 public:
  struct Value {
    float n = 0;
    JsonVariantConst j;        // wartość z JSON-a
    const char* s = nullptr;   // napis (stały albo z JSON-a) i jego długość
    uint16_t len = 0;
    bool none = false;         // pola nie ma w JSON-ie albo jest puste
  };
  JsonVariantConst d, p;
  Cards::Bars list;            // tu trafiają liczby z funkcji list()
  float let[8] = {};
  int h = 0, wd = 0;
  float lat = 0, lon = 0;
  bool bad = false;            // błąd w zapisie albo zbyt złożone wyrażenie

  Value eval(const char* s);      // całe s to jedno wyrażenie
  static float num(const Value& v);
  float number(const char* s) { return num(eval(s)); }
  String text(const char* tpl);   // "stale {wyrażenie|miejsca po przecinku}"

 private:
  const char* c = "";
  int i = 0, deep = 0, steps = 0;

  char peek();
  bool eat(char x);
  bool word(const char* s, int n, PGM_P name);
  Value start(const char* s);
  Value expr(int level);
  Value atom();
  Value call(const char* name, int n);
  void loop(Value& r, int kind, int from, int to);
  char key[24];
};
