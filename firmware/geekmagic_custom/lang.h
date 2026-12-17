// Język interfejsu urządzenia: angielski (domyślny) albo polski (ustawienie "lang").
#pragma once
#include "pstr.h"

namespace Lang {
extern bool pl;  // true = polski; ustawiane z ustawień (ui.cpp), w symulatorze ręcznie
}

// Napis we flash zależny od języka: TR - kopia w RAM (do Canvas::text), TRP - wskaźnik PGM_P (do *_P).
#define TR(p, e) (Lang::pl ? RS(p) : RS(e))
#define TRP(p, e) (Lang::pl ? PSTR(p) : PSTR(e))
