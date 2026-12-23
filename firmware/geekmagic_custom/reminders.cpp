#include "reminders.h"
#include <LittleFS.h>
#include <time.h>
#include "config.h"
#include "settings.h"
#include "pstr.h"

namespace {

const char ACK_FILE[] = OWN_DIR "/rem.txt";
const time_t TIME_VALID = 1600000000;
const long PENDING_MAX = 86400;  // niepotwierdzone dłużej niż dobę - przestaje wisieć

time_t ack[REMINDER_COUNT];      // ostatnie potwierdzone wystąpienie
time_t due[REMINDER_COUNT];      // wystąpienie czekające na potwierdzenie (0 = brak)
uint32_t seq = 0;
uint32_t flashUntil = 0;
uint32_t lastCheck = 0;
bool ackAllOnSync = false;       // brak pliku potwierdzeń: po synchronizacji czasu potwierdź wszystko
uint32_t sig[REMINDER_COUNT];    // skrót ustawień przypomnienia (wykrywanie edycji)
bool sigReady = false;
// Pamięć podręczna wystąpień: szukanie terminu przegląda do ~400 dni, więc liczymy je tylko po minięciu
// zapamiętanego następnego terminu, po zmianie ustawień albo co 10 minut (zmiana strefy, korekta czasu).
time_t prevAt[REMINDER_COUNT], nextAt[REMINDER_COUNT];
bool cacheOk[REMINDER_COUNT];
uint32_t cacheMs = 0;

void refresh(int i, time_t now) {
  if (cacheOk[i] && !(nextAt[i] > 0 && now >= nextAt[i])) return;
  prevAt[i] = settings.rem[i].at.previous(now);
  nextAt[i] = settings.rem[i].at.next(now);
  cacheOk[i] = true;
}

// Skrót nazwy i terminu (FNV-1a): zmiana w panelu = nowe przypomnienie.
uint32_t signature(int i) {
  const Reminder& r = settings.rem[i];
  char b[64];
  snprintf_P(b, sizeof b, PSTR("%04d%02d%02d%02d%02d|%d|%d|"), r.at.year, r.at.mon, r.at.day, r.at.hour, r.at.minute,
             r.at.repeat, r.at.every);
  uint32_t h = 2166136261u + settings.installed(SCR_REMIND);  // po ponownym włączeniu nie wracają zaległe
  for (const char* p = b; *p; p++) h = (h ^ (uint8_t)*p) * 16777619u;
  for (char ch : r.name) h = (h ^ (uint8_t)ch) * 16777619u;
  return h;
}

bool used(int i) { return settings.installed(SCR_REMIND) && settings.rem[i].name.length() > 0; }

void save() {
  File f = LittleFS.open(ACK_FILE, "w");
  if (!f) return;
  for (int i = 0; i < REMINDER_COUNT; i++) {
    f.print((long)ack[i]);
    f.print('\n');
  }
  f.close();
}

void check() {
  const time_t now = time(nullptr);
  if (now < TIME_VALID) return;
  bool dirty = false;
  for (int i = 0; i < REMINDER_COUNT; i++) {
    const uint32_t g = signature(i);
    // Nowe albo zmienione przypomnienie nie przypomina o terminach sprzed zmiany.
    if (g != sig[i]) cacheOk[i] = false;
    if ((sigReady && g != sig[i]) || ackAllOnSync) {
      ack[i] = now;
      due[i] = 0;
      dirty = true;
    }
    sig[i] = g;
  }
  sigReady = true;
  ackAllOnSync = false;
  if (dirty) save();
  if (millis() - cacheMs > 600000UL) {
    cacheMs = millis();
    for (bool& c : cacheOk) c = false;
  }
  for (int i = 0; i < REMINDER_COUNT; i++) {
    if (!used(i)) {
      due[i] = 0;
      continue;
    }
    refresh(i, now);
    const time_t p = prevAt[i];
    const bool pend = p > 0 && p > ack[i] && now - p < PENDING_MAX;
    if (pend && due[i] != p) {  // nowe wystąpienie
      due[i] = p;
      seq++;
      flashUntil = millis() + 10000;
    } else if (!pend) {
      due[i] = 0;
    }
  }
}

}  // namespace

