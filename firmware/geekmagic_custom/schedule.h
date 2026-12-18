// Terminy z cyklicznością (dla minutnika "do terminu" i stopera "od terminu").
// Czas lokalny wg strefy ustawionej przez setenv("TZ")/configTime. Kompiluje się też na PC.
#pragma once
#include <stddef.h>
#include <time.h>

enum Repeat : int { R_ONCE = 0, R_DAILY = 1, R_WORKDAYS = 2, R_WEEKLY = 3, R_MONTHLY = 4, R_YEARLY = 5, R_EVERY_N = 6 };

struct Schedule {
  int year = 2026, mon = 1, day = 1;  // mon 1..12
  int hour = 8, minute = 0;
  int repeat = R_ONCE;
  int every = 2;                      // R_EVERY_N: co ile dni (od daty pierwszego wystąpienia)

  bool parse(const char* iso);                 // "2026-12-17T08:00"
  void format(char* buf, size_t n) const;      // odwrotnie
  time_t first() const;                        // pierwsze wystąpienie (epoch)
  // Ostatnie wystąpienie <= now (lub -1) i najbliższe > now (lub -1).
  time_t previous(time_t now) const;
  time_t next(time_t now) const;
  void describe(char* buf, size_t n) const;    // np. "w dni robocze o 17:00"
};

// "1 dzień", "3 dni"
const char* daysWord(long days);

// Liczby całkowite bez znaku rozdzielone kolejnymi znakami z sep (np. "2026-12-17T08:00", sep "--T:").
// Zwraca, ile liczb wczytano (zamiast sscanf - bez dużej funkcji z biblioteki C).
int parseInts(const char* s, const char* sep, long* v, int n);
