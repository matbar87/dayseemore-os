#include "notify.h"
#include <new>
#include "lang.h"
#include "text_util.h"
#include "ui.h"

namespace {
struct Item {
  char title[40], text[160], from[28];
  bool high;
  uint32_t atMs, showMs, shownAt;  // shownAt: 0 = jeszcze niepokazane
};
const int MAX = 4;
Item* q[MAX];  // q[0] = bieżące
int used = 0;
uint32_t version = 0;
}  // namespace

const char* Notify::push(JsonVariantConst o, const char* defaultFrom) {
  const char* title = o["title"] | "";
  const char* text = o["message"] | (o["text"] | "");
  if (!*title && !*text) return TR("podaj title albo message", "give title or message");
  const String prio = o["priority"] | "normal";
  if (prio == F("low") && Ui::night()) return nullptr;
  const bool high = prio == F("high");
  if (used == MAX && high && !q[MAX - 1]->high) delete q[--used];  // ważne wypiera ostatnie zwykłe
  if (used == MAX) return TR("kolejka powiadomień jest pełna", "the notification queue is full");
  Item* n = new (std::nothrow) Item;
  if (!n) return TR("za mało pamięci", "not enough memory");
  TextUtil::copy(n->title, sizeof n->title, title);
  TextUtil::copy(n->text, sizeof n->text, text);
  TextUtil::copy(n->from, sizeof n->from, o["from"] | defaultFrom);
  n->high = high;
  n->atMs = millis();
  n->showMs = constrain(o["time"].isNull() ? 30 : o["time"].as<int>(), 3, 3600) * 1000;
  n->shownAt = 0;
  int pos = used;
  if (high)  // za innymi ważnymi, przed resztą
    for (pos = 0; pos < used && q[pos]->high; pos++) {}
  for (int i = used++; i > pos; i--) q[i] = q[i - 1];
  q[pos] = n;
  if (!pos && used > 1 && q[1]->shownAt) {  // przerwane wróci na resztę swojego czasu
    const uint32_t shown = millis() - q[1]->shownAt;
    q[1]->showMs = q[1]->showMs > shown + 3000 ? q[1]->showMs - shown : 3000;
    q[1]->shownAt = 0;
  }
  version++;
  return nullptr;
}

bool Notify::active() { return used > 0; }

void Notify::view(NoticeView& v) {
  Item& n = *q[0];
  if (!n.shownAt) n.shownAt = millis() | 1;
  v.title = n.title;
  v.text = n.text;
  v.from = n.from;
  v.high = n.high;
  v.ago = (millis() - n.atMs) / 1000;
  const long left = (long)n.showMs - (long)(millis() - n.shownAt);
  v.left = left > 0 ? (left + 999) / 1000 : 0;
}

void Notify::dismiss() {
  if (!used) return;
  delete q[0];
  used--;
  for (int i = 0; i < used; i++) q[i] = q[i + 1];
  version++;
}

void Notify::loop() {
  if (used && q[0]->shownAt && millis() - q[0]->shownAt >= q[0]->showMs) dismiss();
}

uint32_t Notify::changes() { return version; }
