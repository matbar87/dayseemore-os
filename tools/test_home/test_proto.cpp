// Testy protokołów urządzeń domowych (home_proto.cpp) na PC. Wzorce: vectors.h (biblioteki referencyjne).
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <string>
#include <vector>
#include "home_proto.h"
#include "vectors.h"

using namespace HomeProto;
static int fails = 0, checks = 0;
#define CHECK(c) (checks++, (c) ? 0 : (fails++, printf("BŁĄD %s:%d: %s\n", __FILE__, __LINE__, #c)))

using Buf = std::vector<uint8_t>;
#define VEC(v) Buf(v, v + sizeof v)
static const uint8_t KEY[17] = "0123456789abcdef", IV[13] = "ABCDEFGHIJKL";
static uint8_t NONCE[16], TOKEN[16];

// Otwarcie ramki z kopii o dokładnym rozmiarze + 1 (ASan wykryje wyjście poza bufor).
static int openT(Buf v, uint8_t ver, const uint8_t* key, std::string& out, uint32_t* cmd = nullptr) {
  const size_t n = v.size();
  v.push_back(0xAA);
  TuyaFrame f{};
  const int r = tuyaOpen(v.data(), n, ver, key, f);
  out = r > 0 ? std::string(f.data, f.len) : "";
  if (r > 0) CHECK(strlen(f.data) == f.len || f.cmd == TC_NEG_RESP);
  if (cmd) *cmd = f.cmd;
  return r;
}
static bool sealIs(const Buf& want, uint8_t ver, const uint8_t* key, uint32_t seq, uint8_t cmd, const std::string& body) {
  Buf out(600);
  const size_t n = tuyaSeal(out.data(), out.size(), ver, key, seq, cmd, body.data(), body.size(), IV);
  out.resize(n);
  return out == want;
}

