// Testy bez urządzenia: odpowiedzi mDNS, pakiety MQTT i wyliczanie deszczu. Uruchamia je tools/sim/test.sh.
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "mdns_proto.h"
#include "mqtt_proto.h"
#include "rain_calc.h"

typedef std::vector<uint8_t> Bytes;
static int fails = 0;
static void ck(bool ok, const char* what) {
  printf("%s %s\n", ok ? "ok  " : "BŁĄD", what);
  if (!ok) fails++;
}
static Bytes raw(const std::string& s) { return Bytes(s.begin(), s.end()); }

// ---- mDNS
static Bytes name(const std::vector<std::string>& labels) {
  Bytes b;
  for (const auto& l : labels) {
    b.push_back(l.size());
    b.insert(b.end(), l.begin(), l.end());
  }
  b.push_back(0);
  return b;
}
static Bytes query(const std::vector<Bytes>& names, uint8_t type) {
  Bytes q = {0x12, 0x34, 0, 0, 0, (uint8_t)names.size(), 0, 0, 0, 0, 0, 0};
  for (const Bytes& n : names) {
    q.insert(q.end(), n.begin(), n.end());
    const uint8_t t[4] = {0, type, 0, 1};
    q.insert(q.end(), t, t + 4);
  }
  return q;
}
// Zapytanie w dokładnie dopasowanym buforze na stercie: ASan wykryje czytanie poza pakietem.
static size_t ask(const Bytes& q, const char* host, bool legacy, uint8_t* out, size_t cap) {
  return MdnsProto::answer(q.data(), q.size(), host, inet_addr("192.168.1.23"), legacy, out, cap);
}
static void mdns() {
  uint8_t out[192];
  const Bytes gm = name({"GeekMagic", "local"}), other = name({"drukarka", "local"});
  size_t n = ask(query({gm}, 1), "geekmagic", false, out, sizeof out);
  const Bytes rec = name({"geekmagic", "local"});
  ck(n == 12 + rec.size() + 14 && out[2] == 0x84 && out[5] == 0 && out[7] == 1 && !memcmp(out + 12, rec.data(), rec.size()),
     "mDNS: odpowiedź na pytanie o nazwę (wielkość liter bez znaczenia)");
  const uint8_t tail[14] = {0, 1, 0x80, 1, 0, 0, 0, 120, 0, 4, 192, 168, 1, 23};
  ck(n > 14 && !memcmp(out + n - 14, tail, 14), "mDNS: typ A, ważność, adres");
  ck(ask(query({other, gm}, 1), "geekmagic", false, out, sizeof out) > 0, "mDNS: nasza nazwa jako drugie pytanie");
  ck(!ask(query({other}, 1), "geekmagic", false, out, sizeof out), "mDNS: cudza nazwa bez odpowiedzi");
  ck(!ask(query({gm}, 28), "geekmagic", false, out, sizeof out), "mDNS: pytanie o IPv6 bez odpowiedzi");
  ck(!ask(query({name({"a", "geekmagic", "local"})}, 1), "geekmagic", false, out, sizeof out), "mDNS: dłuższa nazwa bez odpowiedzi");
  n = ask(query({gm}, 1), "geekmagic", true, out, sizeof out);
  ck(n && out[0] == 0x12 && out[1] == 0x34 && out[5] == 1, "mDNS: zwykły klient DNS dostaje numer i pytanie");
  ck(MdnsProto::answer(nullptr, 0, "geekmagic", 1, false, out, sizeof out) > 0, "mDNS: ogłoszenie nazwy");
  ck(!ask(query({gm}, 1), "geekmagic", false, out, 40), "mDNS: za mały bufor");
  // Wskaźnik w nazwie: pierwsza nazwa "x.local", druga "geekmagic" + wskaźnik na "local".
  Bytes ptr = {9, 'g', 'e', 'e', 'k', 'm', 'a', 'g', 'i', 'c', 0xC0, 14};
  ck(ask(query({name({"x", "local"}), ptr}, 1), "geekmagic", false, out, sizeof out) > 0, "mDNS: nazwa skrócona wskaźnikiem");
  Bytes loop = {0xC0, 12};
  ck(!ask(query({loop}, 1), "geekmagic", false, out, sizeof out), "mDNS: wskaźnik na siebie nie zapętla");
  // Uszkodzone pakiety: każda długość i podmieniony każdy bajt.
  const Bytes good = query({other, gm}, 1);
  for (size_t cut = 0; cut <= good.size(); cut++) ask(Bytes(good.begin(), good.begin() + cut), "geekmagic", true, out, sizeof out);
  for (size_t i = 0; i < good.size(); i++)
    for (int v = 0; v < 256; v++) {
      Bytes b = good;
      b[i] = v;
      ask(b, "geekmagic", true, out, sizeof out);
    }
  ck(true, "mDNS: uszkodzone pakiety bez wyjścia poza bufor");
}

