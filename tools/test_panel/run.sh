#!/usr/bin/env bash
# Testy panelu WWW w przeglądarce, z udawanym urządzeniem. Potrzebne: ./build.sh, tools/get_stock.sh i Playwright.
#   STORE_DATA = wynik store/build.js albo kopia gałęzi "data" repozytorium dayseemore-store (domyślnie pobierana z GitHuba)
#   SHOTS      = katalog na zrzuty ekranu (opcjonalnie)
set -euo pipefail
cd "$(dirname "$0")/../.."
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
RAW=https://raw.githubusercontent.com
export STOCK_ZIP="${STOCK_ZIP:-$T/stock.zip}" OLD_GZ="${OLD_GZ:-$T/old.gz}"
[ -f "$STOCK_ZIP" ] || curl -sSfL -o "$STOCK_ZIP" "$RAW/GeekMagicClock/smalltv-ultra/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip"
[ -f "$OLD_GZ" ] || curl -sSfL -o "$OLD_GZ" "$RAW/matbar87/dayseemore-os/26ccbde/release/dayseemore-os-v0.8.4.bin.gz"
if [ -z "${STORE_DATA:-}" ]; then
  git clone -q --depth 1 -b data https://github.com/matbar87/dayseemore-store "$T/store"
  export STORE_DATA="$T/store"
fi
node tools/test_panel/update.js & A=$!
node tools/test_panel/modules.js & B=$!
wait $A && wait $B
