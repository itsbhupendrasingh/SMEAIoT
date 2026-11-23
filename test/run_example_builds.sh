#!/usr/bin/env bash
# Builds and runs every example in examples/01.GettingStarted, 02.Widgets and
# 03.Sensors, once as ESP32 (NuttyFi32) and once as ESP8266 (NuttyFi 2.0).
# Other libraries (Servo, DHT, LCD, NeoPixel) are small stand-ins in
# test/example_libs. Run test/run_tests.sh once first (it fetches ArduinoJson).
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
DEPS="$HERE/.deps"
OUT="$HERE/.build/examples"
CXX="${CXX:-$(command -v g++ || command -v clang++)}"
mkdir -p "$OUT"
cd "$ROOT"
SRC=(
  "$ROOT/src/SMEAIoT.cpp" "$ROOT/src/net/SMEHttp.cpp" "$ROOT/src/net/SMEMqtt.cpp" "$ROOT/src/net/SMECerts.cpp"
  "$ROOT/src/sync/SMESyncEngine.cpp" "$ROOT/src/storage/SMEStore.cpp" "$ROOT/src/SMEBoard.cpp" "$HERE/fakes/fakes.cpp"
)
FLAGS=(
  -std=c++17 -O0 -Wall -Wno-unused-function
  -I "$HERE/example_libs" -I "$HERE" -I "$HERE/fakes" -I "$ROOT/src" -I "$DEPS/ArduinoJson/src"
  -DARDUINOJSON_ENABLE_ARDUINO_STRING=1 -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_PROGMEM=0
)
fail=0; n=0
for BOARD in ESP32 ESP8266; do
  mkdir -p "$OUT/$BOARD"
  for f in "${SRC[@]}"; do "$CXX" "${FLAGS[@]}" -w -D"$BOARD" -c "$f" -o "$OUT/$BOARD/$(basename "$f" .cpp).o" & done
  wait
  for INO in "$ROOT"/examples/*/*.ino; do
    name="$(basename "$INO" .ino)"
    bin="$OUT/${name}_${BOARD}"
    if "$CXX" "${FLAGS[@]}" -D"$BOARD" -DSKETCH="\"$INO\"" "$HERE/example_build.cpp" "$OUT/$BOARD"/*.o -o "$bin" && "$bin" > "$bin.log"; then
      n=$((n + 1))
    else
      echo "FAILED: $name on $BOARD"; cat "$bin.log" 2>/dev/null || true; fail=1
    fi
  done
done
if [ "$fail" -eq 0 ]; then echo "ALL $n EXAMPLE BUILDS PASSED"; else echo "SOME EXAMPLE BUILDS FAILED"; exit 1; fi
