#include "actions.h"
#include "pomodoro.h"
#include "settings.h"
#include "timers.h"
#include "ui.h"

namespace {
struct Cmd {
  char what[10], act[8];
  void (*fn)();
  int8_t screen;  // ekran do pokazania, -1 = bez zmiany
};
constexpr Cmd CMDS[] PROGMEM = {
    {"timer", "start", Timers::timerStart, SCR_TIMER},
    {"timer", "pause", Timers::timerPause, -1},
    {"timer", "reset", Timers::timerReset, -1},
    {"timer", "dismiss", Timers::dismissAlarm, -1},
    {"stopwatch", "start", Timers::swStart, SCR_STOPWATCH},
    {"stopwatch", "pause", Timers::swPause, -1},
    {"stopwatch", "reset", Timers::swReset, -1},
    {"pomodoro", "start", Pomodoro::start, SCR_POMO},
    {"pomodoro", "pause", Pomodoro::pause, -1},
    {"pomodoro", "reset", Pomodoro::reset, -1},
    {"pomodoro", "skip", Pomodoro::skip, -1},
};
}  // namespace

bool Actions::run(const char* what, const String& a) {
  for (const Cmd& p : CMDS) {
    if (strcmp_P(what, p.what) || strcmp_P(a.c_str(), p.act)) continue;
    Cmd c;
    memcpy_P(&c, &p, sizeof c);
    c.fn();
    if (c.screen >= 0) Ui::show(c.screen);
    return true;
  }
  return false;
}
