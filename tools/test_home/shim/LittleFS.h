#pragma once
#include <Arduino.h>
struct File {
  String data;
  bool ok = false;
  explicit operator bool() const { return ok; }
  String readString() { return data; }
  void close() {}
};
extern String fsHome;  // zawartość /custom/home.txt
struct Fs {
  File open(const char*, const char*) { File f; f.data = fsHome; f.ok = fsHome.length() > 0; return f; }
};
extern Fs LittleFS;
