#include "home.h"
#include <ESP8266WiFi.h>
#include <LittleFS.h>
#include <WiFiUdp.h>
#include <memory>
#include <time.h>
#include "config.h"
#include "home_proto.h"
#include "lang.h"
#include "mdns.h"
#include "pstr.h"
#include "settings.h"

// Cykl co ok. 30 s: zapytanie mDNS (Chromecasty odpowiadają stanem), potem kolejno każde urządzenie.
// Automat stanów: serwer WWW i ekran działają w trakcie. Blokuje tylko łączenie TCP w sieci lokalnej (Tuya;
// najwyżej CONNECT_MS) i zapytanie do Sonosa (zwykle kilkadziesiąt ms). Adresy IP z rozgłoszeń: przy starcie
// i co 5 min, gdy czegoś brakuje.
// Pamięć (gniazda, bufor) jest zajęta tylko w trakcie cyklu, bo HTTPS potrzebuje dużego wolnego bloku.

using namespace HomeProto;

namespace {

const uint32_t START_MS = 20000, PAUSE_MS = 25000, SCAN_MS = 8000, RESCAN_MS = 300000, CAST_MS = 1500;
const uint32_t CONNECT_MS = 600, REPLY_MS = 1200, FOUND_KEEP_MS = 300000;
const int MAX_DEV = HomeView::MAX, MAX_FOUND = 40;
const size_t BUF = 1472;  // największy pakiet UDP bez dzielenia

enum Kind : char { K_TUYA = 't', K_GREE = 'g', K_MIIO = 'x', K_CAST = 'c', K_SONOS = 's' };

struct Dev : HomeItem {
  char kind = 0;
  char id[24] = "";
  uint8_t key[16] = {};
  bool hasKey = false;
  bool verKnown = false;  // Tuya: wersja protokołu z rozgłoszenia
  bool ctl22 = false;     // Tuya: urządzenie wymaga zapytania poleceniem 0x0D
  uint8_t ver = 0;        // Tuya: 33-35, Gree: 1-2, Xiaomi: MiProfile
  uint8_t fails = 0;
  uint32_t ip = 0;
  String model;           // Xiaomi
};
struct Found {
  char kind;
  uint32_t ip;
  char id[24], name[32];
};

std::unique_ptr<Dev[]> devs;
int count = 0;
std::unique_ptr<Found[]> found;
int foundCount = 0;
uint32_t foundMs = 0;
bool changed = true, scanWanted = false, userScan = false, pollNow = false;

enum Phase : uint8_t { P_IDLE, P_SCAN, P_CAST, P_POLL };
Phase phase = P_IDLE;
uint32_t phaseMs = 0, lastCycle = 0, lastScan = 0;  // lastCycle: koniec ostatniego odczytu
int sent = 0;            // P_SCAN / P_CAST: ile razy wysłano zapytania
uint32_t heard = 0;      // P_CAST: które urządzenia odpowiedziały
int cur = 0;             // P_POLL: numer urządzenia
uint8_t cycle = 0, step = 0, tries = 0;
uint32_t stepMs = 0;

// Zasoby na czas cyklu.
struct Work {
  WiFiUDP udp;       // zapytania i odpowiedzi: Gree, Xiaomi, SSDP
  WiFiUDP tuya[2];   // rozgłoszenia Tuya: 6667 i 7000 (tylko P_SCAN)
  WiFiClient tcp;
  uint8_t buf[BUF + 1];
  size_t have = 0;
  uint32_t seq = 0, did = 0, stamp = 0;
  uint8_t nonce[16], session[16];
};
std::unique_ptr<Work> w;
uint16_t miioId = 0;

// ---------------------------------------------------------------- pomocnicze

void setState(Dev& d, HomeTone tone, const char* value) {
  if (d.tone == tone && !strcmp(d.value, value)) return;
  d.tone = tone;
  snprintf_P(d.value, sizeof d.value, PSTR("%s"), value);
  utf8Cut(d.value);
  changed = true;
}

Dev* match(char kind, const char* id) {
  for (int i = 0; i < count; i++)
    if (devs[i].kind == kind && !strcmp(devs[i].id, id)) return &devs[i];
  return nullptr;
}

void randomBytes(uint8_t* d, size_t n) {
  while (n--) *d++ = ESP.random() >> 11;
}

void send(IPAddress ip, uint16_t port, const void* d, size_t n) {
  const bool multi = ip[0] >= 224 && ip[0] < 240;
  if (n && (multi ? w->udp.beginPacketMulticast(ip, port, WiFi.localIP(), 2) : w->udp.beginPacket(ip, port))) {
    w->udp.write((const uint8_t*)d, n);
    w->udp.endPacket();
  }
}

size_t receive(WiFiUDP& u) {
  if (u.parsePacket() <= 0) return 0;
  const int n = u.read(w->buf, BUF);
  w->buf[n > 0 ? n : 0] = 0;
  return n > 0 ? n : 0;
}

bool openWork() {
  w.reset(new (std::nothrow) Work);
  return w && w->udp.begin(50321);
}

void toIdle() {
  w.reset();
  phase = P_IDLE;
}

// Urządzenie zgłosiło się w sieci: zaktualizuj adres na liście i wyniki szukania.
void onFound(char kind, const char* id, uint32_t ip, uint8_t ver, const char* name) {
  if (Dev* d = match(kind, id)) {
    if (d->ip != ip) d->fails = 0;
    d->ip = ip;
    if (ver) {
      if (kind == K_TUYA) d->verKnown = true;
      if (kind == K_TUYA || !d->ver) d->ver = ver;
    }
  }
  if (!found) return;
  int i = 0;
  while (i < foundCount && (found[i].kind != kind || strcmp(found[i].id, id))) i++;
  if (i == MAX_FOUND) return;
  Found& f = found[i];
  if (i == foundCount) {
    foundCount++;
    f.kind = kind;
    snprintf_P(f.id, sizeof f.id, PSTR("%s"), id);
    f.name[0] = 0;
  }
  f.ip = ip;
  if (name[0]) snprintf_P(f.name, sizeof f.name, PSTR("%s"), name);
  utf8Cut(f.name);
}

// ---------------------------------------------------------------- Sonos

// Wywołanie UPnP głośnika Sonos: b i a zbierają wartości znaczników z odpowiedzi. false = brak połączenia.
bool sonosCall(uint32_t ip, PGM_P path, PGM_P service, PGM_P action, PGM_P args, TagScan& a,
               TagScan* b = nullptr) {
  WiFiClient& c = w->tcp;
  c.setTimeout(CONNECT_MS);
  if (!c.connect(IPAddress(ip), 1400)) return false;
  char svc[20], act[24], p[40], arg[32], body[360];
  strcpy_P(svc, service);
  strcpy_P(act, action);
  strcpy_P(p, path);
  strcpy_P(arg, args);
  const int n = snprintf_P(body, sizeof body,
      PSTR("<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" s:encodingStyle=\"http://schemas.xmlsoap.org/"
           "soap/encoding/\"><s:Body><u:%s xmlns:u=\"urn:schemas-upnp-org:service:%s:1\">%s</u:%s></s:Body>"
           "</s:Envelope>"), act, svc, arg, act);
  const int h = snprintf_P((char*)w->buf, BUF,
      PSTR("POST %s HTTP/1.1\r\nHost: sonos\r\nConnection: close\r\nContent-Type: text/xml; charset=\"utf-8\"\r\n"
           "Content-Length: %d\r\nSOAPACTION: \"urn:schemas-upnp-org:service:%s:1#%s\"\r\n\r\n%s"), p, n, svc, act, body);
  c.write(w->buf, h);
  const uint32_t t0 = millis();
  while (millis() - t0 < REPLY_MS && (c.connected() || c.available()) && !(a.done() && (!b || b->done()))) {
    int got = c.available() ? c.read(w->buf, BUF) : 0;
    if (got <= 0) {
      delay(2);
      continue;
    }
    for (int i = 0; i < got; i++) {
      a.feed(w->buf[i]);
      if (b) b->feed(w->buf[i]);
    }
  }
  c.stop();
  return true;
}

// ---------------------------------------------------------------- szukanie urządzeń

void startScan() {
  scanWanted = false;
  lastScan = millis();
  if (!openWork()) {
    userScan = false;
    return toIdle();
  }
  w->tuya[0].begin(6667);
  w->tuya[1].begin(7000);
  phase = P_SCAN;
  phaseMs = millis();
  sent = 0;
}

void sendProbes() {
  const IPAddress all((uint32_t)WiFi.localIP() | ~(uint32_t)WiFi.subnetMask());
  uint8_t key[16], iv[12];
  char js[48];
  snprintf_P(js, sizeof js, PSTR("{\"t\":\"scan\"}"));
  send(all, 7000, js, strlen(js));  // Gree
  send(all, 54321, w->buf, miioHello(w->buf));
  snprintf_P(js, sizeof js, PSTR("{\"from\":\"app\",\"ip\":\"%s\"}"), WiFi.localIP().toString().c_str());
  tuyaUdpKey(key);
  randomBytes(iv, sizeof iv);
  send(all, 7000, w->buf, tuyaSeal(w->buf, BUF, 35, key, 0, TC_DISCOVER, js, strlen(js), iv));
  Mdns::query("_googlecast", "_tcp", sent & 1);
  Mdns::query("_miio", "_udp", sent & 1);
  strcpy_P((char*)w->buf, PSTR("M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\n"
                               "ST: urn:schemas-upnp-org:device:ZonePlayer:1\r\n\r\n"));
  send(IPAddress(239, 255, 255, 250), 1900, w->buf, strlen((char*)w->buf));
}

void scanStep() {
  const uint32_t t = millis() - phaseMs;
  if (t >= (uint32_t)sent * 2000 && sent < 4) {
    sent++;
    sendProbes();
  }
  char id[24], name[32];
  char* pkt = (char*)w->buf;
  if (const size_t n = receive(w->udp)) {
    const uint32_t ip = w->udp.remoteIP();
    const uint16_t port = w->udp.remotePort();
    uint32_t did, stamp;
    uint8_t ver;
    if (port == 54321 && miioHelloReply(w->buf, n, did, stamp)) {
      snprintf_P(id, sizeof id, PSTR("%lu"), (unsigned long)did);
      onFound(K_MIIO, id, ip, 0, "");
    } else if (port == 7000) {
      const char* js = greeOpen(pkt, n, nullptr, ver);
      if (js && jsonText(jsonFind(js, PSTR("mac")), id, sizeof id) && id[0]) {
        jsonText(jsonFind(js, PSTR("name")), name, sizeof name);
        onFound(K_GREE, id, ip, ver, name);
      }
    } else if (const char* u = strstr_P(pkt, PSTR("uuid:RINCON_"))) {
      int k = 0;
      for (u += 12; isalnum((uint8_t)u[k]) && k < 23; k++) id[k] = u[k];
      id[k] = 0;
      onFound(K_SONOS, id, ip, 0, "");
    }
  }
  for (WiFiUDP& u : w->tuya) {
    const size_t n = receive(u);
    if (!n) continue;
    uint8_t key[16];
    TuyaFrame f;
    tuyaUdpKey(key);
    if (tuyaOpen(w->buf, n, 33, key, f) <= 0 || !jsonText(jsonFind(f.data, PSTR("gwId")), id, sizeof id) || !id[0]) continue;
    jsonText(jsonFind(f.data, PSTR("version")), name, sizeof name);
    const uint8_t ver = name[0] == '3' && name[1] == '.' ? 30 + name[2] - '0' : 0;
    onFound(K_TUYA, id, u.remoteIP(), ver, "");
  }
  if (t < SCAN_MS) return;
  for (int i = 0; found && i < foundCount; i++) {  // nazwy pokojów Sonos
    if (found[i].kind != K_SONOS || found[i].name[0]) continue;
    TagScan z(PSTR("<CurrentZoneName>"), found[i].name, sizeof found[i].name);
    sonosCall(found[i].ip, PSTR("/DeviceProperties/Control"), PSTR("DeviceProperties"), PSTR("GetZoneAttributes"), PSTR(""), z);
    xmlUnescape(found[i].name);
  }
  userScan = false;
  foundMs = millis();
  pollNow = true;
  toIdle();
}

// ---------------------------------------------------------------- odczyt stanu

void nextDev() {
  step = tries = 0;
  w->tcp.stop();
  w->have = 0;
  stepMs = millis();
  cur++;
}

// reached: urządzenie odpowiada, ale nie da się go odczytać (zwykle zły klucz).
void finish(Dev& d, bool ok, bool reached = false) {
  if (ok) {
    d.fails = 0;
  } else {
    if (d.fails < 255) d.fails++;
    if (d.fails >= 2) setState(d, reached ? HT_WARN : HT_OFFLINE, reached ? TR("zły klucz?", "wrong key?") : "offline");
  }
  nextDev();
}

void next(uint8_t s) {
  step = s;
  stepMs = millis();
}

void stepGree(Dev& d, size_t n) {
  char* out = (char*)w->buf;
  if (step == 0) {
    char js[112];
    if (!d.ver) d.ver = 1;
    snprintf_P(js, sizeof js, d.hasKey ? PSTR("{\"cols\":[\"Pow\",\"Mod\",\"SetTem\",\"TemSen\"],\"mac\":\"%s\",\"t\":\"status\"}")
                                       : PSTR("{\"mac\":\"%s\",\"t\":\"bind\",\"uid\":0}"), d.id);
    send(d.ip, 7000, out, greeSeal(out, BUF, d.ver, d.hasKey ? d.key : nullptr, d.id, js));
    return next(1);
  }
  if (n) {
    uint8_t ver;
    char t[17];
    GreeState s;
    const char* js = greeOpen(out, n, d.hasKey ? d.key : nullptr, ver);
    if (js && !d.hasKey && jsonText(jsonFind(js, PSTR("key")), t, sizeof t) && strlen(t) == 16) {
      memcpy(d.key, t, 16);
      d.hasKey = true;
      d.ver = ver;
      return next(0);
    }
    if (js && d.hasKey && greeState(js, s)) {
      char v[32];
      if (!s.pow) {
        if (s.room != GreeState::ROOM_NONE) snprintf_P(v, sizeof v, TRP("wył. · %d°", "off · %d°"), s.room);
        else snprintf_P(v, sizeof v, TRP("wył.", "off"));
      } else {
        const char* m = s.mode == 1 ? TR("chłodzi", "cooling") : s.mode == 2 ? TR("osusza", "drying") : s.mode == 3 ? TR("nawiew", "fan")
                        : s.mode == 4 ? TR("grzeje", "heating") : RS("auto");
        if (s.mode == 2 || s.mode == 3 || s.set < 0) snprintf_P(v, sizeof v, PSTR("%s"), m);
        else snprintf_P(v, sizeof v, PSTR("%s %d°"), m, s.set);
      }
      setState(d, s.pow ? HT_ON : HT_OFF, v);
      return finish(d, true);
    }
  }
  if (millis() - stepMs < REPLY_MS) return;
  if (++tries < (d.hasKey ? 2 : 4)) {
    if (!d.hasKey) d.ver = 3 - d.ver;  // nowsze moduły: szyfrowanie GCM
    return next(0);
  }
  d.hasKey = false;  // po ponownym sparowaniu klimatyzacja ma nowy klucz - następnym razem pobierz go od nowa
  finish(d, false);
}

void miioValue(Dev& d, const MiState& s) {
  char v[32];
  if (s.air) {
    if (!s.on) snprintf_P(v, sizeof v, TRP("wył.", "off"));
    else if (s.value < 0) snprintf_P(v, sizeof v, TRP("wł.", "on"));
    else snprintf_P(v, sizeof v, PSTR("PM2.5: %d"), s.value);
    return setState(d, !s.on ? HT_OFF : s.value > 35 ? HT_WARN : HT_ON, v);
  }
  const char* t = s.state == 'c' ? TR("sprząta", "cleaning") : s.state == 'p' ? TR("pauza", "paused") : s.state == 'r' ? TR("wraca", "returning")
                  : s.state == 'd' ? TR("w bazie", "docked") : s.state == 'e' ? TR("błąd", "error") : s.state == 'i' ? TR("czeka", "idle")
                                   : TR("bateria", "battery");
  if (s.value >= 0) snprintf_P(v, sizeof v, PSTR("%s %d%%"), t, s.value);
  else snprintf_P(v, sizeof v, PSTR("%s"), t);
  setState(d, s.state == 'c' || s.state == 'r' ? HT_ON : s.state == 'p' ? HT_WARN : s.state == 'e' ? HT_ALERT : HT_OFF, v);
}

void stepMiio(Dev& d, size_t n) {
  if (step == 0) {
    send(d.ip, 54321, w->buf, miioHello(w->buf));
    return next(1);
  }
  if (n && step == 1 && miioHelloReply(w->buf, n, w->did, w->stamp)) {
    char js[176];
    if (d.ver == MP_UNKNOWN) {
      setState(d, HT_WARN, TR("nieobsługiwane", "unsupported"));
      return finish(d, true);
    }
    miioId = miioId % 9999 + 1;
    miioQuery((MiProfile)d.ver, js, sizeof js, miioId);
    send(d.ip, 54321, w->buf, miioSeal(w->buf, BUF, d.key, w->did, w->stamp + 1, js));
    return next(2);
  }
  if (n && step == 2 && n > 32) {
    const char* js = miioOpen(w->buf, n, d.key);
    if (!js) return finish(d, false, true);
    MiState s;
    if (d.ver == MP_NONE) {  // najpierw model: od niego zależą numery właściwości
      char m[32];
      if (jsonText(jsonFind(js, PSTR("model")), m, sizeof m)) {
        d.model = m;
        d.ver = miioProfile(m);
        return next(0);
      }
    } else {
      if (miioState((MiProfile)d.ver, js, s)) miioValue(d, s);
      else setState(d, HT_WARN, TR("nieobsługiwane", "unsupported"));  // klucz dobry, ale brak takich właściwości
      return finish(d, true);
    }
  }
  if (millis() - stepMs < REPLY_MS) return;
  if (++tries < 3) return next(0);
  finish(d, false, step == 2);
}

void tuyaSend(Dev& d, uint8_t cmd, const void* data, size_t n) {
  uint8_t out[320], iv[12];
  randomBytes(iv, sizeof iv);
  const size_t len = tuyaSeal(out, sizeof out, d.ver, step >= 2 ? w->session : d.key, ++w->seq, cmd, data, n, iv);
  if (len) w->tcp.write(out, len);
}

void tuyaQuery(Dev& d) {
  char js[176] = "{}";
  const char* i = d.id;
  const unsigned long t = (unsigned long)time(nullptr);
  if (d.ctl22) snprintf_P(js, sizeof js, PSTR("{\"devId\":\"%s\",\"uid\":\"%s\",\"t\":\"%lu\",\"dps\":{\"1\":null,\"2\":null,\"3\":null,\"4\":null,\"19\":null,\"20\":null}}"), i, i, t);
  else if (d.ver < 34) snprintf_P(js, sizeof js, PSTR("{\"gwId\":\"%s\",\"devId\":\"%s\",\"uid\":\"%s\",\"t\":\"%lu\"}"), i, i, i, t);
  tuyaSend(d, d.ctl22 ? TC_CONTROL_NEW : d.ver < 34 ? TC_QUERY : TC_QUERY_NEW, js, strlen(js));
}

// false = koniec obsługi tego urządzenia.
bool tuyaFrame(Dev& d, const TuyaFrame& f) {
  if (step == 1) {
    if (f.cmd != TC_NEG_RESP) return true;
    uint8_t fin[32];
    if (!tuyaSession(d.ver, d.key, w->nonce, (const uint8_t*)f.data, f.len, fin, w->session)) {
      finish(d, false, true);
      return false;
    }
    tuyaSend(d, TC_NEG_FINISH, fin, sizeof fin);
    next(2);
    tuyaQuery(d);
    return true;
  }
  TuyaState s;
  if (strstr_P(f.data, PSTR("data unvalid")) && !d.ctl22) {
    d.ctl22 = true;
    tuyaQuery(d);
  } else if (tuyaState(f.data, s)) {
    char v[32];
    int o = s.total > 1 ? snprintf_P(v, sizeof v, TRP("%d z %d", "%d of %d"), s.on, s.total)
                        : snprintf_P(v, sizeof v, PSTR("%s"), s.on ? TR("wł.", "on") : TR("wył.", "off"));
    if (s.on && s.power >= 0) snprintf_P(v + o, sizeof v - o, PSTR(" · %ld W"), (s.power + 5) / 10);
    setState(d, s.on ? HT_ON : HT_OFF, v);
    if (s.power >= 0) {  // pomiar mocy odświeża się dopiero na życzenie - będzie gotowy w następnym cyklu
      strcpy_P(v, PSTR("{\"dpId\":[18,19,20]}"));
      tuyaSend(d, TC_UPDATE_DPS, v, strlen(v));
    }
    finish(d, true);
    return false;
  }
  return true;
}

void stepTuya(Dev& d) {
  WiFiClient& c = w->tcp;
  if (step == 0) {
    c.setTimeout(CONNECT_MS);
    if (!c.connect(IPAddress(d.ip), 6668)) return finish(d, false);
    c.setNoDelay(true);
    if (!d.ver) d.ver = 33;
    w->seq = 0;
    w->have = 0;
    if (d.ver >= 34) {
      randomBytes(w->nonce, 16);
      tuyaSend(d, TC_NEG_START, w->nonce, 16);
      return next(1);
    }
    memcpy(w->session, d.key, 16);
    next(2);
    return tuyaQuery(d);
  }
  if (c.available()) {
    const int got = c.read(w->buf + w->have, BUF - w->have);
    if (got > 0) w->have += got;
    while (w->have) {
      TuyaFrame f;
      const int r = tuyaOpen(w->buf, w->have, d.ver, step == 1 ? d.key : w->session, f);
      if (r == FRAME_MORE) break;
      if (r < 0) return finish(d, false, r == FRAME_KEY);
      if (!tuyaFrame(d, f)) return;
      w->have -= r;
      memmove(w->buf, w->buf + r, w->have);
    }
    if (w->have >= BUF) return finish(d, false);
    return;
  }
  if (c.connected() && millis() - stepMs < 2 * REPLY_MS) return;
  // Połączenie jest, odpowiedzi nie ma: zły klucz albo inna wersja protokołu (gdy nie znamy jej z rozgłoszenia).
  if (!d.verKnown) d.ver = d.ver >= 35 ? 33 : d.ver + 1;
  finish(d, false, true);
}

void stepSonos(Dev& d) {
  char st[20], title[32], radio[32];
  TagScan a(PSTR("<CurrentTransportState>"), st, sizeof st);
  static const char PATH[] PROGMEM = "/MediaRenderer/AVTransport/Control";
  static const char SVC[] PROGMEM = "AVTransport", ARGS[] PROGMEM = "<InstanceID>0</InstanceID>";
  if (!sonosCall(d.ip, PATH, SVC, PSTR("GetTransportInfo"), ARGS, a) || !a.done()) return finish(d, false);
  if (!strcmp_P(st, PSTR("PLAYING")) || !strcmp_P(st, PSTR("TRANSITIONING"))) {
    TagScan t(PSTR("dc:title&gt;"), title, sizeof title), r(PSTR("r:streamContent&gt;"), radio, sizeof radio);
    sonosCall(d.ip, PATH, SVC, PSTR("GetPositionInfo"), ARGS, t, &r);
    char* v = r.done() && radio[0] ? radio : title;
    xmlUnescape(v);
    setState(d, HT_ON, v[0] ? v : TR("gra", "playing"));
  } else {
    setState(d, HT_OFF, !strcmp_P(st, PSTR("PAUSED_PLAYBACK")) ? TR("pauza", "paused") : TR("cisza", "silent"));
  }
  finish(d, true);
}

void pollStep() {
  if (cur >= count) {
    lastCycle = millis();
    return toIdle();
  }
  Dev& d = devs[cur];
  if (d.kind == K_CAST) return nextDev();
  if ((d.kind == K_TUYA || d.kind == K_MIIO) && !d.hasKey) {
    setState(d, HT_WARN, TR("brak klucza", "no key"));
    return nextDev();
  }
  if (!d.ip) return finish(d, false);
  // Niedostępne urządzenia: co czwarty cykl (łączenie TCP z nimi blokuje na CONNECT_MS).
  if (step == 0 && !tries && (d.tone == HT_OFFLINE || d.fails > 6) && cycle % 4) return nextDev();
  if (d.kind == K_TUYA) return stepTuya(d);
  if (d.kind == K_SONOS) return stepSonos(d);
  size_t n = receive(w->udp);
  if (n && (uint32_t)w->udp.remoteIP() != d.ip) n = 0;
  if (d.kind == K_GREE) stepGree(d, n);
  else stepMiio(d, n);
}

void castStep() {
  const uint32_t t = millis() - phaseMs;
  uint32_t want = 0;
  for (int i = 0; i < count; i++)
    if (devs[i].kind == K_CAST) want |= 1UL << i;
  if (want && t >= (uint32_t)sent * 600 && sent < 2) {
    sent++;
    Mdns::query("_googlecast", "_tcp", sent & 1);
  }
  if ((heard & want) != want && t < CAST_MS) return;
  for (int i = 0; i < count; i++) {
    Dev& d = devs[i];
    if (d.kind != K_CAST || heard >> i & 1) continue;
    if (d.fails < 255) d.fails++;
    if (d.fails >= 3) setState(d, HT_OFFLINE, "offline");  // pakiety rozgłoszeniowe bywają gubione
  }
  cur = -1;
  nextDev();
  phase = P_POLL;
}

// ---------------------------------------------------------------- lista urządzeń

// Pole do tabulatora albo końca wiersza.
void field(const char*& p, char* out, size_t cap) {
  size_t n = 0;
  for (; *p && *p != '\t' && *p != '\n'; p++)
    if (n + 1 < cap && (uint8_t)*p >= 0x20) out[n++] = *p;
  out[n] = 0;
  if (*p == '\t') p++;
  utf8Cut(out);
}

// Kolejny wiersz listy; false = koniec. Wiersze z błędnym rodzajem są pomijane.
bool readLine(const char*& p, Dev& d, char hex[33]) {
  while (*p) {
    char k[2], ip[16];
    field(p, k, sizeof k);
    field(p, d.id, sizeof d.id);
    field(p, ip, sizeof ip);
    field(p, hex, 33);
    field(p, d.name, sizeof d.name);
    while (*p && *p != '\n') p++;
    if (*p) p++;
    if (k[0] != K_TUYA && k[0] != K_GREE && k[0] != K_MIIO && k[0] != K_CAST && k[0] != K_SONOS) continue;
    d.kind = k[0];
    IPAddress a;
    d.ip = a.fromString(ip) ? (uint32_t)a : 0;
    d.hasKey = hexKey(hex, d.key);
    return true;
  }
  return false;
}

}  // namespace

