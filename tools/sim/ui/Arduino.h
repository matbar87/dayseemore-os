// Atrapa Arduino.h dla test_ui.cpp: do zwykłej atrapy symulatora dochodzi String i millis().
#pragma once
#include "../Arduino.h"
#include <math.h>
#include <stdlib.h>
#include <string>
#define F(s) (s)

class String : public std::string {
 public:
  using std::string::string;
  String() {}
  String(const std::string& s) : std::string(s) {}
};
template <class T>
T constrain(T v, T a, T b) { return v < a ? a : v > b ? b : v; }
uint32_t millis();