static void tuya() {
  std::string s;
  uint32_t cmd;
  TuyaState t;
  CHECK(sealIs(VEC(T33_QUERY), 33, KEY, 5, TC_QUERY, "{\"gwId\":\"x\"}"));
  CHECK(sealIs(VEC(T33_CONTROL), 33, KEY, 5, TC_CONTROL_NEW, "{\"devId\":\"x\"}"));
  for (const Buf& v : {VEC(T33_REPLY), VEC(T33_PUSH), VEC(T33_PUSH_NORET)}) {
    CHECK(openT(v, 33, KEY, s, &cmd) == (int)v.size());
    CHECK(tuyaState(s.c_str(), t) && t.on == 1 && t.total == 1 && t.power == 455);
    for (size_t n = 0; n < v.size(); n++) CHECK(openT(Buf(v.begin(), v.begin() + n), 33, KEY, s) == FRAME_MORE);
  }
  CHECK(openT(VEC(T33_ACK), 33, KEY, s, &cmd) > 0 && s.empty() && cmd == TC_CONTROL_NEW);
  CHECK(openT(VEC(T33_UNVALID), 33, KEY, s) > 0 && s == "json obj data unvalid");
  CHECK(openT(VEC(T33_BADKEY), 33, KEY, s) == FRAME_KEY);
  Buf bad = VEC(T33_REPLY);
  bad[30] ^= 1;
  CHECK(openT(bad, 33, KEY, s) == FRAME_BAD);

  uint8_t fin[32], ses[16], wrong[16] = {};
  CHECK(sealIs(VEC(T34_START), 34, KEY, 5, TC_NEG_START, std::string((char*)NONCE, 16)));
  CHECK(openT(VEC(T34_RESP), 34, KEY, s, &cmd) > 0 && cmd == TC_NEG_RESP && s.size() == 48);
  CHECK(tuyaSession(34, KEY, NONCE, (const uint8_t*)s.data(), s.size(), fin, ses));
  CHECK(!memcmp(fin, T3X_FINISH, 32) && !memcmp(ses, T34_SESSION, 16));
  CHECK(!tuyaSession(34, wrong, NONCE, (const uint8_t*)s.data(), s.size(), fin, ses));
  CHECK(openT(VEC(T34_RESP), 34, wrong, s) == FRAME_KEY);
  CHECK(sealIs(VEC(T34_QUERY), 34, T34_SESSION, 5, TC_QUERY_NEW, "{}"));
  CHECK(openT(VEC(T34_REPLY), 34, T34_SESSION, s) > 0 && tuyaState(s.c_str(), t) && t.on == 1 && t.power == 455);
  CHECK(openT(VEC(T34_PUSH), 34, T34_SESSION, s) > 0 && tuyaState(s.c_str(), t) && t.on == 1 && t.total == 2 && t.power == -1);

  CHECK(openT(VEC(T35_RESP), 35, KEY, s, &cmd) > 0 && cmd == TC_NEG_RESP && s.size() == 48);
  CHECK(tuyaSession(35, KEY, NONCE, (const uint8_t*)s.data(), s.size(), fin, ses));
  CHECK(!memcmp(fin, T3X_FINISH, 32) && !memcmp(ses, T35_SESSION, 16));
  CHECK(openT(VEC(T35_RESP), 35, wrong, s) == FRAME_KEY);
  CHECK(sealIs(VEC(T35_QUERY), 35, T35_SESSION, 5, TC_QUERY_NEW, "{}"));
  CHECK(sealIs(VEC(T35_CONTROL), 35, T35_SESSION, 5, TC_CONTROL_NEW, "{\"a\":1}"));
  CHECK(openT(VEC(T35_REPLY), 35, T35_SESSION, s) > 0 && tuyaState(s.c_str(), t) && t.power == 455);
  CHECK(openT(VEC(T35_PUSH), 35, T35_SESSION, s) > 0 && tuyaState(s.c_str(), t) && t.on == 1 && t.total == 2);

  uint8_t uk[16];
  char id[24], v[8];
  tuyaUdpKey(uk);
  CHECK(openT(VEC(T_UDP33), 33, uk, s) > 0 && jsonText(jsonFind(s.c_str(), "gwId"), id, sizeof id) && !strcmp(id, "bf0123456789abcdefgh"));
  CHECK(openT(VEC(T_UDP35), 35, uk, s) > 0 && jsonText(jsonFind(s.c_str(), "version"), v, sizeof v) && !strcmp(v, "3.5"));
  CHECK(sealIs(VEC(T_DISCOVER), 35, uk, 0, TC_DISCOVER, "{\"from\":\"app\",\"ip\":\"192.168.1.9\"}"));

  CHECK(!tuyaState("{\"dps\":{\"19\":455}}", t));
  CHECK(tuyaState("{\"dps\":{\"1\":true,\"2\":false,\"3\":true,\"38\":\"mem{ory\\\",\",\"41\":true}}", t) && t.on == 2 && t.total == 3);
  CHECK(tuyaState("{ \"dps\" : { \"20\" : false , \"21\":\"white\"}}", t) && t.on == 0 && t.total == 1);
  CHECK(!tuyaState("{}", t) && !tuyaState("{\"dps\":{", t) && !tuyaState("{\"dps\":{\"1", t));
}

