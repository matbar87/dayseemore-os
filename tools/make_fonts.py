#!/usr/bin/env python3
"""Generuje czcionki wygładzane (format VLW biblioteki TFT_eSPI) jako tablice PROGMEM.

    python3 tools/make_fonts.py            # -> firmware/geekmagic_custom/fonts.h

Wymaga Pillow. Czcionki: Barlow i Barlow Condensed (SIL Open Font License, fonts/OFL.txt).
Wynikowy plik fonts.h jest w repozytorium, więc do zwykłego budowania Pillow nie jest potrzebny.

Format VLW (wszystkie liczby int32 big-endian):
  nagłówek: liczba_glifów, wersja(11), rozmiar, 0, ascent, descent
  na glif:  unicode, wysokość, szerokość, xAdvance, dY (góra bitmapy nad linią bazową), dX, 0
  dalej bitmapy glifów: szerokość*wysokość bajtów (alfa 0..255), w tej samej kolejności.
TFT_eSPI przyjmuje ascent z nagłówka (nie liczy go z glifów), więc wpisujemy maksimum po glifach,
żeby litery z akcentami (Ś, Ż, Ó) nie wychodziły ponad pole tekstu.
"""
import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONTS = os.path.join(ROOT, "fonts")
OUT_H = os.path.join(ROOT, "firmware", "geekmagic_custom", "fonts.h")
OUT_C = os.path.join(ROOT, "firmware", "geekmagic_custom", "fonts.cpp")

# Tekst może pochodzić z zewnątrz (tytuły wydarzeń, miasto, nazwa sieci), więc zostaje prawie całe
# ASCII. Pominięte są tylko rzadkie symbole: brakujący znak TFT_eSPI rysuje jako prostokąt.
RARE = "^`~|\\{}"
ASCII = "".join(chr(c) for c in range(0x21, 0x7F) if chr(c) not in RARE)
POLISH = "ąćęłńóśźżĄĆĘŁŃÓŚŹŻ"
TEXT = ASCII + POLISH + "°·–µ³"

# nazwa, plik, rozmiar w px, znaki
SPECS = [
    ("FONT_HERO", "BarlowCondensed-Medium.ttf", 84, "0123456789:-,."),
    ("FONT_MID", "BarlowCondensed-Medium.ttf", 52, "0123456789-−:°.,%+"),
    ("FONT_VALUE", "BarlowCondensed-Medium.ttf", 26, "0123456789-:%.,"),
    ("FONT_TEXT", "Barlow-Medium.ttf", 17, TEXT + "−"),
    ("FONT_SMALL", "Barlow-Medium.ttf", 14, TEXT + "−"),
]


def glyph(font, ch):
    x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")  # współrzędne względem linii bazowej
    w, h = max(0, x1 - x0), max(0, y1 - y0)
    img = Image.new("L", (max(w, 1), max(h, 1)), 0)
    ImageDraw.Draw(img).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
    adv = int(round(font.getlength(ch)))
    return dict(code=ord(ch), w=w, h=h, adv=adv, dy=-y0, dx=x0, bmp=img.tobytes() if w and h else b"")


def rle(alpha8):
    """Kompresja glifu: piksele 4-bitowe (0..15), strumień półbajtów (starszy pierwszy):
    0..7   - (t+1) pikseli przezroczystych,
    8..11  - (t-7) pikseli pełnych (15),
    12..15 - (t-11) pikseli pośrednich, każdy w kolejnym półbajcie."""
    q = [(a + 8) // 17 for a in alpha8]
    out, i = [], 0
    while i < len(q):
        v, j = q[i], i
        if v == 0:
            while j < len(q) and q[j] == 0 and j - i < 8: j += 1
            out.append(j - i - 1)
        elif v == 15:
            while j < len(q) and q[j] == 15 and j - i < 4: j += 1
            out.append(8 + j - i - 1)
        else:
            while j < len(q) and q[j] not in (0, 15) and j - i < 4: j += 1
            out.append(12 + j - i - 1)
            out += q[i:j]
        i = j
    if len(out) % 2: out.append(0)
    return bytes(out[k] << 4 | out[k + 1] for k in range(0, len(out), 2))


def build_font(path, size, chars):
    """Format GMF (firmware/geekmagic_custom/font_render.h): nagłówek 6 B, tabela glifów po 9 B,
    dane RLE. Metryki liczone jak TFT_eSPI dla czcionek VLW (układ ekranów bez zmian)."""
    font = ImageFont.truetype(path, size)
    glyphs = [glyph(font, ch) for ch in sorted(set(chars), key=ord)]
    ascent = max(g["dy"] for g in glyphs)
    descent = max(max(g["h"] - g["dy"] for g in glyphs), 0)
    max_desc = descent
    for g in glyphs:
        c = g["code"]
        if ((0x20 < c < 0xA0 and c != 0x7F) or c > 0xFF) and g["h"] - g["dy"] > max_desc:
            max_desc = g["h"] - g["dy"]
    y_adv = ascent + max_desc
    space = (ascent + descent) * 2 // 7
    data = bytearray()
    table = bytearray()
    for g in glyphs:
        off = len(data)
        data += rle(g["bmp"])
        assert off < 65536 and 0 <= g["w"] < 256 and 0 <= g["h"] < 256 and 0 <= g["adv"] < 256
        table += struct.pack("<HBBBbbH", g["code"], g["w"], g["h"], g["adv"], g["dy"], g["dx"], off)
    assert y_adv < 256 and ascent < 256 and space < 256
    head = struct.pack("<HBBBB", len(glyphs), y_adv, ascent, space, 0)
    return bytes(head + table + data), ascent, descent, len(glyphs)


def main():
    head = [
        "// WYGENEROWANE przez tools/make_fonts.py - nie edytować ręcznie.",
        "// Czcionka Barlow, SIL Open Font License 1.1 (fonts/OFL.txt).",
    ]
    # Nagłówek tylko z deklaracjami: dane są w fonts.cpp, więc trafiają do obrazu raz
    # (definicje "static" w nagłówku byłyby kopiowane do każdego pliku .cpp, który go dołącza).
    h = head + ["#pragma once", "#include <Arduino.h>", ""]
    c = head + ['#include "fonts.h"', ""]
    total = 0
    for name, ttf, size, chars in SPECS:
        data, asc, desc, n = build_font(os.path.join(FONTS, ttf), size, chars)
        total += len(data)
        info = f"// {ttf} {size}px, {n} glifów, ascent {asc}, descent {desc}, {len(data)} B"
        h += [info, f"extern const uint8_t {name}[];"]
        c.append(info)
        c.append(f"const uint8_t {name}[] PROGMEM = {{")
        for i in range(0, len(data), 24):
            c.append("  " + ",".join(str(b) for b in data[i:i + 24]) + ",")
        c.append("};")
        c.append("")
        print(f"{name:12s} {ttf:22s} {size:3d}px {n:4d} glifów  {len(data):6d} B")
    open(OUT_H, "w").write("\n".join(h) + "\n")
    open(OUT_C, "w").write("\n".join(c))
    print(f"razem {total} B -> {OUT_H}, {OUT_C}")


if __name__ == "__main__":
    sys.exit(main())
