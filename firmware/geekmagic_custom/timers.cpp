#include "timers.h"
#include "settings.h"
#include <time.h>

namespace {

const time_t TIME_VALID = 1600000000;

// --- minutnik ręczny (odmierzany millis(), działa także bez synchronizacji czasu) ---
bool tmRunning = false;
uint32_t tmStartMs = 0;      // millis() przy (wznowieniu) startu
uint32_t tmElapsedMs = 0;    // czas odliczony przed pauzą
bool tmUsed = false;         // był uruchomiony od ostatniego zerowania

// --- minutnik do terminu ---
time_t tmTarget = -1;        // najbliższy termin (cache)

// --- alarm ---
bool alarm = false;
uint32_t alarmStartMs = 0;

// --- stoper od terminu: ostatnie i najbliższe wystąpienie (cache) ---
time_t swPrev = -1, swNext = -1;
bool swCacheValid = false;

// --- stoper ręczny ---
bool swRunning = false;
uint32_t swStartMs = 0, swElapsedMs = 0;

time_t now() { return time(nullptr); }
bool timeValid() { return now() > TIME_VALID; }

long manualRemaining() {
  uint32_t elapsed = tmElapsedMs + (tmRunning ? millis() - tmStartMs : 0);
  const long total = (long)settings.tmDuration * 1000L;
  return elapsed >= (uint32_t)total ? 0 : (total - (long)elapsed + 999) / 1000;
}

void startAlarm() {
  alarm = true;
  alarmStartMs = millis();
}

void fmtWhen(char* buf, size_t n, time_t t) {
  struct tm a, b;
  const time_t nw = now();
  localtime_r(&t, &a);
  localtime_r(&nw, &b);
  if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday) snprintf(buf, n, "dziś %02d:%02d", a.tm_hour, a.tm_min);
  else if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday + 1) snprintf(buf, n, "jutro %02d:%02d", a.tm_hour, a.tm_min);
  else snprintf(buf, n, "%02d.%02d %02d:%02d", a.tm_mday, a.tm_mon + 1, a.tm_hour, a.tm_min);
}

}  // namespace

void Timers::onSettingsChanged() {
  tmTarget = -1;  // przelicz przy następnym loop()
  swCacheValid = false;
  if (settings.tmMode != 0) { tmRunning = false; tmElapsedMs = 0; tmUsed = false; }
  if (settings.swMode != 0) { swRunning = false; swElapsedMs = 0; }
}

void Timers::loop() {
  // Minutnik ręczny dobiegł końca
  if (settings.tmMode == 0 && tmRunning && manualRemaining() == 0) {
    tmRunning = false;
    tmElapsedMs = (uint32_t)settings.tmDuration * 1000UL;
    startAlarm();
  }
  // Minutnik do terminu: alarm dokładnie w chwili terminu, potem kolejne wystąpienie
  if (settings.tmMode == 1 && timeValid()) {
    const time_t nw = now();
    if (tmTarget < 0) tmTarget = settings.tmAt.next(nw);
    if (tmTarget > 0 && nw >= tmTarget) {
      if (nw - tmTarget < 120) startAlarm();  // nie alarmuj o terminie sprzed wyłączenia urządzenia
      tmTarget = settings.tmAt.next(nw);
    }
  }
  if (alarm && millis() - alarmStartMs > (uint32_t)settings.alarmSeconds * 1000UL) alarm = false;
}

void Timers::timerStart() {
  if (settings.tmMode != 0) return;
  if (manualRemaining() == 0) tmElapsedMs = 0;  // po zakończeniu start od nowa
  if (!tmRunning) {
    tmRunning = true;
    tmUsed = true;
    tmStartMs = millis();
  }
  alarm = false;
}

void Timers::timerPause() {
  if (!tmRunning) return;
  tmElapsedMs += millis() - tmStartMs;
  tmRunning = false;
}

void Timers::timerReset() {
  tmRunning = false;
  tmElapsedMs = 0;
  tmUsed = false;
  alarm = false;
}

bool Timers::alarmActive() { return alarm; }
void Timers::dismissAlarm() { alarm = false; }

bool Timers::timerActive() {
  if (alarm) return true;
  if (settings.tmMode == 0) return tmRunning || (tmUsed && manualRemaining() > 0);
  return tmTarget > 0;
}

