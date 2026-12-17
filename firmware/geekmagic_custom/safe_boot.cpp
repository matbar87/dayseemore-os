#include "safe_boot.h"
#include "lang.h"
#include "config.h"
#include <LittleFS.h>
#include <user_interface.h>

// Pamięć RTC przetrwa restart programowy i wyjątek, ale nie odłączenie zasilania.
// Pierwsze 128 bajtów (bloki 0..31) pamięci użytkownika RTC zajmuje eboot (polecenie kopiowania OTA),
// więc używamy bloków od 96 wzwyż.
static const uint32_t RTC_BLOCK = 96;
static const uint32_t RTC_MAGIC = 0x6E6B4D47;  // "GMkn"

struct RtcState {
  uint32_t magic;
  uint32_t crashCount;
  uint32_t forceRescue;
  uint32_t risky;  // SafeBoot::Risk trwającej operacji
  uint32_t riskCrashes;  // awarie z rzędu w ryzykownej operacji (zerowane po udanej operacji)
  uint32_t adminLen;
  char admin[64];  // hasło panelu z ostatniego normalnego startu (dla głębokiego trybu ratunkowego)
  uint32_t check;
};
static_assert(sizeof(RtcState) <= 128, "RTC: dostepne bloki 96..127");

static RtcState rtc;
static bool stableMarked = false;
static bool fsOk = false;
static bool deep = false;
static bool physical = false;
static SafeBoot::Risk lastCrashRisk = SafeBoot::RISK_NONE;
static uint8_t lastCrashReason = 0, lastCrashCause = 0;
static const char* rescueReason = "";

static uint32_t checksum(const RtcState& s) {
  uint32_t h = 0x811C9DC5UL;  // FNV-1a po całej strukturze bez pola check
  const uint8_t* p = reinterpret_cast<const uint8_t*>(&s);
  for (size_t i = 0; i < offsetof(RtcState, check); i++) h = (h ^ p[i]) * 16777619UL;
  return h;
}

static void rtcSave() {
  rtc.magic = RTC_MAGIC;
  rtc.check = checksum(rtc);
  ESP.rtcUserMemoryWrite(RTC_BLOCK, reinterpret_cast<uint32_t*>(&rtc), sizeof(rtc));
}

static uint32_t readPowerCycles() {
  File f = LittleFS.open(OWN_BOOTCNT, "r");
  if (!f) return 0;
  uint32_t v = f.parseInt();
  f.close();
  return v;
}

static void writePowerCycles(uint32_t v) {
  if (!fsOk) return;
  File f = LittleFS.open(OWN_BOOTCNT, "w");
  if (!f) return;
  f.print(v);
  f.close();
}

