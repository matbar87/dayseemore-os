#include "safe_boot.h"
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
  uint32_t check;
};

static RtcState rtc;
static bool stableMarked = false;
static bool fsOk = false;
static const char* rescueReason = "";

static uint32_t checksum(const RtcState& s) { return s.magic ^ s.crashCount ^ s.forceRescue ^ 0xA5A5A5A5; }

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
    rtc = RtcState{RTC_MAGIC, 0, 0, 0};
  }

  const rst_info* ri = ESP.getResetInfoPtr();
  const bool crashed = ri->reason == REASON_EXCEPTION_RST || ri->reason == REASON_SOFT_WDT_RST ||
                       ri->reason == REASON_WDT_RST;
  if (crashed) rtc.crashCount++;
  else rtc.crashCount = 0;

  bool rescue = false;
  if (rtc.forceRescue) {
    rescue = true;
    rescueReason = "na zadanie uzytkownika";
    rtc.forceRescue = 0;
  } else if (rtc.crashCount >= RESCUE_CRASH_THRESHOLD) {
    rescue = true;
    rescueReason = "powtarzajace sie awarie";
  }
  rtcSave();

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
