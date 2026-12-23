#include <Arduino.h>
#include "lang.h"
// Dayseemore OS - własny firmware dla GeekMagic SmallTV Ultra (SMART DISPLAY FIRMWARE).
//
// Najważniejsza zasada: urządzenie ZAWSZE musi dać się zaktualizować przez WiFi.
//  - strona /update jest dostępna w każdym trybie (normalnym, AP, ratunkowym),
//  - gdy WiFi nie działa -> punkt dostępowy "Dayseemore-Setup" (http://192.168.4.1),
//  - powtarzające się awarie -> tryb ratunkowy (bez ekranu/aplikacji, tylko WiFi + OTA),
//  - nie modyfikujemy plików oryginalnego firmware w LittleFS ani układu pamięci flash.

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <time.h>

#include "actions.h"
#include "calendar.h"
#include "cards.h"
#include "config.h"
#include "display.h"
#include "http_json.h"
#include "mdns.h"
#include "mqtt.h"
#include "notify.h"
#include "ota.h"
#include "panel_file.h"
#include "rain.h"
#include "safe_boot.h"
#include "screen.h"
#include "settings.h"
#include "stock_fw.h"
#include "themes.h"
#include "timers.h"
#include "ui.h"
#include "weather.h"
#include "web_auth.h"
#include "web_form.h"
#include "web_pages.h"
#include "boot.h"
#include "photos.h"
#include "pomodoro.h"
#include "fx.h"
#include "netstat.h"
#include "reminders.h"
#include "pstr.h"

static ESP8266WebServer server(80);
static DNSServer dns;
static bool rescueMode = false;
static bool apMode = false;
static uint32_t wifiStart = 0;
static String staSsid, staPass;   // sieć, z którą łączy się STA
static bool staPaused = false;     // STA wstrzymane, bo ktoś korzysta z awaryjnego AP
static uint32_t apIdleSince = 0;   // od kiedy nikt nie jest podłączony do AP
static uint32_t staPausedAt = 0, staResumedAt = 0;
static uint32_t restartAt = 0;  // != 0: zaplanowany restart (po wysłaniu odpowiedzi)

// ---------------------------------------------------------------- Wi-Fi

static void startAp() {
  if (apMode) return;
  apMode = true;
  WiFi.mode(settings.noWifi && !rescueMode ? WIFI_AP : WIFI_AP_STA);  // STA dalej próbuje w tle
  WiFi.softAP(FALLBACK_AP_SSID);
  dns.start(53, "*", WiFi.softAPIP());  // captive portal: każda domena -> 192.168.4.1
}

static void startWifi() {
  WiFi.persistent(false);  // nie nadpisuj danych WiFi zapisanych przez SDK/stock
  WiFi.hostname(settings.hostname);
  if (settings.noWifi) {  // po resecie fabrycznym bez zachowania Wi-Fi: od razu punkt dostępowy
    startAp();
    return;
  }
  // Kolejność: nasza konfiguracja -> dane zapisane przez SDK (stock) -> /wifi.json stocku.
  // Zapamiętujemy je, bo po WiFi.disconnect() (wstrzymanie STA) SDK zapomina bieżącą konfigurację.
  WiFi.mode(WIFI_STA);  // przed odczytem konfiguracji SDK (przy wyłączonym STA bywa pusta)
  struct station_config sdk;
  memset(&sdk, 0, sizeof sdk);
  String sdkSsid, sdkPass;
  if (wifi_station_get_config_default(&sdk)) {
    char n[33] = {0};  // pola SDK nie muszą kończyć się zerem
    memcpy(n, sdk.ssid, 32);
    sdkSsid = n;
    char p[65] = {0};
    memcpy(p, sdk.password, 64);
    sdkPass = p;
  }
  if (!sdkSsid.length()) {
    sdkSsid = WiFi.SSID();
    sdkPass = WiFi.psk();
  }
  if (settings.ownWifi) {
    staSsid = settings.ssid;
    staPass = settings.pass;
  } else if (sdkSsid.length()) {
    staSsid = sdkSsid;
    staPass = sdkPass;
  } else {
    staSsid = settings.ssid;
    staPass = settings.pass;
  }
  if (staSsid.length()) WiFi.begin(staSsid.c_str(), staPass.c_str());
  wifiStart = millis();
}

static void applyTz() {
  configTime(settings.tz.length() ? settings.tz.c_str() : DEFAULT_TZ, "pool.ntp.org", "time.google.com");
}

