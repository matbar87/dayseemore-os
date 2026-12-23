#!/usr/bin/env bash
# Testy bootloadera: zanik zasilania przy każdej operacji na flash (także drugi, zaraz po pierwszym).
#   tools/test_boot/run.sh                        małe obrazy, wszystkie miejsca zaniku
#   tools/test_boot/run.sh stary.bin nowy.bin.gz  prawdziwe pliki, zanik w wybranych miejscach
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
CORE="${SDK_DIR:-$ROOT/.sdk}/hardware/esp8266com/esp8266"
EBOOT="$CORE/bootloaders/eboot"
UZ="$CORE/tools/sdk/uzlib/src"
LFS="$CORE/libraries/LittleFS/lib/littlefs"
FW="$ROOT/firmware/geekmagic_custom"
T="${KEEP:-$(mktemp -d)}"
[ -n "${KEEP:-}" ] || trap 'rm -rf "$T"' EXIT
STEP=1
[ $# -eq 0 ] || STEP=25

"$ROOT/bootloader/build.sh"
python3 -I "$HERE/make_images.py" "$ROOT/bootloader/boot.bin" "$T" "$@"
INC=(-I"$FW" -I"$EBOOT" -I"$CORE/tools/sdk/include" -I"$UZ" -I"$LFS")
gcc -O1 -w -DLFS_NO_DEBUG -DLFS_NO_WARN -DLFS_NO_ERROR -DLFS_NAME_MAX=32 "${INC[@]}" -c "$LFS/lfs.c" -o "$T/lfs.o" &
gcc -O1 -w "${INC[@]}" -c "$LFS/lfs_util.c" -o "$T/util.o" &
gcc -O1 -w "${INC[@]}" -c "$EBOOT/eboot_command.c" -o "$T/command.o" &
wait
g++ -std=c++17 -g -w -DLFS_NAME_MAX=32 "${INC[@]}" "$HERE/make_flash.cpp" "$T"/{lfs,util,command}.o -o "$T/make_flash"
"$T/make_flash" "$ROOT/bootloader/boot.bin" "$T/old.bin" "$T/new.gz" "$T/old.gz" "$T/flash.img"

gcc -O1 -g -w -fcommon -fsanitize=address,undefined -fno-sanitize=alignment -fno-sanitize-recover=undefined -DBOOT_TEST -DRUNTIME_BITS_TABLES \
  "${INC[@]}" -Dmain=eboot_main -c "$ROOT/bootloader/boot.c" -o "$T/boot.o"
gcc -O1 -g -w -fcommon -fsanitize=address,undefined -fno-sanitize=alignment -fno-sanitize-recover=undefined -DRUNTIME_BITS_TABLES \
  "${INC[@]}" "$HERE/test_boot.c" "$T/boot.o" "$EBOOT/eboot_command.c" "$UZ"/{tinflate,tinfgzip,crc32,adler32}.c -o "$T/host"
N=$(nproc)
all() {  # nazwa, polecenie przyjmujące numer i liczbę części
  local pids=() i bad=0
  for ((i = 0; i < N; i++)); do "$2" "$i" "$N" > "$T/$1.$i" 2>&1 & pids+=($!); done
  for i in "${pids[@]}"; do wait "$i" || bad=1; done
  echo "== $1 (część 1 z $N)"; cat "$T/$1.0"
  for ((i = 1; i < N; i++)); do tail -n 1 "$T/$1.$i"; done
  [ $bad = 0 ] || { cat "$T/$1".*; return 1; }
}
host() { "$T/host" "$T/flash.img" "$T/old.len" "$T/new.len" "$1" "$2" "$STEP"; }
all PC host

# Cała droga aktualizacji: kod z firmware (boot.cpp) z atrapami bibliotek ESP8266.
if [ $# -eq 0 ]; then
  mkdir -p "$T/fw"
  cp "$FW"/{boot.cpp,boot.h,boot_map.h,boot_job.h,config.h,lang.h} "$T/fw/"
  python3 -I "$ROOT/tools/make_web.py" --boot "$T/fw/boot_md5.h"
  for h in Arduino LittleFS MD5Builder coredecls ESP8266WebServer ESP8266WiFi settings ota web_auth pstr; do echo '#include "stubs.h"' > "$T/fw/$h.h"; done
  g++ -std=c++17 -g -O1 -w -fsanitize=address,undefined -fno-sanitize=alignment -DLFS_NAME_MAX=32 -I"$T/fw" -I"$HERE" -I"$EBOOT" -I"$UZ" -I"$LFS" \
    "$HERE/test_fw.cpp" "$T/fw/boot.cpp" "$T"/{lfs,util,command,boot}.o -x c -fcommon "$UZ"/{tinflate,tinfgzip,crc32,adler32}.c -o "$T/fwtest"
  fw() { ASAN_OPTIONS=detect_leaks=0 "$T/fwtest" "$T/old.bin" "$T/new.bin" "$T/old.gz" "$T/new.gz" "$ROOT/bootloader/boot.bin" "$1" "$2"; }
  all "firmware i bootloader" fw
fi

if ! command -v qemu-system-xtensa > /dev/null; then
  echo "Brak qemu-system-xtensa (pakiet qemu-system-misc): pomijam test gotowego binarium" >&2
  [ -z "${CI:-}" ] || exit 1
  exit 0
fi
GCC="$CORE/tools/xtensa-lx106-elf/bin/xtensa-lx106-elf-gcc"
"$GCC" -Os -w -mlongcalls -mtext-section-literals -ffreestanding -fno-builtin -fno-tree-loop-distribute-patterns -nostdlib "${INC[@]}" -T"$HERE/rom.ld" \
  "$HERE"/{rom.S,test_boot.c} "$EBOOT/eboot_command.c" "$HERE/mem.c" -lgcc -o "$T/rom.elf"
cpu() {
  printf "$(printf '\\x%02x\\0\\0\\0' "$1" "$2" "$STEP")" > "$T/arg.$1"
  timeout "${LIMIT:-900}" qemu-system-xtensa -M sim -cpu lx106 -m 8M -display none -monitor none -serial none -semihosting -kernel "$T/rom.elf" \
    -device loader,file="$T/flash.img",addr=0x51000000,force-raw=on -device loader,file="$T/old.len",addr=0x51800000,force-raw=on \
    -device loader,file="$T/new.len",addr=0x51A00000,force-raw=on -device loader,file="$T/arg.$1",addr=0x51C00000,force-raw=on
}
all "QEMU lx106" cpu