void Home::begin() {
  toIdle();
  devs.reset();
  count = 0;
  changed = true;
  String s;
  File f = LittleFS.open(OWN_HOME, "r");
  if (f) s = f.readString();
  f.close();
  char hex[33];
  Dev tmp;
  int n = 0;
  for (const char* p = s.c_str(); n < MAX_DEV && readLine(p, tmp, hex);) n++;
  if (!n) return;
  devs.reset(new (std::nothrow) Dev[n]);
  if (!devs) return;
  for (const char* p = s.c_str(); count < n && readLine(p, devs[count], hex);) count++;
  scanWanted = true;  // adresy IP i wersje protokołu Tuya
}

bool Home::configured() { return count > 0; }
bool Home::busy() { return phase != P_IDLE; }

// Chromecast ogłasza stan w rekordzie TXT: odpowiada na pytanie i sam rozgłasza zmiany.
void Home::onMdns(const uint8_t* pkt, size_t n, uint32_t ip) {
  if (!count && !found) return;
  DnsRecord r;
  char id[24], t[32];
  for (size_t pos = 0; dnsNext(pkt, n, pos, r);) {
    if (r.type == 12) {  // "zhimi-airpurifier-mb3_miio180145885"
      char* did = strstr_P(r.name, PSTR("_miio"));
      if (!did || did == r.name) continue;
      *did = 0;
      snprintf_P(id, sizeof id, PSTR("%s"), did + 5);
      onFound(K_MIIO, id, ip, 0, r.name);
    } else if (txtGet(r, PSTR("id"), id, sizeof id) && txtGet(r, PSTR("md"), t, sizeof t) && !strstr_P(t, PSTR("Group"))) {
      txtGet(r, PSTR("fn"), t, sizeof t);
      onFound(K_CAST, id, ip, 0, t);
      Dev* d = match(K_CAST, id);
      if (!d) continue;
      heard |= 1UL << (d - devs.get());
      d->fails = 0;
      const bool active = txtGet(r, PSTR("st"), t, sizeof t) && t[0] == '1';
      txtGet(r, PSTR("rs"), t, sizeof t);
      setState(*d, active || t[0] ? HT_ON : HT_OFF, t[0] ? t : active ? TR("aktywny", "active") : TR("bezczynny", "idle"));
    }
  }
}

