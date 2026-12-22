// Kiedy zacznie i przestanie padać - z opadów kwadransowych. Kompiluje się też na PC (testy).
#pragma once
#include "model.h"

namespace RainCalc {
void view(const RainData& d, long long now, RainView& v);
}