// ---------------------------------------------------------------- pomocnicze

static void jsonStr(String& out, const char* s) {
  out += '"';
  for (; *s; s++) {
    const char c = *s;
    if (c == '"' || c == '\\') {
      out += '\\';
      out += c;
    } else if ((uint8_t)c >= 0x20) {
      out += c;
    }
  }
  out += '"';
}

static bool auth() {
  if (WebAuth::check(server)) return true;
  WebAuth::request(server);
  return false;
}

static void sendJson(const String& j) {
  server.sendHeader(F("Cache-Control"), F("no-store"));
  server.send(200, F("application/json"), j);
}

static void sendOk() { sendJson(F("{\"ok\":true}")); }

// ---------------------------------------------------------------- API

static void handleState() {
  if (!auth()) return;
  const time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  char clock[24];
  snprintf_P(clock, sizeof clock, PSTR("%04d-%02d-%02d %02d:%02d:%02d"), t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
             t.tm_hour, t.tm_min, t.tm_sec);
  const bool connected = WiFi.status() == WL_CONNECTED;

  String j;
  j.reserve(4200);
  j = F("{\"fw\":\"" FW_NAME "\",\"version\":\"" FW_VERSION "\",\"rescue\":");
  jsonStr(j, rescueMode ? SafeBoot::reason() : "");
  j += F(",\"connected\":");
  j += connected ? "true" : "false";
  j += F(",\"ap\":");
  j += apMode ? "true" : "false";
  j += F(",\"ap_ssid\":\"" FALLBACK_AP_SSID "\",\"wifi\":");
  jsonStr(j, connected ? WiFi.SSID().c_str() : "");
  j += F(",\"ip\":\"");
  j += connected ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  j += F("\",\"rssi\":");
  j += connected ? WiFi.RSSI() : 0;
  j += F(",\"uptime\":");
  j += millis() / 1000;
  j += F(",\"heap\":");
  j += ESP.getFreeHeap();
  j += F(",\"time_valid\":");
  j += now > 1600000000 ? "true" : "false";
  j += F(",\"time\":\"");
  j += clock;
  j += F("\",\"screen\":");
  j += Ui::current();
  j += F(",\"brightness_now\":");
  j += Display::brightness();
  j += F(",\"weather\":");
  String part;
  Weather::toJson(part);
  j += part;
  j += F(",\"timers\":");
  Timers::stateJson(part);
  j += part;
  j += F(",\"calendar\":");
  Calendar::toJson(part);
  j += part;
  j += F(",\"pomodoro\":");
  Pomodoro::stateJson(part);
  j += part;
  j += F(",\"fx\":");
  Fx::toJson(part);
  j += part;
  j += F(",\"reminders\":");
  Reminders::stateJson(part);
  j += part;
  j += F(",\"net\":");
  NetStat::toJson(part);
  j += part;
  j += F(",\"cards\":");
  Cards::toJson(part);
  j += part;
  j += F(",\"rain\":");
  Rain::toJson(part);
  j += part;
  j += F(",\"mqtt\":");
  Mqtt::toJson(part);
  j += part;
  j += '}';
  sendJson(j);
}

static void handleSettingsGet() {
  if (!auth()) return;
  String j;
  settings.toJson(j);
  sendJson(j);
}

// Formularz panelu: dowolny podzbiór pól. nosave=1 -> tylko podgląd na ekranie (np. kolory podczas wybierania).
static void handleSettingsPost() {
  if (!auth()) return;
  const float lat0 = settings.lat, lon0 = settings.lon;
  const String tz0 = settings.tz;
  bool needRestart = false, timersChanged = false, calChanged = false, mqttChanged = false;
  String unknown;
  for (int i = 0; i < server.args(); i++) {
    const String k = server.argName(i);
    if (k == "nosave" || k == "plain") continue;
    if (!settings.apply(k, server.arg(i), needRestart)) {
      if (unknown.length()) unknown += ',';
      unknown += k;
      continue;
    }
    if (k.startsWith("tm_") || k.startsWith("sw_")) timersChanged = true;
    if ((k.startsWith("cal_") && k != "cal_cycle") || k == "mail_en" || k == "tasks_en" || k == "cards_en") calChanged = true;
    if (k.startsWith("mqtt_") || k == "hostname") mqttChanged = true;
    if (k == "fx_codes") Fx::refreshNow();
    if (k == "cards_en" && !settings.cardsEn) Cards::fromScript(JsonVariantConst());  // znikają od razu
  }
  const bool save = !server.hasArg("nosave");
  if (save && !settings.save()) {
    server.send(500, F("application/json"), F("{\"ok\":false,\"error\":\"Nie udało się zapisać ustawień\"}"));
    return;
  }
  if (save) SafeBoot::rememberAdmin(settings.adminPass);
  if (timersChanged) Timers::onSettingsChanged();
  if (calChanged) Calendar::refreshNow();
  if (mqttChanged) Mqtt::restart();
  const bool moved = !(settings.lat == lat0 || (isnan(settings.lat) && isnan(lat0))) ||
                     !(settings.lon == lon0 || (isnan(settings.lon) && isnan(lon0)));
  if (moved) {
    Weather::refreshNow(true);
    Rain::refreshNow();
  }
  if (settings.tz != tz0) applyTz();
  Ui::redraw();

  String j = F("{\"ok\":true,\"restart\":");
  j += needRestart && save ? "true" : "false";
  j += F(",\"ignored\":");
  jsonStr(j, unknown.c_str());
  j += '}';
  sendJson(j);
  if (needRestart && save) restartAt = millis() + 800;
}

