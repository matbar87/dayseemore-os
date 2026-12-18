// Test harmonogramu: g++ -I firmware/geekmagic_custom tools/sim/test_schedule.cpp firmware/geekmagic_custom/schedule.cpp
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "schedule.h"

static time_t at(const char* iso) { Schedule s; assert(s.parse(iso)); return s.first(); }
static void show(const char* label, time_t t) {
  char b[32];
  if (t < 0) { printf("%-38s -\n", label); return; }
  struct tm m; localtime_r(&t, &m); strftime(b, sizeof b, "%a %Y-%m-%d %H:%M %Z", &m);
  printf("%-38s %s\n", label, b);
}
static int fails = 0;
static void expect(const char* label, time_t got, time_t want) {
  show(label, got);
  if (got != want) { printf("   !! oczekiwano: "); show("", want); fails++; }
}

int main() {
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1); tzset();
  Schedule s; char d[48];
  // dni robocze 17:00, start 2026-12-01; teraz czwartek 17.12 14:37
  s.parse("2026-12-01T17:00"); s.repeat = R_WORKDAYS; s.describe(d, sizeof d); printf("[%s]\n", d);
  time_t now = at("2026-12-17T14:37");
  expect("next (czw 14:37)", s.next(now), at("2026-12-17T17:00"));
  expect("prev (czw 14:37)", s.previous(now), at("2026-12-16T17:00"));
  now = at("2026-12-18T18:00");  // piątek wieczór -> poniedziałek
  expect("next (pt 18:00)", s.next(now), at("2026-12-21T17:00"));
  // przed pierwszym terminem: brak poprzedniego
  expect("prev przed startem", s.previous(at("2026-11-30T12:00")), -1);
  expect("next przed startem", s.next(at("2026-11-30T12:00")), at("2026-12-01T17:00"));
  // codziennie przez zmianę czasu (25.10.2026 CEST->CET)
  s.parse("2026-10-01T08:00"); s.repeat = R_DAILY;
  expect("daily po zmianie czasu", s.next(at("2026-10-25T07:00")), at("2026-10-25T08:00"));
  // co miesiąc 31. -> pomija miesiące bez 31. dnia
  s.parse("2026-01-31T09:00"); s.repeat = R_MONTHLY; s.describe(d, sizeof d); printf("[%s]\n", d);
  expect("monthly 31 od 1 lutego", s.next(at("2026-02-01T00:00")), at("2026-03-31T09:00"));
  // co tydzień (dzień tygodnia z daty startu: pt 2026-12-04)
  s.parse("2026-12-04T19:30"); s.repeat = R_WEEKLY; s.describe(d, sizeof d); printf("[%s]\n", d);
  expect("weekly next", s.next(at("2026-12-17T14:37")), at("2026-12-18T19:30"));
  expect("weekly prev", s.previous(at("2026-12-17T14:37")), at("2026-12-11T19:30"));
  // co roku
  s.parse("2025-03-15T07:00"); s.repeat = R_YEARLY;
  expect("yearly next", s.next(at("2026-12-17T14:37")), at("2027-03-15T07:00"));
  // co N dni (podlewanie co 3 dni od wt 15.12 18:00), także przez zmianę czasu
  s.parse("2026-12-15T18:00"); s.repeat = R_EVERY_N; s.every = 3; s.describe(d, sizeof d); printf("[%s]\n", d);
  expect("every3 next", s.next(at("2026-12-17T14:37")), at("2026-12-18T18:00"));
  expect("every3 prev", s.previous(at("2026-12-17T14:37")), at("2026-12-15T18:00"));
  expect("every3 next w dniu terminu po godzinie", s.next(at("2026-12-18T18:01")), at("2026-12-21T18:00"));
  s.parse("2026-10-20T08:00"); s.every = 7;
  expect("every7 przez zmianę czasu", s.next(at("2026-10-27T09:00")), at("2026-11-03T08:00"));
  s.parse("2026-01-01T08:00"); s.every = 365;
  expect("every365", s.next(at("2026-06-01T00:00")), at("2027-01-01T08:00"));
  // jednorazowo
  s.parse("2026-12-24T18:00"); s.repeat = R_ONCE;
  expect("once next", s.next(at("2026-12-17T14:37")), at("2026-12-24T18:00"));
  expect("once next po terminie", s.next(at("2026-12-25T00:00")), -1);
  printf(fails ? "BŁĘDY: %d\n" : "OK - wszystkie testy przeszły\n", fails);
  return fails != 0;
}
