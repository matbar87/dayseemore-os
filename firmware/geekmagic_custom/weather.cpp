#include "weather.h"
#include "lang.h"
#include <ArduinoJson.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266WiFi.h>
#include <time.h>
#include "screen.h"
#include "settings.h"
#include "pstr.h"

namespace {

WeatherData wx;
String err;
bool changed = true;
bool force = true;
uint32_t lastAttemptMs = 0, lastOkMs = 0;
int lastYday = -1;  // doba (czas urządzenia) ostatniego pobrania: po północy "jutro" to już dziś
bool everOk = false;

// "2026-12-17T07:38" -> minuty od północy
int isoMinutes(const char* s) {
  if (!s) return -1;
  const char* t = strchr(s, 'T');
  if (!t) return -1;
  return atoi(t + 1) * 60 + atoi(t + 4);
}

// GET + parsowanie z filtrem (ograniczenie zużycia RAM). Zwraca pusty String przy sukcesie.
String fetch(const String& url, JsonDocument& doc, const JsonDocument& filter) {
  WiFiClient client;
  HTTPClient http;
  http.setTimeout(8000);
  http.useHTTP10(true);  // bez "chunked" - można parsować prosto ze strumienia
  if (!http.begin(client, url)) return Lang::pl ? String(F("nie można połączyć")) : String(F("cannot connect"));
  const int code = http.GET();
  String e;
  if (code != HTTP_CODE_OK) {
    e = code < 0 ? HTTPClient::errorToString(code) : String(F("HTTP ")) + code;
  } else {
    DeserializationError de = deserializeJson(doc, http.getStream(), DeserializationOption::Filter(filter));
    if (de) e = String(F("JSON: ")) + de.c_str();
  }
  http.end();
  return e;
}

void update() {
  char ll[48];
  snprintf_P(ll, sizeof ll, PSTR("latitude=%.4f&longitude=%.4f"), settings.lat, settings.lon);

  String url = F("http://api.open-meteo.com/v1/forecast?");
  url += ll;
  url += F("&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,weather_code,"
           "pressure_msl,wind_speed_10m,wind_direction_10m"
           "&daily=temperature_2m_max,temperature_2m_min,sunrise,sunset,uv_index_max,weather_code,"
           "precipitation_probability_max,precipitation_sum,wind_speed_10m_max"
           "&hourly=temperature_2m,precipitation_probability&timezone=auto&forecast_days=3&wind_speed_unit=kmh");
  JsonDocument filter;
  filter["current"] = true;
  filter["daily"] = true;
  filter["hourly"]["temperature_2m"] = true;
  filter["hourly"]["precipitation_probability"] = true;
  JsonDocument doc;
  String e = fetch(url, doc, filter);
  if (e.length()) {
    err = (Lang::pl ? String(F("pogoda: ")) : String(F("weather: "))) + e;
    changed = true;
    return;
  }
  JsonObject cur = doc["current"];
  JsonObject day = doc["daily"];
  if (cur.isNull() || cur["temperature_2m"].isNull()) {
    err = Lang::pl ? F("pogoda: niepełna odpowiedź") : F("weather: incomplete response");
    changed = true;
    return;
  }
  WeatherData n;
  n.valid = true;
  n.temp = cur["temperature_2m"] | 0.0f;
  n.feels = cur["apparent_temperature"] | n.temp;
  n.humidity = cur["relative_humidity_2m"] | 0;
  n.isDay = (cur["is_day"] | 1) == 1;
  n.code = cur["weather_code"] | 0;
  n.pressure = cur["pressure_msl"] | 0.0f;
  n.wind = cur["wind_speed_10m"] | 0.0f;
  n.windDir = cur["wind_direction_10m"] | 0;
  n.tmax = day["temperature_2m_max"][0] | n.temp;
  n.tmin = day["temperature_2m_min"][0] | n.temp;
  n.sunrise = isoMinutes(day["sunrise"][0] | "");
  n.sunset = isoMinutes(day["sunset"][0] | "");
  n.uvMax = day["uv_index_max"][0].isNull() ? -1.0f : day["uv_index_max"][0].as<float>();
  // Godziny w "hourly" zaczynają się o 00:00 dziś (czas lokalny miejsca).
  // Szansa opadów dziś: maksimum od bieżącej godziny (wg "current.time" miejsca) do 23:00.
  JsonArray pops = doc["hourly"]["precipitation_probability"];
  const int nowMin = isoMinutes(cur["time"] | "");
  for (int h = nowMin >= 0 ? nowMin / 60 : 24; h < 24 && h < (int)pops.size(); h++)
    if (!pops[h].isNull()) n.popToday = max(n.popToday, pops[h].as<int>());
  // Jutro i pojutrze.
  JsonArray hourly = doc["hourly"]["temperature_2m"];
  for (int d = 0; d < 2; d++) {
    DayForecast& f = n.days[d];
    const int i = d + 1;
    if (day["temperature_2m_max"][i].isNull() || day["temperature_2m_min"][i].isNull()) continue;
    f.valid = true;
    f.tmax = day["temperature_2m_max"][i];
    f.tmin = day["temperature_2m_min"][i];
    f.code = day["weather_code"][i] | 3;
    f.pop = day["precipitation_probability_max"][i].isNull() ? -1 : day["precipitation_probability_max"][i].as<int>();
    f.precip = day["precipitation_sum"][i] | 0.0f;
    f.windMax = day["wind_speed_10m_max"][i] | 0.0f;
    float sum = 0;
    int cnt = 0;
    for (int h = i * 24 + 9; h <= i * 24 + 18; h++) {
      if (h < (int)hourly.size() && !hourly[h].isNull()) {
        sum += hourly[h].as<float>();
        cnt++;
      }
    }
    f.hasDay = cnt > 0;
    f.tday = cnt ? sum / cnt : 0;
  }
  doc.clear();

  // Jakość powietrza (CAMS) - opcjonalna; brak danych nie jest błędem.
  url = F("http://air-quality-api.open-meteo.com/v1/air-quality?");
  url += ll;
  url += F("&current=european_aqi,pm2_5,pm10,nitrogen_dioxide,ozone&hourly=european_aqi&forecast_days=2&timezone=auto");
  JsonDocument f2;
  f2["current"] = true;
  f2["hourly"]["european_aqi"] = true;
  if (fetch(url, doc, f2).length() == 0 && !doc["current"]["european_aqi"].isNull()) {
    JsonObject ac = doc["current"];
    n.aqi = ac["european_aqi"].as<int>();
    n.pm25 = ac["pm2_5"] | -1.0f;
    n.pm10 = ac["pm10"] | -1.0f;
    n.no2 = ac["nitrogen_dioxide"] | -1.0f;
    n.o3 = ac["ozone"] | -1.0f;
    // Prognoza godzinowa od bieżącej godziny (tablica zaczyna się o 00:00 dziś czasu miejsca).
    JsonArray ah = doc["hourly"]["european_aqi"];
    const int am = isoMinutes(ac["time"] | "");
    if (am >= 0) {
      for (int i = 0; i < WeatherData::AQ_HOURS; i++) {
        const int h = am / 60 + i;
        if (h >= (int)ah.size() || ah[h].isNull()) continue;
        n.aqiNext[i] = ah[h].as<int>();
        if (n.bestAqi < 0 || n.aqiNext[i] < n.bestAqi) {
          n.bestAqi = n.aqiNext[i];
          n.bestHour = h % 24;
        }
      }
    }
  }
  wx = n;
  err = "";
  everOk = true;
  lastOkMs = millis();
  changed = true;
}

}  // namespace

