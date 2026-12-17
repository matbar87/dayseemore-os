#include "settings.h"
#include "config.h"
#include <LittleFS.h>

Settings settings;

namespace {

enum Type : uint8_t { T_STR, T_INT, T_BOOL, T_COLOR, T_FLOAT, T_SCHED_AT, T_SCHED_REP };
enum : uint8_t { F_SECRET = 1, F_RESTART = 2 };

struct Field {
  const char* key;
  Type type;
  void* ptr;
  int32_t min, max;
  uint8_t flags;
};

Settings& S = settings;
const Field FIELDS[] = {
    {"ssid", T_STR, &S.ssid, 0, 0, F_RESTART},
    {"pass", T_STR, &S.pass, 0, 0, F_SECRET | F_RESTART},
    {"hostname", T_STR, &S.hostname, 0, 0, F_RESTART},
    {"nowifi", T_BOOL, &S.noWifi, 0, 1, F_RESTART},
    {"tz", T_STR, &S.tz, 0, 0, 0},
    {"admin", T_STR, &S.adminPass, 0, 0, F_SECRET},
    {"brightness", T_INT, &S.brightness, 0, 100, 0},
    {"night_en", T_BOOL, &S.nightEn, 0, 1, 0},
    {"night_from", T_INT, &S.nightFrom, 0, 1439, 0},
    {"night_to", T_INT, &S.nightTo, 0, 1439, 0},
    {"night_brt", T_INT, &S.nightBrightness, 0, 100, 0},
    {"show_ip", T_BOOL, &S.showIp, 0, 1, 0},
    {"city", T_STR, &S.city, 0, 0, 0},
    {"lat", T_FLOAT, &S.lat, -90, 90, 0},
    {"lon", T_FLOAT, &S.lon, -180, 180, 0},
    {"wx_int", T_INT, &S.wxInterval, 5, 180, 0},
    {"theme", T_STR, &S.themeName, 0, 0, 0},
    {"c_bg", T_COLOR, &S.theme.bg, 0, 0, 0},
    {"c_card", T_COLOR, &S.theme.card, 0, 0, 0},
    {"c_text", T_COLOR, &S.theme.text, 0, 0, 0},
    {"c_muted", T_COLOR, &S.theme.muted, 0, 0, 0},
    {"c_accent", T_COLOR, &S.theme.accent, 0, 0, 0},
    {"c_cold", T_COLOR, &S.theme.cold, 0, 0, 0},
    {"c_warm", T_COLOR, &S.theme.warm, 0, 0, 0},
    {"rot", T_BOOL, &S.rotation, 0, 1, 0},
    {"s0_en", T_BOOL, &S.scrEnabled[SCR_WEATHER], 0, 1, 0},
    {"s0_sec", T_INT, &S.scrSeconds[SCR_WEATHER], 3, 3600, 0},
    {"s1_en", T_BOOL, &S.scrEnabled[SCR_TIMER], 0, 1, 0},
    {"s1_sec", T_INT, &S.scrSeconds[SCR_TIMER], 3, 3600, 0},
    {"s2_en", T_BOOL, &S.scrEnabled[SCR_STOPWATCH], 0, 1, 0},
    {"s2_sec", T_INT, &S.scrSeconds[SCR_STOPWATCH], 3, 3600, 0},
    {"s3_en", T_BOOL, &S.scrEnabled[SCR_CALENDAR], 0, 1, 0},
    {"s3_sec", T_INT, &S.scrSeconds[SCR_CALENDAR], 3, 3600, 0},
    {"s4_en", T_BOOL, &S.scrEnabled[SCR_FORECAST], 0, 1, 0},
    {"s4_sec", T_INT, &S.scrSeconds[SCR_FORECAST], 3, 3600, 0},
    {"alarm_sec", T_INT, &S.alarmSeconds, 5, 3600, 0},
    {"tm_name", T_STR, &S.tmName, 0, 0, 0},
    {"tm_mode", T_INT, &S.tmMode, 0, 2, 0},
    {"tm_dur", T_INT, &S.tmDuration, 1, 99 * 3600 + 59 * 60 + 59, 0},
    {"tm_at", T_SCHED_AT, &S.tmAt, 0, 0, 0},
    {"tm_rep", T_SCHED_REP, &S.tmAt, 0, 5, 0},
    {"sw_name", T_STR, &S.swName, 0, 0, 0},
    {"sw_mode", T_INT, &S.swMode, 0, 1, 0},
    {"sw_at", T_SCHED_AT, &S.swAt, 0, 0, 0},
    {"sw_rep", T_SCHED_REP, &S.swAt, 0, 5, 0},
    {"cal_url", T_STR, &S.calUrl, 0, 200, 0},     // dla T_STR: max = maks. długość (0 = 64)
    {"cal_token", T_STR, &S.calToken, 0, 64, 0},
    {"cal_int", T_INT, &S.calInterval, 5, 240, 0},
};

const Field* find(const String& key) {
  for (const Field& f : FIELDS)
    if (key == f.key) return &f;
  return nullptr;
}

String valueOf(const Field& f) {
  char buf[24];
  switch (f.type) {
    case T_STR: return *static_cast<String*>(f.ptr);
    case T_INT: return String(*static_cast<int*>(f.ptr));
    case T_BOOL: return *static_cast<bool*>(f.ptr) ? "1" : "0";
    case T_COLOR: snprintf(buf, sizeof buf, "#%06lX", (unsigned long)*static_cast<uint32_t*>(f.ptr)); return buf;
    case T_FLOAT: {
      const float v = *static_cast<float*>(f.ptr);
      return isnan(v) ? String() : String(v, 4);
    }
    case T_SCHED_AT: static_cast<Schedule*>(f.ptr)->format(buf, sizeof buf); return buf;
    case T_SCHED_REP: return String(static_cast<Schedule*>(f.ptr)->repeat);
  }
  return String();
}

// Zwraca true, gdy wartość się zmieniła.
bool setValue(const Field& f, String v) {
  const String before = valueOf(f);
  // Hasła zapisujemy dokładnie tak, jak wpisano (spacje na końcu też są częścią hasła).
  if (f.flags & F_SECRET) {
    while (v.endsWith("\r") || v.endsWith("\n")) v.remove(v.length() - 1);
  } else {
    v.trim();
  }
  switch (f.type) {
    case T_STR:
      v.replace("\n", " ");
      v.replace("\r", "");
      *static_cast<String*>(f.ptr) = v.substring(0, f.max ? f.max : 64);
      break;
    case T_INT: *static_cast<int*>(f.ptr) = constrain(v.toInt(), f.min, f.max); break;
    case T_BOOL: *static_cast<bool*>(f.ptr) = v == "1" || v == "on" || v == "true"; break;
    case T_COLOR:
      if (v.startsWith("#")) v.remove(0, 1);
      if (v.length() == 6) *static_cast<uint32_t*>(f.ptr) = strtoul(v.c_str(), nullptr, 16) & 0xFFFFFF;
      break;
    case T_FLOAT:
      if (v.length() == 0) *static_cast<float*>(f.ptr) = NAN;
      else *static_cast<float*>(f.ptr) = constrain(v.toFloat(), (float)f.min, (float)f.max);
      break;
    case T_SCHED_AT: static_cast<Schedule*>(f.ptr)->parse(v.c_str()); break;
    case T_SCHED_REP: static_cast<Schedule*>(f.ptr)->repeat = constrain(v.toInt(), f.min, f.max); break;
  }
  return valueOf(f) != before;
}

// Minimalny odczyt wartości z płaskiego JSON-a stocku, np. {"a":"SSID", "p":"haslo"}.
bool jsonValue(const String& json, const char* key, String& out) {
  String k = String('"') + key + '"';
  int i = json.indexOf(k);
  if (i < 0) return false;
  i = json.indexOf(':', i + k.length());
  if (i < 0) return false;
  i++;
  while (i < (int)json.length() && json[i] == ' ') i++;
  if (i >= (int)json.length()) return false;
  if (json[i] == '"') {
    out = "";
    for (int j = i + 1; j < (int)json.length(); j++) {
      char c = json[j];
      if (c == '\\' && j + 1 < (int)json.length()) { out += json[++j]; continue; }
      if (c == '"') return true;
      out += c;
    }
    return false;
  }
  int j = i;
  while (j < (int)json.length() && json[j] != ',' && json[j] != '}') j++;
  out = json.substring(i, j);
  out.trim();
  return true;
}

String readFile(const char* path) {
  File f = LittleFS.open(path, "r");
  if (!f) return String();
  String s = f.readString();
  f.close();
  return s;
}

void jsonString(String& out, const String& v) {
  out += '"';
  for (char c : v) {
    if (c == '"' || c == '\\') out += '\\';
    if ((uint8_t)c >= 0x20) out += c;
  }
  out += '"';
}

}  // namespace

