#!/usr/bin/env bash
# Próba home.cpp + mdns.cpp na PC przeciw emulatorom urządzeń (bez dostępu do sieci: wszystko na 127.0.0.x).
# Wymaga: g++, libbearssl-dev, a w PYTHON: tinytuya greeclimate python-miio zeroconf (patrz make_vectors.py).
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
HERE="$ROOT/tools/test_home" FW="$ROOT/firmware/geekmagic_custom" PY="${PYTHON:-python3}"
TMP="$(mktemp -d)" EMU=
trap '[ -z "$EMU" ] || kill "$EMU" 2>/dev/null; rm -rf "$TMP"' EXIT
mkdir "$TMP/bearssl" && echo '#include_next <bearssl.h>' > "$TMP/bearssl/bearssl.h"
g++ -std=c++17 -O1 -g -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined \
  -I"$HERE/shim" -I"$FW" -I"$TMP" "$HERE/test_e2e.cpp" "$FW"/{home,mdns,home_proto}.cpp -lbearssl -o "$TMP/t"
"$PY" -W ignore "$HERE/emulator.py" > "$TMP/emu.log" 2>&1 & EMU=$!
for _ in $(seq 100); do grep -q gotowy "$TMP/emu.log" && break; sleep 0.1; done
rc=0
(cd "$TMP" && timeout 80 ./t) || rc=1
[ $rc = 0 ] || sort "$TMP/emu.log" | uniq -c | tail -15
"$PY" - "$TMP/e2e.json" <<'PY' || rc=1
import json, socket, sys
j = json.load(open(sys.argv[1]))
found = {(f["k"], f["i"]): f for f in j["found"]}
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.settimeout(3)
s.sendto(b"report", ("127.0.0.1", 50998))
r = json.loads(s.recv(65535))
ids = [("t", i) for i in ("plug33", "strip34", "dev22", "zly33", "zly34", "nowe35")] + [("g", "f4911e000001"), ("g", "f4911e000002"),
       ("x", "3001"), ("x", "3002"), ("x", "3003"), ("c", "cast0001"), ("s", "000E58000001")]
bad = [f"nie znaleziono {i}" for i in ids if i not in found]
if found.get(("s", "000E58000001"), {}).get("n") != "Salon & kuchnia": bad.append("nazwa pokoju Sonos")
if found.get(("c", "cast0001"), {}).get("n") != "Kuchnia": bad.append("nazwa Chromecasta")
if [d["n"] for d in j["devs"]] != ['Nowa "nazwa"', "Bez"] or [d["key"] for d in j["devs"]] != [True, False]: bad.append("lista urządzeń")
if r.get("host") != ["127.0.0.1"] or r.get("announced") != "127.0.0.1": bad.append(f"nazwa .local: {r}")
if not r.get("probed") or not r.get("qu"): bad.append("zapytania o urządzenia Tuya 3.5 / mDNS unicast")
bad += r["problems"]
print("szukanie, JSON i nazwa .local:", "OK" if not bad else bad)
sys.exit(bool(bad))
PY
exit $rc
