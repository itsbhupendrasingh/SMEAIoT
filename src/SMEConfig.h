#pragma once

// Settings. Override any with a #define before including <SMEAIoT.h>.

// ---- Backend ----------------------------------------------------------------
// The SME AIoT cloud. SME.setServerUrl(url) before SME.begin() points a sketch at
// another server.
#ifndef SME_URL_PRODUCTION
  #define SME_URL_PRODUCTION "https://apps.nuttyengineer.cloud/api"
#endif

#ifndef SME_BASE_URL
  #define SME_BASE_URL SME_URL_PRODUCTION
#endif

// ---- Device identity defaults ----------------------------------------------
// This SDK's version (also in library.properties).
#define SME_SDK_VERSION "1.1.0"

// 1: SME.begin() prints the SME AIoT logo with the versions in the Serial
// Monitor (call Serial.begin() first). 0: no logo. A sketch turns it off with
// SME.banner(false) before SME.begin() (a #define in the sketch does not reach
// the library's own files).
#ifndef SME_BANNER
  #define SME_BANNER 1
#endif

#ifndef SME_DEVICE_TYPE
  #if defined(ESP8266)
    #define SME_DEVICE_TYPE "NuttyFi2.0 (ESP8266)"
  #elif defined(ESP32)
    #define SME_DEVICE_TYPE "NuttyFi32 (ESP32)"
  #elif defined(ARDUINO_PIMORONI_PICO_PLUS_2W)
    #define SME_DEVICE_TYPE "Pimoroni Pico Plus 2W (RP2350)"
  #elif defined(ARDUINO_ARCH_RP2040) && !defined(ARDUINO_ARCH_MBED) && defined(PICO_RP2350)
    #define SME_DEVICE_TYPE "Raspberry Pi Pico 2 W (RP2350)"
  #elif defined(ARDUINO_ARCH_RP2040) && !defined(ARDUINO_ARCH_MBED)
    #define SME_DEVICE_TYPE "Raspberry Pi Pico W (RP2040)"
  #elif defined(ARDUINO_ARCH_MBED)
    #define SME_DEVICE_TYPE "Arduino Nano RP2040 Connect (RP2040)"
  #else
    #define SME_DEVICE_TYPE "SME-Device"
  #endif
#endif

// The board name in the start-up logo (the backend still gets SME_DEVICE_TYPE).
#ifndef SME_BOARD_NAME
  #if defined(ESP8266)
    #define SME_BOARD_NAME "NuttyFi2.0"
  #elif defined(ESP32)
    #define SME_BOARD_NAME "NuttyFi32"
  #elif defined(ARDUINO_PIMORONI_PICO_PLUS_2W)
    #define SME_BOARD_NAME "PicoPlus2W"
  #elif defined(ARDUINO_ARCH_RP2040) && !defined(ARDUINO_ARCH_MBED) && defined(PICO_RP2350)
    #define SME_BOARD_NAME "Pico2W"
  #elif defined(ARDUINO_ARCH_RP2040) && !defined(ARDUINO_ARCH_MBED)
    #define SME_BOARD_NAME "PicoW"
  #elif defined(ARDUINO_ARCH_MBED)
    #define SME_BOARD_NAME "NanoRP2040"
  #else
    #define SME_BOARD_NAME "SME-Device"
  #endif
#endif

// ---- Pins -------------------------------------------------------------------
// Pins are TP0..TP127. SME_SYNC_SLOTS = how many pins one device tracks at once;
// bump it if you use close to a hundred.
#ifndef SME_MAX_PINS
  #define SME_MAX_PINS 128
#endif

#ifndef SME_SYNC_SLOTS
  #define SME_SYNC_SLOTS 48
#endif

// Longest string value a single pin may carry. Anything longer is clipped.
#ifndef SME_STR_MAX
  #define SME_STR_MAX 64
#endif