static void handleThemes() {
  String j = "[";
  char buf[200];
  for (int i = 0; i < THEME_PRESET_COUNT; i++) {
    const Theme& t = THEME_PRESETS[i].t;
    snprintf_P(buf, sizeof buf, PSTR("%s{\"name\":\"%s\",\"c_bg\":\"#%06lX\",\"c_card\":\"#%06lX\",\"c_text\":\"#%06lX\","
             "\"c_muted\":\"#%06lX\",\"c_accent\":\"#%06lX\",\"c_cold\":\"#%06lX\",\"c_warm\":\"#%06lX\"}"),
             i ? "," : "", THEME_PRESETS[i].name, (unsigned long)t.bg, (unsigned long)t.card, (unsigned long)t.text,
             (unsigned long)t.muted, (unsigned long)t.accent, (unsigned long)t.cold, (unsigned long)t.warm);
    j += buf;
  }
  j += ']';
  server.sendHeader(F("Cache-Control"), F("max-age=3600"));
  server.send(200, F("application/json"), j);
}

static void handleScan() {
  if (!auth()) return;
  const int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_FAILED || n == WIFI_SCAN_RUNNING) {
    if (n == WIFI_SCAN_FAILED) WiFi.scanNetworks(true);  // asynchronicznie; panel odpyta ponownie
    sendJson(F("{\"scanning\":true}"));
    return;
  }
  String j = F("{\"scanning\":false,\"networks\":[");
  int shown = 0;
  for (int i = 0; i < n && shown < 25; i++) {
    const String ssid = WiFi.SSID(i);
    if (!ssid.length()) continue;
    bool dup = false;  // ta sama sieć z kilku punktów dostępowych: pokaż raz
    for (int k = 0; k < i && !dup; k++) dup = WiFi.SSID(k) == ssid;
    if (dup) continue;
    if (shown++) j += ',';
    j += F("{\"ssid\":");
    jsonStr(j, ssid.c_str());
    j += F(",\"rssi\":");
    j += WiFi.RSSI(i);
    j += F(",\"open\":");
    j += WiFi.encryptionType(i) == ENC_TYPE_NONE ? "true" : "false";
    j += '}';
  }
  j += F("]}");
  WiFi.scanDelete();
  sendJson(j);
}

