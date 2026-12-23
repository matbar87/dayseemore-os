// Atrapa pamięci plików: słownik ścieżka -> treść; test może wymusić błąd zapisu.
#pragma once
#include <Arduino.h>
#include <map>
struct FakeFs;
struct File {
  std::string* data = nullptr;
  size_t at = 0, room = 0;
  explicit operator bool() const { return data; }
  size_t size() const { return data->size(); }
  bool available() const { return at < data->size(); }
  void close() {}
  String readString() { const size_t a = at; at = data->size(); return String(data->substr(a)); }
  String readStringUntil(char c) {
    const size_t e = data->find(c, at), a = at;
    at = e == std::string::npos ? data->size() : e + 1;
    return String(data->substr(a, e == std::string::npos ? e : e - a));
  }
  size_t write(const uint8_t* p, size_t n) { n = std::min(n, room); data->append((const char*)p, n); return n; }
};
struct FakeFs {
  std::map<std::string, std::string> files;
  size_t room = 1 << 20;
  File open(const char* p, const char* mode) {
    if (*mode == 'w') files[p] = "";
    else if (!files.count(p)) return File();
    return {&files[p], 0, room};
  }
  bool exists(const char* p) { return files.count(p); }
  bool remove(const char* p) { return files.erase(p); }
  bool rename(const char* a, const char* b) { files[b] = files[a]; files.erase(a); return true; }
  void mkdir(const char*) {}
};
inline FakeFs LittleFS;