void Weather::loop() {
  if (WiFi.status() != WL_CONNECTED || !settings.locationSet()) return;
  const uint32_t interval = (uint32_t)settings.wxInterval * 60000UL;
  // po błędzie ponawiaj co minutę, aż do zwykłego interwału
  const uint32_t retry = err.length() ? min<uint32_t>(60000UL, interval) : interval;
  // Nowa doba: prognoza "jutro/pojutrze" i min/max "dziś" są nieaktualne - pobierz od razu.
  const time_t now = time(nullptr);
  int yday = -1;
  if (now > 1600000000) {
    struct tm t;
    localtime_r(&now, &t);
    yday = t.tm_yday;
  }
  const bool newDay = yday >= 0 && lastYday >= 0 && yday != lastYday;
  if (!force && !newDay && lastAttemptMs != 0 && millis() - lastAttemptMs < retry) return;
  force = false;
  if (yday >= 0) lastYday = yday;
  lastAttemptMs = millis();
  update();
}

void Weather::refreshNow(bool newLocation) {
  force = true;
  if (newLocation) {
    wx.valid = false;
    err = "";
    changed = true;
  }
}

const WeatherData& Weather::data() { return wx; }
const String& Weather::lastError() { return err; }
uint32_t Weather::updatedAgoSec() { return everOk ? (millis() - lastOkMs) / 1000 : UINT32_MAX; }

