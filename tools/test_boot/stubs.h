// Atrapy bibliotek ESP8266 dla test_fw.cpp: prawdziwy LittleFS (biblioteka z SDK) na pamięci flash testu.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
extern "C" {
#include "lfs.h"
uint32_t crc_update(uint32_t crc, const uint8_t* data, size_t length);
}
#define PROGMEM
#define PSTR(s) (s)
#define PGM_P const char*
#define F(s) (s)
#define FPSTR(s) (s)
#define memcpy_P memcpy
#define memcmp_P memcmp
#define strcpy_P strcpy
#define strncpy_P strncpy

struct String : std::string {
  using std::string::string;
  String& operator+=(const char* s) { append(s); return *this; }
  String& operator+=(char c) { push_back(c); return *this; }
  String& operator+=(uint32_t v) { append(std::to_string(v)); return *this; }
  String& operator+=(int v) { append(std::to_string(v)); return *this; }
};
extern uint32_t nowMs;
inline uint32_t millis() { return nowMs; }
inline void yield() {}
inline uint32_t crc32(const void* d, size_t n) { return crc_update(0xFFFFFFFF, (const uint8_t*)d, n); }

struct FakeEsp {
  bool flashRead(uint32_t a, uint32_t* d, size_t n);
  bool flashWrite(uint32_t a, const uint32_t* d, size_t n);
  bool flashEraseSector(uint32_t s);
  uint32_t getSketchSize();
  void wdtFeed() {}
  [[noreturn]] void restart();
};
extern FakeEsp ESP;
enum { WL_CONNECTED = 3 };
struct FakeWiFi { int status() { return online ? WL_CONNECTED : 0; } bool online = true; };
extern FakeWiFi WiFi;

namespace fs {
struct FSInfo { size_t totalBytes, usedBytes; };
struct FSImpl { virtual ~FSImpl() {} };
class File {
 public:
  File() {}
  File(lfs_t* l, const char* name, int flags) : l(l), f(new lfs_file_t) { if (lfs_file_open(l, f.get(), name, flags)) f.reset(); }
  File(File&&) = default;
  File& operator=(File&& o) { close(); l = o.l, f = std::move(o.f); return *this; }
  ~File() { close(); }
  explicit operator bool() const { return !!f; }
  void close() { if (f) lfs_file_close(l, f.get()); f.reset(); }
  size_t size() { return lfs_file_size(l, f.get()); }
  size_t write(const uint8_t* d, size_t n) { return std::max<int>(0, lfs_file_write(l, f.get(), d, n)); }
  size_t read(uint8_t* d, size_t n) { return std::max<int>(0, lfs_file_read(l, f.get(), d, n)); }
 private:
  lfs_t* l = nullptr;
  std::unique_ptr<lfs_file_t> f;
};
class FS {
 public:
  bool begin();
  bool info(FSInfo& i);
  File open(const char* n, const char* mode) { return File(raw(), n, *mode == 'w' ? LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC : LFS_O_RDONLY); }
  bool remove(const char* n) { return !lfs_remove(raw(), n); }
  bool rename(const char* a, const char* b) { return !lfs_rename(raw(), a, b); }
  bool exists(const char* n) { lfs_info i; return !lfs_stat(raw(), n, &i); }
  lfs_t* raw();
 protected:
  std::shared_ptr<FSImpl> _impl;
};
}  // namespace fs
using fs::File;
using fs::FSInfo;
namespace littlefs_impl {
class LittleFSImpl : public fs::FSImpl { protected: lfs_t* getFS() { return &l; } public: lfs_t l; };
}
extern fs::FS LittleFS;

struct MD5Builder {
  std::string all;
  void begin() { all.clear(); }
  void add(const uint8_t* d, size_t n) { all.append((const char*)d, n); }
  void calculate() {}
  void getBytes(uint8_t* out);
};

enum { HTTP_GET, HTTP_POST };
enum { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload { int status; size_t currentSize; uint8_t buf[2048]; };
struct ESP8266WebServer {
  struct Route { std::function<void()> done, upload; };
  std::string answer;
  HTTPUpload up;
  Route boot, back;
  void on(const char* p, int, std::function<void()> d, std::function<void()> u = nullptr) { (strcmp(p, "/api/boot") ? back : boot) = {d, u}; }
  HTTPUpload& upload() { return up; }
  void send(int, const char*, const String& s) { answer = s; }
};
namespace WebAuth {
inline bool check(ESP8266WebServer&) { return true; }
inline void request(ESP8266WebServer&) {}
}
namespace Ota {
inline bool inProgress() { return false; }
void restartSoon();
}
namespace SafeBoot { inline void forget() {} }
struct Settings { bool noWifi = false; };
extern Settings settings;
