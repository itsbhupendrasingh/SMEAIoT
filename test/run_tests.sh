#!/usr/bin/env bash
# Runs the SME AIoT SDK tests on this computer (no board needed). It builds the
# SDK twice, once as ESP32 and once as ESP8266, against small stand-ins for
# the Arduino core, WiFi, HTTPS, MQTT and LittleFS (test/fakes), and runs every
# test. Needs a C++17 compiler (g++ or clang++) and git (to fetch ArduinoJson 7
# once, into test/.deps).
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
DEPS="$HERE/.deps"
OUT="$HERE/.build"
CXX="${CXX:-$(command -v g++ || command -v clang++)}"

if [ ! -d "$DEPS/ArduinoJson/src" ]; then
  mkdir -p "$DEPS"
  git clone -q --depth 1 --branch v7.4.2 https://github.com/bblanchon/ArduinoJson.git "$DEPS/ArduinoJson"
fi

mkdir -p "$OUT"
cd "$ROOT"   # tests read files such as library.properties from here
SRC=(
  "$ROOT/src/SMEAIoT.cpp"
  "$ROOT/src/net/SMEHttp.cpp"
  "$ROOT/src/net/SMEMqtt.cpp"
  "$ROOT/src/net/SMECerts.cpp"
  "$ROOT/src/sync/SMESyncEngine.cpp"
  "$ROOT/src/storage/SMEStore.cpp"
  "$ROOT/src/SMEBoard.cpp"
  "$HERE/fakes/fakes.cpp"
)
FLAGS=(
  -std=c++17 -g -O0 -Wall -Wno-unused-function
  -I "$HERE/fakes" -I "$ROOT/src" -I "$DEPS/ArduinoJson/src"
  -DARDUINOJSON_ENABLE_ARDUINO_STRING=1
  -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0
  -DARDUINOJSON_ENABLE_PROGMEM=0
)

fail=0
for BOARD in ESP32 ESP8266; do
  echo "== $BOARD"
  for T in "$HERE"/test_*.cpp; do
    name="$(basename "$T" .cpp)"
    bin="$OUT/${name}_${BOARD}"
    "$CXX" "${FLAGS[@]}" -D"$BOARD" "${SRC[@]}" "$T" -o "$bin"
    "$bin" || fail=1
  done
done

if [ "$fail" -eq 0 ]; then
  echo "ALL SDK TESTS PASSED"
else
  echo "SOME SDK TESTS FAILED"
  exit 1
fi
