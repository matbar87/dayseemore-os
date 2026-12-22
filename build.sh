#!/usr/bin/env bash
# Buduje firmware do build/geekmagic_custom.bin (+ .bin.gz) i sprawdza go narzędziem check_image.py.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
SDK="${SDK_DIR:-$ROOT/.sdk}"
[ -x "$SDK/arduino-cli" ] || "$ROOT/tools/setup_toolchain.sh"

# Ustawienia płytki zgodne z nagłówkiem firmware producenta:
#   flash 4 MB, układ 4M3M (FS 3 MB, OTA ~512 KB), tryb DIO, 40 MHz, CPU 80 MHz.
FQBN="esp8266com:esp8266:generic:eesz=4M3M,FlashMode=dio,FlashFreq=40,xtal=80,ip=lm2n,mmu=3232,ssl=basic,exception=disabled"

# Konfiguracja TFT_eSPI dla ekranu SmallTV Ultra (ST7789V 240x240, bez CS, SPI mode 3).
TFT_FLAGS="-DUSER_SETUP_LOADED=1 -DST7789_DRIVER=1 -DTFT_WIDTH=240 -DTFT_HEIGHT=240 \
-DTFT_MOSI=13 -DTFT_SCLK=14 -DTFT_CS=-1 -DTFT_DC=0 -DTFT_RST=2 -DTFT_RGB_ORDER=TFT_BGR -DTFT_INVERSION_ON=1 \
-DSPI_FREQUENCY=40000000 \
-DARDUINOJSON_USE_DOUBLE=0 -DNO_GLOBAL_SPIFFS -DSPIFFS=TFT_NO_FS -include $ROOT/tools/tft_no_spiffs.h"

python3 -I "$ROOT/tools/make_web.py"   # panel WWW -> web_panel.h (gzip)
mkdir -p "$ROOT/build"
# build.float: bez obsługi %f w scanf (nieużywana, ok. 3 KB); printf jej potrzebuje.
ARDUINO_DIRECTORIES_USER="$SDK" ARDUINO_DIRECTORIES_DATA="$SDK/data" \
"$SDK/arduino-cli" compile --fqbn "$FQBN" \
  --build-property "build.extra_flags=$TFT_FLAGS" \
  --build-property "build.float=-u _printf_float" \
  --build-property "runtime.tools.ctags.path=${CTAGS_DIR:-$(dirname "$(command -v ctags)")}" \
  --output-dir "$ROOT/build" "$ROOT/firmware/geekmagic_custom" "$@"

BIN="$ROOT/build/geekmagic_custom.ino.bin"
cp "$BIN" "$ROOT/build/geekmagic_custom.bin"
gzip -9 -n -c "$BIN" > "$ROOT/build/geekmagic_custom.bin.gz"
python3 -I "$ROOT/tools/check_image.py" "$ROOT/build/geekmagic_custom.bin" "$ROOT/build/geekmagic_custom.bin.gz"
