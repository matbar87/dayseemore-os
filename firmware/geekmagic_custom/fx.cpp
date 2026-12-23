#include "fx.h"
#include <ESP8266WiFi.h>
#include "http_json.h"
#include "lang.h"
#include "settings.h"
#include "pstr.h"

namespace {

FxData fx;
bool changed = true;
bool force = true;
int pending = -1;            // indeks pobieranej pozycji (-1 = nic w toku)
bool cycleErr = false;
uint32_t lastCycleMs = 0;
int lastSlot = -1;           // ostatnia pora pobierania: dzień roku * 8 + hourSlot()
String parsedFrom;           // fx_codes, z którego powstała lista kodów
char codes[FxData::MAX][5];
int codeCount = 0;

// "eur, usd;gold" -> EUR, USD, GOLD (tylko litery: kod trafia do adresu URL).
void parseCodes() {
  parsedFrom = settings.fxCodes;
  codeCount = 0;
  char cur[6];
  int n = 0;
  const String& s = settings.fxCodes;
  for (size_t i = 0; i <= s.length(); i++) {
    const char ch = i < s.length() ? s[i] : ',';
    if (isalpha((unsigned char)ch)) {
      if (n < 5) cur[n] = toupper((unsigned char)ch);
      n++;
    } else {
      if ((n == 3 || n == 4) && codeCount < FxData::MAX) {
        cur[n] = 0;
        if (n == 3 || !strcmp_P(cur, PSTR("GOLD"))) strcpy(codes[codeCount++], cur);
      }
      n = 0;
    }
  }
}

// Pora pobierania: -1 przed 12:20, potem 0..6 co godzinę (12:20 ... 18:20).
int hourSlot(const struct tm& t) { return constrain((t.tm_hour * 60 + t.tm_min - 680) / 60 - 1, -1, 6); }

// api.nbp.pl wymaga szyfrowania (ECDHE), którego to urządzenie nie ma, dlatego te same kursy podaje Frankfurter.
// Jego odpowiedzi są buforowane do północy UTC, więc każda pora pobierania pyta o inny dzień początkowy.
bool fetchOne(const char* code, FxItem& it, String& err) {
  const bool gold = !strcmp_P(code, PSTR("GOLD"));
  const time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  const time_t from = now - (51 + hourSlot(t)) * 86400L;  // przynajmniej 30 dni roboczych, także w okresie świąt
  localtime_r(&from, &t);
  char url[112];
  snprintf_P(url, sizeof url, PSTR("https://api.frankfurter.dev/v2/rates?base=%s&quotes=PLN&providers=NBP&from=%d-%02d-%02d"),
             gold ? "XAU" : code, t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
  JsonDocument filter, doc;
  filter[0]["date"] = true;
  filter[0]["rate"] = true;
  const String e = httpsJson(url, nullptr, doc, nullptr, nullptr, filter);  // publiczne dane, bez sprawdzania serwera
  if (e.length()) {
    err = code;
    err += F(": ");
    err += e;
    if (e.endsWith(F(" 422"))) err += Lang::pl ? F(" (nieznany kod?)") : F(" (unknown code?)");
    return false;
  }
  float v[FxItem::HIST];
  int n = 0;
  const char* date = "";
  for (JsonObject o : doc.as<JsonArray>()) {
    float x = o["rate"] | 0.0f;
    if (x <= 0) continue;
    if (gold) x /= 31.1034768f;  // uncja -> gram, jak w cenniku NBP
    if (n == FxItem::HIST) memmove(v, v + 1, --n * sizeof v[0]);
    v[n++] = x;
    date = o["date"] | "";
  }
  if (!n) {
    err = code;
    err += Lang::pl ? F(": brak notowań") : F(": no quotes");
    return false;
  }
  strcpy(it.code, code);
  snprintf_P(it.date, sizeof it.date, PSTR("%s"), date);
  it.rate = v[n - 1];
  it.prev = n > 1 ? v[n - 2] : v[n - 1];
  it.lo = it.hi = v[0];
  for (int i = 1; i < n; i++) {
    it.lo = min(it.lo, v[i]);
    it.hi = max(it.hi, v[i]);
  }
  const float span = it.hi - it.lo;
  for (int i = 0; i < n; i++) it.hist[i] = span > 0 ? (uint8_t)lroundf((v[i] - it.lo) / span * 255) : 128;
  it.n = n;
  return true;
}

}  // namespace

bool Fx::configured() {
  if (parsedFrom != settings.fxCodes) parseCodes();
  return codeCount > 0;
}

void Fx::loop() {
  if (parsedFrom != settings.fxCodes) {
    parseCodes();
    fx.count = 0;
    fx.valid = false;
    fx.error[0] = 0;
    pending = -1;
    force = true;
    changed = true;
  }
  if (!codeCount || !settings.installed(SCR_FX) || WiFi.status() != WL_CONNECTED) return;
  if (pending < 0) {
    // NBP publikuje kursy raz dziennie w dni robocze ok. 12:00. Pobieramy po starcie i po zmianie walut, a w dni
    // robocze od 12:20 co godzinę, aż pojawi się dzisiejszy kurs. Po błędzie - ponów po 5 min.
    const time_t now = time(nullptr);
    if (now < 1600000000) return;
    struct tm t;
    localtime_r(&now, &t);
    const int h = t.tm_wday == 0 || t.tm_wday == 6 ? -1 : hourSlot(t), slot = h < 0 ? -1 : t.tm_yday * 8 + h;
    char today[24];
    snprintf_P(today, sizeof today, PSTR("%d-%02d-%02d"), t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
    bool old = false;
    for (int i = 0; i < codeCount; i++) old |= strcmp(fx.it[i].date, today) != 0;
    const bool due = force || (old && slot >= 0 && slot != lastSlot) || (cycleErr && millis() - lastCycleMs >= 300000UL);
    if (!due) return;
    if (slot >= 0) lastSlot = slot;
    force = false;
    pending = 0;
    cycleErr = false;
    fx.error[0] = 0;
  }
  // Jedna pozycja na wywołanie: serwer WWW i ekran nie czekają na całą listę.
  FxItem& it = fx.it[pending];
  String err;
  FxItem n;
  if (fetchOne(codes[pending], n, err)) it = n;
  else {
    cycleErr = true;
    snprintf_P(fx.error, sizeof fx.error, PSTR("%s"), err.c_str());
    if (strcmp(it.code, codes[pending])) it = FxItem();  // nie pokazuj starego kursu pod nowym kodem
    strcpy(it.code, codes[pending]);
  }
  if (++pending >= codeCount) {
    pending = -1;
    lastCycleMs = millis();
    fx.count = codeCount;
    fx.valid = false;
    for (int i = 0; i < fx.count; i++)
      if (fx.it[i].n) fx.valid = true;
    changed = true;
  }
}

void Fx::refreshNow() {
  force = true;
  pending = -1;
}

const FxData& Fx::data() { return fx; }

bool Fx::consumeChanged() {
  const bool c = changed;
  changed = false;
  return c;
}

void Fx::toJson(String& out) {
  out = F("{\"valid\":");
  out += fx.valid ? "true" : "false";
  out += F(",\"ago\":");
  out += lastCycleMs ? (long)((millis() - lastCycleMs) / 1000) : -1L;
  out += F(",\"error\":\"");
  for (const char* p = fx.error; *p; p++) {
    if (*p == '"' || *p == '\\') out += '\\';
    if ((uint8_t)*p >= 0x20) out += *p;
  }
  out += F("\",\"items\":[");
  char b[96];
  for (int i = 0; i < fx.count; i++) {
    const FxItem& it = fx.it[i];
    snprintf_P(b, sizeof b, PSTR("%s{\"c\":\"%s\",\"r\":%s,\"p\":%s,\"lo\":%s,\"hi\":%s,\"d\":\"%s\",\"h\":["), i ? "," : "",
               it.code, NUM(it.rate, 4), NUM(it.prev, 4), NUM(it.lo, 4), NUM(it.hi, 4), it.date);
    out += b;
    for (int k = 0; k < it.n; k++) {
      if (k) out += ',';
      out += it.hist[k];
    }
    out += F("]}");
  }
  out += F("]}");
}
