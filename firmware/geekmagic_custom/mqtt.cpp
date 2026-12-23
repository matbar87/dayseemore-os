#include "mqtt.h"
#include <ArduinoJson.h>
#include <ESP8266WiFi.h>
#include <memory>
#include <new>
#include "actions.h"
#include "cards.h"
#include "config.h"
#include "http_json.h"
#include "lang.h"
#include "mqtt_proto.h"
#include "notify.h"
#include "pomodoro.h"
#include "settings.h"
#include "text_util.h"
#include "timers.h"
#include "ui.h"
#include "pstr.h"

namespace {

const uint16_t KEEP_ALIVE = 60;
const size_t RX_MAX = 900;       // największa wiadomość (karta z wykresem to ok. 400 B)

// Pamięć zajęta tylko przy włączonym MQTT.
struct Link {
  WiFiClient tcp;
  uint8_t buf[RX_MAX + 1];
  MqttProto::Parser in{buf, RX_MAX};
  bool ready = false;            // broker przyjął połączenie
  int announce = 0;              // następna encja do ogłoszenia
  uint32_t rxMs = 0, pingMs = 0, stateMs = 0;
  uint32_t stateKey = 0;
};
Link* link_ = nullptr;
uint32_t nextTryMs = 0, backoffMs = 0;
char error[64] = "";

const char SCREENS[SCR_COUNT][10] PROGMEM = {"weather", "timer", "stopwatch", "calendar", "forecast", "next", "pomodoro", "mail",
                                             "air", "rates", "tasks", "reminders", "day", "network", "card", "rain",
                                             "module1", "module2", "module3", "module4", "module5", "module6", "module7", "module8"};

String uid() {
  char b[20];
  snprintf_P(b, sizeof b, PSTR("dayseemore_%06x"), ESP.getChipId());
  return b;
}

String base() { return String(F("dayseemore/")) + settings.hostname; }

void drop(const char* why) {
  if (link_) {
    link_->tcp.stop();
    delete link_;
    link_ = nullptr;
  }
  if (why) {
    TextUtil::copy(error, sizeof error, why);
    backoffMs = constrain(backoffMs * 2, 5000UL, 300000UL);
    nextTryMs = millis() + backoffMs;
  }
}

bool send(const uint8_t* p, size_t n) {
  return n && link_->tcp.write(p, n) == n;
}

bool publish(const String& topic, const String& payload, bool retain) {
  uint8_t head[128];
  return send(head, MqttProto::publishHead(head, sizeof head, topic.c_str(), payload.length(), retain)) &&
         (!payload.length() || send(reinterpret_cast<const uint8_t*>(payload.c_str()), payload.length()));
}

// Encje Home Assistant. "~" to baza tematów; reszta pól jest wspólna (patrz announce()).
struct Entity {
  char comp[8];
  char id[12];
  char pl[28], en[24];
  char extra[132];
};
#define VAL(f) "\"stat_t\":\"~/state\",\"val_tpl\":\"{{value_json." f "}}\""
const Entity ENTITIES[] PROGMEM = {
    {"select", "screen", "Ekran", "Screen", "\"cmd_t\":\"~/set/screen\"," VAL("screen") ",\"ops\":["},
    {"number", "brightness", "Jasność", "Brightness", "\"cmd_t\":\"~/set/brightness\"," VAL("brightness") ",\"unit_of_meas\":\"%\",\"min\":0,\"max\":100"},
    {"switch", "rotation", "Rotacja ekranów", "Screen rotation", "\"cmd_t\":\"~/set/rotation\"," VAL("rotation")},
    {"notify", "notify", "Powiadomienie", "Notification", "\"cmd_t\":\"~/set/notify\""},
    {"button", "tm_start", "Minutnik: start", "Timer: start", "\"cmd_t\":\"~/set/timer\",\"pl_prs\":\"start\""},
    {"button", "tm_stop", "Minutnik: wyłącz alarm", "Timer: stop the alarm", "\"cmd_t\":\"~/set/timer\",\"pl_prs\":\"dismiss\""},
    {"button", "po_start", "Pomodoro: start", "Pomodoro: start", "\"cmd_t\":\"~/set/pomodoro\",\"pl_prs\":\"start\""},
    {"button", "po_pause", "Pomodoro: pauza", "Pomodoro: pause", "\"cmd_t\":\"~/set/pomodoro\",\"pl_prs\":\"pause\""},
    {"sensor", "timer", "Minutnik", "Timer", VAL("timer")},
    {"sensor", "pomodoro", "Pomodoro", "Pomodoro", VAL("pomodoro")},
    {"sensor", "rssi", "Sygnał Wi-Fi", "Wi-Fi signal", VAL("rssi") ",\"dev_cla\":\"signal_strength\",\"unit_of_meas\":\"dBm\",\"ent_cat\":\"diagnostic\""},
};
const int ENTITY_COUNT = sizeof ENTITIES / sizeof ENTITIES[0];

bool announce(int i) {
  std::unique_ptr<Entity> e(new (std::nothrow) Entity);
  if (!e) return true;  // pomijamy: następne połączenie spróbuje jeszcze raz
  memcpy_P(e.get(), &ENTITIES[i], sizeof *e);
  String p;
  p.reserve(720);
  p = F("{\"~\":\"");
  p += base();
  p += F("\",\"avty_t\":\"~/status\",\"name\":\"");
  p += Lang::pl ? e->pl : e->en;
  p += F("\",\"uniq_id\":\"");
  p += uid();
  p += '_';
  p += e->id;
  p += F("\",\"dev\":{\"ids\":\"");
  p += uid();
  p += F("\",\"name\":");
  TextUtil::jsonEsc(p, settings.hostname.c_str());
  p += F(",\"mdl\":\"SmallTV Ultra\",\"sw\":\"" FW_NAME " " FW_VERSION "\",\"cu\":\"http://");
  p += WiFi.localIP().toString();
  p += F("/\"},");
  p += e->extra;
  if (i == 0) {  // lista ekranów do wyboru
    for (int s = 0; s < SCR_COUNT; s++) {
      if (s) p += ',';
      p += '"';
      p += FPSTR(SCREENS[s]);
      p += '"';
    }
    p += ']';
  }
  p += '}';
  return publish(String(F("homeassistant/")) + e->comp + '/' + uid() + '/' + e->id + F("/config"), p, true);
}

// Stan: po każdej zmianie, a dla poziomu sygnału co minutę.
bool sendState() {
  TimerView t;
  Timers::timerView(t);
  PomoView p;
  Pomodoro::view(p);
  const uint8_t tm = t.alarm ? 3 : t.paused ? 2 : t.active ? 1 : 0;
  const uint8_t po = p.phase == POMO_IDLE ? 0 : !p.running ? 1 : p.phase == POMO_WORK ? 2 : 3;
  const uint32_t key = 1 + Ui::current() + (settings.brightness << 5) + ((uint32_t)settings.rotation << 12) + ((uint32_t)tm << 13) + ((uint32_t)po << 15);
  if (key == link_->stateKey && millis() - link_->stateMs < 60000UL) return true;
  link_->stateKey = key;
  link_->stateMs = millis();
  static const char TIMER[][8] PROGMEM = {"idle", "running", "paused", "alarm"};
  static const char POMO[][8] PROGMEM = {"idle", "paused", "focus", "break"};
  String s = F("{\"screen\":\"");
  s += FPSTR(SCREENS[Ui::current()]);
  s += F("\",\"brightness\":");
  s += settings.brightness;
  s += F(",\"rotation\":\"");
  s += settings.rotation ? F("ON") : F("OFF");
  s += F("\",\"timer\":\"");
  s += FPSTR(TIMER[tm]);
  s += F("\",\"pomodoro\":\"");
  s += FPSTR(POMO[po]);
  s += F("\",\"rssi\":");
  s += WiFi.RSSI();
  s += '}';
  return publish(base() + F("/state"), s, true);
}

void setAndSave(const __FlashStringHelper* key, const String& v) {
  const String before = String(settings.brightness) + settings.rotation;
  bool restart;
  settings.apply(key, v, restart);
  if (before != String(settings.brightness) + settings.rotation) settings.save();
}

void command(const char* what, const char* payload, bool retained) {
  const bool card = !strcmp_P(what, PSTR("card"));
  // Zachowane polecenie broker powtarza przy każdym połączeniu: sens ma to tylko dla treści karty.
  if (retained && !card) return;
  JsonDocument doc;
  const char* err = nullptr;
  if (card) {
    if (!parseJson(payload, doc)) err = RS("card: JSON?");
    else err = Cards::put(doc.as<JsonVariantConst>());
  } else if (!strcmp_P(what, PSTR("notify"))) {
    if (*payload != '{' || !parseJson(payload, doc)) {
      doc.clear();
      doc["message"] = payload;
    }
    err = Notify::push(doc.as<JsonVariantConst>(), RS("Home Assistant"));
  } else if (!strcmp_P(what, PSTR("screen"))) {
    int id = isdigit((uint8_t)*payload) ? atoi(payload) : -1;
    for (int i = 0; i < SCR_COUNT; i++)
      if (!strcmp_P(payload, SCREENS[i])) id = i;
    Ui::show(id);
  } else if (!strcmp_P(what, PSTR("brightness"))) {
    setAndSave(F("brightness"), payload);
  } else if (!strcmp_P(what, PSTR("rotation"))) {
    setAndSave(F("rot"), !strcasecmp_P(payload, PSTR("ON")) || !strcmp_P(payload, PSTR("1")) ? "1" : "0");
  } else {
    Actions::run(what, payload);
  }
  if (err) TextUtil::copy(error, sizeof error, err);
}

void connect() {
  link_ = new (std::nothrow) Link;
  if (!link_) return drop(TR("za mało pamięci", "not enough memory"));
  link_->tcp.setTimeout(1500);  // na tyle najwyżej staje ekran, gdy brokera nie ma w sieci
  if (!link_->tcp.connect(settings.mqttHost.c_str(), settings.mqttPort)) return drop(TR("broker nie odpowiada", "the broker does not answer"));
  link_->tcp.setNoDelay(true);
  link_->rxMs = link_->pingMs = millis();
  uint8_t pkt[340];
  const size_t n = MqttProto::connect(pkt, sizeof pkt, uid().c_str(), settings.mqttUser.c_str(), settings.mqttPass.c_str(),
                                      (base() + F("/status")).c_str(), KEEP_ALIVE);
  if (!send(pkt, n)) drop(TR("nie można wysłać danych", "cannot send data"));
}

// Zwraca false, gdy trzeba się rozłączyć (powód już zapisany przez drop()).
bool receive() {
  while (link_->tcp.available()) {
    if (!link_->in.feed(link_->tcp.read())) {
      if (link_->in.broken()) return drop(RS("MQTT?")), false;
      continue;
    }
    link_->rxMs = millis();
    const MqttProto::Parser& in = link_->in;
    if (in.type() == MqttProto::CONNACK) {
      const uint8_t code = in.length() == 2 ? in.body()[1] : 255;
      if (code) {
        drop(code == 4 || code == 5 ? TR("zły użytkownik lub hasło", "wrong user or password") : TR("broker odrzucił połączenie", "the broker refused the connection"));
        return false;
      }
      link_->ready = true;
      backoffMs = 0;
      error[0] = 0;
      uint8_t pkt[128];
      if (!send(pkt, MqttProto::subscribe(pkt, sizeof pkt, 1, (base() + F("/set/#")).c_str())) ||
          !publish(base() + F("/status"), F("online"), true)) {
        drop(TR("nie można wysłać danych", "cannot send data"));
        return false;
      }
    } else if (in.type() == MqttProto::PUBLISH) {
      const char *topic, *payload;
      const bool retained = in.retained();
      if (!link_->in.message(topic, payload)) continue;
      const size_t skip = base().length() + 5;  // "<baza>/set/"
      if (strlen(topic) > skip) command(topic + skip, payload, retained);
      return true;  // jedna wiadomość na obieg pętli
    }
  }
  return true;
}

}  // namespace