bool Weather::consumeChanged() {
  const bool c = changed;
  changed = false;
  return c;
}

void Weather::toJson(String& out) {
  char b[480];
  const WeatherData& w = wx;
  snprintf_P(b, sizeof b, PSTR("{\"valid\":%s,\"temp\":%.1f,\"feels\":%.1f,\"tmin\":%.1f,\"tmax\":%.1f,\"humidity\":%d,"
           "\"wind\":%.1f,\"wind_dir\":%d,\"wind_dir_txt\":\"%s\",\"pressure\":%.0f,\"code\":%d,\"desc\":\"%s\","
           "\"is_day\":%s,\"sunrise\":%d,\"sunset\":%d,\"aqi\":%d,\"aqi_txt\":\"%s\",\"pm25\":%.1f,\"pm10\":%.1f,"
           "\"uv\":%.1f,\"pop\":%d,\"ago\":%ld,"),
           w.valid ? "true" : "false", w.temp, w.feels, w.tmin, w.tmax, w.humidity, w.wind, w.windDir,
           Screen::windDirection(w.windDir), w.pressure, w.code, Screen::weatherDescription(w.code),
           w.isDay ? "true" : "false", w.sunrise, w.sunset, w.aqi, Screen::aqiCategory(w.aqi), w.pm25, w.pm10,
           w.uvMax, w.popToday, everOk ? (long)updatedAgoSec() : -1L);
  out = b;
  out += F("\"days\":[");
  for (int d = 0; d < 2; d++) {
    const DayForecast& f = w.days[d];
    snprintf_P(b, sizeof b, PSTR("%s{\"valid\":%s,\"code\":%d,\"desc\":\"%s\",\"tmin\":%.1f,\"tmax\":%.1f,\"tday\":%s,\"pop\":%d,"
             "\"precip\":%.1f,\"wind\":%.0f}"),
             d ? "," : "", f.valid ? "true" : "false", f.code, Screen::weatherDescription(f.code), f.tmin, f.tmax,
             f.hasDay ? String(f.tday, 1).c_str() : "null", f.pop, f.precip, f.windMax);
    out += b;
  }
  snprintf_P(b, sizeof b, PSTR("],\"no2\":%.1f,\"o3\":%.1f,\"best_h\":%d,\"best_aqi\":%d,\"aqi_next\":["), w.no2, w.o3,
             w.bestHour, w.bestAqi);
  out += b;
  for (int i = 0; i < WeatherData::AQ_HOURS; i++) {
    if (i) out += ',';
    out += w.aqiNext[i];
  }
  out += F("],\"error\":\"");
  for (char c : err) {
    if (c == '"' || c == '\\') out += '\\';
    out += c;
  }
  out += F("\"}");
}
