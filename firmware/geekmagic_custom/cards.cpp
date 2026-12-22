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
  // Liczba: najwyżej 2 miejsca po przecinku, bez zer na końcu.
  String s(v.as<float>(), 2);
  while (s.endsWith("0")) s.remove(s.length() - 1);
  if (s.endsWith(".")) s.remove(s.length() - 1);
  if (Lang::pl) s.replace('.', ',');
  TextUtil::copy(dst, n, s.c_str());
}

// Słupki: wartości z tablicy albo napisu "1,2,3"; więcej niż 24 punkty łączone po kilka (maksimum).
void chart(CardData& d, JsonVariantConst o) {
  JsonArrayConst a = o["chart"];
  JsonDocument list;
  if (o["chart"].is<const char*>()) {
    parseJson((String('[') + o["chart"].as<const char*>() + ']').c_str(), list);
    a = list.as<JsonArrayConst>();
  }
  const int total = a.size();
  if (total < 1 || total > 1000) return;
  float v[CardData::BARS];
  const int n = min(total, CardData::BARS + 0);
  int i = 0, last = -1;
  for (JsonVariantConst x : a) {
    const int k = i++ * n / total;
    const float f = x.as<float>();
    if (k != last || f > v[k]) v[k] = f;
    last = k;
  }
  float lo = v[0], hi = v[0];
  for (i = 1; i < n; i++) {
    lo = min(lo, v[i]);
    hi = max(hi, v[i]);
  }
  // Podstawa słupków: zero (uczciwe proporcje), chyba że podano "min" albo są wartości ujemne.
  if (!o["min"].isNull()) lo = o["min"].as<float>();
  else if (lo > 0) lo = 0;
  const float warn = o["warn"].isNull() ? hi + 1 : o["warn"].as<float>();
  for (i = 0; i < n; i++) {
    d.bar[i] = hi > lo ? (uint8_t)constrain(lroundf((v[i] - lo) / (hi - lo) * 255), 0L, 255L) : 0;
    if (v[i] >= warn) d.warm |= 1UL << i;
  }
  d.n = n;
  if (!o["mark"].isNull()) {
    const int m = o["mark"].as<int>();
    if (m >= 0 && m < total) d.mark = m * n / total;
  }
}
}  // namespace

int Cards::count() { return used; }

const CardData* Cards::at(int i) { return i >= 0 && i < used ? &slots[i]->d : nullptr; }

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
  s.d = CardData();
  strcpy(s.d.id, id);
  copyField(s.d.title, sizeof s.d.title, o["title"]);
  copyField(s.d.value, sizeof s.d.value, o["value"]);
  copyField(s.d.unit, sizeof s.d.unit, o["unit"]);
  copyField(s.d.text, sizeof s.d.text, o["text"]);
  chart(s.d, o);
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

void Cards::toJson(String& out) {
  out = '[';
  for (int i = 0; i < used; i++) {
    const Slot& s = *slots[i];
    out += i ? F(",{\"id\":") : F("{\"id\":");
    TextUtil::jsonEsc(out, s.d.id);
    out += F(",\"title\":");
    TextUtil::jsonEsc(out, s.d.title);
    out += F(",\"value\":");
    TextUtil::jsonEsc(out, s.d.value);
    out += F(",\"unit\":");
    TextUtil::jsonEsc(out, s.d.unit);
    out += F(",\"text\":");
    TextUtil::jsonEsc(out, s.d.text);
    out += F(",\"script\":");
    out += s.script ? '1' : '0';
    out += F(",\"ago\":");
    out += (millis() - s.since) / 1000;
    out += '}';
  }
  out += ']';
}
