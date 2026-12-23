#!/usr/bin/env bash
# Testy na PC: ustawienia, harmonogramy, strefy czasowe, mDNS, MQTT, deszcz, wybór ekranu, odświeżanie ekranów, ikony pogody, obraz na matrycy i podgląd (z wykrywaniem wyjścia poza bufor).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
FW="$ROOT/firmware/geekmagic_custom"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
CC=(g++ -std=c++17 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined -I"$ROOT/tools/sim" -I"$FW")
"${CC[@]}" "$ROOT/tools/sim/test_schedule.cpp" "$FW/schedule.cpp" -o "$T/schedule" &
"${CC[@]}" "$ROOT/tools/sim/test_proto.cpp" "$FW/mdns_proto.cpp" "$FW/mqtt_proto.cpp" "$FW/rain_calc.cpp" -o "$T/proto" &
"${CC[@]}" -O1 "$ROOT"/tools/sim/{test_redraw,host_canvas}.cpp "$FW"/screen*.cpp \
  "$FW"/{schedule,fonts,font_render,canvas_raster,rain_calc,qr}.cpp -o "$T/redraw" &
"${CC[@]}" -O2 "$ROOT/tools/sim/test_matrix.cpp" "$FW"/{canvas_tft,schedule,fonts,font_render,canvas_raster,rain_calc,qr}.cpp \
  "$FW"/screen*.cpp -Wl,--wrap=_ZN10ScreenUtil4ringER6CanvasPKNS_3ArcEiRK6Colorsbi -o "$T/matrix" &
"${CC[@]:0:5}" -I"$ROOT/tools/sim/ui" "${CC[@]:5}" -O1 "$ROOT/tools/sim/test_ui.cpp" "$FW"/{ui,canvas_tft,schedule,fonts,font_render,canvas_raster,rain_calc,qr}.cpp \
  "$FW"/screen*.cpp -o "$T/ui" &
"${CC[@]}" -O1 "$ROOT"/tools/sim/{test_icons,host_canvas}.cpp "$FW"/screen*.cpp \
  "$FW"/{schedule,fonts,font_render,canvas_raster,rain_calc,qr}.cpp -o "$T/icons" &
"${CC[@]:0:5}" -I"$ROOT/tools/sim/settings" "${CC[@]:5}" "$ROOT/tools/sim/test_settings.cpp" "$FW"/{settings,files,schedule}.cpp -o "$T/settings" &
"${CC[@]}" "$ROOT/tools/sim/test_tz.cpp" "$FW/tz_scan.cpp" -o "$T/tz" &
wait %1; wait %2; wait %3; wait %4; wait %5; wait %6; wait %7; wait %8
"$T/settings"
"$T/schedule"
"$T/tz" "$ROOT/web/panel.html"
"$T/proto"
"$T/ui"
"$T/ui" wifi
"$T/ui" rescue
"$T/icons" & pids=($!)
for v in 0 1 2 3; do "$T/matrix" $v & pids+=($!); done
for v in {0..15}; do "$T/redraw" $v & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done
