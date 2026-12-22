#!/usr/bin/env bash
# Copies the current build into release/: the firmware, the panel (stored on the device by the browser) and
# latest.json, which the panel reads from main to offer an update.
# Run after ./build.sh, before merging to main. The build is reproducible, so the file matches
# the one CI publishes in Releases (CI compares the checksums).
set -euo pipefail
cd "$(dirname "$0")/.."

VER=$(sed -n 's/^#define FW_VERSION "\(.*\)"/\1/p' firmware/geekmagic_custom/config.h)
SRC=build/geekmagic_custom.bin.gz
PANEL=build/panel.gz
for f in "$SRC" "$PANEL"; do [ -f "$f" ] || { echo "missing $f - run ./build.sh first" >&2; exit 1; }; done

# Only a safe image goes to the repository.
REPORT=$(python3 tools/check_image.py "$SRC")
echo "$REPORT" | grep -q "WYNIK: BEZPIECZNY" || { echo "$REPORT"; echo "image is not BEZPIECZNY - not copied" >&2; exit 1; }

NAME="dayseemore-os-v$VER.bin.gz"
rm -f release/dayseemore-os-v*.bin.gz
cp "$SRC" "release/$NAME"
cp "$PANEL" release/panel.gz
printf '{"version":"%s","file":"%s","size":%s,"md5":"%s"}\n' \
  "$VER" "$NAME" "$(stat -c %s "$SRC")" "$(md5sum < "$SRC" | cut -d" " -f1)" > release/latest.json
(cd release && sha256sum "$NAME" panel.gz > SHA256SUMS.txt)
(cd release && python3 ../tools/check_image.py "$NAME" > check_image.txt)
# File names in the release guides follow the version.
sed -i "s/dayseemore-os-v[0-9][0-9.]*\.bin\.gz/$NAME/g" release/README.md release/README-PL.md README.md README-PL.md
echo "release/$NAME ($(stat -c %s "release/$NAME") B)"
cat release/SHA256SUMS.txt release/latest.json