// ---- Timing (milliseconds) --------------------------------------------------
// Smallest gap between two telemetry sends — a coalescing window. Every pin that
// changes inside this window is collected and sent TOGETHER in one message, so it
// lands at ONE timestamp and the app's graph rows line up (no pin left blank at
// another pin's time). 200 ms is invisible on a graph and still caps server load.
// 0 removes the window, so sibling pins published across two run()s can split onto
// two timestamps. This delays only UP-going telemetry; commands coming DOWN to the
// device are never delayed by it.
#ifndef SME_FLUSH_INTERVAL
  #define SME_FLUSH_INTERVAL 200
#endif

// Wait before a message that failed to send is tried again.
#ifndef SME_MSG_RETRY_GAP
  #define SME_MSG_RETRY_GAP 250
#endif

// Full-state resync is triggered on every (re)connect, not on a timer, so an idle
// device that isn't changing any pin sends nothing and adds no load to itself or
// the server. Set this > 0 only if you also want an extra periodic safety
// reconcile; 0 = connect-triggered only (recommended, zero idle load).
#ifndef SME_FULL_RESYNC_INTERVAL
  #define SME_FULL_RESYNC_INTERVAL 0
#endif

// Max pins packed into one snapshot message. Kept at/above a normal device's pin
// count so every active pin of a reading ships in ONE message (one timestamp) =
// aligned graph rows. Only a device using close to a hundred pins splits a
// snapshot across messages (bounded by SME_JSON_CAPACITY); the overflow follows on
// the next flush.
#ifndef SME_RESYNC_BATCH
  #define SME_RESYNC_BATCH 48
#endif

#ifndef SME_HEARTBEAT_INTERVAL
  #define SME_HEARTBEAT_INTERVAL 30000
#endif

// MQTT presence beacon: while connected, re-publish "online" this often even when idle, so the
// backend keeps the device live within its window (not just on the flaky Last-Will). 25s (not 6s):
// on the RAM-tight ESP8266, MQTTS publishing too often churns TLS buffers and DESTABILISES the
// session itself -> the cure becomes worse than the disease. 25s is gentle on RAM and still well
// under the backend MQTT_PRESENCE_WINDOW (90s) — ~3 beacons per window, so a couple of missed
// beacons never flap a live board, and a truly dead one is caught within ~90s (the sweeper backstop).
#ifndef SME_PRESENCE_BEACON_INTERVAL
  // 7s: a small retained "online" publish (device-push, data-INDEPENDENT) over the already-open TLS
  // session — cheap, no handshake, so ESP8266 does it fine without touching session stability (keepalive
  // stays 60). The backend marks offline after ~3 missed beacons (~21s window), independent of the broker
  // keepalive. This is how we get ~20s offline on ESP8266+TLS with NO churn (a missed beacon never makes
  // the broker drop the device — only keepalive does, and that stays a safe 60s).
  #define SME_PRESENCE_BEACON_INTERVAL 7000
#endif

// HTTP-fallback heartbeat (on by default). Runs ONLY while MQTT is down: then the
// board pings over HTTP every SME_HEARTBEAT_INTERVAL so the server still knows it is
// alive (and marks it offline after ~40 s of silence). While MQTT is the live link
// this does NOT run - presence rides the MQTT birth + Last-Will (fast), so there is
// never a double signal. This is the industry pattern: MQTT first for speed, HTTP
// heartbeat as the always-there fallback so a device's presence is NEVER unknown.
// Set to 0 only for MQTT-only with no fallback.
#ifndef SME_HTTP_HEARTBEAT
  #define SME_HTTP_HEARTBEAT 1
#endif

#ifndef SME_REGISTER_INTERVAL
  #define SME_REGISTER_INTERVAL 5000
#endif

#ifndef SME_COMMAND_POLL_INTERVAL
  #define SME_COMMAND_POLL_INTERVAL 400
#endif

#ifndef SME_MQTT_BACKOFF_MIN
  #define SME_MQTT_BACKOFF_MIN 2000
#endif

#ifndef SME_MQTT_BACKOFF_MAX
  #define SME_MQTT_BACKOFF_MAX 30000
