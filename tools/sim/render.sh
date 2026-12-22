#!/usr/bin/env bash
# Kompiluje symulator ekranu (ten sam screen.cpp co w firmware) i zapisuje podglądy do docs/img/.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
OUT="${1:-$ROOT/docs/img}"
TMP="$(mktemp -d)"
FW="$ROOT/firmware/geekmagic_custom"
g++ -std=c++17 -O2 -Wall -Wno-unused-function -I"$ROOT/tools/sim" -I"$FW" \
  "$ROOT/tools/sim/sim_main.cpp" "$ROOT/tools/sim/host_canvas.cpp" "$FW/screen.cpp" "$FW/screen_tools.cpp" "$FW/screen_calendar.cpp" "$FW/schedule.cpp" "$FW/fonts.cpp" "$FW/font_render.cpp" "$FW/canvas_raster.cpp" "$FW/screen_focus.cpp" "$FW/screen_info.cpp" "$FW/screen_more.cpp" "$FW/screen_cards.cpp" "$FW/rain_calc.cpp" -o "$TMP/sim"
mkdir -p "$OUT"
"$TMP/sim" "$TMP" >/dev/null
python3 - "$TMP" "$OUT" <<'PY'
import glob, os, sys
from PIL import Image
src, out = sys.argv[1], sys.argv[2]
shots = []
for p in sorted(glob.glob(os.path.join(src, "*.ppm"))):
    im = Image.open(p)
    name = os.path.splitext(os.path.basename(p))[0]
    big = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
    big.save(os.path.join(out, name + ".png"))
    if im.size == (240, 240):
        shots.append(big)
# arkusz zbiorczy
cols = 3
rows = (len(shots) + cols - 1) // cols
pad = 16
sheet = Image.new("RGB", (cols * (480 + pad) + pad, rows * (480 + pad) + pad), (40, 40, 44))
for i, im in enumerate(shots):
    sheet.paste(im, (pad + (i % cols) * (480 + pad), pad + (i // cols) * (480 + pad)))
sheet.save(os.path.join(out, "podglad_ekranow.png"))
print("zapisano", len(shots), "ekranów do", out)
PY
rm -rf "$TMP"
