// Atrapa rdzenia ESP8266 na PC dla testu home.cpp i mdns.cpp: prawdziwe gniazda, czas z możliwością przeskoku.
#pragma once
#include "../../sim/Arduino.h"
#include <algorithm>
#include <ctype.h>
#include <math.h>
#include <new>
#include <stdlib.h>
#include <string>
#include <strings.h>

#define F(s) (s)
using std::max;
using std::min;
#define constrain(v, a, b) ((v) < (a) ? (a) : (v) > (b) ? (b) : (v))

struct String {
  std::string s;
  String() {}
  String(const char* p) : s(p ? p : "") {}
  const char* c_str() const { return s.c_str(); }
  size_t length() const { return s.size(); }
  void reserve(size_t n) { s.reserve(n); }
  String& operator+=(char c) { s += c; return *this; }
  String& operator+=(const char* p) { s += p; return *this; }
  String& operator+=(const String& o) { s += o.s; return *this; }
  String& operator+=(int v) { s += std::to_string(v); return *this; }
};

struct IPAddress {
  uint32_t v = 0;  // kolejność sieciowa, jak w lwIP
  IPAddress() {}
  IPAddress(uint32_t a) : v(a) {}
  IPAddress(int a, int b, int c, int d) : v((uint32_t)a | b << 8 | c << 16 | (uint32_t)d << 24) {}
  operator uint32_t() const { return v; }
  uint8_t operator[](int i) const { return v >> (8 * i); }
  bool operator==(const IPAddress& o) const { return v == o.v; }
  bool fromString(const char* s);
  String toString() const;
};

uint32_t millis();
void delay(uint32_t ms);
struct Esp {
  uint32_t random() { return (uint32_t)rand() << 16 ^ rand(); }
};
extern Esp ESP;