#endif

// MQTT keep-alive (SECONDS). The broker declares the device dead — and fires its
// Last-Will "offline" — about 1.5x this after the last packet it heard, so this is
// the real lever for how fast "offline" shows (a power cut can never be instant: the
// TCP socket is never closed). 10 s -> offline in ~15 s (ESP8266 floor). It must stay
// safely ABOVE the device's worst loop stall, or the broker drops a LIVE board and
// it flaps online/offline. 5 s (~8 s offline) is fine on ESP32 or a board that keeps
// publishing every 1-2 s, but risky for an IDLE ESP8266 (one blocking sensor read or
// TLS handshake can stall the loop past 5 s). 15 s is the safe-for-everything value.
// After MQTT (re)connects the backend sends the latest stored value of every pin.
// The device applies them first (SME_LISTEN runs) and holds its own data for this
// long, so the first data it sends is the real state (e.g. a status pin shows the
// LED the app switched on, not the OFF it started with). 0 = no wait.
#ifndef SME_ONLINE_HOLD
  #define SME_ONLINE_HOLD 300   // graph/sensor data appears ~0.3 s after online (was 1000); control
                                // pins still get the cloud's stored value first within this window
#endif

#ifndef SME_MQTT_KEEPALIVE
  // 60s: keeps the MQTT SESSION rock-stable on a RAM-tight ESP8266 over TLS (no "exceeded timeout"
  // churn). We DON'T use a low keepalive for fast offline — instead the backend detects offline from
  // the fast presence BEACON below (device says "alive" every 10s; 2-3 misses => offline in ~30s),
  // which is independent of this 60s and avoids the ESP8266+TLS churn entirely.
  #define SME_MQTT_KEEPALIVE 60
#endif

// ---- Time sync --------------------------------------------------------------
// TLS certificate validation needs a real clock. The SDK pulls NTP time
// (non-blocking) and will NOT attempt any HTTPS/MQTTS call until the clock is
// past this epoch, so a slow or missed NTP never turns into a storm of failed
// handshakes. NTP is re-kicked on a timer until it lands.
#ifndef SME_TIME_VALID_EPOCH
  #define SME_TIME_VALID_EPOCH 1700000000UL   // ~2023-11-14; any later real time is fine
#endif

#ifndef SME_TIME_RETRY_INTERVAL
  #define SME_TIME_RETRY_INTERVAL 3000
#endif

// With SME_PRINT on: after this long without NTP time, print a hint that the
// network may block NTP (the board cannot reach the cloud until it has time).
#ifndef SME_TIME_SLOW_WARN
  #define SME_TIME_SLOW_WARN 30000
#endif

// 1 = also bootstrap the clock from the backend's HTTP Date header (plain port 80)
// while NTP has not landed. This is what keeps the board from hanging in "time
// syncing" on networks that block/throttle NTP (UDP 123) — most office / school /
// hotel / captive Wi-Fi. Safe: the clock only gates the cert validity window, the
// real authentication stays the pinned-cert TLS handshake.
#ifndef SME_HTTP_TIME_FALLBACK
  #define SME_HTTP_TIME_FALLBACK 1
#endif
// How often to try the HTTP-Date fallback while the clock is still unset (ms).
#ifndef SME_HTTP_TIME_INTERVAL
  #define SME_HTTP_TIME_INTERVAL 2000
#endif

// Minimum free heap required before a TLS handshake is attempted. Below this the
// SDK skips the attempt and retries later instead of risking an out-of-memory
// crash mid-handshake. ESP8266 BearSSL needs a safe margin; ESP32 has ample heap.
#ifndef SME_MIN_TLS_HEAP
  #if defined(ESP8266)
    // 24000 was over-conservative and BLOCKED valid connections: the working SMEIoT SDK uses the
    // same 4096-byte buffers and registers fine with ~16.9 KB heap, so the real safe threshold is
    // ~16 KB, not 24 KB. 16000 matches that proven point (this board has ~21.6 KB free at register).
    #define SME_MIN_TLS_HEAP 16000
  #else
    #define SME_MIN_TLS_HEAP 0
  #endif
