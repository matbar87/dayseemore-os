// Ustawienia: te same klucze w pliku co dotąd, zapis i odczyt bez strat, aktualizacja ze starszych wersji.
#include <LittleFS.h>
#include <set>
#include "config.h"
#include "files.h"
#include "lang.h"
#include "settings.h"

uint32_t millis() { return 0; }

namespace {
int checks = 0, failures = 0;
void check(bool ok, const std::string& what) {
  checks++;
  if (!ok) failures++, printf("ŹLE %s\n", what.c_str());
}
void load(const char* config) {
  settings = Settings();
  LittleFS.files.clear();
  if (config) LittleFS.files[OWN_CONFIG] = config;
  settings.load();
}
bool set(const char* key, const char* value) {
  bool restart = false;
  return settings.apply(key, value, restart);
}
}  // namespace

int main() {
  load(nullptr);
  check(settings.fresh && !settings.mods && settings.brightness == 80, "pierwsze uruchomienie");
  check(settings.save(), "zapis");
  const std::string saved = LittleFS.files[OWN_CONFIG];
  std::set<std::string> keys;
  for (size_t i = 0, e; i < saved.size(); i = e + 1) {
    e = saved.find('\n', i);
    check(keys.insert(saved.substr(i, saved.find('=', i) - i)).second, "powtórzony klucz " + saved.substr(i, e - i));
  }
  // Klucze z poprzednich wersji zostają: czytają je kopie ustawień i aplikacja.
  for (int n = 0; n < SCR_COUNT; n++)
    for (const char* k : {"_en", "_sec", "_from", "_to"}) check(keys.count("s" + std::to_string(n) + k), "brak klucza ekranu " + std::to_string(n) + k);
  for (int n = 0; n < REMINDER_COUNT; n++)
    for (const char* k : {"_name", "_at", "_rep", "_n"}) check(keys.count("rm" + std::to_string(n) + k), "brak klucza przypomnienia " + std::to_string(n) + k);
  for (const char* k : {"hostname", "lang", "brightness", "shift_y", "lat", "wx_int", "scr_style", "theme", "c_bg", "rot", "show_qr", "scr_order", "mods", "pomo_work", "mail_en",
                        "tasks_en", "cards_en", "mqtt_host", "fx_codes", "tm_mode", "sw_at", "cal_url", "cal_cycle"})
    check(keys.count(k), std::string("brak klucza ") + k);
  check(!keys.count("ssid"), "dane Wi-Fi z oryginału nie trafiają do pliku");

  // Każde pole trafia tam, gdzie trzeba.
  check(set("s3_en", "0") && !settings.scrEnabled[3] && settings.scrEnabled[2] && settings.scrEnabled[4], "s3_en");
  check(set("s23_sec", "45") && settings.scrSeconds[23] == 45 && settings.scrSeconds[22] == 6, "s23_sec");
  check(set("s10_from", "60") && set("s10_to", "2000") && settings.scrFrom[10] == 60 && settings.scrTo[10] == 1439, "s10_from i zakres s10_to");
  check(set("rm5_name", "Leki") && settings.rem[5].name == "Leki" && settings.rem[4].name.empty(), "rm5_name");
  check(set("rm2_at", "2026-12-24T08:30") && set("rm2_rep", "6") && set("rm2_n", "14") && settings.rem[2].at.hour == 8 && settings.rem[2].at.repeat == 6 && settings.rem[2].at.every == 14, "termin przypomnienia");
  check(set("sw_name", "Bieg") && set("show_ip", "0") && set("scr_style", "1") && !settings.showIp && settings.swName == "Bieg", "pola zaczynające się na s");
  for (const char* k : {"s24_en", "s1_foo", "s_en", "rm6_name", "rm_at", "s1", "", "xyz", "s-1_en"}) check(!set(k, "1"), std::string("nieznany klucz ") + k);
  check(settings.save(), "drugi zapis");
  const std::string second = LittleFS.files[OWN_CONFIG];
  load(second.c_str());
  check(!settings.fresh && settings.scrSeconds[23] == 45 && settings.rem[2].at.every == 14 && !settings.scrEnabled[3], "odczyt");
  settings.save();
  check(LittleFS.files[OWN_CONFIG] == second, "zapis i odczyt bez strat");

  // Brak miejsca: zostaje poprzedni plik.
  LittleFS.room = 100;
  check(!settings.save() && LittleFS.files[OWN_CONFIG] == second && LittleFS.files.size() == 1, "brak miejsca");
  LittleFS.room = 1 << 20;

  // Kolejność: pełna, bez powtórzeń, z brakującymi na końcu.
  settings.scrOrder = "5,23,5,99,0";
  int8_t order[SCR_COUNT];
  settings.screenOrder(order);
  check(order[0] == 5 && order[1] == 23 && order[2] == 0 && order[3] == 1 && order[SCR_COUNT - 1] == 22, "kolejność");
  std::string all;
  for (int i = SCR_COUNT; i--;) all += (all.empty() ? "" : ",") + std::to_string(i);
  check(set("scr_order", all.c_str()) && settings.scrOrder == all, "pełna kolejność mieści się w ustawieniu");

  // Aktualizacja z wersji bez Modułów: używane funkcje zostają włączone.
  load("theme=Bursztyn\nfx_codes=EUR\ncal_url=https://script.google.com/x\ns13_en=0\nrm0_name=Leki\n");
  check(settings.mods == (MOD_NOTIFY | MOD_CALENDAR | MOD_REMINDERS | MOD_FX | MOD_DAY), "aktualizacja: " + std::to_string(settings.mods));
  check(settings.installed(SCR_CALENDAR) && settings.installed(SCR_NEXT) && settings.installed(SCR_FX) && !settings.installed(SCR_NET) && settings.installed(SCR_POMO) && settings.installed(SCR_WEATHER) &&
            settings.installed(SCR_MAIL) && settings.installed(SCR_MOD0 + 7), "zainstalowane ekrany");
  load("theme=Bursztyn\nmods=0\ns12_en=1\n");
  check(!settings.mods, "odinstalowane zostaje odinstalowane");
  load("ssid=dom\npass=x\n");
  check(!settings.mods && settings.ownWifi, "po resecie fabrycznym: krótkie menu");
  printf("ustawienia: %d sprawdzeń, błędów: %d\n", checks, failures);
  return failures ? 1 : 0;
}
