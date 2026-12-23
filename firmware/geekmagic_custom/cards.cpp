#include "cards.h"
#include <new>
#include "http_json.h"
#include "text_util.h"
#include "pstr.h"
#include "lang.h"

namespace {
struct Slot {
  CardData d;
  uint32_t since = 0, ttlMs = 0;
  bool script = false;
};
Slot* slots[Cards::MAX];
int used = 0;
uint32_t version = 0;
const uint32_t DEFAULT_TTL = 86400;  // karta, której nikt nie odświeża przez dobę, znika

void drop(int i) {
  delete slots[i];
  for (used--; i < used; i++) slots[i] = slots[i + 1];
  version++;
}

void copyField(char* dst, size_t n, JsonVariantConst v) {
  if (!v.is<float>()) return TextUtil::copy(dst, n, v | "");
  if (v.is<int>()) return TextUtil::copy(dst, n, String(v.as<int>()).c_str());  // float gubi cyfry od 16,7 mln
  Cards::number(dst, n, v.as<float>());
}

float optional(JsonVariantConst v) { return v.isNull() ? NAN : v.as<float>(); }

struct Fields {
  JsonVariantConst base, step;
  JsonVariantConst operator[](const char* k) const {
    JsonVariantConst v = step[k];
    if (v.isNull()) v = base[k];
    return v.is<JsonObjectConst>() ? v[Lang::pl ? "pl" : "en"] : v;
  }
};

}  // namespace

void Cards::number(char* dst, size_t n, float v) {
  String s(v, 2);
  while (s.endsWith("0")) s.remove(s.length() - 1);
  if (s.endsWith(".")) s.remove(s.length() - 1);
  if (Lang::pl) s.replace('.', ',');
  TextUtil::copy(dst, n, s.c_str());
}

void Cards::Bars::begin(int count) {
  total = count > 0 && count <= 1000 ? count : 0;
  n = min(total, CardData::BARS + 0);
  i = 0;
  last = -1;
}

void Cards::Bars::add(float x) {
  if (i >= total) return;
  const int k = i++ * n / total;
  if (k != last || x > v[k]) v[k] = x;
  last = k;
}

void Cards::Bars::draw(CardData& d, float lowest, float warn, int mark) const {
  if (!n) return;
  float lo = v[0], hi = v[0];
  for (int k = 1; k < n; k++) {
    lo = min(lo, v[k]);
    hi = max(hi, v[k]);
  }
  // Podstawa słupków: zero (uczciwe proporcje), chyba że podano "min" albo są wartości ujemne.
  if (!isnan(lowest)) lo = lowest;
  else if (lo > 0) lo = 0;
  for (int k = 0; k < n; k++) {
    d.bar[k] = hi > lo ? (uint8_t)constrain(lroundf((v[k] - lo) / (hi - lo) * 255), 0L, 255L) : 0;
    if (v[k] >= warn) d.warm |= 1UL << k;  // bez progu (NAN) zawsze fałsz
  }
  d.n = n;
  if (mark >= 0 && mark < total) d.mark = mark * n / total;
}

int Cards::count() { return used; }

const CardData* Cards::at(int i) { return i >= 0 && i < used ? &slots[i]->d : nullptr; }

void Cards::fill(CardData& d, JsonVariantConst base, JsonVariantConst step) {
  const Fields o{base, step};
  copyField(d.title, sizeof d.title, o["title"]);
  copyField(d.value, sizeof d.value, o["value"]);
  copyField(d.unit, sizeof d.unit, o["unit"]);
  copyField(d.text, sizeof d.text, o["text"]);
  d.n = 0;
  d.mark = -1;
  d.warm = 0;
  JsonArrayConst a = o["chart"];
  JsonDocument list;
  if (o["chart"].is<const char*>()) {  // także napis "1,2,3" (formularz HTTP)
    parseJson((String('[') + o["chart"].as<const char*>() + ']').c_str(), list);
    a = list.as<JsonArrayConst>();
  }
  Bars b;
  b.begin(a.size());
  for (JsonVariantConst x : a) b.add(x.as<float>());
  b.draw(d, optional(o["min"]), optional(o["warn"]), o["mark"].isNull() ? -1 : o["mark"].as<int>());
}

const char* Cards::put(JsonVariantConst o, bool script) {
  if (!o.is<JsonObjectConst>()) return TR("to nie jest JSON z polami karty", "not a JSON object with card fields");
  char id[sizeof CardData::id];
  copyField(id, sizeof id, o["id"]);
  int i = 0;
  while (i < used && strcmp(slots[i]->d.id, id)) i++;
  if (o["remove"].as<bool>()) {
    if (i < used) drop(i);
    return nullptr;
  }
  if (o["title"].isNull() && o["value"].isNull() && o["text"].isNull() && o["chart"].isNull())
    return TR("podaj title, value, text albo chart", "give title, value, text or chart");
  if (i == used) {
    if (used == MAX) return TR("jest już 6 kart", "there are already 6 cards");
    Slot* s = new (std::nothrow) Slot;
    if (!s) return TR("za mało pamięci", "not enough memory");
    slots[used++] = s;
  }
  Slot& s = *slots[i];
  strcpy(s.d.id, id);
  fill(s.d, o);
  const uint32_t ttl = o["ttl"].isNull() ? DEFAULT_TTL : constrain(o["ttl"].as<int>(), 10, 2000000);
  s.ttlMs = ttl * 1000;
  s.since = millis();
  s.script = script;
  version++;
  return nullptr;
}

void Cards::fromScript(JsonVariantConst list) {
  // Najpierw znikają poprzednie: inaczej 6 kart o nowych id nie miałoby miejsca.
  for (int i = used - 1; i >= 0; i--)
    if (slots[i]->script) drop(i);
  for (JsonVariantConst o : list.as<JsonArrayConst>()) put(o, true);
}

void Cards::loop() {
  for (int i = used - 1; i >= 0; i--)
    if (millis() - slots[i]->since >= slots[i]->ttlMs) drop(i);
}

uint32_t Cards::changes() { return version; }

void Cards::fieldsJson(String& out, const CardData& d) {
  out += F("\"title\":");
  TextUtil::jsonEsc(out, d.title);
  out += F(",\"value\":");
  TextUtil::jsonEsc(out, d.value);
  out += F(",\"unit\":");
  TextUtil::jsonEsc(out, d.unit);
  out += F(",\"text\":");
  TextUtil::jsonEsc(out, d.text);
}

void Cards::toJson(String& out) {
  out = '[';
  for (int i = 0; i < used; i++) {
    const Slot& s = *slots[i];
    out += i ? F(",{\"id\":") : F("{\"id\":");
    TextUtil::jsonEsc(out, s.d.id);
    out += ',';
    fieldsJson(out, s.d);
    out += F(",\"script\":");
    out += s.script ? '1' : '0';
    out += F(",\"ago\":");
    out += (millis() - s.since) / 1000;
    out += '}';
  }
  out += ']';
}
