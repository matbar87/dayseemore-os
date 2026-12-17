#!/usr/bin/env bash
# Instaluje środowisko budowania w ./.sdk (wszystko pobierane z GitHuba, wersje przypięte).
# Wersja rdzenia MUSI odpowiadać tej z firmware producenta (Arduino ESP8266 core 3.1.x),
# bo bootloader eboot jest wgrywany razem z każdym obrazem OTA.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK="${SDK_DIR:-$ROOT/.sdk}"
CORE_TAG=3.1.2
TFT_TAG=V2.5.43
JSON_TAG=v7.4.3
CLI_VER=1.3.1

mkdir -p "$SDK/hardware/esp8266com" "$SDK/libraries"
if [ ! -d "$SDK/hardware/esp8266com/esp8266" ]; then
  git clone --depth 1 --branch "$CORE_TAG" https://github.com/esp8266/Arduino.git "$SDK/hardware/esp8266com/esp8266"
  (cd "$SDK/hardware/esp8266com/esp8266" && git submodule update --init --depth 1 && cd tools && python3 get.py)
fi
if [ ! -d "$SDK/libraries/TFT_eSPI" ]; then
  git clone --depth 1 --branch "$TFT_TAG" https://github.com/Bodmer/TFT_eSPI.git "$SDK/libraries/TFT_eSPI"
fi
if [ ! -d "$SDK/libraries/ArduinoJson" ]; then
  git clone --depth 1 --branch "$JSON_TAG" https://github.com/bblanchon/ArduinoJson.git "$SDK/libraries/ArduinoJson"
fi
if [ ! -x "$SDK/arduino-cli" ]; then
  curl -fsSL "https://github.com/arduino/arduino-cli/releases/download/v$CLI_VER/arduino-cli_${CLI_VER}_Linux_64bit.tar.gz" \
    | tar xz -C "$SDK" arduino-cli
fi
echo "Gotowe: $SDK"
