#include "calendar.h"
#include "lang.h"
#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <WiFiClientSecureBearSSL.h>
#include <time.h>
#include "google_roots.h"
#include "safe_boot.h"
#include "settings.h"
#include "pstr.h"

namespace {

CalendarData cal;
MailData mailData;
TasksData tasksData;
bool changed = true;
bool force = true;
uint32_t lastAttemptMs = 0, lastOkMs = 0;
bool everOk = false;
int lastYday = -1;
// Poprzedni start zakończył się awarią w trakcie połączenia TLS: kolejna próba dopiero po przerwie
// (10, 20 min), a po 3 awariach z rzędu - dopiero po ręcznym odświeżeniu (bez pętli restartów).
bool pausedAfterCrash = false;
uint32_t crashDelayMs = 0;
const uint32_t MAX_TLS_CRASHES = 3;
bool crashChecked = false;

// Znacznik w pamięci RTC na czas połączenia TLS (patrz SafeBoot::markRisky).
struct RiskGuard {
  RiskGuard() { SafeBoot::markRisky(SafeBoot::RISK_TLS); }
  ~RiskGuard() { SafeBoot::clearRisky(); }
};

const time_t TIME_VALID = 1600000000;

String urlEncode(const String& s) {
  static const char hex[] = "0123456789ABCDEF";
  String o;
  o.reserve(s.length() + 8);
  for (char c : s) {
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') {
      o += c;
    } else {
      o += '%';
      o += hex[(uint8_t)c >> 4];
      o += hex[(uint8_t)c & 15];
    }
  }
  return o;
}

void jsonEsc(String& out, const char* p) {
  out += '"';
  for (; *p; p++) {
    if (*p == '"' || *p == '\\') out += '\\';
    if ((uint8_t)*p >= 0x20) out += *p;
  }
  out += '"';
}

// Kopia napisu UTF-8 przycięta do n-1 bajtów bez rozcinania znaku wielobajtowego.
void utf8Copy(char* dst, size_t n, const char* src) {
  size_t len = strlen(src);
  if (len >= n) {
    len = n - 1;
    while (len > 0 && ((uint8_t)src[len] & 0xC0) == 0x80) len--;
  }
  memcpy(dst, src, len);
  dst[len] = 0;
}

void setError(const String& e) {
  snprintf_P(cal.error, sizeof cal.error, PSTR("%s"), e.c_str());
  changed = true;
}

enum Attempt { A_OK, A_FAIL, A_TOO_LARGE };

