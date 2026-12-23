#!/usr/bin/env bash
# Szyfrowanie HTTPS dokładnie takie jak na urządzeniu, sprawdzane na PC.
#   run.sh        lokalny serwer (openssl) z każdym szyfrem osobno, bez internetu
#   run.sh live   także prawdziwe serwery, które urządzenie pyta samo: GitHub (dane ze Store) i Frankfurter (kursy NBP)
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SDK="${SDK_DIR:-$ROOT/.sdk}" FW="$ROOT/firmware/geekmagic_custom"
CORE="$SDK/hardware/esp8266com/esp8266"
[ -d "$CORE/tests/host" ] || { echo "brak rdzenia ESP8266 - najpierw tools/setup_toolchain.sh" >&2; exit 1; }
T="$(mktemp -d)"
trap 'kill $(jobs -p) 2>/dev/null || true; rm -rf "$T"' EXIT

H="$CORE/tests/host/common"; C="$CORE/cores/esp8266"; L="$CORE/libraries"; B="$CORE/tools/sdk/ssl/bearssl"
FLAGS=(-g -O1 -w -funsigned-char -DHOST_MOCK=1 -DLWIP_IPV6=0 -DNONOSDK221=1 -DF_CPU=80000000 -DBEARSSL_SSL_BASIC -DARDUINOJSON_USE_DOUBLE=0
  -include "$ROOT/tools/test_web_form/host_compat.h" -include "$H/mock.h" -include "$H/c_types.h"
  -I"$H" -I"$CORE/tests/host" -I"$C" -I"$L/ESP8266WiFi/src" -I"$L/ESP8266HTTPClient/src"
  -I"$CORE/tools/sdk/include" -I"$CORE/tools/sdk/lwip2/include" -isystem "$SDK/libraries/ArduinoJson/src" -I"$FW")
SRC=("$C"/{StreamSend,Stream,WString,Print,FS,MD5Builder,core_esp8266_noniso,stdlib_noniso,Schedule,HardwareSerial,IPAddress,base64,LwipIntf,LwipIntfCB,crc32,time}.cpp
  "$C"/libb64/{cencode,cdecode}.cpp
  "$H"/{Arduino,MockUART,MockTools,MocklwIP,HostWiring,ClientContextSocket,ClientContextTools,MockWiFiServerSocket,MockWiFiServer,UdpContextSocket,MockEsp,user_interface,DhcpServer,strl}.cpp
  "$H"/{md5,noniso}.c
  "$L"/ESP8266WiFi/src/{ESP8266WiFi,ESP8266WiFiAP,ESP8266WiFiGeneric,ESP8266WiFiSTA,ESP8266WiFiScan,WiFiClient,WiFiClientSecureBearSSL,BearSSLHelpers,CertStoreBearSSL}.cpp
  "$L"/ESP8266HTTPClient/src/ESP8266HTTPClient.cpp
  "$FW"/{http_json,tls_gcm}.cpp "$ROOT/tools/test_tls/test.cpp")

compile() {
  case "$1" in
    */MockEsp.cpp) set -- "$@" -DgetFreeHeap=mockFreeHeap -DgetMaxFreeBlockSize=mockMaxFreeBlockSize ;;&
    */ClientContext*.cpp) set -- "$@" -Dconnect=test_connect -Dgethostbyname=test_gethostbyname ;;&
    */bearssl/*) gcc -Os -w -DBR_SLOW_MUL15=1 -I"${1%%/bearssl/*}/bearssl/src" -I"${1%%/bearssl/*}/bearssl/inc" -c "$1" -o "$2" ;;
    *.c) gcc -std=gnu17 "${@:3}" -c "$1" -o "$2" ;;
    *) g++ -std=gnu++17 -fno-rtti "${@:3}" -c "$1" -o "$2" ;;
  esac
}
export -f compile
mapfile -t BR < <(find "$B/src" -name '*.c')
mkdir "$T/br"
{ for i in "${!SRC[@]}"; do printf '%s\0%s\0' "${SRC[$i]}" "$T/$i.o"; done; for i in "${!BR[@]}"; do printf '%s\0%s\0' "${BR[$i]}" "$T/br/$i.o"; done; } |
  xargs -0 -n2 -P"$(nproc)" bash -c 'compile "${@: -2:1}" "${@: -1}" "${@:1:$#-2}"' _ "${FLAGS[@]}"
ar rcs "$T/br.a" "$T"/br/*.o
g++ "$T"/*.o "$T/br.a" -lpthread -o "$T/test"

BAD=0
get() { local rc=0; timeout 60 "$T/test" get "$1" "$2" 2>>"$T/err" || rc=$?; return $rc; }
"$T/test" ghash || BAD=1

# Lokalny serwer: krótki plik, plik dłuższy od pierwszego bufora (8 KB) i serwer z samym ECDHE.
cd "$T"
openssl req -x509 -newkey rsa:2048 -nodes -keyout key.pem -out cert.pem -days 2 -subj /CN=localhost 2>/dev/null
echo '{"until": 1}' > s.json
python3 -I -c 'import json; print(json.dumps({"x": list(range(5000))}))' > l.json
PORT=$((20000 + RANDOM % 20000))
for SUITE in AES128-GCM-SHA256 AES256-GCM-SHA384 AES128-SHA256 AES256-SHA256 AES128-SHA AES256-SHA ECDHE-RSA-AES128-GCM-SHA256; do
  PORT=$((PORT + 1)) WANT=ok
  case $SUITE in ECDHE*) WANT="serwer wymaga szyfrowania" ;; esac
  openssl s_server -accept 127.0.0.1:$PORT -key key.pem -cert cert.pem -tls1_2 -cipher "$SUITE@SECLEVEL=0" -WWW >/dev/null 2>&1 &
  for _ in $(seq 50); do (: < "/dev/tcp/127.0.0.1/$PORT") 2>/dev/null && break; sleep 0.1; done
  for F in s l; do
    printf '%-28s ' "$SUITE"
    get "https://127.0.0.1:$PORT/$F.json" "$WANT" || BAD=1
  done
done

if [ "${1:-}" = live ]; then
  FROM="$(date -u -d '-20 days' +%F)"
  for URL in https://raw.githubusercontent.com/matbar87/dayseemore-store/data/{zorza/5,swieta/PL,prad/PL}.json \
    "https://api.frankfurter.dev/v2/rates?base=EUR&quotes=PLN&providers=NBP&from=$FROM"; do
    for TRY in 1 2 3; do RC=0; get "$URL" ok || RC=$?; [ $RC = 0 ] && break; sleep $((TRY * 3)); done
    # Cudza awaria (3 = brak połączenia albo kod HTTP, 124 = brak odpowiedzi) nie zatrzymuje wydania, błąd szyfrowania tak.
    if [ $RC = 3 ] || [ $RC = 124 ]; then echo "::warning::$URL: nie udało się połączyć, szyfrowanie niesprawdzone"; elif [ $RC != 0 ]; then BAD=1; fi
  done
fi
[ $BAD = 0 ] || { tail -5 "$T/err"; echo "TLS: są błędy"; exit 1; }
echo "TLS: wszystko OK"
