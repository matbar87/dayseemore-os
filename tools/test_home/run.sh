#!/usr/bin/env bash
# Testy protokołów urządzeń domowych na PC (wymaga: g++, libbearssl-dev).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
FW="$ROOT/firmware/geekmagic_custom"
# W systemowym BearSSL nagłówek jest w <bearssl.h>, w rdzeniu ESP8266 w <bearssl/bearssl.h>.
mkdir "$TMP/bearssl" && echo '#include_next <bearssl.h>' > "$TMP/bearssl/bearssl.h"
g++ -std=c++17 -O1 -g -Wall -Wextra -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  -I"$ROOT/tools/sim" -I"$FW" -I"$TMP" "$ROOT/tools/test_home/test_proto.cpp" "$FW/home_proto.cpp" -lbearssl -o "$TMP/t"
"$TMP/t"
