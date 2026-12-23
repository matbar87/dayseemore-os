#!/usr/bin/env bash
# Builds the permanent bootloader into bootloader/boot.bin (one 4 KB flash sector: image header, code, signature).
# The file in the repository is the one that was tested; a build that gives other bytes is an error.
#   bootloader/build.sh          build and compare with boot.bin
#   bootloader/build.sh --write  replace boot.bin (then run every test in tools/test_boot again)
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(dirname "$HERE")"
CORE="${SDK_DIR:-$ROOT/.sdk}/hardware/esp8266com/esp8266"
EBOOT="$CORE/bootloaders/eboot"
GCC="$CORE/tools/xtensa-lx106-elf/bin/xtensa-lx106-elf"
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT
cp "$HERE/boot.c" "$T/"
FLAGS=(-std=gnu17 -Os -fcommon -Wall -Wno-implicit-function-declaration -fno-inline-functions -nostdlib -mlongcalls
  -mno-text-section-literals -ffunction-sections -fdata-sections -free -fipa-pta -DRUNTIME_BITS_TABLES
  -I"$EBOOT" -I"$CORE/tools/sdk/include" -I"$CORE/tools/sdk/uzlib/src" -I"$ROOT/firmware/geekmagic_custom")
OBJ=()
for f in "$T/boot.c" "$EBOOT/eboot_command.c" "$CORE"/tools/sdk/uzlib/src/{tinflate,tinfgzip,crc32}.c; do
  o="$T/$(basename "$f" .c).o"
  "$GCC-gcc" "${FLAGS[@]}" -c "$f" -o "$o"
  OBJ+=("$o")
done
(cd "$EBOOT" && "$GCC-gcc" -Teboot.ld -nostdlib -Wl,--no-check-sections -Wl,--gc-sections -umain \
  -Wl,--start-group -Wl,--sort-common "${OBJ[@]}" -Wl,--end-group -o "$T/boot.elf")
python3 -I "$HERE/make_sector.py" "$GCC" "$T/boot.elf" "$T/boot.bin" "$EBOOT/eboot.elf"
if [ "${1:-}" = --elf ]; then cp "$T/boot.elf" "$2"; fi
if [ "${1:-}" = --write ]; then
  cp "$T/boot.bin" "$HERE/boot.bin"
elif ! cmp -s "$T/boot.bin" "$HERE/boot.bin"; then
  echo "bootloader/boot.bin does not match its source" >&2
  exit 1
fi
echo "bootloader/boot.bin: $(md5sum < "$HERE/boot.bin" | cut -d' ' -f1)"