// Zrzut bieżącego ekranu jako BMP 16 bit (RGB565). Ekran rysowany jest ponownie pasami po 16 linii do sprite'a,
// bo pamięci obrazu ST7789 nie da się odczytać (brak linii MISO), a cały ekran (115 KB) nie zmieści się w RAM.
// Obraz to dokładnie widoczna część matrycy: bez linii zasłoniętych przez obudowę.
static void handleScreenshot() {
  if (!auth()) return;
  if (rescueMode) {
    server.send(404, F("text/plain"), F("tryb ratunkowy"));
    return;
  }
  Screen::style.window(settings.shiftY);
  const int W = 240, H = Screen::style.bottom - Screen::style.top, STRIP = 16;
  TftCanvas* strip = TftCanvas::newLayer(W, STRIP);
  if (!strip) {
    server.send(503, F("text/plain"), F("za mało pamięci"));
    return;
  }
  // Nagłówek BMP: BITMAPINFOHEADER + maski BI_BITFIELDS, wysokość ujemna = wiersze od góry.
  uint8_t hdr[66] = {'B', 'M'};
  auto put32 = [&](int off, uint32_t v) {
    for (int i = 0; i < 4; i++) hdr[off + i] = (v >> (8 * i)) & 0xFF;
  };
  put32(2, sizeof hdr + W * H * 2);
  put32(10, sizeof hdr);
  put32(14, 40);
  put32(18, W);
  put32(22, (uint32_t)-H);
  hdr[26] = 1;
  hdr[28] = 16;
  put32(30, 3);  // BI_BITFIELDS
  put32(34, W * H * 2);
  put32(54, 0xF800);
  put32(58, 0x07E0);
  put32(62, 0x001F);

  server.sendHeader(F("Cache-Control"), F("no-store"));
  server.setContentLength(sizeof hdr + W * H * 2);
  server.send(200, F("image/bmp"), "");
  server.sendContent(reinterpret_cast<const char*>(hdr), sizeof hdr);
  std::unique_ptr<uint8_t[]> rowBuf(new (std::nothrow) uint8_t[W * 2]);
  if (!rowBuf) {
    Display::canvas().deleteLayer(strip);
    return;  // nagłówek już wysłany; przeglądarka dostanie niepełny obraz
  }
  uint8_t* row = rowBuf.get();
  for (int y0 = 0; y0 < H && server.client().connected(); y0 += STRIP) {
    strip->rect(0, 0, W, STRIP, 0);
    ShiftedCanvas sc(*strip, y0 + Screen::style.top);
    Ui::render(sc);
    for (int y = 0; y < STRIP && y0 + y < H; y++) {
      for (int x = 0; x < W; x++) {
        const uint16_t c = strip->pixel(x, y);
        row[2 * x] = c & 0xFF;
        row[2 * x + 1] = c >> 8;
      }
      server.sendContent(reinterpret_cast<const char*>(row), W * 2);
    }
    yield();
  }
  Display::canvas().deleteLayer(strip);
}

// /api/timer, /api/stopwatch, /api/pomodoro: polecenie w polu "a".
static void handleAction() {
  if (!auth()) return;
  if (Actions::run(server.uri().c_str() + 5, server.arg("a"))) return sendOk();
  server.send(400, F("text/plain"), F("a=start|pause|reset|dismiss|skip"));
}

// Treść zapytania: JSON albo zwykły formularz (pola jako napisy).
static bool bodyTo(JsonDocument& doc) {
  if (server.hasArg("plain") && server.arg("plain").startsWith("{")) return parseJson(server.arg("plain").c_str(), doc);
  for (int i = 0; i < server.args(); i++)
    if (server.argName(i) != "plain") doc[server.argName(i)] = server.arg(i);
  return true;
}

static void sendResult(const char* err) {
  if (!err) return sendOk();
  String j = F("{\"ok\":false,\"error\":");
  jsonStr(j, err);
  j += '}';
  server.send(400, F("application/json"), j);
}

// Panel -> urządzenie -> skrypt Apps Script (token zna tylko urządzenie i panel).
static void calendarProxy(const String& query) {
  String body, err;
  if (Calendar::rawRequest(query, body, err)) {
    sendJson(body);
    return;
  }
  String j = F("{\"error\":");
  jsonStr(j, err.c_str());
  j += '}';
  sendJson(j);
}

