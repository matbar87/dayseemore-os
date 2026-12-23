// Gotowe motywy kolorystyczne (panel pozwala je potem dowolnie zmieniać kolor po kolorze).
#pragma once
#include "model.h"

struct ThemePreset {
  const char* name;
  Theme t;
};

static const ThemePreset THEME_PRESETS[] = {
    {"Bursztyn", {0x000000, 0x1C1408, 0xFFE2B8, 0xB48A55, 0xFFB020, 0xFFD08A, 0xFF7A1A}},
    {"Granat",   {0x0B1220, 0x17223A, 0xF1F5F9, 0x8A9BB8, 0x7DD3FC, 0x60A5FA, 0xFB923C}},
    {"Grafit",   {0x0E0E10, 0x1F1F23, 0xFAFAFA, 0x9CA3AF, 0xFFFFFF, 0x7DD3FC, 0xFDBA74}},
    {"Las",      {0x0A1712, 0x15291F, 0xECFDF5, 0x8DB8A2, 0x6EE7B7, 0x7DD3FC, 0xFCD34D}},
    {"Zmierzch", {0x1C0F1E, 0x2E1A33, 0xFFF1F2, 0xC4A1C9, 0xFDA4AF, 0xA5B4FC, 0xFDBA74}},
    {"Jasny",    {0xE9EEF5, 0xFFFFFF, 0x0F172A, 0x64748B, 0x1D4ED8, 0x2563EB, 0xEA580C}},
};
static const int THEME_PRESET_COUNT = sizeof(THEME_PRESETS) / sizeof(THEME_PRESETS[0]);
