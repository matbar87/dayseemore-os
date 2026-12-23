#!/usr/bin/env bash
# Android app for Releases: checks a signed APK and copies it to release/dayseemore-app.apk (one file, always the
# latest version). Without an argument it only checks the file already there (CI does this before publishing).
#   tools/update_app.sh android/app/build/outputs/apk/basic/debug/app-basic-debug.apk
set -euo pipefail
cd "$(dirname "$0")/.."

OUT=release/dayseemore-app.apk
APK=${1:-$OUT}
# Android installs an update only when it is signed with the same key as the installed app.
CERT=f6235043cb476e9db53f3586bddcbd9d2607dfbd21cbec7de2786a1160e1e5af
SDK=${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}
BT=$(ls -d "$SDK"/build-tools/* | sort -V | tail -1)
VER=$(sed -n 's/.*versionName = "\(.*\)".*/\1/p' android/app/build.gradle.kts)

fail() { echo "$APK: $*" >&2; exit 1; }
INFO=$("$BT/aapt2" dump badging "$APK")
CERTS=$("$BT/apksigner" verify --print-certs "$APK")
grep -q "^package: name='io.github.matbar87.dayseemore' .*versionName='$VER'" <<<"$INFO" || fail "not version $VER from build.gradle.kts"
grep -q "SHA-256 digest: $CERT" <<<"$CERTS" || fail "signed with a different key - phones would refuse the update"
# Play Protect blocks installing apps with this access from a file; only the "basic" variant is published.
if grep -q BIND_NOTIFICATION_LISTENER <<<"$("$BT/aapt2" dump xmltree --file AndroidManifest.xml "$APK")"; then fail "this is the full variant"; fi

[ "$APK" = "$OUT" ] || cp "$APK" "$OUT"
echo "$OUT: version $VER, $(stat -c %s "$OUT") B, SHA-256 $(sha256sum "$OUT" | cut -d' ' -f1)"