void Reminders::begin() {
  File f = LittleFS.open(ACK_FILE, "r");
  const bool had = f;
  for (int i = 0; i < REMINDER_COUNT; i++) ack[i] = 0;
  if (f) {
    for (int i = 0; i < REMINDER_COUNT && f.available(); i++) ack[i] = (time_t)f.readStringUntil('\n').toInt();
    f.close();
  }
  // Pierwsze uruchomienie (brak pliku): starsze terminy uznajemy za potwierdzone - bez zalewu
  // przypomnień z ostatniej doby zaraz po instalacji (czas znamy dopiero po synchronizacji).
  ackAllOnSync = !had;
}

void Reminders::loop() {
  if (millis() - lastCheck < 1000) return;
  lastCheck = millis();
  check();
}

void Reminders::done(int idx) {
  bool any = false;
  for (int i = 0; i < REMINDER_COUNT; i++) {
    if ((idx >= 0 && i != idx) || !due[i]) continue;
    ack[i] = due[i];
    due[i] = 0;
    any = true;
  }
  if (any) {
    flashUntil = 0;
    save();
  }
}

int Reminders::pending() {
  int n = 0;
  for (int i = 0; i < REMINDER_COUNT; i++)
    if (due[i]) n++;
  return n;
}

bool Reminders::upcoming(long secs) {
  if (pending()) return true;
  const time_t now = time(nullptr);
  if (now < TIME_VALID) return false;
  for (int i = 0; i < REMINDER_COUNT; i++) {
    if (!used(i)) continue;
    refresh(i, now);
    const time_t n = nextAt[i];
    if (n > 0 && n - now <= secs) return true;
  }
  return false;
}

void Reminders::view(ReminderView& v) {
  const time_t now = time(nullptr);
  v.count = 0;
  v.flash = (int32_t)(millis() - flashUntil) < 0 && (millis() / 500) % 2 == 0;
  // Najpierw oczekujące, potem wg najbliższego terminu.
  for (int i = 0; i < REMINDER_COUNT; i++) {
    if (!used(i)) continue;
    ReminderItem& it = v.it[v.count++];
    it.name = settings.rem[i].name.c_str();
    it.pending = due[i] != 0;
    if (now > TIME_VALID) refresh(i, now);
    it.when = it.pending ? due[i] : (now > TIME_VALID ? nextAt[i] : 0);
    if (it.when < 0) it.when = 0;
  }
  for (int a = 1; a < v.count; a++)  // sortowanie przez wstawianie (do 6 pozycji)
    for (int b = a; b > 0; b--) {
      const ReminderItem &x = v.it[b - 1], &y = v.it[b];
      const bool swap = (y.pending && !x.pending) ||
                        (y.pending == x.pending && y.when && (!x.when || y.when < x.when));
      if (!swap) break;
      const ReminderItem t = v.it[b - 1];
      v.it[b - 1] = v.it[b];
      v.it[b] = t;
    }
}

uint32_t Reminders::changes() { return seq; }

void Reminders::stateJson(String& out) {
  const time_t now = time(nullptr);
  out = F("{\"seq\":");
  out += seq;
  out += F(",\"items\":[");
  bool first = true;
  char b[48];
  for (int i = 0; i < REMINDER_COUNT; i++) {
    if (!used(i)) continue;
    if (now > TIME_VALID) refresh(i, now);
    const time_t nx = now > TIME_VALID ? nextAt[i] : -1;
    snprintf_P(b, sizeof b, PSTR("%s{\"i\":%d,\"due\":%ld,\"next\":%ld}"), first ? "" : ",", i, (long)due[i], (long)nx);
    out += b;
    first = false;
  }
  out += F("]}");
}
