# Changelog

## 1.1.0 (2026-11-24): more Wi-Fi boards

- **New boards:** Raspberry Pi Pico W and Pico 2 W, Pimoroni Pico Plus 2W, Galactic
  Unicorn, Stellar Unicorn and Badger 2350 (Raspberry Pi Pico/RP2040/RP2350 package by
  Earle Philhower), and the Arduino Nano RP2040 Connect (Arduino Mbed OS Nano Boards +
  WiFiNINA). Every ESP32 and ESP8266 board works as before, including the Arduino Nano
  ESP32 and the ESP32-P4 boards with an ESP32-C6 for Wi-Fi.
- The same sketch, calls and examples on every board. The board-specific parts are in
  one new file, `src/SMEPlatform.h` (Wi-Fi start, TLS socket, network time, free memory,
  MAC address).
- Pico W family: Wi-Fi joins without blocking (`beginNoBlock`), the radio stays awake
  for MQTT, BearSSL with the pinned root (as on NuttyFi 2.0), network time from NTP,
  LittleFS for the flash store.
- Nano RP2040 Connect: the NINA chip does the TLS (its own root certificates); a small
  HTTP/1.1 client (`src/net/SMEHttpLite.h`: keep-alive, Content-Length or chunked
  bodies, timeouts) stands in for HTTPClient, which the Mbed core has not got. Time comes
  from the NINA chip.
- Boards without auto reconnect (Pico W, Nano RP2040 Connect): the SDK rejoins 8 s after
  a drop (`SME_WIFI_REJOIN_DELAY`), then every `SME_WIFI_RETRY_INTERVAL`.