void Timers::timerView(TimerView& v) {
  v = TimerView();
  v.name = settings.tmName.c_str();
  v.alarm = alarm;
  char hm[24];
  if (settings.tmMode == 0) {
    const long d = settings.tmDuration;
    v.remaining = manualRemaining();
    v.total = d;
    v.active = tmRunning;
    v.paused = !tmRunning && tmUsed && v.remaining > 0;
    snprintf(v.info, sizeof v.info, "ustawiono %02ld:%02ld:%02ld", d / 3600, (d / 60) % 60, d % 60);
    if (tmRunning) snprintf(v.status, sizeof v.status, "Odliczanie");
    else if (v.paused) snprintf(v.status, sizeof v.status, "Pauza");
    else if (tmUsed) snprintf(v.status, sizeof v.status, "Koniec");
    else snprintf(v.status, sizeof v.status, "Gotowy - start w panelu");
  } else {
    settings.tmAt.describe(v.info, sizeof v.info);
    if (!timeValid()) {
      snprintf(v.status, sizeof v.status, "Czekam na synchronizację czasu");
    } else if (tmTarget > 0) {
      v.remaining = (long)(tmTarget - now());
      v.active = true;
      fmtWhen(hm, sizeof hm, tmTarget);
      snprintf(v.status, sizeof v.status, "Do terminu: %s", hm);
    } else {
      v.remaining = 0;
      snprintf(v.status, sizeof v.status, "Termin minął");
    }
  }
}

void Timers::swStart() {
  if (settings.swMode != 0 || swRunning) return;
  swRunning = true;
  swStartMs = millis();
}

void Timers::swPause() {
  if (!swRunning) return;
  swElapsedMs += millis() - swStartMs;
  swRunning = false;
}

void Timers::swReset() {
  swRunning = false;
  swElapsedMs = 0;
}

bool Timers::swActive() {
  if (settings.swMode == 0) return swRunning || swElapsedMs > 0;
  return true;
}

void Timers::swView(StopwatchView& v) {
  v = StopwatchView();
  v.name = settings.swName.c_str();
  char hm[24];
  if (settings.swMode == 0) {
    v.elapsed = (long)((swElapsedMs + (swRunning ? millis() - swStartMs : 0)) / 1000);
    v.running = swRunning;
    v.paused = !swRunning && swElapsedMs > 0;
    snprintf(v.status, sizeof v.status, "%s", swRunning ? "Liczy" : (v.paused ? "Pauza" : "Gotowy - start w panelu"));
    snprintf(v.info, sizeof v.info, "tryb ręczny");
    return;
  }
  settings.swAt.describe(v.info, sizeof v.info);
  if (!timeValid()) {
    snprintf(v.status, sizeof v.status, "Czekam na synchronizację czasu");
    return;
  }
  const time_t nw = now();
  if (!swCacheValid || (swNext > 0 && nw >= swNext)) {
    swPrev = settings.swAt.previous(nw);
    swNext = settings.swAt.next(nw);
    swCacheValid = true;
  }
  const time_t prev = swPrev;
  if (prev > 0) {
    v.running = true;
    v.elapsed = (long)(nw - prev);
    fmtWhen(hm, sizeof hm, prev);
    snprintf(v.status, sizeof v.status, "Liczy od %s", hm);
  } else {
    const time_t nx = swNext;
    v.waiting = nx > 0;
    v.untilStart = nx > 0 ? (long)(nx - nw) : 0;
    snprintf(v.status, sizeof v.status, "do startu");
  }
}

void Timers::stateJson(String& out) {
  TimerView t;
  StopwatchView s;
  timerView(t);
  swView(s);
  out = "{\"timer\":{\"active\":";
  out += t.active ? "true" : "false";
  out += ",\"paused\":";
  out += t.paused ? "true" : "false";
  out += ",\"alarm\":";
  out += t.alarm ? "true" : "false";
  out += ",\"remaining\":";
  out += t.remaining;
  out += ",\"status\":\"";
  out += t.status;
  out += "\",\"info\":\"";
  out += t.info;
  out += "\"},\"stopwatch\":{\"running\":";
  out += s.running ? "true" : "false";
  out += ",\"paused\":";
  out += s.paused ? "true" : "false";
  out += ",\"waiting\":";
  out += s.waiting ? "true" : "false";
  out += ",\"elapsed\":";
  out += s.waiting ? s.untilStart : s.elapsed;
  out += ",\"status\":\"";
  out += s.status;
  out += "\",\"info\":\"";
  out += s.info;
  out += "\"}}";
}
