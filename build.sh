#!/usr/bin/env bash
# Buduje firmware do build/geekmagic_custom.bin (+ .bin.gz) i sprawdza go narzędziem check_image.py.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
SDK="${SDK_DIR:-$ROOT/.sdk}"
[ -x "$SDK/arduino-cli" ] || "$ROOT/tools/setup_toolchain.sh"

# Ustawienia płytki zgodne z nagłówkiem firmware producenta:
#   flash 4 MB, układ 4M3M (FS 3 MB, OTA ~512 KB), tryb DIO, 40 MHz, CPU 80 MHz.
FQBN="esp8266com:esp8266:generic:eesz=4M3M,FlashMode=dio,FlashFreq=40,xtal=80,ip=lm2n,mmu=3232,ssl=basic,exception=disabled"

CXX_FLAGS="-DARDUINOJSON_USE_DOUBLE=0 -DNO_GLOBAL_SPIFFS"

python3 -I "$ROOT/tools/make_web.py"   # panel WWW -> web_panel.h (gzip)
mkdir -p "$ROOT/build"
# build.float: bez %f w printf i scanf (razem ok. 10 KB); liczby formatuje NUM() z pstr.h.
if grep -nE '%[-+0-9.*]*l?[fge][^a-z]' "$ROOT"/firmware/geekmagic_custom/*.{cpp,h} | grep -E 'printf|PSTR'; then
  echo "BŁĄD: %f w printf nic nie wypisze - użyj NUM() z pstr.h" >&2
  exit 1
fi
ARDUINO_DIRECTORIES_USER="$SDK" ARDUINO_DIRECTORIES_DATA="$SDK/data" \
"$SDK/arduino-cli" compile --fqbn "$FQBN" \
  --build-property "build.extra_flags=$CXX_FLAGS" \
  --build-property "build.float=" \
  --build-property "runtime.tools.ctags.path=${CTAGS_DIR:-$(dirname "$(command -v ctags)")}" \
  --output-dir "$ROOT/build" "$ROOT/firmware/geekmagic_custom" "$@"

BIN="$ROOT/build/geekmagic_custom.ino.bin"
cp "$BIN" "$ROOT/build/geekmagic_custom.bin"
python3 -I "$ROOT/tools/compress.py" "$BIN" "$ROOT/build/geekmagic_custom.bin.gz"
python3 -I "$ROOT/tools/check_image.py" "$ROOT/build/geekmagic_custom.bin" "$ROOT/build/geekmagic_custom.bin.gz"
