#!/usr/bin/env bash
# Testy na PC: harmonogramy, mDNS, MQTT, deszcz (z wykrywaniem wyjścia poza bufor).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
FW="$ROOT/firmware/geekmagic_custom"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
CC=(g++ -std=c++17 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined -I"$ROOT/tools/sim" -I"$FW")
"${CC[@]}" "$ROOT/tools/sim/test_schedule.cpp" "$FW/schedule.cpp" -o "$T/schedule" &
"${CC[@]}" "$ROOT/tools/sim/test_proto.cpp" "$FW/mdns_proto.cpp" "$FW/mqtt_proto.cpp" "$FW/rain_calc.cpp" -o "$T/proto" &
wait %1; wait %2
"$T/schedule"
"$T/proto"