// ---- MQTT
static Bytes publish(const std::string& topic, const std::string& body, uint8_t head = 0x30) {
  std::vector<uint8_t> h(topic.size() + 16);
  h.resize(MqttProto::publishHead(h.data(), h.size(), topic.c_str(), body.size(), head & 1));
  h.insert(h.end(), body.begin(), body.end());
  return h;
}
static void mqtt() {
  uint8_t out[256];
  size_t n = MqttProto::connect(out, sizeof out, "id", "u", "pw", "t", 60);
  Bytes want = raw(std::string("\x10\x21\0\4MQTT\4\xE6\0\x3C\0\2id\0\1t\0\7offline\0\1u\0\2pw", 35));
  ck(n == want.size() && !memcmp(out, want.data(), n), "MQTT: CONNECT z hasłem i testamentem");
  n = MqttProto::connect(out, sizeof out, "id", "", "", "t", 60);
  ck(n == 28 && out[1] == 26 && out[9] == 0x26, "MQTT: CONNECT bez hasła");
  ck(!MqttProto::connect(out, 20, "id", "u", "pw", "t", 60), "MQTT: za mały bufor");
  n = MqttProto::subscribe(out, sizeof out, 1, "a/#");
  want = raw(std::string("\x82\x08\0\1\0\3a/#\0", 10));
  ck(n == want.size() && !memcmp(out, want.data(), n), "MQTT: SUBSCRIBE");
  n = MqttProto::publishHead(out, sizeof out, "ab", 300, true);  // reszta: 304 = 0xB0 0x02
  ck(n == 7 && out[0] == 0x31 && out[1] == 0xB0 && out[2] == 2, "MQTT: długość powyżej 127 B");

  // Odbiór: bufor z zapasem dokładnie cap bajtów, pakiety podawane jeden po drugim.
  const size_t CAP = 64;
  std::vector<uint8_t> buf(CAP);
  MqttProto::Parser p(buf.data(), CAP);
  const char *t = nullptr, *m = nullptr;
  auto feed = [&](const Bytes& b) {
    int full = 0;
    for (uint8_t c : b) full += p.feed(c);
    return full;
  };
  ck(feed({0x20, 2, 0, 0}) == 1 && p.type() == MqttProto::CONNACK && p.length() == 2 && !p.body()[1], "MQTT: CONNACK");
  ck(feed({0xD0, 0}) == 1 && p.type() == MqttProto::PINGRESP, "MQTT: PINGRESP bez treści");
  ck(feed(publish("a/set/screen", "rain")) == 1 && p.message(t, m) && !strcmp(t, "a/set/screen") && !strcmp(m, "rain") && !p.retained(),
     "MQTT: wiadomość");
  ck(feed(publish("a", "")) == 1 && p.message(t, m) && !strcmp(t, "a") && !*m, "MQTT: pusta treść");
  ck(feed(publish("a", "x", 0x31)) == 1 && p.retained(), "MQTT: znacznik zachowanej");
  ck(feed(publish("tt", std::string(CAP - 4, 'z'))) == 1 && p.message(t, m) && strlen(m) == CAP - 4, "MQTT: pakiet równy buforowi");
  ck(feed(publish("tt", std::string(500, 'z'))) == 1 && p.skipped() && !p.message(t, m), "MQTT: za duży pakiet pominięty");
  ck(feed(publish("b", "po")) == 1 && p.message(t, m) && !strcmp(m, "po"), "MQTT: następny po pominiętym czytany poprawnie");
  ck(feed({0x30, 4, 0, 9, 'a', 'b'}) == 1 && !p.message(t, m), "MQTT: temat dłuższy niż pakiet odrzucony");
  ck(feed({0x30, 1, 0}) == 1 && !p.message(t, m), "MQTT: PUBLISH bez tematu odrzucony");
  feed({0x30, 0x80, 0x80, 0x80, 0x80});
  ck(p.broken(), "MQTT: błędna długość rozłącza");
}

// ---- deszcz
static RainView rain(const char* mm, int nowMin, uint16_t snow = 0) {
  RainData d;
  d.valid = true;
  d.start = 1000000800;
  d.snow = snow;
  for (int i = 0; i < RainData::N; i++) d.mm10[i] = mm[i] - '0';
  RainView v;
  RainCalc::view(d, d.start + nowMin * 60, v);
  return v;
}
static void rainTests() {
  RainView v = rain("000000000000", 5);
  ck(v.valid && v.startMin == -1, "deszcz: bez opadów");
  v = rain("001120000000", 5);
  ck(v.startMin == 25 && v.endMin == 70 && !v.open && v.mm10[2] == 1, "deszcz: zacznie za 25 min, koniec za 70");
  v = rain("310000000000", 5);
  ck(v.startMin == 0 && v.endMin == 25, "deszcz: pada, przestanie za 25 min");
  v = rain("111111111111", 0);
  ck(v.startMin == 0 && v.open && v.endMin == 180, "deszcz: nie przestaje w znanym okresie");
  v = rain("000000001000", 5);
  ck(v.valid && v.startMin == -1, "deszcz: poza 2 godzinami się nie liczy");
  v = rain("000000001000", 20);
  ck(v.startMin == 100 && v.mm10[7] == 1, "deszcz: okno przesuwa się z czasem");
  v = rain("011000000000", 0, 1 << 1);
  ck(v.snow, "deszcz: śnieg według pierwszego kwadransa opadów");
  ck(!rain("111111111111", 75).valid && !rain("111111111111", -1).valid, "deszcz: stare i przyszłe dane nieważne");
}

int main() {
  mdns();
  mqtt();
  rainTests();
  printf(fails ? "\nBŁĘDY: %d\n" : "\nwszystko ok\n", fails);
  return fails != 0;
}