// Jedno połączenie HTTPS z buforem odbioru rx bajtów.
Attempt attempt(const String& query, String* raw, JsonDocument* doc, String& err, uint16_t rx, time_t now) {
  // TLS z buforem 16 KB potrzebuje ok. 36 KB: bufor odbioru (rx + 325 B w jednym kawałku), stos
  // BearSSL (6,2 KB), konteksty SSL/X.509 (6,5 KB), certyfikaty główne (~2,7 KB), bufory TCP
  // i HTTP oraz JSON. Brak pamięci w trakcie połączenia kończy się restartem, więc sprawdzamy
  // z zapasem i wolimy zgłosić błąd.
  const uint32_t heap = ESP.getFreeHeap(), block = ESP.getMaxFreeBlockSize();
  if (heap < rx + 19616u || block < rx + 3616u) {
    err = String(Lang::pl ? F("za mało pamięci na HTTPS (wolne ") : F("not enough memory for HTTPS (free ")) + heap +
          (Lang::pl ? F(" B, blok ") : F(" B, block ")) + block + F(" B)");
    return A_FAIL;
  }
  RiskGuard guard;
  BearSSL::X509List roots(GOOGLE_ROOTS);
  BearSSL::WiFiClientSecure client;
  client.setTrustAnchors(&roots);
  client.setX509Time(now);
  client.setBufferSizes(rx, 512);
  HTTPClient http;
  http.setTimeout(15000);
  http.useHTTP10(true);  // bez "chunked": JSON prosto ze strumienia
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setRedirectLimit(3);
  String url = settings.calUrl;
  url += url.indexOf('?') >= 0 ? '&' : '?';
  url += F("token=");
  url += urlEncode(settings.calToken);
  url += query;
  if (!http.begin(client, url)) {
    err = Lang::pl ? F("nieprawidłowy adres skryptu") : F("invalid script URL");
    return A_FAIL;
  }
  const int code = http.GET();
  bool ok = false;
  if (code != HTTP_CODE_OK) {
    if (code < 0) {
      err = HTTPClient::errorToString(code);
      char sslErr[64];
      if (client.getLastSSLError(sslErr, sizeof sslErr)) {
        err += F(" / TLS: ");
        err += sslErr;
      }
    } else {
      err = String(F("HTTP ")) + code;
      if (code == 401 || code == 403) err += Lang::pl ? F(" (dostęp do skryptu: „Każdy”?)") : F(" (script access: \"Anyone\"?)");
    }
  } else if (raw) {
    *raw = http.getString();
    ok = true;
  } else {
    JsonDocument filter;
    filter["error"] = true;
    filter["events"][0]["t"] = true;
    filter["events"][0]["s"] = true;
    filter["events"][0]["e"] = true;
    filter["events"][0]["a"] = true;
    filter["events"][0]["c"] = true;
    filter["mail"]["n"] = true;
    filter["mail"]["error"] = true;
    filter["mail"]["m"][0]["f"] = true;
    filter["mail"]["m"][0]["s"] = true;
    filter["tasks"] = true;  // mała struktura - bez filtrowania pól
    DeserializationError de = deserializeJson(*doc, http.getStream(), DeserializationOption::Filter(filter));
    if (de) err = String(Lang::pl ? F("odpowiedź nie jest JSON-em (") : F("response is not JSON (")) + de.c_str() +
                  (Lang::pl ? F(") - sprawdź adres /exec") : F(") - check the /exec URL"));
    else if (!(*doc)["error"].isNull()) err = String(Lang::pl ? F("skrypt: ") : F("script: ")) + (*doc)["error"].as<const char*>();
    else ok = true;
  }
  // Rekord TLS większy niż bufor - w trakcie uzgadniania albo w środku odpowiedzi (wtedy dane
  // są niepełne, nawet jeśli kod HTTP był 200).
  const bool tooLarge = client.getLastSSLError() == BR_ERR_TOO_LARGE;
  http.end();
  if (tooLarge && rx < 16384) return A_TOO_LARGE;
  return ok ? A_OK : A_FAIL;
}

// GET do skryptu (z przekierowaniem na script.googleusercontent.com). Wywołujący decyduje,
// czy zapisać surową odpowiedź (raw) czy ją sparsować (doc).
bool request(const String& query, String* raw, JsonDocument* doc, String& err) {
  if (!Calendar::configured()) {
    err = Lang::pl ? F("kalendarz nie jest skonfigurowany") : F("calendar is not configured");
    return false;
  }
  if (!settings.calUrl.startsWith(F("https://"))) {
    err = Lang::pl ? F("adres skryptu musi zaczynać się od https://") : F("script URL must start with https://");
    return false;
  }
  if (WiFi.status() != WL_CONNECTED) {
    err = Lang::pl ? F("brak Wi-Fi") : F("no Wi-Fi");
    return false;
  }
  const time_t now = time(nullptr);
  if (now < TIME_VALID) {
    err = Lang::pl ? F("brak synchronizacji czasu") : F("time not synchronized");
    return false;
  }
  // Najpierw mniejszy bufor odbioru (8 KB zamiast 16 KB): Google przy krótkich odpowiedziach
  // wysyła małe rekordy TLS. Gdyby rekord się nie zmieścił, BearSSL zgłasza błąd
  // (BR_ERR_TOO_LARGE - bez awarii), a wtedy próbujemy jeszcze raz z pełnym buforem 16 KB.
  static const uint16_t RX_SIZES[] = {8192, 16384};
  for (uint16_t rx : RX_SIZES) {
    const Attempt a = attempt(query, raw, doc, err, rx, now);
    if (a != A_TOO_LARGE) return a == A_OK;
    if (doc) doc->clear();
    if (raw) *raw = String();
  }
  return false;
}

uint32_t parseColor(const char* s) {
  if (!s || s[0] != '#' || strlen(s) < 7) return 0x7DD3FC;
  return strtoul(s + 1, nullptr, 16) & 0xFFFFFF;
}

