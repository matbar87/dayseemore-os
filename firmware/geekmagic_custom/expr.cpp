#include "expr.h"
#include "lang.h"
#include "pstr.h"

namespace {
// Stos ma 4 KB, a każde zagnieżdżenie (nawias, mocniejszy operator, funkcja) to ok. 225 B.
const int MAX_DEEP = 10;
const int MAX_STEPS = 4000;  // obroty wszystkich pętli jednego przepisu

enum { F_MIN, F_MAX, F_SUM, F_AVG, F_IMIN, F_IMAX, F_CNT, F_FIRST, F_RUN, F_RUNLEN, F_LIST, F_ROUND, F_FLOOR, F_ABS, F_LEN, F_HAS, F_COUNT };
const char NAMES[F_COUNT][7] PROGMEM = {"min", "max", "sum", "avg", "imin", "imax", "cnt", "first", "run", "runlen", "list",
                                        "round", "floor", "abs", "len", "has"};
}  // namespace

float Expr::num(const Value& v) { return v.j.isNull() ? v.n : v.j.as<float>(); }

char Expr::peek() {
  while (*c == ' ') c++;
  return *c;
}

bool Expr::eat(char x) {
  if (peek() != x) return false;
  c++;
  return true;
}

bool Expr::word(const char* s, int n, PGM_P name) { return (int)strlen_P(name) == n && !strncmp_P(s, name, n); }

Expr::Value Expr::start(const char* s) {
  c = s;
  i = deep = 0;
  return expr(0);
}

Expr::Value Expr::eval(const char* s) {
  const Value v = start(s);
  if (peek()) bad = true;
  return v;
}

// Poziomy: 0 = ?:, 1 = ||, 2 = &&, 3 = porównania, 4 = + -, 5 = * / %.
Expr::Value Expr::expr(int level) {
  Value a;
  if (bad || ++deep > MAX_DEEP) {
    bad = true;
    return a;
  }
  a = atom();
  while (!bad) {
    const char o = peek();
    const char o2 = o ? c[1] : 0;
    int l;
    if (o == '?') l = 0;
    else if (o == '|' && o2 == '|') l = 1;
    else if (o == '&' && o2 == '&') l = 2;
    else if (o == '<' || o == '>' || ((o == '=' || o == '!') && o2 == '=')) l = 3;
    else if (o == '+' || o == '-') l = 4;
    else if (o == '*' || o == '/' || o == '%') l = 5;
    else break;
    if (l < level) break;
    c += l == 1 || l == 2 || (l == 3 && o2 == '=') ? 2 : 1;
    if (!l) {
      const bool yes = num(a) != 0;
      const Value x = expr(0);
      if (!eat(':')) bad = true;
      const Value y = expr(0);
      a = yes ? x : y;
      break;
    }
    const Value b = expr(l + 1);
    const float x = num(a), y = num(b);
    float r;
    if (l == 1) r = x || y;
    else if (l == 2) r = x && y;
    else if (l == 3) {
      if (o == '=' || o == '!') r = (a.s && b.s ? a.len == b.len && !memcmp(a.s, b.s, a.len) : x == y) == (o == '=');
      else r = o == '<' ? (o2 == '=' ? x <= y : x < y) : (o2 == '=' ? x >= y : x > y);
    } else if (l == 4) r = o == '+' ? x + y : x - y;
    else r = o == '*' ? x * y : !y ? 0 : o == '/' ? x / y : x - y * (int)(x / y);
    a = Value();
    a.n = r;
  }
  deep--;
  return a;
}

