#include "settings.h"
#include "config.h"
#include <LittleFS.h>

Settings settings;

// Minimalny odczyt wartości tekstowej/liczbowej z płaskiego JSON-a stocku, np. {"a":"SSID", "p":"haslo"}.
static bool jsonValue(const String& json, const char* key, String& out) {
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

static String readFile(const char* path) {
  File f = LittleFS.open(path, "r");
  if (!f) return String();
  String s = f.readString();
  f.close();
  return s;
}

void Settings::load() {
  // 1) Wartości domyślne z plików stocku (tylko odczyt) - dzięki temu po wgraniu
  //    urządzenie od razu łączy się z tą samą siecią WiFi.
  String v;
  String stockWifi = readFile("/wifi.json");
  if (jsonValue(stockWifi, "a", v)) ssid = v;
  if (jsonValue(stockWifi, "p", v)) pass = v;
  String stockBrt = readFile("/brt.json");
  if (jsonValue(stockBrt, "brt", v)) brightness = constrain(v.toInt(), 0, 100);

  // 2) Własny plik konfiguracyjny ma pierwszeństwo.
  File f = LittleFS.open(OWN_CONFIG, "r");
  if (!f) return;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    int eq = line.indexOf('=');
    if (eq <= 0) continue;
    String k = line.substring(0, eq);
    String val = line.substring(eq + 1);
    if (k == "ssid" && val.length()) { ssid = val; ownWifi = true; }
    else if (k == "pass" && ownWifi) pass = val;
    else if (k == "hostname" && val.length()) hostname = val;
    else if (k == "tz") tz = val;
    else if (k == "admin") adminPass = val;
    else if (k == "brightness") brightness = constrain(val.toInt(), 0, 100);
  }
  f.close();
}

bool Settings::save() const {
  File f = LittleFS.open(OWN_CONFIG, "w");
  if (!f) return false;
  f.printf("ssid=%s\npass=%s\nhostname=%s\ntz=%s\nadmin=%s\nbrightness=%d\n", ssid.c_str(), pass.c_str(),
           hostname.c_str(), tz.c_str(), adminPass.c_str(), brightness);
  f.close();
  return true;
}
