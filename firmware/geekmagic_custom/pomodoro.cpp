#include "pomodoro.h"
#include <LittleFS.h>
#include <time.h>
#include "config.h"
#include "settings.h"
#include "schedule.h"

namespace {

const char STATS_FILE[] = OWN_DIR "/pomo.txt";
const int HIST = 7;  // poprzednie dni w statystykach

struct Day {
  uint32_t key = 0;   // RRRRMMDD (0 = jeszcze bez synchronizacji czasu)
  uint32_t done = 0;  // ukończone sesje skupienia
  uint32_t focus = 0; // sekundy skupienia
};

PomoPhase phase = POMO_IDLE;
bool running = false;
uint32_t phaseEndMs = 0;     // koniec fazy (gdy running)
uint32_t pausedMs = 0;       // pozostały czas fazy (gdy wstrzymana)
long phaseTotal = 0;         // s
uint32_t segStartMs = 0;     // początek nieodliczonego jeszcze odcinka skupienia
int cycle = 0;               // ukończone sesje w tym cyklu (długa przerwa co pomoEvery)
uint32_t seq = 0;
uint32_t flashUntil = 0;
uint32_t lastDayCheck = 0;
Day today;
Day hist[HIST];  // [0] wczoraj (ostatni zapisany dzień przed dzisiejszym)

long remainingMs() {
  if (!running) return (long)pausedMs;
  const int32_t r = (int32_t)(phaseEndMs - millis());
  return r > 0 ? r : 0;
}

// Dolicza do statystyk upływ czasu bieżącego odcinka skupienia (pełne sekundy).
void accrue() {
  if (phase != POMO_WORK || !running) return;
  const uint32_t s = (millis() - segStartMs) / 1000;
  today.focus += s;
  segStartMs += s * 1000;
}

void save() {
  File f = LittleFS.open(STATS_FILE, "w");
  if (!f) return;
  char line[40];
  snprintf_P(line, sizeof line, PSTR("%lu %lu %lu\n"), (unsigned long)today.key, (unsigned long)today.done,
             (unsigned long)today.focus);
  f.print(line);
  for (int i = 0; i < HIST; i++) {
    if (!hist[i].key) continue;
    snprintf_P(line, sizeof line, PSTR("%lu %lu %lu\n"), (unsigned long)hist[i].key, (unsigned long)hist[i].done,
               (unsigned long)hist[i].focus);
    f.print(line);
  }
  f.close();
}

uint32_t dayKey() {
  const time_t now = time(nullptr);
  if (now < 1600000000) return 0;
  struct tm t;
  localtime_r(&now, &t);
  return (uint32_t)(t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday;
}

// Nowa doba: dzisiejszy wynik przechodzi do historii.
void checkDay() {
  const uint32_t key = dayKey();
  if (!key || key == today.key) return;
  if (!today.key) {  // wynik sprzed synchronizacji czasu należy do dzisiaj
    today.key = key;
    return;
  }
  accrue();
  if (today.done || today.focus) {
    for (int i = HIST - 1; i > 0; i--) hist[i] = hist[i - 1];
    hist[0] = today;
  }
  today = Day();
  today.key = key;
  save();
}

long minutesOf(PomoPhase p) {
  if (p == POMO_WORK) return settings.pomoWork;
  if (p == POMO_LONG) return settings.pomoLong;
  return settings.pomoBreak;
}

void enter(PomoPhase p, bool run) {
  phase = p;
  phaseTotal = minutesOf(p) * 60L;
  running = run;
  pausedMs = phaseTotal * 1000UL;
  phaseEndMs = millis() + pausedMs;
  segStartMs = millis();
}

// Koniec fazy (completed = upłynął czas; false = pominięta przyciskiem).
void finish(bool completed) {
  accrue();
  PomoPhase next = POMO_WORK;
  if (phase == POMO_WORK) {
    next = POMO_BREAK;
    if (completed) {
      today.done++;
      cycle++;
      if (settings.pomoEvery > 0 && cycle % settings.pomoEvery == 0) next = POMO_LONG;
    }
  }
  enter(next, completed ? settings.pomoAuto : true);
  seq++;
  if (completed) flashUntil = millis() + 6000;
  save();
}

}  // namespace

void Pomodoro::begin() {
  File f = LittleFS.open(STATS_FILE, "r");
  if (!f) return;
  int n = 0;
  while (f.available() && n <= HIST) {
    const String l = f.readStringUntil('\n');
    long v[3];
    if (parseInts(l.c_str(), "  ", v, 3) != 3 || v[0] < 20000101 || v[0] > 30000101) continue;
    const unsigned long k = v[0], d = v[1], s = v[2];
    Day& x = n == 0 ? today : hist[n - 1];
    x.key = k;
    x.done = d;
    x.focus = s;
    n++;
  }
  f.close();
}

void Pomodoro::loop() {
  if (millis() - lastDayCheck >= 1000) {
    lastDayCheck = millis();
    checkDay();
  }
  if (phase != POMO_IDLE && running && remainingMs() == 0) finish(true);
}

void Pomodoro::start() {
  if (phase == POMO_IDLE) {
    cycle = 0;
    enter(POMO_WORK, true);
    return;
  }
  if (running) return;
  running = true;
  phaseEndMs = millis() + pausedMs;
  segStartMs = millis();
}

void Pomodoro::pause() {
  if (!running) return;
  accrue();
  pausedMs = remainingMs();
  running = false;
  save();
}

void Pomodoro::reset() {
  accrue();
  const bool wasActive = phase != POMO_IDLE;
  phase = POMO_IDLE;
  running = false;
  cycle = 0;
  flashUntil = 0;
  if (wasActive) save();
}

void Pomodoro::skip() {
  if (phase == POMO_IDLE) return;
  finish(false);
}

bool Pomodoro::active() { return phase != POMO_IDLE; }

uint32_t Pomodoro::changes() { return seq; }

void Pomodoro::view(PomoView& v) {
  v.phase = phase;
  v.running = running;
  v.total = phase == POMO_IDLE ? settings.pomoWork * 60L : phaseTotal;
  v.remaining = phase == POMO_IDLE ? v.total : (remainingMs() + 999) / 1000;
  v.done = today.done;
  v.goal = settings.pomoGoal;
  v.focusSec = today.focus;
  if (phase == POMO_WORK && running) v.focusSec += (millis() - segStartMs) / 1000;
  v.flash = (int32_t)(flashUntil - millis()) > 0 && (millis() / 500) % 2 == 0;
}

void Pomodoro::stateJson(String& out) {
  PomoView v;
  view(v);
  char b[160];
  snprintf_P(b, sizeof b,
             PSTR("{\"phase\":%d,\"running\":%s,\"remaining\":%ld,\"total\":%ld,\"done\":%d,\"goal\":%d,"
                  "\"focus\":%ld,\"cycle\":%d,\"seq\":%lu,\"today\":%lu,\"hist\":["),
             (int)v.phase, v.running ? "true" : "false", v.remaining, v.total, v.done, v.goal, v.focusSec, cycle,
             (unsigned long)seq, (unsigned long)today.key);
  out = b;
  bool first = true;
  for (int i = 0; i < HIST; i++) {
    if (!hist[i].key) continue;
    snprintf_P(b, sizeof b, PSTR("%s{\"d\":%lu,\"n\":%lu,\"f\":%lu}"), first ? "" : ",", (unsigned long)hist[i].key,
               (unsigned long)hist[i].done, (unsigned long)hist[i].focus);
    out += b;
    first = false;
  }
  out += F("]}");
}
