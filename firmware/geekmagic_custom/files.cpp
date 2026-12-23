#include "files.h"
#include <LittleFS.h>
#include "config.h"

String Files::read(const char* path) {
  File f = LittleFS.open(path, "r");
  if (!f) return String();
  String s = f.readString();
  f.close();
  return s;
}

bool Files::write(const char* path, const String& content) {
  static const char TMP[] = OWN_DIR "/config.tmp";
  if (!content.length()) return LittleFS.remove(path) || !LittleFS.exists(path);
  LittleFS.mkdir(OWN_DIR);
  File f = LittleFS.open(TMP, "w");
  if (!f) return false;
  const size_t n = f.write(reinterpret_cast<const uint8_t*>(content.c_str()), content.length());
  f.close();
  bool ok = n == content.length();
  if (ok) {
    File chk = LittleFS.open(TMP, "r");
    ok = chk && chk.size() == content.length();
    if (chk) chk.close();
  }
  if (ok) ok = LittleFS.rename(TMP, path);
  if (!ok) LittleFS.remove(TMP);
  return ok;
}
