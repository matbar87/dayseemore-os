#!/usr/bin/env bash
# Testy ImageCheck na PC: prawdziwe obrazy (nasz build, oryginał) i obrazy celowo błędne.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
FW="$ROOT/firmware/geekmagic_custom"
gcc -O1 -c "$FW"/src/uzlib/{tinflate,tinfgzip,crc32,adler32}.c -I"$FW/src/uzlib"
mv ./*.o "$T/"
g++ -O1 -std=c++17 -o "$T/test" "$(dirname "$0")/test.cpp" "$FW/image_check.cpp" "$T"/*.o
python3 -I "$(dirname "$0")/make_cases.py" "$ROOT" "$T"
# shellcheck disable=SC2046
"$T/test" $(cat "$T/cases.txt")
