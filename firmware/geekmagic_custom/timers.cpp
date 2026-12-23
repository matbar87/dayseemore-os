#include "timers.h"
#include "lang.h"
#include "settings.h"
#include <time.h>
#include "pstr.h"

namespace {

const time_t TIME_VALID = 1600000000;

// --- minutnik ręczny (odmierzany millis(), działa także bez synchronizacji czasu) ---
bool tmRunning = false;
uint32_t tmStartMs = 0;      // millis() przy (wznowieniu) startu
uint32_t tmElapsedMs = 0;    // czas odliczony przed pauzą
bool tmUsed = false;         // był uruchomiony od ostatniego zerowania

// --- minutnik do terminu ---
time_t tmTarget = -1;        // najbliższy termin (cache)

// --- minutnik z planowanym startem: ostatni i najbliższy start (cache) ---
time_t tmPrev = -1, tmNext = -1;
bool tmCacheValid = false;
time_t tmAlarmedEnd = -1;    // koniec odliczania, dla którego alarm już był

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

void updateStartCache(time_t nw) {
  if (tmCacheValid && !(tmNext > 0 && nw >= tmNext)) return;
  tmPrev = settings.tmAt.previous(nw);
  tmNext = settings.tmAt.next(nw);
  tmCacheValid = true;
}

// Tryb 2: sekundy do końca bieżącego odliczania (> 0 = trwa), 0/ujemne = nie trwa.
long plannedRemaining(time_t nw) {
  if (tmPrev <= 0) return 0;
  return (long)(tmPrev + settings.tmDuration - nw);
}

void fmtWhen(char* buf, size_t n, time_t t) {
  struct tm a, b;
  const time_t nw = now();
  localtime_r(&t, &a);
  localtime_r(&nw, &b);
  if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday)
    snprintf_P(buf, n, TRP("dziś %02d:%02d", "today %02d:%02d"), a.tm_hour, a.tm_min);
  else if (a.tm_year == b.tm_year && a.tm_yday == b.tm_yday + 1)
    snprintf_P(buf, n, TRP("jutro %02d:%02d", "tomorrow %02d:%02d"), a.tm_hour, a.tm_min);
  else if (Lang::pl) snprintf_P(buf, n, PSTR("%02d.%02d %02d:%02d"), a.tm_mday, a.tm_mon + 1, a.tm_hour, a.tm_min);
  else snprintf_P(buf, n, PSTR("%02d/%02d %02d:%02d"), a.tm_mon + 1, a.tm_mday, a.tm_hour, a.tm_min);
}

}  // namespace