void Home::scan() {
  if (!found) found.reset(new (std::nothrow) Found[MAX_FOUND]);
  foundCount = 0;
  foundMs = millis();
  scanWanted = userScan = true;
}

void Home::loop() {
  if (WiFi.status() != WL_CONNECTED) {
    if (phase != P_IDLE) toIdle();
    userScan = false;
    return;
  }
  switch (phase) {
    case P_IDLE: {
      if (found && !userScan && millis() - foundMs > FOUND_KEEP_MS) found.reset();
      if (!userScan && (!count || millis() < START_MS)) return;
      bool missing = false;
      for (int i = 0; i < count; i++)
        if (!devs[i].ip || devs[i].fails >= 3) missing = true;
      if (scanWanted || (missing && millis() - lastScan > RESCAN_MS)) return startScan();
      if (!pollNow && millis() - lastCycle < PAUSE_MS) return;
      pollNow = false;
      lastCycle = phaseMs = millis();
      cycle++;
      heard = 0;
      sent = 0;
      if (openWork()) phase = P_CAST;
      else toIdle();
      return;
    }
    case P_SCAN: return scanStep();
    case P_CAST: return castStep();
    case P_POLL: return pollStep();
  }
}

void Home::view(HomeView& v) {
  v.count = count;
  for (int i = 0; i < count; i++) v.it[i] = &devs[i];
}