bool SafeBoot::begin() {
  ESP.rtcUserMemoryRead(RTC_BLOCK, reinterpret_cast<uint32_t*>(&rtc), sizeof(rtc));
  if (rtc.magic != RTC_MAGIC || rtc.check != checksum(rtc)) {
    rtc = RtcState();
    rtc.magic = RTC_MAGIC;
  }

  const rst_info* ri = ESP.getResetInfoPtr();
  const bool crashed = ri->reason == REASON_EXCEPTION_RST || ri->reason == REASON_SOFT_WDT_RST ||
                       ri->reason == REASON_WDT_RST;
  const bool powerOn = ri->reason == REASON_DEFAULT_RST || ri->reason == REASON_EXT_SYS_RST ||
                       ri->reason == REASON_DEEP_SLEEP_AWAKE;
  // Restart w trakcie ryzykownej operacji (synchronicznej - nasz kod nie restartuje wtedy urządzenia)
  // to awaria także wtedy, gdy SDK zgłasza "software restart" (abort() przy braku pamięci).
  const bool riskyCrash = rtc.risky && !powerOn;
  if (riskyCrash) {
    lastCrashRisk = static_cast<SafeBoot::Risk>(rtc.risky);
    lastCrashReason = ri->reason;
    lastCrashCause = ri->exccause;
    rtc.riskCrashes++;
  }
  if (crashed || riskyCrash) rtc.crashCount++;
  else rtc.crashCount = 0;
  rtc.risky = 0;

  bool rescue = false;
  if (rtc.forceRescue) {
    rescue = true;
    rescueReason = "na zadanie uzytkownika";
    rtc.forceRescue = 0;
  } else if (rtc.crashCount >= RESCUE_DEEP_THRESHOLD) {
    // Awarie trwają mimo trybu ratunkowego: przyczyną może być system plików albo ustawienia.
    rescue = true;
    deep = true;
    rescueReason = "awarie takze w trybie ratunkowym - bez systemu plikow";
  } else if (rtc.crashCount >= RESCUE_CRASH_THRESHOLD) {
    rescue = true;
    rescueReason = "powtarzajace sie awarie";
  }
  rtcSave();
  if (deep) return true;  // LittleFS celowo NIE jest montowany

  // Licznik szybkich cykli zasilania trzymamy w LittleFS (RTC znika po odłączeniu zasilania).
  // LittleFS montujemy BEZ autoformatowania: jeśli montowanie się nie uda, nie niszczymy danych stocku.
  LittleFSConfig cfg;
  cfg.setAutoFormat(false);
  LittleFS.setConfig(cfg);
  fsOk = LittleFS.begin();
  if (fsOk) {
    if (!LittleFS.exists(OWN_DIR)) LittleFS.mkdir(OWN_DIR);
    if (ri->reason == REASON_DEFAULT_RST || ri->reason == REASON_EXT_SYS_RST) {
      uint32_t pc = readPowerCycles() + 1;
      writePowerCycles(pc);
      if (pc >= RESCUE_POWERCYCLE_THRESHOLD && !rescue) {
        rescue = true;
        physical = true;
        rescueReason = "szybkie wlaczenia zasilania";
      }
    }
  }
  return rescue;
}

void SafeBoot::loop() {
  if (stableMarked || millis() < STABLE_UPTIME_MS) return;
  stableMarked = true;
  rtc.crashCount = 0;
  rtcSave();
  if (fsOk && readPowerCycles() != 0) writePowerCycles(0);
}

void SafeBoot::rebootIntoRescue() {
  rtc.forceRescue = 1;
  rtcSave();
  delay(100);
  ESP.restart();
}

const char* SafeBoot::reason() { return rescueReason; }
bool SafeBoot::deepRescue() { return deep; }
// Tylko tryb z cykli zasilania (fizyczny dostęp) i tylko przez 10 minut od startu.
bool SafeBoot::noPassword() { return physical && millis() < 10UL * 60 * 1000; }

void SafeBoot::rememberAdmin(const String& pass) {
  const size_t n = pass.length() < sizeof rtc.admin ? pass.length() : sizeof rtc.admin;
  if (rtc.adminLen == n && memcmp(rtc.admin, pass.c_str(), n) == 0) return;
  memset(rtc.admin, 0, sizeof rtc.admin);
  memcpy(rtc.admin, pass.c_str(), n);
  rtc.adminLen = n;
  rtcSave();
}

String SafeBoot::rememberedAdmin() {
  String s;
  for (uint32_t i = 0; i < rtc.adminLen && i < sizeof rtc.admin; i++) s += rtc.admin[i];
  return s;
}

void SafeBoot::markRisky(Risk r) {
  rtc.risky = r;
  rtcSave();
}

void SafeBoot::clearRisky() {
  if (!rtc.risky) return;
  rtc.risky = 0;
  rtcSave();
}

SafeBoot::Risk SafeBoot::crashedIn() { return lastCrashRisk; }
uint32_t SafeBoot::riskCrashes() { return rtc.riskCrashes; }

void SafeBoot::riskSucceeded() {
  if (!rtc.riskCrashes) return;
  rtc.riskCrashes = 0;
  rtcSave();
}

void SafeBoot::crashText(char* buf, size_t n) {
  switch (lastCrashReason) {
    case REASON_EXCEPTION_RST: snprintf_P(buf, n, TRP("wyjątek %u", "exception %u"), lastCrashCause); break;
    case REASON_SOFT_WDT_RST: snprintf_P(buf, n, TRP("watchdog programowy", "software watchdog")); break;
    case REASON_WDT_RST: snprintf_P(buf, n, TRP("watchdog sprzętowy", "hardware watchdog")); break;
    default: snprintf_P(buf, n, TRP("brak pamięci?", "out of memory?")); break;
  }
}