void Settings::load() {
  // 1) Wartości domyślne z plików oryginalnego firmware (tylko odczyt).
  String v;
  String stock = readFile("/wifi.json");
  if (jsonValue(stock, "a", v)) ssid = v;
  if (jsonValue(stock, "p", v)) pass = v;
  stock = readFile("/brt.json");
  if (jsonValue(stock, "brt", v)) brightness = constrain(v.toInt(), 0, 100);
  stock = readFile("/city.json");
  if (jsonValue(stock, "ct", v)) city = v;
  stock = readFile("/lon.json");
  if (jsonValue(stock, "lat", v) && v.toFloat() != 0) lat = v.toFloat();
  if (jsonValue(stock, "lon", v) && v.toFloat() != 0) lon = v.toFloat();
  tmAt.hour = 17;
  tmAt.repeat = R_WORKDAYS;

  // 2) Własny plik konfiguracyjny ma pierwszeństwo.
  File f = LittleFS.open(OWN_CONFIG, "r");
  if (!f) return;
  String ownSsid;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    const int eq = line.indexOf('=');
    if (eq <= 0) continue;
    const String key = line.substring(0, eq);
    const Field* fld = find(key);
    if (!fld) continue;
    setValue(*fld, line.substring(eq + 1));
    if (key == "ssid") ownSsid = ssid;
  }
  f.close();
  ownWifi = ownSsid.length() > 0;
}

