#!/usr/bin/env bash
# Testy modułów ze Store na prawdziwym kodzie z firmware (z wykrywaniem wyjścia poza bufor).
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
"$HERE/build.sh" test.cpp "$T/test" -g -fsanitize=address,undefined -fno-sanitize-recover=undefined
"$T/test"