#endif

// ---- Rate limiting ----------------------------------------------------------
// Token bucket on outbound messages so a tight publish() loop can't flood the
// server. Burst = bucket depth, per_sec = refill rate.
#ifndef SME_RATE_BURST
  #define SME_RATE_BURST 8
#endif

#ifndef SME_RATE_PER_SEC
  #define SME_RATE_PER_SEC 5
#endif

// Max commands handled per run() tick, so a flooded queue doesn't starve your
// own loop() code.
#ifndef SME_MAX_CMDS_PER_TICK
  #define SME_MAX_CMDS_PER_TICK 8
#endif

// How many executed-acks can wait in the queue. Acks are sent outside the MQTT
// callback, a few per tick, so network I/O doesn't block message handling.
#ifndef SME_ACK_QUEUE
  #define SME_ACK_QUEUE 8
#endif

// ---- JSON buffers -----------------------------------------------------------
// Size of one batched payload. Pins that don't fit stay queued for the next
// flush, so nothing is dropped.
#ifndef SME_JSON_CAPACITY
  #define SME_JSON_CAPACITY 2048
#endif

// ---- Security ---------------------------------------------------------------
// 1 = verify the server cert against the pinned root (recommended).
// 0 = only for quick local testing against a self-signed host.
#ifndef SME_TLS_VERIFY
  #define SME_TLS_VERIFY 1
#endif

// The broker cert can differ from the API cert. Follows SME_TLS_VERIFY by
// default; set to 0 alone if the broker cert isn't Let's Encrypt.
#ifndef SME_MQTT_TLS_VERIFY
  #define SME_MQTT_TLS_VERIFY SME_TLS_VERIFY
#endif

// ---- State persistence ------------------------------------------------------
// OFF by default: the cloud is the source of truth. After a reboot or power cut
// the board does NOT push old values from flash; when it comes online the
// backend sends the latest stored value of every pin and the SME_LISTEN
// handlers apply it. (Example: a bulb switched off in the app while the board
// had no power stays off when the power comes back.)
// Until then outputs stay in the state the sketch sets in setup().
//
// 1 = old behaviour: save each pin's latest value to flash (LittleFS) and push
// it to the cloud again after a reboot. Needs a Flash Size with a filesystem.
// Change it HERE (a #define in the sketch does not reach the library's files).
#ifndef SME_STATE_PERSIST
  #define SME_STATE_PERSIST 0
#endif

// Min gap between flash writes. Saved at most this often and only when something
// changed, so a fast loop won't wear out the flash.
#ifndef SME_STATE_SAVE_INTERVAL
  #define SME_STATE_SAVE_INTERVAL 60000
#endif

#ifndef SME_STATE_FILE
  #define SME_STATE_FILE "/sme_state.bin"
#endif

// WiFi: wait this long after WiFi.begin() before calling it again. Joining a
// router takes a few seconds, and a new begin() starts it over, so too short a
// wait means it never joins. Drops in between are rejoined by the board itself
// (auto reconnect).
#ifndef SME_WIFI_RETRY_INTERVAL
  #define SME_WIFI_RETRY_INTERVAL 20000
#endif
// Boards that do not rejoin by themselves (Pico W family, Nano RP2040 Connect): after
// a drop the SDK calls begin() again this long afterwards (then every
// SME_WIFI_RETRY_INTERVAL). Long enough not to cut short a join already under way.
#ifndef SME_WIFI_REJOIN_DELAY
  #define SME_WIFI_REJOIN_DELAY 8000
#endif

// ---- Debug ------------------------------------------------------------------
// Internal details for SDK development only (server, ids, memory, links).
// Sketches use #define SME_PRINT Serial instead, which shows plain status only.
#ifndef SME_DEBUG
  #define SME_DEBUG 0
#endif
