#include "netstat.h"
#include "settings.h"
#include <ESP8266WiFi.h>
extern "C" {
#include <ping.h>
}

namespace {

const uint32_t PERIOD_MS = 20000;
const uint32_t TIMEOUT_MS = 2500;

NetData nd;
bool changed = true;
uint32_t lastStart = 0;
uint32_t upSinceMs = 0;          // od kiedy internet odpowiada (0 = nie odpowiada)

// Ping SDK działa asynchronicznie; wynik zapisuje wywołanie zwrotne (kontekst systemowy).
struct ping_option opts[2];  // osobno dla routera i internetu: SDK może jeszcze kończyć poprzedni ping
volatile int result = -2;        // -2 = w toku, -1 = brak odpowiedzi, >=0 = czas (ms)
int stage = 0;                   // 0 = bezczynnie, 1 = ping do routera, 2 = ping do internetu
uint32_t stageMs = 0;

void onRecv(void*, void* resp) {
  const struct ping_resp* r = static_cast<const struct ping_resp*>(resp);
  result = r->ping_err == -1 ? -1 : (int)r->resp_time;
}

bool startPing(IPAddress ip, int n) {
  struct ping_option& opt = opts[n];
  memset(&opt, 0, sizeof opt);
  opt.count = 1;
  opt.ip = (uint32_t)ip;
  opt.coarse_time = 1;
  ping_regist_recv(&opt, onRecv);
  result = -2;
  stageMs = millis();
  return ping_start(&opt);
}

void push(int ms) {
  if (nd.n == NetData::HIST) {
    memmove(nd.hist, nd.hist + 1, sizeof nd.hist[0] * (NetData::HIST - 1));
    nd.n--;
  }
  nd.hist[nd.n++] = ms;
  nd.lost = 0;
  for (int i = 0; i < nd.n; i++)
    if (nd.hist[i] < 0) nd.lost++;
}

}  // namespace

void NetStat::loop() {
  nd.wifi = WiFi.status() == WL_CONNECTED;
  if (!nd.wifi) {
    if (stage || upSinceMs) changed = true;
    stage = 0;
    upSinceMs = 0;
    nd.gwMs = nd.netMs = -1;
    return;
  }
  if (stage == 0) {
    if (!settings.installed(SCR_NET)) return;
    if (lastStart && millis() - lastStart < PERIOD_MS) return;
    lastStart = millis();
    nd.rssi = WiFi.RSSI();
    stage = startPing(WiFi.gatewayIP(), 0) ? 1 : 0;
    return;
  }
  // Wynik albo przekroczony czas (wywołanie zwrotne mogło nie nadejść).
  const bool timeout = millis() - stageMs > TIMEOUT_MS;
  if (result == -2 && !timeout) return;
  const int ms = result >= 0 ? result : -1;
  if (stage == 1) {
    nd.gwMs = ms;
    stage = startPing(IPAddress(1, 1, 1, 1), 1) ? 2 : 0;
    return;
  }
  nd.netMs = ms;
  push(ms);
  if (ms >= 0 && !upSinceMs) upSinceMs = millis() ? millis() : 1;
  if (ms < 0) upSinceMs = 0;
  nd.upSec = upSinceMs ? (long)((millis() - upSinceMs) / 1000) : -1;
  stage = 0;
  changed = true;
}

const NetData& NetStat::data() {
  nd.upSec = upSinceMs ? (long)((millis() - upSinceMs) / 1000) : -1;
  return nd;
}

bool NetStat::consumeChanged() {
  const bool c = changed;
  changed = false;
  return c;
}

void NetStat::toJson(String& out) {
  const NetData& d = data();
  char b[96];
  snprintf_P(b, sizeof b, PSTR("{\"wifi\":%s,\"rssi\":%d,\"gw\":%d,\"net\":%d,\"lost\":%d,\"up\":%ld,\"h\":["),
             d.wifi ? "true" : "false", d.rssi, d.gwMs, d.netMs, d.lost, d.upSec);
  out = b;
  for (int i = 0; i < d.n; i++) {
    if (i) out += ',';
    out += d.hist[i];
  }
  out += F("]}");
}
