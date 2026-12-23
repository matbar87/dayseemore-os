#include "modules.h"
#include <ESP8266WiFi.h>
#include <math.h>
#include <memory>
#include <new>
#include <time.h>
#include "calendar.h"
#include "cards.h"
#include "config.h"
#include "expr.h"
#include "files.h"
#include "http_json.h"
#include "lang.h"
#include "pstr.h"
#include "safe_boot.h"
#include "settings.h"
#include "text_util.h"

namespace {
const size_t MAX_DEF = 2000;

struct Slot {
  CardData* card = nullptr;  // nullptr = wolne miejsce
  uint32_t next = 0;         // kiedy pobrać (unix); 0 = teraz
  uint32_t until = 0;        // do kiedy karta jest aktualna; 0 = ukryta
  uint16_t every = 60;       // minuty
  bool google = false;
  String error;
};
Slot slots[MODULE_COUNT];
uint32_t version = 0;
uint32_t startMs = 15000;  // najpierw pogoda i kalendarz

// Definicja modułu: osobny plik, żeby zmiana jednego nie ruszała innych.
const char* path(int slot) {
  static char p[] = OWN_DIR "/mod0.txt";
  p[sizeof OWN_DIR + 3] = '0' + slot;
  return p;
}

// Ekran rysuje się od nowa tylko wtedy, gdy karta naprawdę się zmieniła (FNV-1a całej struktury).
struct Watch {
  const Slot& s;
  const uint32_t before;
  explicit Watch(const Slot& slot) : s(slot), before(sum()) {}
  ~Watch() { version += sum() != before; }
  uint32_t sum() const {
    uint32_t h = s.until != 0;
    const uint8_t* b = reinterpret_cast<const uint8_t*>(s.card);
    for (size_t i = 0; i < sizeof(CardData); i++) h = (h ^ b[i]) * 16777619u;
    return h;
  }
};

void hide(Slot& s, const char* why) {
  Watch w(s);
  s.until = 0;
  s.card->value[0] = s.card->unit[0] = 0;
  s.card->n = 0;
  TextUtil::copy(s.card->text, sizeof s.card->text, why);
}

void show(Slot& s, uint32_t until, JsonVariantConst card) {
  Watch w(s);
  Cards::fill(*s.card, card);
  s.until = until;
}

const char* nothing() { return TR("teraz nie ma nic do pokazania", "nothing to show right now"); }

// Miejsce na moduł zgodnie z definicją (albo wolne, gdy jest pusta).
bool setup(int slot, JsonVariantConst m) {
  Slot& s = slots[slot];
  delete s.card;
  s = Slot();
  version++;
  if (m["id"].isNull()) return true;
  s.card = new (std::nothrow) CardData;
  if (!s.card) return false;
  TextUtil::copy(s.card->id, sizeof s.card->id, m["id"] | "");
  JsonVariantConst name = m["name"];
  if (name.is<JsonObjectConst>()) name = name[Lang::pl ? "pl" : "en"];
  TextUtil::copy(s.card->title, sizeof s.card->title, name | "");
  TextUtil::copy(s.card->text, sizeof s.card->text, TR("pobieram dane…", "fetching data…"));
  s.every = constrain(m["every"] | 60, 1, 1440);
  s.google = !m["g"].isNull();
  return true;
}

// Pole karty z przepisu: napis z wyrażeniami w {} albo "=wyrażenie".
void field(Expr& x, char* dst, size_t n, JsonVariantConst v) {
  if (v.is<JsonObjectConst>()) v = v[Lang::pl ? "pl" : "en"];
  const char* s = v | "";
  if (*s != '=') return TextUtil::copy(dst, n, x.text(s).c_str());
  const Expr::Value r = x.eval(s + 1);
  if (r.s || r.none) TextUtil::copy(dst, min<size_t>(n, r.len + 1), r.s ? r.s : "");
  else Cards::number(dst, n, Expr::num(r));
}

float optional(Expr& x, JsonVariantConst v) { return v.isNull() ? NAN : v.is<const char*>() ? x.number(v.as<const char*>() + 1) : v.as<float>(); }

// Karta z przepisu (docs/MODULES.md). Zwraca opis błędu; shown = false, gdy warunek "if" ją ukrywa.
const char* recipe(Slot& s, JsonVariantConst m, JsonVariantConst data, const struct tm& t, uint32_t until, bool& shown) {
  std::unique_ptr<Expr> e(new (std::nothrow) Expr);
  if (!e) return TR("za mało pamięci", "not enough memory");
  Expr& x = *e;
  x.d = data;
  x.p = m["p"];
  x.h = t.tm_hour;
  x.wd = t.tm_wday;
  x.lat = settings.lat;
  x.lon = settings.lon;
  int k = 0;
  for (JsonVariantConst v : m["let"].as<JsonArrayConst>())
    if (k < 8) {
      const float r = x.number(v | "");
      x.let[k++] = r;
    }
  const char* cond = m["if"] | "";
  shown = !*cond || x.number(cond);
  if (shown) {
    Watch w(s);
    CardData& d = *s.card;
    JsonVariantConst c = m["card"];
    field(x, d.title, sizeof d.title, c["title"]);
    field(x, d.value, sizeof d.value, c["value"]);
    field(x, d.unit, sizeof d.unit, c["unit"]);
    field(x, d.text, sizeof d.text, c["text"]);
    d.n = 0;
    d.mark = -1;
    d.warm = 0;
    const char* chart = c["chart"] | "";
    if (*chart) x.eval(chart + 1);
    const float mark = optional(x, c["mark"]);
    x.list.draw(d, optional(x, c["min"]), optional(x, c["warn"]), isnan(mark) ? -1 : (int)mark);
    s.until = until;
  }
  return x.bad ? TR("błąd w przepisie", "error in the recipe") : nullptr;
}

void run(int slot, uint32_t now) {
  Slot& s = slots[slot];
  JsonDocument m;
  s.next = now + s.every * 60UL;
  if (s.google) return;
  if (!parseJson(Files::read(path(slot)).c_str(), m)) {
    s.error = TR("błąd w definicji", "invalid definition");
    return;
  }
  const time_t clock = now;
  struct tm t;
  localtime_r(&clock, &t);
  String url = m["url"] | "";
  char day[36];
  snprintf_P(day, sizeof day, PSTR("%04d-%02d-%02d"), t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
  url.replace(F("$day"), day);
  if (url.indexOf(F("$l")) >= 0 && !settings.locationSet()) {
    s.error = TR("ustaw miejsce w Pogodzie", "set the location in Weather");
    hide(s, s.error.c_str());
    s.next = now + 60;
    return;
  }
  url.replace(F("$lat"), String(settings.lat, 2));  // ok. 1 km: dokładne położenie nie jest potrzebne
  url.replace(F("$lon"), String(settings.lon, 2));
  JsonDocument d;
  String err;
  if (url.length()) err = url.startsWith(F("https://")) ? httpsJson(url, nullptr, d, nullptr, nullptr, m["filter"]) : httpJson(url, d, m["filter"], 4000);
  bool shown = true;
  if (!err.length()) {
    if (!m["card"].isNull()) {
      const char* e = recipe(s, m, d.as<JsonVariantConst>(), t, now + s.every * 180UL + 600, shown);
      if (e) err = e, s.until = 0;
    } else {
      uint32_t until = d["until"] | 0;
      for (JsonVariantConst a : d["at"].as<JsonArrayConst>()) {  // krok osi czasu, który obowiązuje teraz
        const uint32_t from = a[0] | 0;
        if (from > now) {
          // Za kilka sekund po zmianie; każde urządzenie w trochę innej chwili.
          s.next = min(s.next, from + 3 + ESP.getChipId() % 40);
          until = min(until, from + 900);
          break;
        }
        shown = !a[1].isNull();
        for (JsonPairConst kv : a[1].as<JsonObjectConst>()) d["card"][kv.key()] = kv.value();  // krok zmienia tylko te pola
      }
      if (until <= now) err = TR("brak aktualnych danych", "no current data");
      else if (d["card"].isNull()) shown = false;
      else if (shown) show(s, until, d["card"]);
    }
  }
  s.error = err;
  if (err.length()) {
    s.next = min(s.next, now + 300);
    if (!s.until) hide(s, err.c_str());
  } else if (!shown) {
    hide(s, nothing());
  }
}
}  // namespace

void Modules::begin() {
  for (int i = 0; i < MODULE_COUNT; i++) {
    JsonDocument m;
    if (parseJson(Files::read(path(i)).c_str(), m)) setup(i, m.as<JsonVariantConst>());
  }
  // Poprzedni start skończył się awarią w trakcie pobierania: coraz dłuższa przerwa zamiast pętli restartów.
  if (SafeBoot::crashedIn() == SafeBoot::RISK_TLS) startMs += SafeBoot::riskCrashes() * 600000UL;
}

void Modules::loop() {
  static uint32_t last = 0;
  if (millis() - last < 1000) return;
  last = millis();
  const uint32_t now = time(nullptr);
  if (now < 1600000000) return;
  for (Slot& s : slots)
    if (s.until && now >= s.until) hide(s, s.error.length() ? s.error.c_str() : nothing());
  if (millis() < startMs || WiFi.status() != WL_CONNECTED) return;
  for (int i = 0; i < MODULE_COUNT; i++)
    if (slots[i].card && now >= slots[i].next) return run(i, now);  // po jednym naraz
}

const char* Modules::save(int slot, const String& def) {
  if (slot < 0 || slot >= MODULE_COUNT) return RS("i=0..7");
  JsonDocument m;
  if (def.length() && (!parseJson(def.c_str(), m) || !(m["id"] | "")[0])) return TR("błąd w JSON", "invalid JSON");
  if (def.length() > MAX_DEF) return TR("definicja jest za długa", "the definition is too long");
  if (!Files::write(path(slot), def)) return TR("nie udało się zapisać", "saving failed");
  if (!setup(slot, m.as<JsonVariantConst>())) return TR("za mało pamięci", "not enough memory");
  startMs = 0;
  if (slots[slot].google) Calendar::refreshNow();
  return nullptr;
}

void Modules::refreshNow(int slot) {
  if (slot < 0 || slot >= MODULE_COUNT) return;
  slots[slot].next = 0;
  startMs = 0;
  if (slots[slot].google) Calendar::refreshNow();
}

bool Modules::visible(int slot) { return slots[slot].until != 0; }

const CardData* Modules::card(int slot) { return slots[slot].card; }

uint32_t Modules::changes() { return version; }

void Modules::toJson(String& out) {
  out = '[';
  const uint32_t now = time(nullptr);
  for (int i = 0; i < MODULE_COUNT; i++) {
    const Slot& s = slots[i];
    if (i) out += ',';
    if (!s.card) {
      out += F("null");
      continue;
    }
    out += F("{\"def\":");
    out += Files::read(path(i));
    out += F(",\"on\":");
    out += s.until ? '1' : '0';
    out += F(",\"in\":");
    out += s.next > now ? s.next - now : 0;
    out += F(",\"error\":");
    TextUtil::jsonEsc(out, s.error.c_str());
    out += ',';
    Cards::fieldsJson(out, *s.card);
    out += '}';
  }
  out += ']';
}

int Modules::googleMinutes() {
  int m = 0;
  for (const Slot& s : slots)
    if (s.google && (!m || s.every < m)) m = s.every;
  return m;
}

void Modules::googleQuery(String& q) {
  bool any = false;
  for (int i = 0; i < MODULE_COUNT; i++) {
    if (!slots[i].google) continue;
    any = true;
    JsonDocument m;
    parseJson(Files::read(path(i)).c_str(), m);
    q += F("&st=");
    q += m["g"] | "";
  }
  if (!any) return;
  if (Lang::pl) q += F("&pl=1");
  if (settings.locationSet()) {
    q += F("&at=");
    q += String(settings.lat, 2);
    q += ',';
    q += String(settings.lon, 2);
  }
}

void Modules::fromGoogle(JsonVariantConst list, const char* error) {
  const uint32_t now = time(nullptr);
  for (Slot& s : slots) {
    if (!s.google) continue;
    if (error) {
      s.error = error;
    } else {
      JsonVariantConst mine;
      for (JsonVariantConst c : list.as<JsonArrayConst>())
        if (!strcmp(c["id"] | "", s.card->id)) mine = c;
      // Skrypt odpowiada na każdą kartę, także ukrytą; brak odpowiedzi = nie zna tej karty.
      s.error = mine.isNull() ? TR("wklej skrypt jeszcze raz (Ustawienia · Konto Google)", "paste the script again (Settings · Google account)") : mine["error"] | "";
      if (!s.error.length()) {
        if (mine["hide"].as<bool>()) hide(s, nothing());
        else show(s, now + s.every * 180UL + 1800, mine);
      }
    }
    if (s.error.length() && !s.until) hide(s, s.error.c_str());
  }
}