bool Home::consumeChanged() {
  const bool c = changed;
  changed = false;
  return c;
}

bool Home::save(const String& list) {
  String out;
  out.reserve(list.length() + MAX_DEV * 32);
  Dev d;
  char hex[33];
  int n = 0;
  for (const char* p = list.c_str(); n < MAX_DEV && readLine(p, d, hex); n++) {
    if (hex[0] == '-') {
      const Dev* old = match(d.kind, d.id);
      d.hasKey = old && old->hasKey && d.kind != K_GREE;  // klucz Gree nie jest zapisywany: podaje go urządzenie
      if (d.hasKey) memcpy(d.key, old->key, 16);
    }
    char b[2];
    out += d.kind;
    out += '\t';
    out += d.id;
    out += '\t';
    if (d.ip) out += IPAddress(d.ip).toString();
    out += '\t';
    for (int i = 0; d.hasKey && i < 16; i++) {
      for (int s = 4; s >= 0; s -= 4) {
        b[0] = "0123456789abcdef"[d.key[i] >> s & 15];
        out += b[0];
      }
    }
    out += '\t';
    out += d.name;
    out += '\n';
  }
  if (!writeFile(OWN_HOME, out)) return false;
  begin();
  return true;
}

static void itemJson(String& out, char kind, const char* id, uint32_t ip, const char* name) {
  out += F("{\"k\":\"");
  out += kind;
  out += F("\",\"i\":");
  jsonStr(out, id);
  out += F(",\"a\":\"");
  if (ip) out += IPAddress(ip).toString();
  out += F("\",\"n\":");
  jsonStr(out, name);
}

void Home::toJson(String& out) {
  out.reserve(80 + count * 170 + foundCount * 100);
  out = F("{\"scan\":");
  out += userScan ? "true" : "false";
  out += F(",\"devs\":[");
  for (int i = 0; i < count; i++) {
    const Dev& d = devs[i];
    if (i) out += ',';
    itemJson(out, d.kind, d.id, d.ip, d.name);
    out += F(",\"key\":");
    out += d.hasKey ? "true" : "false";
    out += F(",\"t\":");
    out += (int)d.tone;
    out += F(",\"v\":");
    jsonStr(out, d.value);
    out += F(",\"m\":");
    char m[6] = "";
    if (d.kind == K_TUYA && d.ver) snprintf_P(m, sizeof m, PSTR("v3.%d"), d.ver % 10);
    jsonStr(out, d.kind == K_MIIO ? d.model.c_str() : m);
    out += '}';
  }
  out += F("],\"found\":[");
  for (int i = 0; found && i < foundCount; i++) {
    if (i) out += ',';
    itemJson(out, found[i].kind, found[i].id, found[i].ip, found[i].name);
    out += '}';
  }
  out += F("]}");
}
