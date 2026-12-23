#!/usr/bin/env bash
# Testy na PC: harmonogramy, mDNS, MQTT, deszcz, odświeżanie ekranów (z wykrywaniem wyjścia poza bufor).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
FW="$ROOT/firmware/geekmagic_custom"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
CC=(g++ -std=c++17 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined -I"$ROOT/tools/sim" -I"$FW")
"${CC[@]}" "$ROOT/tools/sim/test_schedule.cpp" "$FW/schedule.cpp" -o "$T/schedule" &
"${CC[@]}" "$ROOT/tools/sim/test_proto.cpp" "$FW/mdns_proto.cpp" "$FW/mqtt_proto.cpp" "$FW/rain_calc.cpp" -o "$T/proto" &
"${CC[@]}" -O1 "$ROOT"/tools/sim/{test_redraw,host_canvas}.cpp "$FW"/screen*.cpp \
  "$FW"/{schedule,fonts,font_render,canvas_raster,rain_calc}.cpp -o "$T/redraw" &
wait %1; wait %2; wait %3
"$T/schedule"
"$T/proto"
pids=()
for v in 0 1 2 3 4 5 6 7; do "$T/redraw" $v & pids+=($!); done
for p in "${pids[@]}"; do wait "$p"; done
