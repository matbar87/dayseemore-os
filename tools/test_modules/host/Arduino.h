// Atrapa Arduino.h dla modułów: do atrapy symulatora dochodzi String, millis() i ESP.
#pragma once
#include "../../sim/Arduino.h"
#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <algorithm>
#include <string>
#define F(s) (s)
#define strncmp_P strncmp
#define strcat_P strcat
using std::max;
using std::min;

class String : public std::string {
 public:
  using std::string::string;
  String() {}
  String(const std::string& s) : std::string(s) {}
  explicit String(int v) : std::string(std::to_string(v)) {}
  explicit String(char c) : std::string(1, c) {}
  String& operator=(char c) { assign(1, c); return *this; }
  String(const String&) = default;
  String& operator=(const String&) = default;
  String& operator=(const char* s) { assign(s); return *this; }
  String(float v, int decimals) {
    char b[40];
    snprintf(b, sizeof b, "%.*f", decimals, v);
    assign(b);
  }
  bool endsWith(const char* s) const { return size() >= strlen(s) && !compare(size() - strlen(s), std::string::npos, s); }
  bool startsWith(const char* s) const { return !compare(0, strlen(s), s); }
  void remove(int from) { erase(from); }
  void concat(const char* s, size_t n) { append(s, n); }
  int indexOf(const std::string& s, int from = 0) const { return at_(find(s, from)); }
  int indexOf(char c, int from = 0) const { return at_(find(c, from)); }
  String substring(int from, int to = 1 << 30) const { return String(substr(std::min<size_t>(from, size()), std::max(0, to - from))); }
  void remove(int from, int n) { erase(from, n); }
  long toInt() const { return atol(c_str()); }
  void trim() {
    while (!empty() && isspace((unsigned char)back())) pop_back();
    while (!empty() && isspace((unsigned char)front())) erase(0, 1);
  }
  void replace(char a, char b) { std::replace(begin(), end(), a, b); }
  void replace(const char* a, const String& b) {
    for (size_t i = 0; (i = find(a, i)) != npos; i += b.size()) std::string::replace(i, strlen(a), b);
  }
  String& operator+=(unsigned v) { append(std::to_string(v)); return *this; }
  String& operator+=(uint8_t v) { return *this += (unsigned)v; }
  String& operator+=(long v) { append(std::to_string(v)); return *this; }
  String& operator+=(char c) { push_back(c); return *this; }
  String& operator+=(const char* s) { append(s); return *this; }
  String& operator+=(const String& s) { append(s); return *this; }
  friend String operator+(const String& a, const String& b) { return String(static_cast<const std::string&>(a) + static_cast<const std::string&>(b)); }
  friend String operator+(String&& a, const char* b) { a.append(b); return a; }

 private:
  static int at_(size_t i) { return i == npos ? -1 : (int)i; }
};
template <class T, class A, class B>
T constrain(T v, A a, B b) { return v < a ? a : v > b ? b : v; }
uint32_t millis();
struct FakeEsp { uint32_t getChipId() const { return 7; } };
inline FakeEsp ESP;