// Trasy API w tabeli we flash zamiast server.on(): każda trasa server.on() to kilka obiektów
// na stercie (~100 B), a RAM jest potrzebny na HTTPS. Trasy z wysyłaniem plików (Ota, StockFw)
// zostają przy server.on().
struct Route {
  char path[24];
  HTTPMethod method;
  void (*fn)();
};
constexpr Route ROUTES[] PROGMEM = {
    // Panel z pamięci plików; bez pasującego pliku: strona z obrazu firmware, która go zainstaluje.
    {"/", HTTP_GET, []() {
        if (!auth()) return;
        if (PanelFile::ok()) PanelFile::send(server);
        else Ota::sendPage();
      }},
    {"/style.css", HTTP_GET, []() { server.send_P(200, PSTR("text/css"), PAGE_CSS); }},
    {"/api/state", HTTP_GET, handleState},
    {"/api/settings", HTTP_GET, handleSettingsGet},
    {"/api/settings", HTTP_POST, handleSettingsPost},
    {"/api/themes", HTTP_GET, handleThemes},
    {"/api/scan", HTTP_GET, handleScan},
    {"/api/screen.bmp", HTTP_GET, handleScreenshot},
    {"/api/screen", HTTP_POST, []() {
        if (!auth()) return;
        Ui::show(server.arg("id").toInt());
        sendOk();
      }},
    {"/api/brightness", HTTP_POST, []() {  // podgląd suwaka (bez zapisu)
        if (!auth()) return;
        Ui::previewBrightness(server.arg("v").toInt());
        sendOk();
      }},
    {"/api/colortest", HTTP_POST, []() {
        if (!auth()) return;
        Ui::colorTest(15);
        sendOk();
      }},
    {"/api/weather/refresh", HTTP_POST, []() {
        if (!auth()) return;
        Weather::refreshNow(false);
        sendOk();
      }},
    {"/api/calendar/list", HTTP_GET, []() {
        if (!auth()) return;
        calendarProxy(F("&list=1"));
      }},
    {"/api/calendar/select", HTTP_POST, []() {
        if (!auth()) return;
        String ids = server.arg("ids"), enc;
        for (char ch : ids) {  // identyfikatory kalendarzy: litery, cyfry, @ . _ - # i przecinki
          if (isalnum((unsigned char)ch) || ch == '.' || ch == '_' || ch == '-' || ch == ',') enc += ch;
          else if (ch == '@') enc += F("%40");
          else if (ch == '#') enc += F("%23");
        }
        calendarProxy(String(F("&select=")) + enc);
        Calendar::refreshNow();
      }},
    {"/api/calendar/refresh", HTTP_POST, []() {
        if (!auth()) return;
        Calendar::refreshNow();
        sendOk();
      }},
    {"/api/timer", HTTP_POST, handleAction},
    {"/api/stopwatch", HTTP_POST, handleAction},
    {"/api/pomodoro", HTTP_POST, handleAction},
    {"/api/card", HTTP_POST, []() {
        if (!auth()) return;
        JsonDocument d;
        sendResult(bodyTo(d) ? Cards::put(d.as<JsonVariantConst>()) : TR("błąd w JSON", "invalid JSON"));
      }},
    {"/api/notify", HTTP_POST, []() {
        if (!auth()) return;
        if (server.arg("a") == "dismiss") {
          Notify::dismiss();
          return sendOk();
        }
        JsonDocument d;
        sendResult(bodyTo(d) ? Notify::push(d.as<JsonVariantConst>()) : TR("błąd w JSON", "invalid JSON"));
      }},
    {"/api/reminder", HTTP_POST, []() {
       if (!auth()) return;
       const String i = server.arg("i");
       if (i != "all" && (i.length() != 1 || i[0] < '0' || i[0] >= '0' + REMINDER_COUNT)) {
         server.send(400, F("text/plain"), F("i=0..5|all"));
         return;
       }
       Reminders::done(i == "all" ? -1 : i[0] - '0');
       sendOk();
     }},
    {"/api/fx/refresh", HTTP_POST, []() {
       if (!auth()) return;
       Fx::refreshNow();
       sendOk();
     }},
    {"/api/reboot", HTTP_POST, []() {
        if (!auth()) return;
        sendOk();
        restartAt = millis() + 500;
      }},
    {"/api/factory", HTTP_POST, []() {
        if (!auth()) return;
        if (!settings.factoryReset(server.arg("keepwifi") == "1")) {
          server.send(500, F("application/json"), F("{\"ok\":false,\"error\":\"Nie udało się zapisać ustawień\"}"));
          return;
        }
        sendOk();
        restartAt = millis() + 800;
      }},
};

class RouteTable : public esp8266webserver::RequestHandler<WiFiServer> {
 public:
  bool canHandle(HTTPMethod method, const String& uri) override { return find(method, uri) >= 0; }
  bool handle(ESP8266WebServer&, HTTPMethod method, const String& uri) override {
    const int i = find(method, uri);
    if (i < 0) return false;
    void (*fn)();
    memcpy_P(&fn, &ROUTES[i].fn, sizeof fn);
    fn();
    return true;
  }

 private:
  static int find(HTTPMethod method, const String& uri) {
    for (size_t i = 0; i < sizeof ROUTES / sizeof ROUTES[0]; i++) {
      HTTPMethod m;
      memcpy_P(&m, &ROUTES[i].method, sizeof m);
      if ((m == HTTP_ANY || m == method) && strcmp_P(uri.c_str(), ROUTES[i].path) == 0) return (int)i;
    }
    return -1;
  }
};

