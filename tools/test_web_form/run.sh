#!/usr/bin/env bash
# Formularze multipart na prawdziwym ESP8266WebServer z .sdk, na PC (atrapy z tests/host rdzenia, ASan/UBSan).
#   run.sh        serwer z naszym web_form.cpp
#   run.sh stock  sama biblioteka: pokazuje błędy, które web_form.cpp naprawia
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
CORE="${SDK_DIR:-$ROOT/.sdk}/hardware/esp8266com/esp8266"
FW="$ROOT/firmware/geekmagic_custom"
[ -d "$CORE/tests/host" ] || { echo "brak rdzenia ESP8266 - najpierw tools/setup_toolchain.sh" >&2; exit 1; }
STOCK=0; [ "${1:-}" = stock ] && { STOCK=1; shift; }
T="$(mktemp -d)"
trap 'rm -rf "$T"' EXIT

H="$CORE/tests/host/common"; C="$CORE/cores/esp8266"; L="$CORE/libraries"
FLAGS=(-g -O1 -w -funsigned-char -fsanitize=address,undefined -fno-sanitize=alignment,null -fno-sanitize-recover=undefined
  -DHOST_MOCK=1 -DLWIP_IPV6=0 -DNONOSDK221=1 -DF_CPU=80000000 -DWEB_FORM_FILE_WAIT=3000 -include "$ROOT/tools/test_web_form/host_compat.h" -include "$H/mock.h" -include "$H/c_types.h"
  -I"$H" -I"$CORE/tests/host" -I"$C" -I"$L/ESP8266WiFi/src" -I"$L/ESP8266WebServer/src"
  -I"$CORE/tools/sdk/include" -I"$CORE/tools/sdk/lwip2/include" -I"$FW")
SRC=("$C"/{StreamSend,Stream,WString,Print,FS,MD5Builder,core_esp8266_noniso,stdlib_noniso,Schedule,HardwareSerial,IPAddress,base64,LwipIntf,LwipIntfCB,crc32,time}.cpp
  "$C"/libb64/{cencode,cdecode}.cpp
  "$H"/{Arduino,MockUART,MockTools,MocklwIP,HostWiring,ClientContextSocket,ClientContextTools,MockWiFiServerSocket,MockWiFiServer,UdpContextSocket,MockEsp,user_interface,DhcpServer,strl}.cpp
  "$H"/{md5,noniso}.c
  "$L"/ESP8266WiFi/src/{ESP8266WiFi,ESP8266WiFiAP,ESP8266WiFiGeneric,ESP8266WiFiSTA,ESP8266WiFiScan,WiFiClient}.cpp
  "$L"/ESP8266WebServer/src/detail/mimetable.cpp "$ROOT/tools/test_web_form/test.cpp")
if [ $STOCK = 1 ]; then FLAGS+=(-DSTOCK_PARSER); else SRC+=("$FW/web_form.cpp"); fi

compile() { case "$1" in *.c) gcc -std=gnu17 "${@:3}" -c "$1" -o "$2" ;; *) g++ -std=gnu++17 -fno-rtti "${@:3}" -c "$1" -o "$2" ;; esac; }
export -f compile
for i in "${!SRC[@]}"; do printf '%s\0%s\0' "${SRC[$i]}" "$T/$i.o"; done |
  xargs -0 -n2 -P"$(nproc)" bash -c 'compile "${@: -2:1}" "${@: -1}" "${@:1:$#-2}"' _ "${FLAGS[@]}"
g++ -fsanitize=address,undefined "$T"/*.o -lpthread -o "$T/test"

# Przypadki równolegle, każdy w osobnym procesie: błąd pamięci kończy program, a pozostałe i tak się wykonają.
PORT=$((20000 + RANDOM % 20000))
CASES=(plain many boundary cut upload text)
for i in "${!CASES[@]}"; do
  (RC=0; timeout 45 "$T/test" $((PORT + i)) "${CASES[$i]}" > "$T/$i.log" 2>&1 || RC=$?; echo $RC > "$T/$i.rc") &
done
wait
BAD=0
for i in "${!CASES[@]}"; do
  RC="$(cat "$T/$i.rc")"
  echo "== ${CASES[$i]}"
  grep -E "^(ok|BŁĄD|     |BŁĘDY)|ERROR: AddressSanitizer|^    #[0-6] |runtime error" "$T/$i.log" | cut -c1-200 || true
  [ "$RC" != 124 ] || echo "BŁĄD: serwer zawieszony (limit 45 s)"
  [ "$RC" = 0 ] || BAD=$((BAD + 1))
done
[ $BAD = 0 ] || { echo "Formularze multipart: przypadki z błędem: $BAD z ${#CASES[@]}"; exit 1; }
echo "Formularze multipart: wszystko OK"