void Mqtt::loop() {
  if (!settings.mqttHost.length()) {
    if (link_) restart();
    return;
  }
  if (WiFi.status() != WL_CONNECTED) return drop(nullptr);
  if (!link_) {
    if ((int32_t)(millis() - nextTryMs) >= 0) connect();
    return;
  }
  if (!receive()) return;
  const uint32_t now = millis();
  if (!link_->tcp.connected()) return drop(link_->ready ? TR("broker zamknął połączenie", "the broker closed the connection") : TR("broker odrzucił połączenie", "the broker refused the connection"));
  if (now - link_->rxMs > (link_->ready ? KEEP_ALIVE * 1500UL : 10000UL)) return drop(TR("broker nie odpowiada", "the broker does not answer"));
  if (!link_->ready) return;
  bool ok = true;
  if (link_->announce < ENTITY_COUNT) ok = announce(link_->announce++);  // po jednej na obieg
  else ok = sendState();
  // Ping także wtedy, gdy stale coś wysyłamy: tylko odpowiedź na niego (QoS 0 nie ma potwierdzeń) mówi, że broker żyje.
  if (ok && now - link_->pingMs > KEEP_ALIVE * 500UL) {
    link_->pingMs = now;
    const uint8_t ping[] = {0xC0, 0};
    ok = send(ping, sizeof ping);
  }
  if (!ok) drop(TR("nie można wysłać danych", "cannot send data"));
}

void Mqtt::restart() {
  if (link_ && link_->ready) {
    publish(base() + F("/status"), F("offline"), true);
    const uint8_t bye[] = {0xE0, 0};
    send(bye, sizeof bye);
  }
  drop(nullptr);
  error[0] = 0;
  backoffMs = 0;
  nextTryMs = millis();
}

void Mqtt::toJson(String& out) {
  out = F("{\"on\":");
  out += settings.mqttHost.length() ? "true" : "false";
  out += F(",\"connected\":");
  out += link_ && link_->ready ? "true" : "false";
  out += F(",\"base\":");
  TextUtil::jsonEsc(out, base().c_str());
  out += F(",\"error\":");
  TextUtil::jsonEsc(out, error);
  out += '}';
}