void update() {
  // Lokalna doba (wg strefy urządzenia) - skrypt zwraca wydarzenia z tego zakresu.
  const time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  t.tm_hour = t.tm_min = t.tm_sec = 0;
  t.tm_isdst = -1;
  const time_t from = mktime(&t);
  t.tm_mday += 1;
  t.tm_isdst = -1;
  const time_t to = mktime(&t);

  String q = F("&from=");
  q += String((long)from);
  q += F("&to=");
  q += String((long)to);
  if (settings.mailEn) q += F("&mail=1");
  if (settings.tasksEn) q += F("&tasks=1");
  JsonDocument doc;
  String err;
  if (!request(q, nullptr, &doc, err)) {
    setError(err);
    return;
  }
  SafeBoot::riskSucceeded();
  // Bez tymczasowego CalendarData na stosie (0,8 KB - stos pętli ma tylko 4 KB).
  cal.configured = true;
  cal.valid = true;
  cal.error[0] = 0;
  cal.count = 0;
  for (JsonObject e : doc["events"].as<JsonArray>()) {
    if (cal.count >= CalendarData::MAX) break;
    CalEvent& x = cal.ev[cal.count++];
    utf8Copy(x.title, sizeof x.title, e["t"] | "");
    x.start = e["s"] | 0LL;
    x.end = e["e"] | 0LL;
    x.allDay = (e["a"] | 0) != 0;
    x.color = parseColor(e["c"] | "");
  }
  // Gmail: brak "mail" w odpowiedzi = skrypt bez obsługi poczty (stara wersja).
  JsonVariant m = doc["mail"];
  mailData.count = 0;
  mailData.valid = false;
  mailData.error[0] = 0;
  if (settings.mailEn) {
    if (m.isNull()) snprintf_P(mailData.error, sizeof mailData.error, TRP("wklej nową wersję skryptu", "paste the new script version"));
    else if (!m["error"].isNull()) utf8Copy(mailData.error, sizeof mailData.error, m["error"] | "?");
    else {
      mailData.valid = true;
      mailData.unread = m["n"] | 0;
      for (JsonObject x : m["m"].as<JsonArray>()) {
        if (mailData.count >= MailData::MAX) break;
        MailData::Item& it = mailData.m[mailData.count++];
        utf8Copy(it.from, sizeof it.from, x["f"] | "");
        utf8Copy(it.subj, sizeof it.subj, x["s"] | "");
      }
    }
  }
  // Google Tasks
  TasksData& td = tasksData;
  JsonVariant tk = doc["tasks"];
  td.valid = false;
  td.count = 0;
  td.error[0] = 0;
  if (settings.tasksEn) {
    if (tk.isNull()) snprintf_P(td.error, sizeof td.error, TRP("wklej nową wersję skryptu", "paste the new script version"));
    else if (!tk["error"].isNull()) utf8Copy(td.error, sizeof td.error, tk["error"] | "?");
    else {
      td.valid = true;
      td.open = tk["n"] | 0;
      td.overdue = tk["od"] | 0;
      td.today = tk["td"] | 0;
      for (JsonObject x : tk["i"].as<JsonArray>()) {
        if (td.count >= TasksData::MAX) break;
        TasksData::Item& it = td.items[td.count++];
        utf8Copy(it.title, sizeof it.title, x["t"] | "");
        it.overdue = (x["o"] | 0) != 0;
      }
      utf8Copy(td.nextTitle, sizeof td.nextTitle, tk["nx"]["t"] | "");
      td.nextDue = tk["nx"]["d"] | 0LL;
    }
  }
  everOk = true;
  lastOkMs = millis();
  changed = true;
}

}  // namespace

bool Calendar::configured() { return settings.calUrl.length() > 0 && settings.calToken.length() > 0; }

void Calendar::loop() {
  if (!configured()) {
    if (cal.configured || cal.valid) {
      // Bez "cal = CalendarData()": tymczasowy obiekt kopiowałby 0,8 KB wzorca trzymanego w RAM.
      cal.configured = false;
      cal.valid = false;
      cal.error[0] = 0;
      cal.count = 0;
      changed = true;
    }
    return;
  }
  if (!cal.configured) {
    cal.configured = true;
    changed = true;
  }
  if (!crashChecked) {
    crashChecked = true;
    if (SafeBoot::crashedIn() == SafeBoot::RISK_TLS) {
      char why[40];
      SafeBoot::crashText(why, sizeof why);
      const uint32_t n = SafeBoot::riskCrashes();
      if (n >= MAX_TLS_CRASHES) {
        pausedAfterCrash = true;
        setError(String(Lang::pl ? F("awaria pobierania (") : F("crash while fetching (")) + why +
                 (Lang::pl ? F(") - odśwież w panelu") : F(") - refresh in the panel")));
      } else {
        crashDelayMs = n * 600000UL;
        setError(String(Lang::pl ? F("awaria pobierania (") : F("crash while fetching (")) + why +
                 (Lang::pl ? F("), ponowię za ") : F("), retry in ")) + n * 10 + F(" min"));
      }
    }
  }
  if (pausedAfterCrash) return;
  if (crashDelayMs) {
    if (millis() < crashDelayMs) return;
    crashDelayMs = 0;
    force = true;
  }
  if (WiFi.status() != WL_CONNECTED) return;
  const time_t now = time(nullptr);
  if (now < TIME_VALID) return;
  struct tm t;
  localtime_r(&now, &t);
  if (t.tm_yday != lastYday) {  // nowa doba: nowe wydarzenia
    lastYday = t.tm_yday;
    force = true;
  }
  const uint32_t interval = (uint32_t)settings.calInterval * 60000UL;
  const uint32_t retry = cal.error[0] ? min<uint32_t>(120000UL, interval) : interval;
  if (!force && lastAttemptMs != 0 && millis() - lastAttemptMs < retry) return;
  force = false;
  lastAttemptMs = millis();
  cal.error[0] = 0;
  update();
}

