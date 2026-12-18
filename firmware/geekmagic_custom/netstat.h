// Status internetu: co 20 s ping (ICMP) do routera i do 1.1.1.1, historia 30 próbek.
#pragma once
#include <Arduino.h>
#include "model.h"

namespace NetStat {
  void loop();
  const NetData& data();
  bool consumeChanged();
  void toJson(String& out);
}