// Zapis atomowy: najpierw plik tymczasowy (sprawdzamy, czy zapisał się w całości), potem
// zamiana nazwy (LittleFS podmienia plik atomowo). Brak miejsca albo zanik zasilania w trakcie
// zapisu zostawia poprzednią, kompletną konfigurację.
static bool writeConfig(const String& content) {
  static const char TMP[] = OWN_DIR "/config.tmp";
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
  if (ok) ok = LittleFS.rename(TMP, OWN_CONFIG);
  if (!ok) LittleFS.remove(TMP);
  return ok;
}

bool Settings::save() const {
  String out;
  out.reserve(1600);
  for (const Field& fld : FIELDS) {
    if (fld.type == T_STR && fld.flags & F_RESTART && !ownWifi && (!strcmp(fld.key, "ssid") || !strcmp(fld.key, "pass")))
      continue;  // nie kopiuj danych Wi-Fi stocku do naszego pliku, dopóki użytkownik ich nie zmieni
    out += fld.key;
    out += '=';
    out += valueOf(fld);
    out += '\n';
  }
  return writeConfig(out);
}

void Settings::toJson(String& out) const {
  out.reserve(1400);
  out = "{";
  bool first = true;
  for (const Field& fld : FIELDS) {
    if (fld.flags & F_SECRET) continue;
    if (!first) out += ',';
    first = false;
    out += '"';
    out += fld.key;
    out += "\":";
    jsonString(out, valueOf(fld));
  }
  out += ",\"has_pass\":";
  out += pass.length() ? "true" : "false";
  out += ",\"has_admin\":";
  out += adminPass.length() ? "true" : "false";
  out += '}';
}

bool Settings::apply(const String& key, const String& value, bool& needRestart) {
  const Field* f = find(key);
  if (!f) return false;
  if ((f->flags & F_SECRET) && value.length() == 0) return true;  // puste hasło = bez zmian
  const bool changed = setValue(*f, value);
  if (changed && (f->flags & F_RESTART)) needRestart = true;
  if (changed && (key == "ssid" || key == "pass")) {
    ownWifi = true;
    noWifi = false;
  }
  return true;
}

bool Settings::factoryReset(bool keepWifi) {
  // Nie zapisujemy wszystkich wartości domyślnych: po restarcie load() weźmie domyślne wartości
  // z plików oryginalnego firmware (miasto, położenie, jasność), tak jak przy pierwszej instalacji.
  String out;
  if (keepWifi && ownWifi) {
    out = F("ssid=");
    out += ssid;
    out += F("\npass=");
    out += pass;
    out += '\n';
  } else if (!keepWifi) {
    out = F("nowifi=1\n");  // start w trybie punktu dostępowego do ponownej konfiguracji
  }
  return writeConfig(out);
}