static char* openG(Buf& v, const uint8_t* key, uint8_t& ver) {
  const size_t n = v.size();
  v.push_back(0xAA);
  return greeOpen((char*)v.data(), n, key, ver);
}
static void gree() {
  uint8_t ver;
  char t[24];
  GreeState g;
  Buf a = VEC(G_SCAN1), b = VEC(G_SCAN2), c = VEC(G_STATE1), d = VEC(G_STATE2), e = c;
  char* js = openG(a, nullptr, ver);
  CHECK(js && ver == 1 && jsonText(jsonFind(js, "mac"), t, sizeof t) && !strcmp(t, "f4911e000001"));
  js = openG(b, nullptr, ver);
  CHECK(js && ver == 2 && jsonText(jsonFind(js, "name"), t, sizeof t) && !strcmp(t, "Salon"));
  js = openG(c, KEY, ver);
  CHECK(js && greeState(js, g) && g.pow == 1 && g.mode == 1 && g.set == 24 && g.room == 26);
  js = openG(d, KEY, ver);
  CHECK(js && ver == 2 && greeState(js, g) && g.set == 24 && g.room == 26);
  CHECK(!openG(e, nullptr, ver));  // klucz ogólny zamiast klucza urządzenia
  // Własny pakiet: odczyt tą samą drogą (zgodność z biblioteką sprawdza emulator).
  for (int v = 1; v <= 2; v++) {
    char out[600];
    const char* inner = "{\"t\":\"status\",\"mac\":\"f4911e000001\",\"cols\":[\"Pow\"]}";
    const size_t n = greeSeal(out, sizeof out, v, KEY, "f4911e000001", inner);
    CHECK(n && n == strlen(out) && !greeSeal(out, 200, v, KEY, "f4911e000001", inner));
    greeSeal(out, sizeof out, v, KEY, "f4911e000001", inner);
    js = greeOpen(out, n, KEY, ver);
    CHECK(js && ver == v && !strcmp(js, inner));
  }
  CHECK(greeState("{\"dat\":[0,4,20,0],\"cols\":[\"Pow\",\"Mod\",\"SetTem\",\"TemSen\"]}", g) && g.pow == 0 && g.room == GreeState::ROOM_NONE);
  CHECK(greeState("{\"cols\":[\"Pow\",\"TemSen\"],\"dat\":[1,23]}", g) && g.room == 23 && g.set == -1);
  CHECK(!greeState("{\"cols\":[],\"dat\":[]}", g));
}

