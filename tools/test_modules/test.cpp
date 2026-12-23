// Moduły ze Store: wyrażenia przepisów, oś czasu gotowych danych, błędy, ukrywanie, karty Google.
#include <string>
#include "expr.h"
#include "fx.h"
#include "lang.h"
#include "modules.h"
#include "settings.h"
#include "world.h"

namespace {
int checks = 0, failures = 0;
void check(bool ok, const std::string& what) {
  checks++;
  if (!ok) failures++, printf("ŹLE %s\n", what.c_str());
}

// --- wyrażenia ---
JsonDocument data, params;
void ex(const char* s, float want) {
  Expr x;
  x.d = data.as<JsonVariantConst>(), x.p = params.as<JsonVariantConst>(), x.h = 14, x.wd = 3, x.lat = 52.2f, x.lon = 21;
  x.let[0] = 5;
  const float got = x.number(s);
  check(!x.bad && fabsf(got - want) < 0.001f, std::string(s) + " = " + std::to_string(got) + (x.bad ? " (błąd)" : ""));
}
void bad(const char* s) {
  Expr x;
  x.number(s);
  check(x.bad, std::string("powinien być błąd: ") + s);
}
void tx(const char* s, const char* want) {
  Expr x;
  x.d = data.as<JsonVariantConst>(), x.p = params.as<JsonVariantConst>(), x.h = 14;
  const String got = x.text(s);
  check(!x.bad && got == want, std::string(s) + " -> " + got);
}
void expressions() {
  deserializeJson(data, R"({"t":[3,-1.5,null,8,8,2],"out":true,"w":"12.5","n":"kuchnia","switch:0":{"p":7},"l":[{"id":"a","v":1},{"id":"b","v":2}],"z":0})");
  deserializeJson(params, R"({"max":10,"name":"Czajnik"})");
  ex("2+3*4", 14), ex("(2+3)*4", 20), ex("10-4-3", 3), ex("7%4", 3), ex("-2*-3", 6), ex("5/0", 0), ex("1.25*4", 5), ex("-A+1", -4);
  ex("1<2 && 3>=3", 1), ex("0||2==2", 1), ex("!0", 1), ex("!(1==1)", 0), ex("1 ? 2 : 3", 2), ex("0?1:0?2:3", 3), ex("h>=9 ? h : 0", 14), ex("1<2==1", 1);
  ex("d.t[0]", 3), ex("d.t[1]*2", -3), ex("d['switch:0'].p", 7), ex("d.w", 12.5), ex("d.out", 1), ex("p.max", 10), ex("d.l[1].v", 2), ex("d.brak.pole", 0);
  ex("d.n=='kuchnia'", 1), ex("d.n!='kuchnia'", 0), ex("d.l[first(0,len(d.l),d.l[i].id=='b')].v", 2), ex("len(d.t)", 6), ex("len('abc')", 3), ex("has(d.z)", 1), ex("has(d.x)", 0), ex("has(d.t[2])", 0);
  ex("min(3,5)", 3), ex("max(3,5)", 5), ex("min(0,6,d.t[i])", -1.5), ex("max(0,6,d.t[i])", 8), ex("imax(0,6,d.t[i])", 3), ex("imin(0,6,d.t[i])", 1), ex("sum(0,6,d.t[i])", 19.5), ex("avg(0,6,d.t[i])", 3.9f);
  ex("cnt(0,6,d.t[i]>=3)", 3), ex("first(0,6,d.t[i]>5)", 3), ex("first(0,6,d.t[i]>50)", -1), ex("run(0,6,d.t[i]>5)", 3), ex("runlen(0,6,d.t[i]>5)", 2), ex("run(0,6,0)", -1), ex("max(2,2,d.t[i])", 0), ex("cnt(3,1,1)+1", 1);
  ex("sum(0,3,sum(0,i,1))", 3), ex("round(2.5)", 3), ex("floor(-1.5)", -2), ex("abs(-4)", 4), ex("i", 0), ex("round(lat)", 52), ex("wd", 3);
  bad(""), bad("2+"), bad("(1"), bad("foo"), bad("foo(1)"), bad("min(1)"), bad("1 2"), bad("'abc"), bad("1?2"), bad("d."), bad("sum(0,100,sum(0,100,1))"), bad("((((((((((((1))))))))))))"), bad("min(0,3,1,2)");
  tx("bez zmian", "bez zmian"), tx("{d.t[1]|1} °C", "-1,5 °C"), tx("{p.name}: {d.out?'włączony':'wyłączony'}", "Czajnik: włączony"), tx("{d.x} W", "– W"), tx("{h}:00", "14:00"), tx("{1/3|2}", "0,33"), tx("a{1}b{2}", "a1b2"), tx("", "");
  Expr x;
  x.text("{1");
  check(x.bad, "brak }");
}

// --- moduły ---
JsonDocument state;
JsonVariantConst at(int i) {
  String j;
  Modules::toJson(j);
  check(!deserializeJson(state, j), "toJson: " + j);
  return state[i];
}
void step(int seconds) {
  for (int i = 0; i < seconds; i++) world.now++, world.ms += 1000, Modules::loop();
}
const char* put(int i, const std::string& def) { return Modules::save(i, String(def)); }

void feed() {
  const long long T = world.now;
  const char* URL = "https://raw.githubusercontent.com/x/prad.json";
  const std::string def = std::string(R"({"id":"prad","name":{"pl":"Prąd","en":"Power"},"every":60,"url":")") + URL + "\"}";
  world.net[URL] = "{\"v\":1,\"until\":" + std::to_string(T + 7200) + R"(,"card":{"title":{"pl":"Prąd teraz","en":"Power now"},"unit":"gr/kWh","chart":[3,1,2]},"at":[[)" + std::to_string(T - 100) +
                   R"(,{"value":41,"mark":2}],[)" + std::to_string(T - 50) + R"(,{"value":42}],[)" + std::to_string(T - 10) + R"(,{"mark":0}],[)" + std::to_string(T + 600) + R"(,{"value":7.5,"mark":1}],[)" + std::to_string(T + 1200) + ",null]]}";
  check(!put(0, def), "zapis");
  check(!Modules::visible(0) && at(0)["title"] == "Prąd" && !at(0)["def"]["url"].isNull(), "przed pobraniem");
  step(2);
  check(Modules::visible(0) && !strcmp(Modules::card(0)->value, "42") && !strcmp(Modules::card(0)->title, "Prąd teraz") && Modules::card(0)->n == 3 && Modules::card(0)->mark == 0, "pierwszy krok");
  const uint32_t v = Modules::changes();
  const int f = world.fetched;
  step(500);
  check(world.fetched == f && Modules::changes() == v, "bez zmian do następnego kroku");
  step(150);
  check(world.fetched == f + 1 && !strcmp(Modules::card(0)->value, "7,5") && Modules::card(0)->mark == 1, "drugi krok");
  step(600);
  check(!Modules::visible(0) && at(0)["on"] == 0 && !(at(0)["error"] | "?")[0], "krok null ukrywa kartę bez błędu");
  // Sieć znika: karta widoczna do końca ważności, potem opis błędu.
  world.net[URL] = "{\"until\":" + std::to_string(world.now + 1000) + R"(,"card":{"title":"A","value":1}})";
  Modules::refreshNow(0);
  step(2);
  check(Modules::visible(0), "bez osi czasu");
  world.net.clear();
  Modules::refreshNow(0);
  step(2);
  check(Modules::visible(0) && !strcmp(at(0)["error"] | "", "HTTP 404") && at(0)["in"].as<int>() <= 300, "błąd nie zasłania ważnej karty");
  step(1100);
  check(!Modules::visible(0) && !strcmp(Modules::card(0)->text, "HTTP 404"), "stara karta znika");
  world.net[URL] = R"({"until":5,"card":{"title":"A"}})";
  Modules::refreshNow(0);
  step(2);
  check(!Modules::visible(0) && (at(0)["error"] | "")[0], "przeterminowany plik");
  world.net[URL] = "<html>";
  Modules::refreshNow(0);
  step(2);
  check(!strncmp(at(0)["error"] | "", "JSON", 4), "nie JSON");
}

void recipes() {
  world.net["http://192.168.1.40/rpc"] = R"({"apower":1842.3,"output":true,"h":[1,2,3,4,30]})";
  check(!put(1, R"J({"id":"shelly","name":"Gniazdko","every":1,"url":"http://192.168.1.40/rpc/Switch.GetStatus?id=0","p":{"name":"Czajnik"},"let":["max(0,5,d.h[i])","A*2"],
    "card":{"title":"{p.name}","value":"=d.apower","unit":"W","text":{"pl":"{d.output?'włączony':'wyłączony'}, {B}","en":"on"},"chart":"=list(0,5,d.h[i])","mark":"=1+1","warn":20}})J"), "zapis przepisu");
  step(2);
  const CardData& c = *Modules::card(1);
  check(Modules::visible(1) && !strcmp(c.title, "Czajnik") && !strcmp(c.value, "1842,3") && !strcmp(c.unit, "W") && !strcmp(c.text, "włączony, 60") && c.n == 5 && c.bar[4] == 255 && c.mark == 2 && c.warm == 16, "karta z przepisu");
  const uint32_t v = Modules::changes();
  step(130);
  check(Modules::changes() == v, "ta sama treść nie odświeża ekranu");
  check(!put(1, R"({"id":"shelly","url":"http://192.168.1.40/rpc","if":"d.apower<10","card":{"title":"x"}})"), "warunek");
  step(2);
  check(!Modules::visible(1) && !(at(1)["error"] | "?")[0], "if ukrywa");
  check(!put(1, R"({"id":"shelly","url":"http://192.168.1.40/rpc","card":{"title":"{d.apower"}})"), "błąd w przepisie");
  step(2);
  check(!Modules::visible(1) && (at(1)["error"] | "")[0], "zły przepis zgłasza błąd");
  check(!put(1, R"({"id":"zegar","card":{"title":"Godzina","value":"{h}:00"}})"), "bez adresu");
  step(2);
  check(Modules::visible(1) && strstr(Modules::card(1)->value, ":00"), "przepis bez pobierania");
  // Położenie: ok. 1 km i tylko gdy jest ustawione.
  settings.lat = settings.lon = NAN;
  world.net["http://api.open-meteo.com"] = "{}";
  check(!put(2, R"({"id":"om","url":"http://api.open-meteo.com/?a=$lat&b=$lon&d=$day","card":{"title":"x"}})"), "położenie");
  const int f = world.fetched;
  step(3);
  check(world.fetched == f && (at(2)["error"] | "")[0], "bez miejsca nie pobiera");
  settings.lat = 52.2297f, settings.lon = 21.0122f;
  step(70);
  check(world.lastUrl == "http://api.open-meteo.com/?a=52.23&b=21.01&d=2026-12-23", world.lastUrl);
}

void google() {
  const int r = world.googleRefresh;
  check(!put(3, R"({"id":"paczki","name":"Paczki","every":15,"g":"paczki"})") && !put(4, R"({"id":"waga","name":"Waga","every":60,"g":"waga~%7B%7D"})"), "karty Google");
  check(world.googleRefresh == r + 2 && Modules::googleMinutes() == 15, "odświeżenie skryptu");
  String q;
  Modules::googleQuery(q);
  check(q == "&st=paczki&st=waga~%7B%7D&pl=1&at=52.23,21.01", q);
  JsonDocument d;
  deserializeJson(d, R"([{"id":"paczki","title":"Paczki","value":2},{"id":"waga","hide":1}])");
  Modules::fromGoogle(d.as<JsonVariantConst>(), nullptr);
  check(Modules::visible(3) && !strcmp(Modules::card(3)->value, "2") && !Modules::visible(4), "odpowiedź skryptu");
  deserializeJson(d, R"([{"id":"waga","error":"nie ma arkusza"}])");
  Modules::fromGoogle(d.as<JsonVariantConst>(), nullptr);
  check(Modules::visible(3) && strstr(at(3)["error"] | "", "skrypt") && !strcmp(Modules::card(4)->text, "nie ma arkusza"), "stary skrypt i błąd karty");
  Modules::fromGoogle(JsonVariantConst(), "HTTP 500");
  check(!strcmp(at(3)["error"] | "", "HTTP 500"), "błąd połączenia");
  check(!put(3, "") && !put(4, "") && !Modules::googleMinutes(), "usunięcie");
}

void files() {
  check(put(0, "{") && put(0, "[1]") && put(8, "{\"id\":\"a\"}") && put(-1, "") && put(0, "{\"id\":\"" + std::string(2100, 'a') + "\"}"), "złe definicje");
  check(Modules::card(0) && at(0)["def"]["id"] == "prad", "zła definicja nie zmienia modułu");
  world.crashes = 1;
  world.ms = 100000;
  Modules::begin();
  const int f = world.fetched;
  step(300);
  check(at(1)["def"]["id"] == "zegar" && world.fetched == f, "po awarii połączenia: przerwa");
  step(400);
  check(world.fetched > f, "po przerwie pobiera znowu");
  check(!put(0, "") && !Modules::card(0) && at(0).isNull(), "usunięcie zwalnia miejsce");
}

// --- kursy NBP (przez api.frankfurter.dev) ---
String day(long long t) {
  const time_t x = t;
  char b[16];
  strftime(b, sizeof b, "%Y-%m-%d", localtime(&x));
  return b;
}
// Notowania w dni robocze od 60 dni wstecz do podanego dnia: 4.00, 4.01, ... razy mnożnik.
std::string quotes(long long last, float k = 1) {
  std::string s = "[";
  int n = 0;
  for (long long t = last - 60 * 86400LL; t <= last; t += 86400) {
    const time_t x = t;
    const int wd = localtime(&x)->tm_wday;
    if (wd == 0 || wd == 6) continue;
    s += (n ? "," : "") + std::string("{\"date\":\"") + day(t).c_str() + "\",\"base\":\"X\",\"quote\":\"PLN\",\"rate\":" + std::to_string((4 + n * 0.01f) * k) + "}";
    n++;
  }
  return s + "]";
}
int cycle() {
  const int f = world.fetched;
  for (int i = 0; i < 8; i++) Fx::loop();
  return world.fetched - f;
}
void rates() {
  const std::string api = "https://api.frankfurter.dev/v2/rates?base=";
  const long long wed = 1798009200, tue = wed - 86400;  // środa 23.12.2026, 8:00
  world.net.clear();
  settings.mods |= 8;
  settings.fxCodes = "EUR,gold";
  world.now = 1000;
  check(cycle() == 0, "kursy: bez zegara nic nie pobiera");
  world.now = wed;
  world.net[api + "EUR"] = quotes(tue), world.net[api + "XAU"] = quotes(tue, 100);
  check(cycle() == 2, "kursy: po starcie");
  const FxData& d = Fx::data();
  const std::string morning = world.lastUrl;
  check(morning == api + "XAU&quotes=PLN&providers=NBP&from=2026-11-03", "kursy: adres " + morning);
  check(d.valid && d.count == 2 && d.it[0].n == 30 && day(tue) == d.it[0].date, "kursy: 30 notowań do wczoraj");
  check(fabsf(d.it[0].rate - d.it[0].prev - 0.01f) < 1e-4f && fabsf(d.it[0].hi - d.it[0].lo - 0.29f) < 1e-4f && d.it[0].hi == d.it[0].rate &&
            d.it[0].hist[0] == 0 && d.it[0].hist[29] == 255, "kursy: ostatnie 30, a nie pierwsze");
  check(!strcmp(d.it[1].code, "GOLD") && fabsf(d.it[1].rate - d.it[0].rate * 100 / 31.1034768f) < 1e-3f, "kursy: złoto za gram");
  check(cycle() == 0, "kursy: rano tylko raz");
  world.now = wed + 4 * 3600 + 19 * 60;
  check(cycle() == 0, "kursy: 12:19 jeszcze nie");
  world.now += 60;
  check(cycle() == 2 && world.lastUrl != morning, "kursy: 12:20, inny adres niż rano");
  const std::string noon = world.lastUrl;
  world.now += 1800;
  check(cycle() == 0, "kursy: 12:50 bez powtórki");
  world.net[api + "EUR"] = quotes(wed);
  world.now += 1800;
  check(cycle() == 2 && world.lastUrl != noon && day(wed) == d.it[0].date, "kursy: 13:20 jest dzisiejszy, złoto jeszcze stare");
  world.net[api + "XAU"] = quotes(wed, 100);
  world.now += 3600;
  check(cycle() == 2 && day(wed) == d.it[1].date, "kursy: 14:20 komplet");
  world.now += 3600;
  check(cycle() == 0, "kursy: komplet, więc bez dalszych pobrań");
  world.now = wed + 3 * 86400LL + 6 * 3600;
  check(cycle() == 0, "kursy: w sobotę nie pobiera");
  world.now = wed + 86400LL + 15 * 3600;
  check(cycle() == 2 && cycle() == 0, "kursy: dzień bez notowań, wieczorem najwyżej raz na porę");
  settings.fxCodes = "ABC";
  world.status = "HTTP 422";
  check(cycle() == 1 && !d.valid && !strcmp(d.error, "ABC: HTTP 422 (nieznany kod?)"), std::string("kursy: nieznany kod: ") + d.error);
  world.ms += 299000;
  check(cycle() == 0, "kursy: po błędzie przerwa 5 minut");
  world.ms += 2000;
  check(cycle() == 1, "kursy: po 5 minutach jeszcze raz");
  settings.mods = 0;
  settings.fxCodes = "USD";
  check(cycle() == 0, "kursy: odinstalowany moduł nic nie pobiera");
  String j;
  Fx::toJson(j);
  JsonDocument t;
  check(!deserializeJson(t, j), "kursy: odpowiedź dla panelu to poprawny JSON");
}
}  // namespace

int main() {
  setenv("TZ", "Europe/Warsaw", 1);
  tzset();
  Lang::pl = true;
  world.now = 1798027200;  // 23.12.2026 13:00
  world.ms = 20000;
  settings.lat = 52.23f, settings.lon = 21.01f;
  expressions();
  feed();
  recipes();
  google();
  files();
  rates();
  printf("moduły: %d sprawdzeń, błędów: %d\n", checks, failures);
  return failures ? 1 : 0;
}
