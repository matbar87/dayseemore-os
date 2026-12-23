#!/usr/bin/env bash
# Kompiluje na PC silnik modułów z firmware: build.sh <test.cpp|check.cpp> <plik wynikowy> [dodatkowe flagi]
# Potrzebne jest źródło ArduinoJson (pobiera je tools/setup_toolchain.sh; inne miejsce: JSON_DIR).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
FW="$ROOT/firmware/geekmagic_custom"
HERE="$ROOT/tools/test_modules"
JSON="${JSON_DIR:-$ROOT/.sdk/libraries/ArduinoJson}"
MAIN="$1" OUT="$2"
shift 2
O="$(mktemp -d)"
trap 'rm -rf "$O"' EXIT
FLAGS=(-std=c++17 -O1 -Wall -Wno-maybe-uninitialized -DARDUINOJSON_USE_DOUBLE=0 "$@")
printf '%s\n' "$HERE/$MAIN" "$HERE/world.cpp" "$ROOT/tools/sim/host_canvas.cpp" \
  "$FW"/{modules,expr,fx,cards,text_util,schedule,fonts,font_render,canvas_raster,rain_calc,qr}.cpp "$FW"/screen*.cpp |
  xargs -P "$(nproc)" -I{} sh -c 'src="$1"; out="$2"; shift 2; g++ -c "$src" -o "$out/$(basename "$src").o" "$@"' _ {} "$O" \
  "${FLAGS[@]}" -I"$HERE/host" -I"$HERE" -I"$FW" -I"$ROOT/tools/sim" -isystem "$JSON/src"
g++ "${FLAGS[@]}" "$O"/*.o -o "$OUT"