void Calendar::refreshNow() {
  pausedAfterCrash = false;
  crashDelayMs = 0;
  crashChecked = true;
  force = true;
  cal.error[0] = 0;
  changed = true;
}

const CalendarData& Calendar::data() { return cal; }

const MailData& Calendar::mail() { return mailData; }

const TasksData& Calendar::tasks() { return tasksData; }

bool Calendar::consumeChanged() {
  const bool c = changed;
  changed = false;
  return c;
}

bool Calendar::rawRequest(const String& extraQuery, String& body, String& err) {
  return request(extraQuery, &body, nullptr, err);
}

void Calendar::toJson(String& out) {
  out = F("{\"configured\":");
  out += configured() ? "true" : "false";
  out += F(",\"valid\":");
  out += cal.valid ? "true" : "false";
  out += F(",\"ago\":");
  out += everOk ? (long)((millis() - lastOkMs) / 1000) : -1L;
  out += F(",\"error\":\"");
  for (const char* p = cal.error; *p; p++) {
    if (*p == '"' || *p == '\\') out += '\\';
    out += *p;
  }
  out += F("\",\"events\":[");
  char b[64];
  for (int i = 0; i < cal.count; i++) {
    const CalEvent& e = cal.ev[i];
    if (i) out += ',';
    out += F("{\"t\":\"");
    for (const char* p = e.title; *p; p++) {
      if (*p == '"' || *p == '\\') out += '\\';
      if ((uint8_t)*p >= 0x20) out += *p;
    }
    snprintf_P(b, sizeof b, PSTR("\",\"s\":%ld,\"e\":%ld,\"a\":%d,\"c\":\"#%06lX\"}"), (long)e.start, (long)e.end, e.allDay ? 1 : 0,
             (unsigned long)e.color);
    out += b;
  }
  out += F("],\"mail\":{\"on\":");
  out += settings.mailEn ? "true" : "false";
  out += F(",\"valid\":");
  out += mailData.valid ? "true" : "false";
  out += F(",\"n\":");
  out += mailData.unread;
  out += F(",\"error\":");
  jsonEsc(out, mailData.error);
  out += F(",\"m\":[");
  for (int i = 0; i < mailData.count; i++) {
    if (i) out += ',';
    out += F("{\"f\":");
    jsonEsc(out, mailData.m[i].from);
    out += F(",\"s\":");
    jsonEsc(out, mailData.m[i].subj);
    out += '}';
  }
  out += F("]},\"tasks\":{\"on\":");
  const TasksData& td = tasksData;
  out += settings.tasksEn ? "true" : "false";
  out += F(",\"valid\":");
  out += td.valid ? "true" : "false";
  out += F(",\"n\":");
  out += td.open;
  out += F(",\"od\":");
  out += td.overdue;
  out += F(",\"td\":");
  out += td.today;
  out += F(",\"error\":");
  jsonEsc(out, td.error);
  out += F(",\"nx\":");
  jsonEsc(out, td.nextTitle);
  out += F(",\"nd\":");
  out += (long)td.nextDue;
  out += F(",\"i\":[");
  for (int i = 0; i < td.count; i++) {
    if (i) out += ',';
    out += F("{\"t\":");
    jsonEsc(out, td.items[i].title);
    out += F(",\"o\":");
    out += td.items[i].overdue ? '1' : '0';
    out += '}';
  }
  out += F("]}}");
}
