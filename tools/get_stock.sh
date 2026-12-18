#!/usr/bin/env bash
# Downloads the original GeekMagic firmware 9.0.50 from the vendor's GitHub repository and prepares
# release/stock/FW-Smalltv-Ultra-V9.0.50.bin.gz (gzip -9 -n). The vendor's file is not redistributed
# with this project, so it is fetched from the source; checksums guarantee the exact same bytes.
set -euo pipefail
cd "$(dirname "$0")/.."

URL="https://raw.githubusercontent.com/GeekMagicClock/smalltv-ultra/main/Ultra-V9.0.50/FW-Smalltv-Ultra-V9.0.50.zip"
BIN_SHA=a40e79eb3ff557acb8e55c7114faa8e64c82974030a54328ffc21adb75c9d32e
GZ_SHA=f4aeb754f462911acc119ae78230ac63e777436d5e5c8bb0d939dceca6cd7abe
OUT=release/stock/FW-Smalltv-Ultra-V9.0.50.bin.gz

if [ -f "$OUT" ] && echo "$GZ_SHA  $OUT" | sha256sum -c --status; then
  echo "$OUT already present (checksum OK)"
  exit 0
fi

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
echo "downloading $URL"
curl -sSfL -o "$TMP/fw.zip" "$URL"
python3 -I - "$TMP/fw.zip" "$TMP/fw.bin" <<'EOF'
import sys, zipfile
open(sys.argv[2], "wb").write(zipfile.ZipFile(sys.argv[1]).read("FW-Smalltv-Ultra-V9.0.50.bin"))
EOF
echo "$BIN_SHA  $TMP/fw.bin" | sha256sum -c --status || { echo "unexpected .bin checksum - file changed at the source" >&2; exit 1; }
gzip -9 -n -c "$TMP/fw.bin" > "$TMP/fw.bin.gz"
echo "$GZ_SHA  $TMP/fw.bin.gz" | sha256sum -c --status || { echo "unexpected .gz checksum" >&2; exit 1; }
mkdir -p release/stock
mv "$TMP/fw.bin.gz" "$OUT"
echo "$OUT ready ($(stat -c %s "$OUT") B, SHA-256 OK)"