Expr::Value Expr::atom() {
  Value v;
  const char o = peek();
  if (eat('(')) {
    v = expr(0);
    if (!eat(')')) bad = true;
  } else if (o == '-' || o == '!') {
    c++;
    const float x = num(expr(6));
    v.n = o == '-' ? -x : !x;
    return v;
  } else if (o == '\'') {
    v.s = ++c;
    while (*c && *c != '\'') c++;
    v.len = c - v.s;
    if (!eat('\'')) bad = true;
    return v;
  } else if (isdigit((uint8_t)o)) {
    float k = 0;
    for (; isdigit((uint8_t)*c) || (*c == '.' && !k); c++) {
      if (*c == '.') k = 1;
      else if (!k) v.n = v.n * 10 + (*c - '0');
      else v.n += (*c - '0') * (k /= 10);
    }
    return v;
  } else {
    const char* s = c;
    while (isalnum((uint8_t)*c) || *c == '_') c++;
    const int n = c - s;
    if (n && eat('(')) return call(s, n);
    if (word(s, n, PSTR("d"))) v.j = d;
    else if (word(s, n, PSTR("p"))) v.j = p;
    else if (n == 1 && *s >= 'A' && *s <= 'H') v.n = let[*s - 'A'];
    else if (word(s, n, PSTR("i"))) v.n = i;
    else if (word(s, n, PSTR("h"))) v.n = h;
    else if (word(s, n, PSTR("wd"))) v.n = wd;
    else if (word(s, n, PSTR("lat"))) v.n = lat;
    else if (word(s, n, PSTR("lon"))) v.n = lon;
    else bad = true;
  }
  while (!bad) {
    const char* s;
    size_t n;
    if (eat('[')) {
      const Value k = expr(0);
      if (!eat(']')) bad = true;
      const long at = lroundf(num(k));
      s = k.s;
      n = k.len;
      if (!s) v.j = at < 0 ? JsonVariantConst() : v.j[(size_t)at];
    } else if (*c == '.') {
      s = ++c;
      while (isalnum((uint8_t)*c) || *c == '_') c++;
      n = c - s;
    } else {
      break;
    }
    if (s) {
      if (!n) bad = true;
      n = min(n, sizeof key - 1);
      memcpy(key, s, n);
      key[n] = 0;
      v.j = v.j[static_cast<const char*>(key)];
    }
    v.n = 0;
    v.none = v.j.isNull();
    v.s = v.j | static_cast<const char*>(nullptr);
    v.len = v.s ? strlen(v.s) : 0;
  }
  return v;
}

Expr::Value Expr::call(const char* s, int n) {
  int f = 0;
  while (f < F_COUNT && !word(s, n, NAMES[f])) f++;
  deep++;
  Value a = expr(0);
  if (f == F_COUNT) bad = true;
  if (f >= F_ROUND) {
    if (f == F_ROUND) a.n = lroundf(num(a));
    else if (f == F_FLOOR) a.n = floorf(num(a));
    else if (f == F_ABS) a.n = fabsf(num(a));
    else if (f == F_HAS) a.n = a.s || !a.j.isNull();
    else a.n = a.s ? a.len : a.j.size();
    a.j = JsonVariantConst();
    a.s = nullptr;
    a.none = false;
  } else {
    if (!eat(',')) bad = true;
    const float x = num(a), y = num(expr(0));
    a = Value();
    if (f <= F_MAX && peek() == ')') a.n = (f == F_MIN) == (x < y) ? x : y;
    else if (eat(',')) loop(a, f, x, y);
    else bad = true;
  }
  if (!eat(')')) bad = true;
  deep--;
  return a;
}

// Wyrażenie za c liczone jest dla i = from…to-1.
void Expr::loop(Value& r, int f, int from, int to) {
  if (f == F_LIST) list.begin(to - from);
  const char* body = c;
  const int outer = i;
  float best = 0, sum = 0;
  int n = 0, cnt = 0, at = -1, start = 0, len = 0, longest = 0, longestAt = -1;
  for (i = from; !bad && (i < to || c == body); i++) {
    c = body;
    const Value v = expr(0);
    if (i >= to) break;  // pusty zakres: tylko przejście za wyrażenie
    if (++steps > MAX_STEPS) bad = true;
    if (v.none && f != F_LIST) {  // luka w danych nie jest zerem
      len = 0;
      continue;
    }
    const float x = num(v);
    if (f == F_LIST) list.add(x);
    if (x) {
      if (!len++) start = i;
      if (len > longest) longest = len, longestAt = start;
      if (f == F_FIRST) at = at < 0 ? i : at;
      cnt++;
    } else {
      len = 0;
    }
    if (f == F_FIRST || f >= F_CNT) continue;
    const bool lower = f == F_MIN || f == F_IMIN;
    if (at < 0 || (lower ? x < best : x > best)) best = x, at = i;
    sum += x;
    n++;
  }
  i = outer;
  r.n = f <= F_MAX ? best : f == F_SUM ? sum : f == F_AVG ? (n ? sum / n : 0) : f <= F_IMAX || f == F_FIRST ? at
        : f == F_CNT ? cnt : f == F_RUN ? longestAt : f == F_RUNLEN ? longest : 0;
}

String Expr::text(const char* t) {
  String o;
  while (*t && !bad) {
    const char* open = strchr(t, '{');
    const size_t n = open ? open - t : strlen(t);
    o.concat(t, n);
    if (!open) break;
    const Value v = start(open + 1);
    int decimals = 0;
    if (eat('|')) {
      decimals = constrain(peek() - '0', 0, 3);
      if (*c) c++;
    }
    if (!eat('}')) bad = true;
    t = c;
    if (v.s) {
      o.concat(v.s, v.len);
    } else if (v.none) {
      o += F("–");
    } else {
      String x(num(v), decimals);
      if (Lang::pl) x.replace('.', ',');
      o += x;
    }
  }
  return o;
}