static void miio() {
  uint8_t hello[32];
  uint32_t did, ts;
  MiState s;
  CHECK(miioHello(hello) == 32 && hello[0] == 0x21 && hello[31] == 0xFF);
  Buf rep(hello, hello + 32);
  rep[8] = 0x0A, rep[9] = 0xBB, rep[10] = 0xCC, rep[11] = 0xDD, rep[12] = 0, rep[13] = 0, rep[14] = 3, rep[15] = 0xE8;
  CHECK(miioHelloReply(rep.data(), 32, did, ts) && did == 0x0ABBCCDD && ts == 1000);
  Buf v = VEC(M_STATUS), w = v;
  char* js = miioOpen(v.data(), v.size(), TOKEN);
  CHECK(js && miioState(MP_VAC_ROBO, js, s) && !s.air && s.state == 'd' && s.value == 100);
  CHECK(!miioOpen(w.data(), w.size(), KEY));
  // Zapytanie: ta sama treść JSON co w bibliotece (inne odstępy), więc porównujemy po odszyfrowaniu.
  Buf q = VEC(M_QUERY);
  js = miioOpen(q.data(), q.size(), TOKEN);
  char want[96], out[300];
  miioQuery(MP_VAC_ROBO, want, sizeof want, 7);
  std::string a = js ? js : "", b = want;
  a.erase(std::remove(a.begin(), a.end(), ' '), a.end());
  CHECK(a == b);
  uint8_t pkt[256];
  const size_t n = miioSeal(pkt, sizeof pkt, TOKEN, did, 1001, "{\"id\": 7, \"method\": \"get_status\", \"params\": []}");
  CHECK(Buf(pkt, pkt + n) == VEC(M_QUERY));

  const struct { const char* m; MiProfile p; } M[] = {
      {"zhimi.airpurifier.ma4", MP_AIR_A}, {"zhimi.airpurifier.mb3", MP_AIR_A}, {"zhimi.airpurifier.mb3a", MP_AIR_A},
      {"zhimi.airpurifier.va1", MP_AIR_A}, {"zhimi.airpurifier.vb2", MP_AIR_A}, {"zhimi.airpurifier.za1", MP_AIR_A},
      {"zhimi.airpurifier.mb4", MP_AIR_B}, {"zhimi.airp.mb4a", MP_AIR_B}, {"zhimi.airp.mb5", MP_AIR_B},
      {"zhimi.airp.va2", MP_AIR_B}, {"zhimi.airpurifier.rma1", MP_AIR_B}, {"xiaomi.airp.cpa4", MP_AIR_B},
      {"zhimi.airpurifier.v6", MP_AIR_OLD}, {"zhimi.airpurifier.m1", MP_AIR_OLD}, {"zhimi.airpurifier.ma2", MP_AIR_OLD},
      {"zhimi.airpurifier.mc1", MP_AIR_OLD}, {"zhimi.airpurifier.sa2", MP_AIR_OLD}, {"rockrobo.vacuum.v1", MP_VAC_ROBO},
      {"roborock.vacuum.s5", MP_VAC_ROBO}, {"viomi.vacuum.v7", MP_VAC_VIOMI}, {"dreame.vacuum.mc1808", MP_VAC_1C},
      {"dreame.vacuum.p2009", MP_VAC_DREAME}, {"roidmi.vacuum.v60", MP_VAC_ROIDMI}, {"mijia.vacuum.v2", MP_VAC_G1},
      {"xiaomi.vacuum.c102", MP_VAC_OTHER}, {"yeelink.light.lamp1", MP_UNKNOWN}, {"", MP_UNKNOWN}};
  for (auto& m : M) CHECK(miioProfile(m.m) == m.p);
  for (int p = 0; p < MP_UNKNOWN; p++) CHECK(miioQuery((MiProfile)p, out, sizeof out, 99999) < 200);
  CHECK(miioState(MP_AIR_A, "{\"id\":1,\"result\":[{\"did\":\"a\",\"siid\":2,\"piid\":2,\"code\":0,\"value\":true},{\"did\":\"b\",\"siid\":3,\"piid\":6,\"code\":0,\"value\":12}]}", s) && s.air && s.on == 1 && s.value == 12);
  CHECK(miioState(MP_AIR_B, "{\"result\":[{\"code\":0,\"value\":7,\"piid\":4,\"siid\":3},{\"value\":false,\"siid\":2,\"piid\":1}]}", s) && s.on == 0 && s.value == 7);
  CHECK(miioState(MP_AIR_B, "{\"result\":[{\"siid\":2,\"piid\":1,\"code\":-4001},{\"siid\":3,\"piid\":4,\"code\":0,\"value\":7}]}", s) == false);
  CHECK(miioState(MP_AIR_OLD, "{\"result\":[\"on\",35],\"id\":1}", s) && s.on == 1 && s.value == 35);
  CHECK(miioState(MP_AIR_OLD, "{\"result\":[\"off\",null],\"id\":1}", s) && s.on == 0 && s.value == -1);
  CHECK(miioState(MP_VAC_VIOMI, "{\"result\":[3,57]}", s) && s.state == 'c' && s.value == 57);
  CHECK(miioState(MP_VAC_DREAME, "{\"result\":[{\"siid\":2,\"piid\":1,\"value\":5},{\"siid\":3,\"piid\":1,\"value\":20}]}", s) && s.state == 'r' && s.value == 20);
  CHECK(miioState(MP_VAC_1C, "{\"result\":[{\"siid\":3,\"piid\":2,\"value\":6},{\"siid\":2,\"piid\":1,\"value\":90}]}", s) && s.state == 'd' && s.value == 90);
  CHECK(miioState(MP_VAC_OTHER, "{\"result\":[{\"siid\":2,\"piid\":1,\"value\":5},{\"siid\":3,\"piid\":1,\"value\":81}]}", s) && s.state == '?' && s.value == 81);
  CHECK(!miioState(MP_VAC_ROBO, "{\"error\":{\"code\":-1}}", s));
  const struct { int code; char st; } R[] = {{3, 'i'}, {5, 'c'}, {6, 'r'}, {8, 'd'}, {10, 'p'}, {12, 'e'}, {18, 'c'}, {19, '?'}, {22, 'd'}, {26, 'r'}, {27, '?'}, {100, 'd'}};
  for (auto& r : R) {
    snprintf(out, sizeof out, "{\"result\":[{\"state\":%d,\"battery\":50}]}", r.code);
    CHECK(miioState(MP_VAC_ROBO, out, s) && s.state == r.st);
  }
}

