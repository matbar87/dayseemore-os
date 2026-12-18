#include "schedule.h"
#include <stdio.h>
#include <string.h>
#include "pstr.h"
#include "lang.h"

// Definicja tutaj: schedule.cpp kompiluje się wszędzie (firmware, symulator, testy).
bool Lang::pl = false;

namespace {

const char WDAY_SHORT[7][4] PROGMEM = {"nd", "pn", "wt", "śr", "cz", "pt", "sb"};
const char WDAY_EN[7][4] PROGMEM = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

time_t makeLocal(int y, int mon1, int d, int h, int mi) {
  struct tm t = {};
  t.tm_year = y - 1900;
  t.tm_mon = mon1 - 1;
  t.tm_mday = d;  // może wyjść poza zakres - mktime normalizuje
  t.tm_hour = h;
  t.tm_min = mi;
  t.tm_isdst = -1;
  return mktime(&t);
}

bool matches(const Schedule& s, const struct tm& d) {
  switch (s.repeat) {
    case R_ONCE: return d.tm_year + 1900 == s.year && d.tm_mon + 1 == s.mon && d.tm_mday == s.day;
    case R_DAILY: return true;
    case R_WORKDAYS: return d.tm_wday >= 1 && d.tm_wday <= 5;
    case R_WEEKLY: {
      struct tm f = {};
      time_t ft = s.first();
      localtime_r(&ft, &f);
      return d.tm_wday == f.tm_wday;
    }
    case R_MONTHLY: return d.tm_mday == s.day;
    case R_YEARLY: return d.tm_mon + 1 == s.mon && d.tm_mday == s.day;
    case R_EVERY_N: {
      // Liczba dni od pierwszego wystąpienia (południe: bez kłopotów ze zmianą czasu).
      const long d0 = (long)(makeLocal(s.year, s.mon, s.day, 12, 0) / 86400);
      const long d1 = (long)(makeLocal(d.tm_year + 1900, d.tm_mon + 1, d.tm_mday, 12, 0) / 86400);
      return s.every > 0 && (d1 - d0) % s.every == 0;
    }
    default: return false;
  }
}

// Przeszukuje kolejne dni (maks. ~13 miesięcy) w podanym kierunku.
time_t search(const Schedule& s, time_t now, int dir) {
  const time_t first = s.first();
  if (first < 0) return -1;
  if (s.repeat == R_ONCE) {
    if (dir < 0) return first <= now ? first : -1;
    return first > now ? first : -1;
  }
  struct tm today = {};
  localtime_r(&now, &today);
  for (int i = 0; i <= 400; i++) {
    const int d = today.tm_mday + dir * i;
    const time_t occ = makeLocal(today.tm_year + 1900, today.tm_mon + 1, d, s.hour, s.minute);
    if (occ < first) {
      if (dir < 0) return -1;  // dalej w przeszłość już tylko wcześniejsze
      continue;
    }
    if (dir < 0 ? occ > now : occ <= now) continue;
    struct tm od = {};
    localtime_r(&occ, &od);
    if (matches(s, od)) return occ;
  }
  return -1;
}

}  // namespace

int parseInts(const char* s, const char* sep, long* v, int n) {
  int k = 0;
  while (s && k < n) {
    if (*s < '0' || *s > '9') break;
    long x = 0;
    while (*s >= '0' && *s <= '9') x = x * 10 + (*s++ - '0');
    v[k++] = x;
    if (k < n && *s++ != sep[k - 1]) break;
  }
  return k;
}

bool Schedule::parse(const char* iso) {
  long v[5];
  if (parseInts(iso, "--T:", v, 5) != 5) return false;
  const int y = v[0], mo = v[1], d = v[2], h = v[3], mi = v[4];
  if (y < 2020 || mo < 1 || mo > 12 || d < 1 || d > 31 || h < 0 || h > 23 || mi < 0 || mi > 59) return false;
  year = y; mon = mo; day = d; hour = h; minute = mi;
  return true;
}

void Schedule::format(char* buf, size_t n) const {
  snprintf_P(buf, n, PSTR("%04d-%02d-%02dT%02d:%02d"), year, mon, day, hour, minute);
}

time_t Schedule::first() const { return makeLocal(year, mon, day, hour, minute); }
time_t Schedule::previous(time_t now) const { return search(*this, now, -1); }
time_t Schedule::next(time_t now) const { return search(*this, now, +1); }

void Schedule::describe(char* buf, size_t n) const {
  char hm[8];
  snprintf_P(hm, sizeof hm, PSTR("%02d:%02d"), hour, minute);
  switch (repeat) {
    case R_DAILY: snprintf_P(buf, n, TRP("codziennie o %s", "daily at %s"), hm); break;
    case R_WORKDAYS: snprintf_P(buf, n, TRP("w dni robocze o %s", "weekdays at %s"), hm); break;
    case R_WEEKLY: {
      struct tm f = {};
      time_t ft = first();
      localtime_r(&ft, &f);
      char wd[4];
      strncpy_P(wd, Lang::pl ? WDAY_SHORT[f.tm_wday % 7] : WDAY_EN[f.tm_wday % 7], sizeof wd - 1);
      wd[sizeof wd - 1] = 0;
      snprintf_P(buf, n, TRP("co tydzień (%s) o %s", "weekly (%s) at %s"), wd, hm);
      break;
    }
    case R_MONTHLY: snprintf_P(buf, n, TRP("co miesiąc %d. dnia o %s", "monthly on day %d at %s"), day, hm); break;
    case R_EVERY_N: snprintf_P(buf, n, TRP("co %d dni o %s", "every %d days at %s"), every, hm); break;
    case R_YEARLY:
      if (Lang::pl) snprintf_P(buf, n, PSTR("co roku %02d.%02d o %s"), day, mon, hm);
      else snprintf_P(buf, n, PSTR("yearly on %02d/%02d at %s"), mon, day, hm);
      break;
    default:
      if (Lang::pl) snprintf_P(buf, n, PSTR("%02d.%02d.%04d o %s"), day, mon, year, hm);
      else snprintf_P(buf, n, PSTR("%02d/%02d/%04d at %s"), mon, day, year, hm);
      break;
  }
}

const char* daysWord(long days) {
  if (!Lang::pl) return days == 1 ? "day" : "days";
  return days == 1 ? "dzień" : "dni";
}