static void setupWeb() {
  server.addHandler(new RouteTable());
  WebAuth::setup(server);
  static const auto message = []() {
    if (!SafeBoot::deepRescue()) Ui::message(TR("Wgrywam firmware", "Installing firmware"), TR("nie wyłączaj zasilania", "do not unplug"), nullptr);
  };
  Ota::setup(server, message);
  PanelFile::setup(server);
  StockFw::setup(server, message);
  Boot::setup(server);
  Photos::setup(server);
  // Captive portal (telefony sprawdzają te adresy po połączeniu z AP) i nieznane ścieżki -> strona główna.
  server.onNotFound([]() {
    server.sendHeader(F("Location"), String(F("http://")) + server.client().localIP().toString() + '/');
    server.send(302, F("text/plain"), "");
  });
  server.begin();
}

// ---------------------------------------------------------------- setup / loop

void setup() {
  rescueMode = SafeBoot::begin();  // montuje też LittleFS (bez autoformatu!), chyba że tryb głęboki
  Boot::begin();
  if (rescueMode) Boot::giveUp();  // awarie nowej wersji: wraca poprzednia
  if (!SafeBoot::deepRescue()) {
    settings.load();
    SafeBoot::rememberAdmin(settings.adminPass);
  } else {
    settings.adminPass = SafeBoot::rememberedAdmin();  // głęboki tryb: same wartości domyślne + hasło
  }

  if (!SafeBoot::deepRescue()) {
    Display::begin();
    Screen::style.window(settings.shiftY);
    Display::canvas().setShift(Screen::style.top);
    Display::splash(TR("v" FW_VERSION " · łączenie z Wi-Fi...", "v" FW_VERSION " · connecting to Wi-Fi..."), settings.theme);
    Display::setBrightness(settings.brightness);
  }

  startWifi();
  if (rescueMode) startAp();  // w trybie ratunkowym AP od razu, niezależnie od STA
  setupWeb();
  applyTz();
  if (!rescueMode) {
    Pomodoro::begin();
    Reminders::begin();
    Ui::begin();
  }
}

void loop() {
  server.handleClient();
  if (apMode) dns.processNextRequest();
  Ota::loop();
  SafeBoot::loop();
  if (!rescueMode) Boot::loop();
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) ESP.restart();

  const bool connected = WiFi.status() == WL_CONNECTED;
  // Otwarty AP nie powinien wisieć bez potrzeby: wyłącz go, gdy STA działa i nikt nie jest podłączony.
  if (connected && apMode && !rescueMode && WiFi.softAPgetStationNum() == 0) {
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apMode = false;
  }
  if (!connected && !apMode && millis() - wifiStart > WIFI_CONNECT_TIMEOUT_MS) startAp();
  // ESP8266 ma jedno radio: gdy STA bez skutku szuka sieci, AP skacze po kanałach i telefon traci
  // połączenie. Gdy ktoś jest podłączony do AP, wstrzymujemy STA - najwyżej na 10 minut (telefon może
  // zostać podłączony do zapamiętanej sieci bez końca), potem STA próbuje co najmniej 2 minuty.
  // Wznawiamy też po 60 s bez klientów.
  if (apMode && !connected) {
    const bool clients = WiFi.softAPgetStationNum() > 0;
    if (clients) apIdleSince = millis();
    const bool mayPause = staResumedAt == 0 || millis() - staResumedAt > 120000UL;
    if (clients && !staPaused && mayPause && staSsid.length() && WiFi.getMode() == WIFI_AP_STA) {
      WiFi.setAutoReconnect(false);
      WiFi.disconnect(false);
      staPaused = true;
      staPausedAt = millis();
    } else if (staPaused && ((!clients && millis() - apIdleSince > 60000UL) || millis() - staPausedAt > 600000UL)) {
      staResumedAt = millis();
      staPaused = false;
      WiFi.setAutoReconnect(true);
      WiFi.begin(staSsid.c_str(), staPass.c_str());
    }
  }
  Mdns::loop();

  if (Ota::inProgress()) return;
  if (rescueMode) {
    if (!SafeBoot::deepRescue()) Ui::rescue();
    return;
  }
  Timers::loop();
  Pomodoro::loop();
  Weather::loop();
  Calendar::loop();
  Fx::loop();
  Rain::loop();
  Cards::loop();
  Notify::loop();
  Mqtt::loop();
  Reminders::loop();
  NetStat::loop();
  Ui::loop();
}