static void dns() {
  const Buf v = VEC(D_CAST);
  size_t pos = 0;
  DnsRecord r;
  char t[64];
  CHECK(dnsNext(v.data(), v.size(), pos, r) && r.type == 12 && !strcmp(r.name, "Chromecast-0123456789abcdef"));
  CHECK(dnsNext(v.data(), v.size(), pos, r) && r.type == 16 && !strcmp(r.name, "Chromecast-0123456789abcdef"));
  CHECK(txtGet(r, "fn", t, sizeof t) && !strcmp(t, "Kuchnia żółta"));
  CHECK(txtGet(r, "rs", t, sizeof t) && !strcmp(t, "YouTube – zażółć"));
  CHECK(txtGet(r, "rs", t, 16) && !strcmp(t, "YouTube – za"));  // cięcie w środku znaku
  CHECK(txtGet(r, "st", t, sizeof t) && !strcmp(t, "1"));
  CHECK(txtGet(r, "rm", t, sizeof t) && !*t && !txtGet(r, "xx", t, sizeof t));
  CHECK(dnsNext(v.data(), v.size(), pos, r) && r.type == 12 && !strcmp(r.name, "zhimi-airpurifier-mb3_miio180145885"));
  CHECK(!dnsNext(v.data(), v.size(), pos, r));
  uint8_t q[64];
  const size_t n = dnsQuery(q, sizeof q, "_googlecast", "_tcp");
  const char want[] = "\0\0\0\0\0\1\0\0\0\0\0\0\x0b_googlecast\4_tcp\5local\0\0\x0c\0\1";
  CHECK(n == sizeof want - 1 && !memcmp(q, want, n));

  // Nazwa <host>.local: pytanie mDNS, zwykłe pytanie DNS, dwa pytania ze skrótem nazwy, cudze nazwy.
  const uint8_t ip4[4] = {192, 168, 1, 23};
  uint32_t ip;
  memcpy(&ip, ip4, 4);
  uint8_t out[160];
  static const char Q[] = "\x12\x34\1\0\0\1\0\0\0\0\0\0\x09GeekMagic\5local\0\0\1\0\1";
  const Buf ask(Q, Q + sizeof Q - 1);
  size_t a = dnsAnswer(ask.data(), ask.size(), "geekmagic", ip, false, out, sizeof out);
  CHECK(a == 12 + 17 + 14 && !out[0] && out[2] == 0x84 && !out[5] && out[7] == 1 && !memcmp(out + a - 4, ip4, 4));
  a = dnsAnswer(ask.data(), ask.size(), "geekmagic", ip, true, out, sizeof out);
  CHECK(a == 12 + 17 + 4 + 17 + 14 && out[0] == 0x12 && out[5] == 1 && !memcmp(out + a - 4, ip4, 4));
  CHECK(!dnsAnswer(ask.data(), ask.size(), "geekmagi", ip, false, out, sizeof out));
  CHECK(!dnsAnswer(ask.data(), ask.size(), "geekmagic2", ip, false, out, sizeof out));
  for (size_t k = 1; k < ask.size(); k++) CHECK(!dnsAnswer(Buf(ask.begin(), ask.begin() + k).data(), k, "geekmagic", ip, false, out, sizeof out));
  Buf two = ask;
  two[5] = 2, two[30] = 28;  // AAAA, potem A z tą samą nazwą
  for (int b : {0xC0, 12, 0, 1, 0, 1}) two.push_back(b);
  CHECK(dnsAnswer(two.data(), two.size(), "geekmagic", ip, false, out, sizeof out));
  two[two.size() - 3] = 28;
  CHECK(!dnsAnswer(two.data(), two.size(), "geekmagic", ip, false, out, sizeof out));
  CHECK(dnsAnswer(nullptr, 0, "geekmagic", ip, false, out, sizeof out) == 43);
}

