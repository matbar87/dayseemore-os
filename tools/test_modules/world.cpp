#include "world.h"
#include <time.h>
#include "calendar.h"
#include "files.h"
#include "http_json.h"
#include "lang.h"
#include "safe_boot.h"
#include "settings.h"

World world;
Settings settings;

bool Settings::installed(int screen) const { return screen == SCR_FX && (mods & MOD_FX); }
uint32_t millis() { return world.ms; }
extern "C" time_t time(time_t* t) noexcept {
  if (t) *t = world.now;
  return world.now;
}

String Files::read(const char* path) { return world.files.count(path) ? String(world.files[path]) : String(); }
bool Files::write(const char* path, const String& s) {
  if (s.empty()) world.files.erase(path);
  else world.files[path] = s;
  return true;
}
bool parseJson(const char* text, JsonDocument& doc) { return !deserializeJson(doc, text); }
String httpJson(const String& url, JsonDocument& doc, JsonVariantConst filter, int) {
  world.lastUrl = url;
  world.fetched++;
  for (auto& n : world.net) {
    if (url.compare(0, n.first.size(), n.first)) continue;
    JsonDocument all;
    all.set(true);
    const DeserializationError e = deserializeJson(doc, n.second, DeserializationOption::Filter(filter.isNull() ? all.as<JsonVariantConst>() : filter));
    return e ? String("JSON: ") + e.c_str() : String();
  }
  return world.status;
}
String httpsJson(const String& url, const char*, JsonDocument& doc, String*, int*, JsonVariantConst filter) { return httpJson(url, doc, filter, 0); }
void Calendar::refreshNow() { world.googleRefresh++; }
SafeBoot::Risk SafeBoot::crashedIn() { return world.crashes ? RISK_TLS : RISK_NONE; }
uint32_t SafeBoot::riskCrashes() { return world.crashes; }
