#include "rain.h"
#include <ESP8266WiFi.h>
#include <time.h>
#include "http_json.h"
#include "lang.h"
#include "rain_calc.h"
#include "settings.h"
#include "text_util.h"
#include "ui.h"
#include "pstr.h"

namespace {
RainData rain;
String err;
bool force = true;
uint32_t lastAttemptMs = 0;

void update() {
  char url[224];
  // Wartość z godziny T to opad z 15 minut przed T (tak samo śnieg, w cm).
  snprintf_P(url, sizeof url,
             PSTR("http://api.open-meteo.com/v1/forecast?latitude=%s&longitude=%s"
                  "&minutely_15=precipitation,snowfall&forecast_minutely_15=12&timeformat=unixtime"),
             NUM(settings.lat, 4), NUM(settings.lon, 4));
  JsonDocument filter, doc;
  filter["minutely_15"] = true;
  err = httpJson(url, doc, filter);
  if (err.length()) return;
  JsonObjectConst m = doc["minutely_15"];
  JsonArrayConst mm = m["precipitation"], snow = m["snowfall"];
  const long long t0 = m["time"][0] | 0LL;
  if (!t0 || mm.size() < RainView::BARS + 1u) {
    err = Lang::pl ? F("niepełna odpowiedź") : F("incomplete response");
    return;
  }
  rain = RainData();
  rain.valid = true;
  rain.start = t0 - 900;
  for (int i = 0; i < RainData::N; i++) {
    const float v = mm[i] | 0.0f;
    rain.mm10[i] = v >= 25 ? 250 : (uint8_t)lroundf(v * 10);
    if ((snow[i] | 0.0f) >= v * 0.35f && v > 0) rain.snow |= 1 << i;  // 0,7 cm śniegu = 1 mm wody; połowa opadu
  }
}
}  // namespace

void Rain::loop() {
  if (WiFi.status() != WL_CONNECTED || !settings.locationSet() || time(nullptr) < 1600000000) return;
  if (!settings.scrEnabled[SCR_RAIN] && Ui::current() != SCR_RAIN) return;
  const uint32_t every = err.length() ? 120000UL : 900000UL;
  if (!force && millis() - lastAttemptMs < every) return;
  force = false;
  lastAttemptMs = millis();
  update();
}

void Rain::refreshNow() {
  force = true;
  rain.valid = false;
}

bool Rain::expected() {
  RainView v;
  view(v);
  return v.startMin >= 0;
}

void Rain::view(RainView& v) { RainCalc::view(rain, (long long)time(nullptr), v); }

const String& Rain::lastError() { return err; }

void Rain::toJson(String& out) {
  RainView v;
  view(v);
  char b[80];
  snprintf_P(b, sizeof b, PSTR("{\"valid\":%s,\"start\":%d,\"end\":%d,\"open\":%s,\"snow\":%s,\"mm\":["), v.valid ? "true" : "false",
             v.startMin, v.endMin, v.open ? "true" : "false", v.snow ? "true" : "false");
  out = b;
  for (int i = 0; i < RainView::BARS; i++) {
    if (i) out += ',';
    out += v.mm10[i];
  }
  out += F("],\"error\":");
  TextUtil::jsonEsc(out, err.c_str());
  out += '}';
}
