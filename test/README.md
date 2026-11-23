# SMEIoT SDK tests

These tests run the SDK on your computer, with no board attached. The SDK is
built twice, once for ESP32 and once for ESP8266. Small stand-ins in `fakes/`
replace the Arduino core, WiFi, HTTPS, MQTT and LittleFS, so each test controls
time, the network and the flash, and checks what the SDK sends.

## Run

```
bash test/run_tests.sh
```

The examples in `examples/01.GettingStarted`, `02.Widgets` and `03.Sensors`
are built and run for both boards by a second script (after the first run):

```
bash test/run_example_builds.sh
```

You need a C++17 compiler (g++ or clang++; on a Mac, the Xcode command line
tools) and git. The first run downloads ArduinoJson 7.4.2 into `test/.deps`.

## What is covered

| File | What it checks |
|---|---|
| `test_units.cpp` | SMEData, the rate limiter, the batched sync (types, latest value, deadband, minimum interval, batch size, pin range, slots, text length, resync slices) and the flash store (save, load, interval, damaged file) |
| `test_device.cpp` | The whole SDK as a sketch uses it: start-up order, WiFi, NTP before HTTPS, registration, certificate check, ESP8266 low-memory guard, HTTPS values, commands and heartbeat, flush and rate limits, MQTT (last will, birth, QoS 1, values, commands, back-off, fallback and resync), values kept across a reboot |
| `test_board.cpp` | The board helpers on both boards: pin map, `SME.led()` polarity, analog in millivolts (NuttyFi 2.0 A0; NuttyFi32 ADS1115: channels, missing chip, stuck conversion, clamp) |
| `test_clock.cpp` | SMEClock and the built-in SME.clock: every, after/once, stop, pause, resume, several timers, no drift, no burst, limits, bad input, millis() rollover, timers that stop or start others, running from SME.run() with or without WiFi |
| `test_messenger.cpp` | SME.sendMessage and SME.messenger: sent once and in order, up to 256 characters, quotes and emoji, refused input, queued while offline, plain-number warning, retries, never resent after a reconnect, never in flash, MQTT or HTTPS, Serial Monitor lines (pieces, Windows line ends, blank lines), [APP -> DEVICE] printing, Serial left alone without messenger() |
| `test_payload.cpp` | Reading what the app sends: every to/as/is function, toJSON with good and bad JSON, and data, payload and param in a real handler |
| `test_latency.cpp` | No waiting inside the SDK: a value or message goes out in the very next SME.run() (HTTPS and MQTT, from a timer, from the Serial Monitor), values published together still leave together, a busy loop is held only by the rate limit, a failed message waits before it is retried |
| `test_wifi.cpp` | WiFi like a real ESP8266: slow routers (7 s, 12 s) are joined, a drop right after joining is rejoined by the board without the SDK interrupting it, out of range it retries every SME_WIFI_RETRY_INTERVAL, timers keep running while it joins |
| `test_print.cpp`, `test_quiet.cpp` | SME_PRINT: the logo and plain status lines, said once, never internal details; without SME_PRINT nothing is printed (the Messenger still shows chat) |
| `test_memory.cpp` | ESP8266 memory guard (heap modelled: about 20 KB per secure connection): over HTTPS only, or with MQTT down, values, commands, acks, heartbeats and messages still go out; MQTT still comes up; a new connection is still refused when memory really is low |
| `test_examples_*.cpp` | Every example (Basic, MultiPin, Clock, Messenger, Payload, SendPolicy, AllInOne) compiles and works as written |

The Arduino IDE builds only `src/`, so this folder does not change the library
on a board.
