#include "rain_calc.h"

void RainCalc::view(const RainData& d, long long now, RainView& v) {
  v = RainView();
  const long long age = now - d.start;
  if (!d.valid || age < 0) return;
  const int first = (int)(age / 900);
  if (first + RainView::BARS > RainData::N) return;  // dane za stare na 2 godziny naprzód
  v.valid = true;
  // Minuty od teraz do początku kwadransa i.
  auto until = [&](int i) { return (int)((d.start + i * 900 - now + 59) / 60); };
  int from = -1, to = -1;
  for (int i = first; i < RainData::N; i++) {
    const bool wet = d.mm10[i] > 0;
    if (i - first < RainView::BARS) v.mm10[i - first] = d.mm10[i];
    if (wet && from < 0 && i - first < RainView::BARS) from = i;
    if (!wet && from >= 0 && to < 0) to = i;
  }
  if (from < 0) return;
  v.startMin = from == first ? 0 : until(from);
  v.open = to < 0;
  v.endMin = until(v.open ? RainData::N : to);
  v.snow = d.snow >> from & 1;
}