- Pin names for the new boards (`SME_LED`, `SME_BUTTON`, `SME_SDA`/`SME_SCL`, free GPIOs,
  analog channels through the board's 12-bit ADC). `SME_BUTTON` can be set in the sketch.
- GraphSimulated and GraphSyncTest print with `print()` instead of `printf()` (the Mbed
  core's Serial has no `printf`); the output is the same.
- Tests: the suite now runs for ESP32, ESP8266, Pico W and Nano RP2040 Connect, with
  tests for the HTTP client, the rejoin, NINA time and the new pin maps. The stand-ins
  are up to date with the 1.0.0 sources again (`setSleep`, `macAddress(mac)`, the MAC
  client id, the presence beacon, the 16 KB ESP8266 memory floor) and the example
  builds compile again.

## 1.0.0 (2026-11-23): first public release

- Connects to the SME AIoT cloud (production). `SME.setServerUrl(url)` before `SME.begin()` points a sketch at another server.
- The server certificate is checked (pinned root, ISRG Root X1) for HTTPS and MQTT.
- Internal debug output off; `#define SME_PRINT Serial` shows the plain status lines.
- Library name `SMEAIoT` (the same as `#include <SMEAIoT.h>`), ready for the Arduino IDE Library Manager; MIT license file.
- Builds on older ESP32 cores too (1.0.5 / 1.0.6, which the NuttyFi32 board package is based on): a core without LittleFS skips the flash store (state saving, `SME_STATE_PERSIST 1`, needs LittleFS).
- The calls, behaviour and examples are those of the development builds below.

## Development builds before 1.0.0 (versioned 0.0.1)

### Changed
- **Examples: only these seven**, each one sketch for NuttyFi 2.0 and NuttyFi32:
  InbuiltLED (Switch TP0 → LED), SendValues (TP1, TP2), SliderToSerial (Slider TP3 →
  Serial Monitor), ButtonToLEDWidget (BOOT/FLASH button → LED widget TP4), Messenger
  (Serial Monitor ↔ Messenger TP15), GraphSimulated (TP0–TP3), GraphSyncTest (TP0–TP3).
- Board LED: NuttyFi 2.0 GPIO2 (D4, on = LOW), NuttyFi32 GPIO13 (on = HIGH).
  `SME_BUTTON` = GPIO0 (BOOT / FLASH button, pressed = LOW) on both boards.
- **Renamed to SME AIoT SDK.** Library name "SME AIoT" (File › Examples › SME AIoT),
  header `SMEAIoT.h`, folder `SMEAIoT`. `#include <SMEIoT.h>` still works.
  Delete an old `SMEIoT` folder from your libraries directory when updating.
- Status lines say "SME AIoT": "Connecting to SME AIoT cloud...",
  "Could not connect to SME AIoT cloud, retrying...".
- Unchanged on purpose: the API (`SME`, `SME_LISTEN`, `TP0`...), MQTT topics
  (`smeiot/devices/...`), endpoints and JSON, which the backend relies on.

### Fixed
- **Stored values could be lost when the device came online.** The device said
  "online" before it subscribed to its commands topic. The backend answers "online"
  by sending the stored pin values at once, and when the broker had no saved session
  for the device (first connection, or a Mosquitto restart without persistence) those
  values arrived before the subscription and were dropped; the device then waited for
  a later resend. It now subscribes first, then says "online" (`src/net/SMEMqtt.cpp`).
- Tests: the expected server address follows `SME_BASE_URL` (production by default),
  so the suite passes again; new test for the subscribe-then-online order.
- **Final connection flow:** power on → WiFi → time → handshake (HTTPS) → MQTT
  (subscribe, then "online") → the backend's stored values are applied → the device's
  own data. No data goes over HTTPS before MQTT (the "first data over HTTP" step and its
  2 s MQTT delay were removed: they sent the start-up state, e.g. LED OFF, before the
  cloud's real state). After MQTT (re)connects the device holds its own data for
  `SME_ONLINE_HOLD` (1000 ms) so the `SME_LISTEN` handlers apply the stored values first.
  Tip: show a device "online" in the app when its MQTT `{"status":"online"}` arrives.
- **Pins published close together go out together.** `SME_FLUSH_INTERVAL` is 200 ms
  (a collecting window), so values published within it share one message and one
  timestamp on the graph; commands coming down are never delayed by it. Only changed
  pins are sent, so `setDeadband` / `setMinInterval` work; a full snapshot of every pin
  goes out after each (re)connect (`SME_RESYNC_BATCH` 48: one message on a normal
  device). An idle device sends nothing.
- **Time from the server when NTP is slow or blocked** (`src/net/SMETimeHttp.h`): the
  board also reads the time from the SME AIoT server's HTTP Date header (port 80), so
  it no longer hangs on "Waiting for time". Its socket uses `sme_set_timeout_ms()`, so
  the 3 s timeout is 3 s on NuttyFi32 with Arduino-ESP32 core 2.x too (not 3000 s).
- **A removed / powered-off board took 30-60 s to show offline.** The MQTT keep-alive
  was 45 s, so the broker waited about 1.5x that before firing the Last-Will. It is
  10 s now (`SME_MQTT_KEEPALIVE` in `src/SMEConfig.h`, the ESP8266 floor), so a yanked
  board shows offline in ~15 s. Lower (5 s) risks a live ESP8266 flapping during a TLS
  handshake, so 10 s is the safe minimum. On an abrupt power cut the TCP socket is
  never closed, so the keep-alive timeout is the floor — "offline" cannot be instant.
- **Presence: MQTT first, HTTP heartbeat as the fallback (industry pattern).** While
  MQTT is the live link, online/offline ride the birth + Last-Will (fast, ~15 s) and
  no HTTP ping is sent. If MQTT is unavailable the board falls back to the HTTP
  heartbeat (`SME_HTTP_HEARTBEAT`, default 1, every SME_HEARTBEAT_INTERVAL) so presence
  is still known — slower (~40 s silence rule) but never "unknown". The new status log
  shows which link the board is on. Set `SME_HTTP_HEARTBEAT 0` for MQTT-only.
- **The Serial Monitor hid the connection steps.** With `#define SME_PRINT Serial` the
  device now prints the whole process end to end: "Verifying device with the cloud...",
  "Device verified & registered", the Device ID, whether the server offered MQTT or
  HTTP, "MQTT connected" (or the exact `MQTT connect FAILED (state N)` so a broker or
  certificate problem is obvious at a glance), "MQTT link lost - reconnecting",
  "Getting the latest values from the cloud..." and "First data sent". These lines used
  to be behind SME_DEBUG only. Never printed: token, passwords, MQTT login, dashboard
  id, server address.

## Development history (builds before the version was reset to 0.0.1)

### 0.0.7

#### Fixed
- **NuttyFi32 HTTPS timeout was about 4 hours.** On Arduino-ESP32 core 2.x
  `WiFiClientSecure::setTimeout()` takes seconds, so `setTimeout(15000)` meant 15000 s.
  A stalled registration or fallback request could freeze the board. Now
  `sme_set_timeout_ms()` (in `src/net/SMETls.h`) gives 15 s on every board and core.
- **Five examples did not compile for NuttyFi32** (Basic, Clock, Payload, MultiPin,
  AllInOne): they used `LED_BUILTIN`, which "ESP32 Dev Module" does not define (and it
  would be GPIO2, not the NuttyFi32 LED on GPIO13). They now use `SME.led()`.
- **Example pins clashed with the NuttyFi32 board**: SwitchRelay, LEDColor, SyncButton,
  ButtonStatus and MotionAlert used GPIO26/27 (the onboard ADS1115 I2C bus); GaugeChart,
  SoilMoisture, MultipleValues and SendPolicy read GPIO34, which no port is wired to.
  All examples now use the shared pin names; NuttyFi 2.0 wiring is unchanged except
  SwitchRelay (relay moved from D1 to D5, since D1 is I2C SCL).
- README: the Quick Start called `SME.setServer()`, which does not exist; ArduinoJson
  is v7, not v6; version and `SME_FULL_RESYNC_INTERVAL` default corrected; settings are
  changed in `src/SMEConfig.h` (a sketch `#define` does not reach the SDK's files).
- The test stand-in defined `LED_BUILTIN` on both boards, which hid the NuttyFi32 build
  failure. It is now defined only on NuttyFi 2.0, like the real boards.

#### Changed
- **After a reboot or power cut the cloud decides.** `SME_STATE_PERSIST` now defaults
  to 0: old values are not pushed up from flash after a reboot. The backend sends the
  latest stored values when the board comes online, and the `SME_LISTEN` handlers apply
  them. (With 0.0.6 a bulb switched off in the app while the board had no power could
  show ON in the app after the power came back.) Set it to 1 for the old behaviour.

#### Added
- `src/SMEBoard.h`: one pin map for both boards (`SME_LED`, `SME_ONEWIRE`,
  `SME_PORT_A1..A5`, `SME_SDA/SCL`, `SME_SDA1/SCL1`, `SME_GPIO_FREE1..4`, board flags).
- `SME.led(on)`, `SME.ledState()`: status LED with polarity handled.
- `SME.analogReadMilliVolts(ch)`, `SME.analogRead(ch)`, `SME.analogAvailable(ch)`:
  NuttyFi 2.0 A0, NuttyFi32 PORT-B1..B8 through the two onboard ADS1115s (no extra library).
- Status lines with `SME_PRINT`: "Waiting for time (NTP)...", "Time synced", and once
  after 30 s "Still no time from NTP. Is NTP (UDP port 123) blocked on this network?".
- Tests: board helpers and ADS1115 (`test_board.cpp`), the bulb power-cut case,
  no flash push after reboot, NTP messages.