void Timers::onSettingsChanged() {
  tmTarget = -1;  // przelicz przy następnym loop()
  tmCacheValid = false;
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
  // Planowany start: odliczanie rusza samo w terminie, alarm po upływie czasu
  if (settings.tmMode == 2 && timeValid()) {
    const time_t nw = now();
    updateStartCache(nw);
    const time_t end = tmPrev > 0 ? tmPrev + settings.tmDuration : -1;
    if (end > 0 && nw >= end && nw - end < 120 && tmAlarmedEnd != end) {
      tmAlarmedEnd = end;
      startAlarm();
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
  if (settings.tmMode == 2) return tmCacheValid && (tmNext > 0 || plannedRemaining(now()) > 0);
  return tmTarget > 0;
}

void Timers::timerView(TimerView& v) {
  v = TimerView();
  v.name = settings.tmName.length() ? settings.tmName.c_str() : (Lang::pl ? "Minutnik" : "Timer");
  v.alarm = alarm;
  char hm[24];
  if (settings.tmMode == 0) {
    const long d = settings.tmDuration;
    v.remaining = manualRemaining();
    v.total = d;
    v.active = tmRunning;
    v.paused = !tmRunning && tmUsed && v.remaining > 0;
    snprintf_P(v.info, sizeof v.info, TRP("ustawiono %02ld:%02ld:%02ld", "set to %02ld:%02ld:%02ld"), d / 3600, (d / 60) % 60, d % 60);
    if (tmRunning) snprintf_P(v.status, sizeof v.status, TRP("Odliczanie", "Counting down"));
    else if (v.paused) snprintf_P(v.status, sizeof v.status, TRP("Pauza", "Paused"));
    else if (tmUsed) snprintf_P(v.status, sizeof v.status, TRP("Koniec", "Finished"));
    else snprintf_P(v.status, sizeof v.status, TRP("Gotowy - start w panelu", "Ready - start in the panel"));
  } else if (settings.tmMode == 2) {
    const long d = settings.tmDuration;
    settings.tmAt.describe(v.info, sizeof v.info);
    v.total = d;
    v.remaining = d;
    if (!timeValid()) {
      snprintf_P(v.status, sizeof v.status, TRP("Synchronizacja czasu...", "Syncing time..."));
    } else {
      const time_t nw = now();
      updateStartCache(nw);
      const long rem = plannedRemaining(nw);
      if (rem > 0) {
        v.active = true;
        v.remaining = rem;
        snprintf_P(v.status, sizeof v.status, TRP("Odliczanie", "Counting down"));
      } else if (tmNext > 0) {
        fmtWhen(hm, sizeof hm, tmNext);
        snprintf_P(v.status, sizeof v.status, TRP("Start: %s", "Starts %s"), hm);
      } else {
        v.remaining = 0;
        snprintf_P(v.status, sizeof v.status, TRP("Termin minął", "Deadline passed"));
      }
    }
  } else {
    settings.tmAt.describe(v.info, sizeof v.info);
    if (!timeValid()) {
      snprintf_P(v.status, sizeof v.status, TRP("Synchronizacja czasu...", "Syncing time..."));
    } else if (tmTarget > 0) {
      v.remaining = (long)(tmTarget - now());
      v.active = true;
      fmtWhen(hm, sizeof hm, tmTarget);
      snprintf_P(v.status, sizeof v.status, TRP("Do terminu: %s", "Until %s"), hm);
    } else {
      v.remaining = 0;
      snprintf_P(v.status, sizeof v.status, TRP("Termin minął", "Deadline passed"));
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
  v.name = settings.swName.length() ? settings.swName.c_str() : (Lang::pl ? "Stoper" : "Stopwatch");
  char hm[24];
  if (settings.swMode == 0) {
    v.elapsed = (long)((swElapsedMs + (swRunning ? millis() - swStartMs : 0)) / 1000);
    v.running = swRunning;
    v.paused = !swRunning && swElapsedMs > 0;
    snprintf_P(v.status, sizeof v.status, PSTR("%s"), swRunning ? TR("Liczy", "Running") : v.paused ? TR("Pauza", "Paused") : TR("Gotowy - start w panelu", "Ready - start in the panel"));
    snprintf_P(v.info, sizeof v.info, TRP("tryb ręczny", "manual mode"));
    return;
  }
  settings.swAt.describe(v.info, sizeof v.info);
  if (!timeValid()) {
    snprintf_P(v.status, sizeof v.status, TRP("Synchronizacja czasu...", "Syncing time..."));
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
    snprintf_P(v.status, sizeof v.status, TRP("Liczy od %s", "Counting since %s"), hm);
  } else {
    const time_t nx = swNext;
    v.waiting = nx > 0;
    v.untilStart = nx > 0 ? (long)(nx - nw) : 0;
    snprintf_P(v.status, sizeof v.status, TRP("do startu", "until start"));
  }
}

void Timers::stateJson(String& out) {
  TimerView t;
  StopwatchView s;
  timerView(t);
  swView(s);
  out = "{\"timer\":{\"active\":";
  out += t.active ? "true" : "false";
  out += F(",\"paused\":");
  out += t.paused ? "true" : "false";
  out += F(",\"alarm\":");
  out += t.alarm ? "true" : "false";
  out += F(",\"remaining\":");
  out += t.remaining;
  out += F(",\"status\":\"");
  out += t.status;
  out += F("\",\"info\":\"");
  out += t.info;
  out += F("\"},\"stopwatch\":{\"running\":");
  out += s.running ? "true" : "false";
  out += F(",\"paused\":");
  out += s.paused ? "true" : "false";
  out += F(",\"waiting\":");
  out += s.waiting ? "true" : "false";
  out += F(",\"elapsed\":");
  out += s.waiting ? s.untilStart : s.elapsed;
  out += F(",\"status\":\"");
  out += s.status;
  out += F("\",\"info\":\"");
  out += s.info;
  out += F("\"}}");
}