static bool scan(const char* tag, const char* xml, char* out, size_t cap) {
  TagScan t(tag, out, cap);
  for (const char* p = xml; *p; p++)
    if (t.feed(*p)) return true;
  return false;
}
static void xml() {
  char o[24];
  CHECK(scan("<CurrentTransportState>", "<<a><CurrentTransportStatus>OK</x><CurrentTransportState>PLAYING</CurrentTransportState>", o, sizeof o) && !strcmp(o, "PLAYING"));
  CHECK(scan("dc:title&gt;", "&lt;dc:title&gt;Rock &amp;amp; Roll&lt;/dc:title&gt;", o, sizeof o));
  xmlUnescape(o);
  CHECK(!strcmp(o, "Rock & Roll"));
  CHECK(scan("dc:title&gt;", "dc:title&gt;Zażółć gęślą jaźń długo&lt;/dc", o, 10) && !strcmp(o, "Zażół"));
  CHECK(scan("<a>", "<a></a>", o, sizeof o) && !*o);
  CHECK(!scan("<a>", "<a>bez końca", o, sizeof o));
  uint8_t k[16];
  CHECK(hexKey("00112233445566778899aAbBcCdDeEfF", k) && !memcmp(k, TOKEN, 16));
  CHECK(!hexKey("0011", k) && !hexKey("00112233445566778899aabbccddeeffa", k) && !hexKey("0011223344556677889zaabbccddeeff", k));
}

// Losowo uszkodzone pakiety: żadnego wyjścia poza bufor (kompilacja z ASan/UBSan).
static void fuzz() {
  srand(1);
  const std::vector<Buf> seeds = {VEC(T33_REPLY), VEC(T33_PUSH), VEC(T34_RESP), VEC(T34_REPLY), VEC(T35_REPLY), VEC(T_UDP33),
                                  VEC(G_SCAN1), VEC(G_STATE2), VEC(M_STATUS), VEC(D_CAST)};
  for (int i = 0; i < 60000; i++) {
    Buf v = seeds[rand() % seeds.size()];
    for (int k = rand() % 4; k >= 0; k--) v[rand() % v.size()] = rand();
    if (rand() % 3 == 0) v.resize(rand() % (v.size() + 1));
    std::string s;
    openT(v, 33 + rand() % 3, KEY, s);
    TuyaState t;
    tuyaState(s.c_str(), t);
    uint8_t ver;
    Buf g = v, m = v;
    if (char* js = openG(g, rand() & 1 ? KEY : nullptr, ver)) {
      GreeState gs;
      greeState(js, gs);
    }
    miioOpen(m.data(), m.size(), TOKEN);
    size_t pos = 0;
    DnsRecord r;
    char x[20];
    uint8_t ans[160];
    dnsAnswer(v.data(), v.size(), "x", 1, true, ans, sizeof ans);
    for (int k = 0; k < 100 && dnsNext(v.data(), v.size(), pos, r); k++) txtGet(r, "rs", x, sizeof x);
    // Uszkodzony JSON
    static const char* const J[] = {"{\"dps\":{\"1\":true,\"2\":\"a\\\"\",\"19\":455}}", "{\"cols\":[\"Pow\",\"TemSen\"],\"dat\":[1,66]}",
                                    "{\"result\":[{\"siid\":2,\"piid\":1,\"value\":5},{\"siid\":3,\"piid\":1,\"value\":20}]}"};
    std::string j = J[rand() % 3];
    for (int k = rand() % 3; k >= 0; k--) j[rand() % j.size()] = "\"{}[]:,\\1t"[rand() % 10];
    j.resize(rand() % (j.size() + 1));
    std::vector<char> z(j.begin(), j.end());
    z.push_back(0);
    GreeState gs;
    MiState ms;
    tuyaState(z.data(), t);
    greeState(z.data(), gs);
    for (int p = 1; p < MP_UNKNOWN; p++) miioState((MiProfile)p, z.data(), ms);
  }
}

int main() {
  for (int i = 0; i < 16; i++) NONCE[i] = 16 + i, TOKEN[i] = i * 0x11;
  tuya();
  gree();
  miio();
  dns();
  xml();
  fuzz();
  printf("home_proto: %d sprawdzeń, %d błędów\n", checks, fails);
  return fails ? 1 : 0;
}
