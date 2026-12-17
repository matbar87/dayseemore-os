#include <Arduino.h>
// GeekMagic SmallTV Ultra - własny firmware (szkielet / proof of concept).
//
// Najważniejsza zasada: urządzenie ZAWSZE musi dać się zaktualizować przez WiFi.
//  - strona /update jest dostępna w każdym trybie (normalnym, AP, ratunkowym),
//  - gdy WiFi nie działa -> punkt dostępowy "GeekMagic-Setup" (http://192.168.4.1),
//  - powtarzające się awarie -> tryb ratunkowy (bez ekranu/aplikacji, tylko WiFi + OTA),
//  - nie modyfikujemy plików oryginalnego firmware w LittleFS ani układu pamięci flash.

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <ESP8266mDNS.h>
#include <DNSServer.h>
#include <LittleFS.h>
#include <time.h>

#include "config.h"
#include "safe_boot.h"
#include "settings.h"
#include "ota.h"
#include "display.h"
#include "web_pages.h"
#include "web_auth.h"

static ESP8266WebServer server(80);
static DNSServer dns;
static bool rescueMode = false;
static bool apMode = false;
static bool shownConnected = false;
static uint32_t wifiStart = 0;

static void startAp() {
  if (apMode) return;
  apMode = true;
  WiFi.mode(WIFI_AP_STA);  // STA dalej próbuje się łączyć w tle
  WiFi.softAP(FALLBACK_AP_SSID);
  dns.start(53, "*", WiFi.softAPIP());  // captive portal: każda domena -> 192.168.4.1
  if (!rescueMode) Display::showStatus(settings.hostname, WiFi.softAPIP().toString(), true);
}

static void startWifi() {
  WiFi.persistent(false);  // nie nadpisuj danych WiFi zapisanych przez SDK/stock
  WiFi.hostname(settings.hostname);
  WiFi.mode(WIFI_STA);
  // Kolejność: nasza konfiguracja -> dane zapisane przez SDK (stock) -> /wifi.json stocku.
  if (settings.ownWifi) {
    WiFi.begin(settings.ssid.c_str(), settings.pass.c_str());
  } else if (WiFi.SSID().length()) {
    WiFi.begin();
  } else if (settings.ssid.length()) {
    WiFi.begin(settings.ssid.c_str(), settings.pass.c_str());
  }
  wifiStart = millis();
}

static void handleSettingsPost() {
  if (!WebAuth::check(server)) return WebAuth::request(server);
  if (server.hasArg("ssid")) settings.ssid = server.arg("ssid");
  if (server.arg("pass").length()) settings.pass = server.arg("pass");
  if (server.arg("hostname").length()) settings.hostname = server.arg("hostname");
  if (server.hasArg("tz")) settings.tz = server.arg("tz");
  if (server.arg("admin").length()) settings.adminPass = server.arg("admin");
  if (server.hasArg("brightness")) settings.brightness = constrain(server.arg("brightness").toInt(), 0, 100);
  if (!settings.save()) {
    server.send(500, F("text/plain"), F("Nie udalo sie zapisac /custom/config.txt"));
    return;
  }
  server.send(200, F("text/html"), F("<meta http-equiv='refresh' content='15;URL=/'>Zapisano. Restart..."));
  delay(300);
  ESP.restart();
}

static String jsonEscape(const String& s) {
  String o;
  for (char c : s) {
    if (c == '"' || c == '\\') o += '\\';
    o += c;
  }
  return o;
}

static void setupWeb() {
  server.on(F("/"), HTTP_GET, []() { server.send_P(200, PSTR("text/html"), PAGE_INDEX); });
  server.on(F("/style.css"), HTTP_GET, []() { server.send_P(200, PSTR("text/css"), PAGE_CSS); });
  server.on(F("/api/settings"), HTTP_GET, []() {
    server.send(200, F("application/json"),
                String(F("{\"ssid\":\"")) + jsonEscape(settings.ssid) + F("\",\"hostname\":\"") +
                    jsonEscape(settings.hostname) + F("\",\"tz\":\"") + jsonEscape(settings.tz) +
                    F("\",\"brightness\":") + settings.brightness + F(",\"rescue\":\"") +
                    (rescueMode ? SafeBoot::reason() : "") + F("\"}"));
  });
  server.on(F("/api/settings"), HTTP_POST, handleSettingsPost);
  server.on(F("/api/brightness"), HTTP_GET, []() {
    if (!WebAuth::check(server)) return WebAuth::request(server);
    if (!rescueMode) Display::setBrightness(server.arg("v").toInt());
    server.send(204);
  });
  server.on(F("/api/reboot"), HTTP_POST, []() {
    if (!WebAuth::check(server)) return WebAuth::request(server);
    server.send(200, F("text/plain"), F("OK"));
    delay(200);
    ESP.restart();
  });
  server.on(F("/api/rescue"), HTTP_POST, []() {
    if (!WebAuth::check(server)) return WebAuth::request(server);
    server.send(200, F("text/plain"), F("OK"));
    delay(200);
    SafeBoot::rebootIntoRescue();
  });
  Ota::setup(server);
  // Captive portal (telefony sprawdzają te adresy po połączeniu z AP) i nieznane ścieżki -> strona główna.
  server.onNotFound([]() {
    server.sendHeader(F("Location"), String(F("http://")) + server.client().localIP().toString() + '/');
    server.send(302, F("text/plain"), "");
  });
  server.begin();
}

void setup() {
  rescueMode = SafeBoot::begin();  // montuje też LittleFS (bez autoformatu!)
  settings.load();

  if (!rescueMode) {
    Display::begin();
    Display::showMessage(F(FW_NAME), F("v" FW_VERSION), F("Laczenie z WiFi..."), 0x07FF /* cyan */);
    Display::setBrightness(settings.brightness);
  }

  startWifi();
  if (rescueMode) startAp();  // w trybie ratunkowym AP od razu, niezależnie od STA
  setupWeb();

  configTime(settings.tz.length() ? settings.tz.c_str() : DEFAULT_TZ, "pool.ntp.org", "time.google.com");
}

void loop() {
  server.handleClient();
  if (apMode) dns.processNextRequest();
  Ota::loop();
  SafeBoot::loop();

  const bool connected = WiFi.status() == WL_CONNECTED;
  // Otwarty AP nie powinien wisieć bez potrzeby: wyłącz go, gdy STA działa i nikt nie jest podłączony.
  if (connected && apMode && !rescueMode && WiFi.softAPgetStationNum() == 0) {
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apMode = false;
    shownConnected = false;
  }
  if (connected && !shownConnected) {
    shownConnected = true;
    if (!MDNS.isRunning()) {
      MDNS.begin(settings.hostname.c_str());
      MDNS.addService("http", "tcp", 80);
    }
    if (!rescueMode) Display::showStatus(settings.hostname, WiFi.localIP().toString(), apMode);
  }
  if (!connected && !apMode && millis() - wifiStart > WIFI_CONNECT_TIMEOUT_MS) startAp();
  if (connected) MDNS.update();

  if (!rescueMode && !Ota::inProgress()) Display::loop();
}
