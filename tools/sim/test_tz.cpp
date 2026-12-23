// tz_scan.cpp (siscanf dla tzset) kontra sscanf z glibc: strefy z panelu, strefy systemowe i uszkodzone napisy.
#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

extern "C" int siscanf(const char* s, const char* fmt, ...);

static int checks = 0, errors = 0;

struct Out {
  char text[24];
  unsigned short v[3];
  int n[3], r;
  bool operator==(const Out& o) const { return !memcmp(this, &o, sizeof *this); }
};

// Każdy format z tzset_r.c (newlib) od każdego miejsca napisu, także tam, gdzie prawdziwy tzset by go nie użył.
static void compare(const std::string& tz) {
  for (size_t at = 0; at <= tz.size(); at++) {
    const char* s = tz.c_str() + at;
    for (int k = 0; k < 5; k++) {
      Out a, b;
      for (Out* o : {&a, &b}) memset(o, 0x5a, sizeof *o);
      const char* const F[] = {"%9[^>]>%n", "%10[^0-9,+-]%n", "%hu%n:%hu%n:%hu%n", "M%hu%n.%hu%n.%hu%n", "/%hu%n:%hu%n:%hu%n"};
      if (k < 2) a.r = siscanf(s, F[k], a.text, &a.n[0]), b.r = sscanf(s, F[k], b.text, &b.n[0]);
      else if (isspace(*s) && k == 2) continue;  // spacji tzset tu nie ma
      else {
        a.r = siscanf(s, F[k], &a.v[0], &a.n[0], &a.v[1], &a.n[1], &a.v[2], &a.n[2]);
        b.r = sscanf(s, F[k], &b.v[0], &b.n[0], &b.v[1], &b.n[1], &b.v[2], &b.n[2]);
      }
      if (b.r < 0) b.r = 0;  // koniec napisu przed pierwszą wartością: tzset odrzuca i 0, i EOF
      checks++;
      if (!(a == b)) errors++, printf("ŹLE \"%s\" format %s: %d zamiast %d\n", s, F[k], a.r, b.r);
    }
  }
}

int main(int argc, char** argv) {
  std::set<std::string> zones = {"", "CET-1CEST,M3.5.0,M10.5.0/3", "<+0330>-3:30", "<-03>3<-02>,M3.5.0/-2,M10.5.0/-1", "IST-5:30", "EST5EDT4,M3.2.0/02:00:00,M11.1.0/02:00:00", "UTC0",
                                 "ABC-1DEF,J60/2,300/3:15", "<+123456789012>-3", "ABCDEFGHIJKLMNOP-3", "<+03-3", "M3", "M3.", "M3.5", "M3.5.x", "12:", "12:3x", "<>1", ">1", "CET-1CEST,M3.5.0"};
  std::ifstream panel(argv[1]);
  std::stringstream ss;
  ss << panel.rdbuf();
  const std::string html = ss.str(), mark = "<option value=\"";
  size_t from = html.find("id=\"tzSel\""), to = html.find("</select>", from), found = 0;
  for (size_t i = from; from != std::string::npos && (i = html.find(mark, i)) < to; i += mark.size()) {
    const std::string v = html.substr(i + mark.size(), html.find('"', i + mark.size()) - i - mark.size());
    zones.insert(v);
    found++;
  }
  if (found < 5) errors++, printf("ŹLE: nie ma listy stref w panelu (%zu)\n", found);
  std::error_code none;
  for (auto& e : std::filesystem::recursive_directory_iterator("/usr/share/zoneinfo", none)) {  // POSIX TZ jest w ostatniej linii pliku
    if (!e.is_regular_file()) continue;
    std::ifstream f(e.path(), std::ios::binary);
    std::string all((std::istreambuf_iterator<char>(f)), {});
    if (all.compare(0, 4, "TZif") || all.back() != '\n') continue;
    all.pop_back();
    zones.insert(all.substr(all.rfind('\n') + 1));
  }
  for (const std::string& z : zones) compare(z);
  printf("strefy czasowe: %zu, %d sprawdzeń, błędów: %d\n", zones.size(), checks, errors);
  return errors != 0;
}
