#!/usr/bin/env bash
# Kompiluje symulator ekranu (ten sam kod ekranów co w firmware) i zapisuje podglądy do docs/img/.
# Zmienne: SIM_STYLE=pole, SIM_WX=1, SIM_THEME=Nazwa, SIM_LANG=en (opis w sim_main.cpp).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="${1:-$ROOT/docs/img}"
TMP="$(mktemp -d)"
FW="$ROOT/firmware/geekmagic_custom"
g++ -std=c++17 -O2 -Wall -Wno-unused-function -I"$ROOT/tools/sim" -I"$FW" \
  "$ROOT"/tools/sim/{sim_main,host_canvas}.cpp "$FW"/screen*.cpp \
  "$FW"/{schedule,fonts,font_render,canvas_raster,rain_calc,qr}.cpp -o "$TMP/sim"
mkdir -p "$OUT"
"$TMP/sim" "$TMP" >/dev/null
python3 - "$TMP" "$OUT" <<'PY'
import glob, os, sys
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
field, en = os.environ.get("SIM_STYLE") == "pole", os.environ.get("SIM_LANG") == "en"
sheet_name = ("screens_field.png" if field else "screens_ring.png") if en else ("podglad_pole.png" if field else "podglad_ekranow.png")
# Arkusz do README: po jednym przykładzie każdego ekranu.
KEY = "01 03b 04 21 17 28 31 11 13 35 37 39 41 43 46 47 60 68".split()
shots, chosen = 0, {}
for p in sorted(glob.glob(os.path.join(src, "*.ppm"))):
    im = Image.open(p)
    name = os.path.splitext(os.path.basename(p))[0]
    im.resize((im.width * 2, im.height * 2), Image.NEAREST).save(os.path.join(out, name + ".png"))
    if im.size == (240, 232):  # widoczna część matrycy, gdy obudowa zasłania 8 dolnych linii
        shots += 1
        chosen[name.split("_")[0]] = im
cols, pad = 6, 10
rows = (len(KEY) + cols - 1) // cols
sheet = Image.new("RGB", (cols * (240 + pad) + pad, rows * (232 + pad) + pad), (96, 96, 102))
for i, k in enumerate(KEY):
    sheet.paste(chosen[k], (pad + i % cols * (240 + pad), pad + i // cols * (232 + pad)))
sheet.save(os.path.join(out, sheet_name))
print("zapisano", shots, "ekranów do", out)
PY
rm -rf "$TMP"
