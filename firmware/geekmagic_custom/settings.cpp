#include "settings.h"
#include "config.h"
#include "files.h"
#include <LittleFS.h>
#include "lang.h"
#include "pstr.h"

Settings settings;

namespace {

enum Type : uint8_t { T_STR, T_INT, T_BOOL, T_COLOR, T_FLOAT, T_SCHED_AT, T_SCHED_REP };
enum : uint8_t { F_SECRET = 1, F_RESTART = 2 };

// Tabela pól leży we flash (PROGMEM), żeby nie zajmować RAM potrzebnego na HTTPS;
// pojedyncze pole kopiujemy do RAM funkcją fieldAt().
struct Field {
  char key[12];
  Type type;
  uint8_t flags;
  void* ptr;
  int32_t min, max;
};

// constexpr: kompilator musi wyliczyć tabelę w czasie kompilacji (zapis do flash w czasie
// działania kończyłby się wyjątkiem).
constexpr Field FIELDS[] PROGMEM = {
    {"ssid", T_STR, F_RESTART, &settings.ssid, 0, 0},
    {"pass", T_STR, F_SECRET | F_RESTART, &settings.pass, 0, 0},
    {"hostname", T_STR, F_RESTART, &settings.hostname, 0, 0},
    {"nowifi", T_BOOL, F_RESTART, &settings.noWifi, 0, 1},
    {"tz", T_STR, 0, &settings.tz, 0, 0},
    {"admin", T_STR, F_SECRET, &settings.adminPass, 0, 0},
    {"lang", T_STR, 0, &settings.lang, 0, 2},
    {"brightness", T_INT, 0, &settings.brightness, 0, 100},
    {"shift_y", T_INT, 0, &settings.shiftY, 0, 14},
    {"lcd_gamma", T_INT, 0, &settings.lcdGamma, 0, 3},
    {"night_en", T_BOOL, 0, &settings.nightEn, 0, 1},
    {"night_from", T_INT, 0, &settings.nightFrom, 0, 1439},
    {"night_to", T_INT, 0, &settings.nightTo, 0, 1439},
    {"night_brt", T_INT, 0, &settings.nightBrightness, 0, 100},
    {"night_clock", T_BOOL, 0, &settings.nightClock, 0, 1},
    {"show_ip", T_BOOL, 0, &settings.showIp, 0, 1},
    {"show_qr", T_BOOL, 0, &settings.showQr, 0, 1},
    {"city", T_STR, 0, &settings.city, 0, 0},
    {"lat", T_FLOAT, 0, &settings.lat, -90, 90},
    {"lon", T_FLOAT, 0, &settings.lon, -180, 180},
    {"wx_int", T_INT, 0, &settings.wxInterval, 5, 180},
    {"scr_style", T_INT, 0, &settings.scrStyle, 0, 1},
    {"wx_layout", T_INT, 0, &settings.wxLayout, 0, 1},
    {"wx_cycle", T_INT, 0, &settings.wxCycle, 0, 6},
    {"theme", T_STR, 0, &settings.themeName, 0, 0},
    {"c_bg", T_COLOR, 0, &settings.theme.bg, 0, 0},
    {"c_card", T_COLOR, 0, &settings.theme.card, 0, 0},
    {"c_text", T_COLOR, 0, &settings.theme.text, 0, 0},
    {"c_muted", T_COLOR, 0, &settings.theme.muted, 0, 0},
    {"c_accent", T_COLOR, 0, &settings.theme.accent, 0, 0},
    {"c_cold", T_COLOR, 0, &settings.theme.cold, 0, 0},
    {"c_warm", T_COLOR, 0, &settings.theme.warm, 0, 0},
    {"rot", T_BOOL, 0, &settings.rotation, 0, 1},
    {"scr_order", T_STR, 0, &settings.scrOrder, 0, 64},
    {"mods", T_INT, 0, &settings.mods, 0, 127},
    {"pomo_work", T_INT, 0, &settings.pomoWork, 1, 180},
    {"pomo_break", T_INT, 0, &settings.pomoBreak, 1, 60},
    {"pomo_long", T_INT, 0, &settings.pomoLong, 1, 90},
    {"pomo_every", T_INT, 0, &settings.pomoEvery, 0, 12},
    {"pomo_goal", T_INT, 0, &settings.pomoGoal, 0, 24},
    {"pomo_auto", T_BOOL, 0, &settings.pomoAuto, 0, 1},
    {"mail_en", T_BOOL, 0, &settings.mailEn, 0, 1},
    {"mail_int", T_INT, 0, &settings.mailInterval, 5, 1440},
    {"tasks_en", T_BOOL, 0, &settings.tasksEn, 0, 1},
    {"tasks_int", T_INT, 0, &settings.tasksInterval, 5, 1440},
    {"cards_en", T_BOOL, 0, &settings.cardsEn, 0, 1},
    {"cards_int", T_INT, 0, &settings.cardsInterval, 5, 1440},
    {"rain_only", T_BOOL, 0, &settings.rainOnly, 0, 1},
    {"mqtt_host", T_STR, 0, &settings.mqttHost, 0, 0},
    {"mqtt_port", T_INT, 0, &settings.mqttPort, 1, 65535},
    {"mqtt_user", T_STR, 0, &settings.mqttUser, 0, 0},
    {"mqtt_pass", T_STR, F_SECRET, &settings.mqttPass, 0, 0},
    {"fx_codes", T_STR, 0, &settings.fxCodes, 0, 23},
    {"alarm_sec", T_INT, 0, &settings.alarmSeconds, 5, 3600},
    {"tm_name", T_STR, 0, &settings.tmName, 0, 0},
    {"tm_mode", T_INT, 0, &settings.tmMode, 0, 2},
    {"tm_dur", T_INT, 0, &settings.tmDuration, 1, 99 * 3600 + 59 * 60 + 59},
    {"tm_at", T_SCHED_AT, 0, &settings.tmAt, 0, 0},
    {"tm_rep", T_SCHED_REP, 0, &settings.tmAt, 0, 5},
    {"sw_name", T_STR, 0, &settings.swName, 0, 0},
    {"sw_mode", T_INT, 0, &settings.swMode, 0, 1},
    {"sw_at", T_SCHED_AT, 0, &settings.swAt, 0, 0},
    {"sw_rep", T_SCHED_REP, 0, &settings.swAt, 0, 5},
    {"cal_url", T_STR, 0, &settings.calUrl, 0, 200},     // dla T_STR: max = maks. długość (0 = 64)
    {"cal_token", T_STR, 0, &settings.calToken, 0, 64},
    {"cal_int", T_INT, 0, &settings.calInterval, 5, 1440},
    {"cal_cycle", T_INT, 0, &settings.calCycle, 0, 6},
};

// Pola powtarzalne: "s<N>_…" dla każdego ekranu (włączony, czas w sekundach, okno czasowe od/do w minutach od północy)
// i "rm<N>_…" dla każdego przypomnienia (nazwa, termin, powtarzanie 0-6, co ile dni). Tu są pola z N = 0.
const int PER_ITEM = 4;
constexpr Field SCREEN_FIELDS[PER_ITEM] PROGMEM = {
    {"_en", T_BOOL, 0, &settings.scrEnabled[0], 0, 1},
    {"_sec", T_INT, 0, &settings.scrSeconds[0], 3, 3600},
    {"_from", T_INT, 0, &settings.scrFrom[0], 0, 1439},
    {"_to", T_INT, 0, &settings.scrTo[0], 0, 1439},
};
constexpr Field REMINDER_FIELDS[PER_ITEM] PROGMEM = {
    {"_name", T_STR, 0, &settings.rem[0].name, 0, 24},
    {"_at", T_SCHED_AT, 0, &settings.rem[0].at, 0, 0},
    {"_rep", T_SCHED_REP, 0, &settings.rem[0].at, 0, 6},
    {"_n", T_INT, 0, &settings.rem[0].at.every, 1, 365},
};

const size_t FIXED_COUNT = sizeof(FIELDS) / sizeof(FIELDS[0]);
const size_t SCREENS_END = FIXED_COUNT + SCR_COUNT * PER_ITEM;
const size_t FIELD_COUNT = SCREENS_END + REMINDER_COUNT * PER_ITEM;

Field fieldAt(size_t i) {
  Field f;
  if (i < FIXED_COUNT) {
    memcpy_P(&f, &FIELDS[i], sizeof f);
    return f;
  }
  const bool screen = i < SCREENS_END;
  i -= screen ? FIXED_COUNT : SCREENS_END;
  const int n = i / PER_ITEM;
  const Field* first = screen ? SCREEN_FIELDS : REMINDER_FIELDS;
  memcpy_P(&f, first + i % PER_ITEM, sizeof f);
  char key[16];
  snprintf_P(key, sizeof key, PSTR("%s%d%s"), screen ? "s" : "rm", n, f.key);
  memcpy(f.key, key, sizeof f.key);  // najdłuższy: "rm5_name"
  f.ptr = static_cast<uint8_t*>(f.ptr) + n * (screen ? (f.type == T_BOOL ? sizeof(bool) : sizeof(int)) : sizeof(Reminder));
  return f;
}

// Liczba z kropką lub przecinkiem dziesiętnym (zamiast String::toFloat, które dołącza strtod - ok. 5 KB).
float toFloat(const String& str) {
  const char* s = str.c_str();
  const bool neg = *s == '-';
  if (*s == '-' || *s == '+') s++;
  float v = 0, scale = 0;
  for (; *s; s++) {
    if (*s >= '0' && *s <= '9') {
      v = v * 10 + (*s - '0');
      if (scale) scale *= 10;
    } else if ((*s == '.' || *s == ',') && !scale) {
      scale = 1;
    } else {
      break;
    }
  }
  if (scale > 1) v /= scale;
  return neg ? -v : v;
}

bool find(const String& key, Field& out) {
  const char* k = key.c_str();
  const bool screen = k[0] == 's' && isdigit((uint8_t)k[1]), reminder = k[0] == 'r' && k[1] == 'm';
  size_t i = 0, end = FIXED_COUNT;
  if (screen || reminder) {  // tylko pola tego ekranu albo przypomnienia
    const int n = atoi(k + (screen ? 1 : 2));
    if (n >= (screen ? SCR_COUNT : REMINDER_COUNT)) return false;
    i = (screen ? FIXED_COUNT : SCREENS_END) + n * PER_ITEM;
    end = i + PER_ITEM;
  }
  for (; i < end; i++) {
    if (i < FIXED_COUNT && strcmp_P(k, FIELDS[i].key)) continue;
    out = fieldAt(i);
    if (!strcmp(k, out.key)) return true;
  }
  return false;
}

String valueOf(const Field& f) {
  char buf[24];
  switch (f.type) {
    case T_STR: return *static_cast<String*>(f.ptr);
    case T_INT: return String(*static_cast<int*>(f.ptr));
    case T_BOOL: return *static_cast<bool*>(f.ptr) ? "1" : "0";
    case T_COLOR: snprintf_P(buf, sizeof buf, PSTR("#%06lX"), (unsigned long)*static_cast<uint32_t*>(f.ptr)); return buf;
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
      else *static_cast<float*>(f.ptr) = constrain(toFloat(v), (float)f.min, (float)f.max);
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
  String stock = Files::read("/wifi.json");
  if (jsonValue(stock, "a", v)) ssid = v;
  if (jsonValue(stock, "p", v)) pass = v;
  stock = Files::read("/brt.json");
  if (jsonValue(stock, "brt", v)) brightness = constrain(v.toInt(), 0, 100);
  stock = Files::read("/city.json");
  if (jsonValue(stock, "ct", v)) city = v;
  stock = Files::read("/lon.json");
  if (jsonValue(stock, "lat", v) && toFloat(v) != 0) lat = toFloat(v);
  if (jsonValue(stock, "lon", v) && toFloat(v) != 0) lon = toFloat(v);
  tmAt.hour = 17;
  tmAt.repeat = R_WORKDAYS;

  // 2) Własny plik konfiguracyjny ma pierwszeństwo.
  File f = LittleFS.open(OWN_CONFIG, "r");
  fresh = !f;
  Lang::pl = false;
  if (!f) return;
  String ownSsid;
  bool full = false, hasMods = false;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    const int eq = line.indexOf('=');
    if (eq <= 0) continue;
    const String key = line.substring(0, eq);
    Field fld;
    if (!find(key, fld)) continue;
    setValue(fld, line.substring(eq + 1));
    if (key == "ssid") ownSsid = ssid;
    if (key == "theme") full = true;
    if (key == "mods") hasMods = true;
  }
  f.close();
  // Aktualizacja z wersji bez Modułów: to, czego użytkownik używał, zostaje włączone.
  if (full && !hasMods) {
    mods = MOD_NOTIFY;
    if (calUrl.length()) mods |= MOD_CALENDAR;
    if (LittleFS.exists(F(OWN_DIR "/pomo.txt"))) mods |= MOD_POMODORO;
    for (const Reminder& r : rem)
      if (r.name.length()) mods |= MOD_REMINDERS;
    if (scrEnabled[SCR_FX] && fxCodes.length()) mods |= MOD_FX;
    if (scrEnabled[SCR_DAY]) mods |= MOD_DAY;
    if (scrEnabled[SCR_NET]) mods |= MOD_NET;
  }
  ownWifi = ownSsid.length() > 0;
  Lang::pl = lang == "pl";
}

bool Settings::save() const {
  String out;
  out.reserve(3700);
  for (size_t i = 0; i < FIELD_COUNT; i++) {
    const Field fld = fieldAt(i);
    if (fld.type == T_STR && fld.flags & F_RESTART && !ownWifi && (!strcmp(fld.key, "ssid") || !strcmp(fld.key, "pass")))
      continue;  // nie kopiuj danych Wi-Fi stocku do naszego pliku, dopóki użytkownik ich nie zmieni
    out += fld.key;
    out += '=';
    out += valueOf(fld);
    out += '\n';
  }
  if (!Files::write(OWN_CONFIG, out)) return false;
  fresh = false;
  return true;
}

void Settings::toJson(String& out) const {
  out.reserve(4600);
  out = "{";
  bool first = true;
  for (size_t i = 0; i < FIELD_COUNT; i++) {
    const Field fld = fieldAt(i);
    if (fld.flags & F_SECRET) continue;
    if (!first) out += ',';
    first = false;
    out += '"';
    out += fld.key;
    out += F("\":");
    jsonString(out, valueOf(fld));
  }
  out += F(",\"has_pass\":");
  out += pass.length() ? "true" : "false";
  out += F(",\"fresh\":");
  out += fresh ? "true" : "false";
  out += F(",\"has_mqtt\":");
  out += mqttPass.length() ? "true" : "false";
  out += F(",\"has_admin\":");
  out += adminPass.length() ? "true" : "false";
  out += '}';
}

bool Settings::apply(const String& key, const String& value, bool& needRestart) {
  Field f;
  if (!find(key, f)) return false;
  if ((f.flags & F_SECRET) && value.length() == 0) return true;  // puste hasło = bez zmian
  const bool changed = setValue(f, value);
  if (changed && (f.flags & F_RESTART)) needRestart = true;
  if (changed && (key == "ssid" || key == "pass")) {
    ownWifi = true;
    noWifi = false;
  }
  if (key == "lang") Lang::pl = lang == "pl";
  return true;
}

void Settings::screenOrder(int8_t out[SCR_COUNT]) const {
  bool used[SCR_COUNT] = {};
  int n = 0;
  const char* p = scrOrder.c_str();
  while (*p) {  // liczby rozdzielone przecinkami
    if (*p < '0' || *p > '9') {
      p++;
      continue;
    }
    const int id = (int)strtol(p, const_cast<char**>(&p), 10);
    if (id < SCR_COUNT && !used[id] && n < SCR_COUNT) {
      used[id] = true;
      out[n++] = id;
    }
  }
  for (int id = 0; id < SCR_COUNT; id++)
    if (!used[id]) out[n++] = id;
}

// Pomodoro uruchomione z aplikacji albo Home Assistant pokazuje się zawsze.
bool Settings::installed(int id) const {
  static const uint8_t NEEDS[SCR_MOD0] PROGMEM = {0, 0, 0, MOD_CALENDAR, 0, MOD_CALENDAR, 0, 0, 0, MOD_FX, 0, MOD_REMINDERS, MOD_DAY, MOD_NET, 0, 0};
  const int need = id < SCR_MOD0 ? pgm_read_byte(&NEEDS[id]) : 0;
  return !need || (mods & need);
}

bool Settings::scrInWindow(int id, int m) const {
  const int a = scrFrom[id], b = scrTo[id];
  if (a == b) return true;
  return a < b ? (m >= a && m < b) : (m >= a || m < b);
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
  if (!Files::write(OWN_CONFIG, out)) return false;
  fresh = false;
  return true;
}
