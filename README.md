<p align="center">
  <a href="https://www.nuttyengineer.com/sdk/"><img src="extras/banner.jpg" alt="SME AIoT SDK for Arduino" width="100%"></a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/SDK-v1.0.0-2563eb" alt="SDK v1.0.0">
  <img src="https://img.shields.io/badge/Arduino%20IDE-Library%20Manager-00979D" alt="Arduino Library Manager">
  <img src="https://img.shields.io/badge/boards-ESP8266%20%C2%B7%20ESP32-0ea5e9" alt="ESP8266 and ESP32">
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-MIT-16a34a" alt="MIT license"></a>
  <a href="https://pypi.org/project/sme-aiot/"><img src="https://img.shields.io/badge/Python%20SDK-sme--aiot-3776AB" alt="Python SDK"></a>
</p>

<p align="center">
  <b>Connect NuttyFi boards to the SME AIoT cloud in a few lines.</b><br>
  You write the sketch and keep full control of the hardware; the SDK handles the connection, the batched sync and the security.
</p>

<p align="center">
  <a href="https://www.nuttyengineer.com/sdk/">SDK page</a> ·
  <a href="https://www.nuttyengineer.com/docs/examples/">Examples</a> ·
  <a href="https://www.nuttyengineer.com/project-builder/">Project Builder</a> ·
  <a href="#install">Install</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="CHANGELOG.md">Changelog</a> ·
  <a href="https://github.com/itsbhupendrasingh/sme-aiot-python">Python SDK</a>
</p>

---

## Install

**Arduino IDE (recommended):** Tools > Manage Libraries, search **SMEAIoT**, click
Install, and choose **Install all** so PubSubClient and ArduinoJson come too. New
versions show an Update button there.

**By hand (a ZIP):** Sketch > Include Library > Add .ZIP Library, or copy this folder
into your Arduino libraries directory as `SMEAIoT`:

- Windows: `Documents/Arduino/libraries/SMEAIoT/`
- macOS: `~/Documents/Arduino/libraries/SMEAIoT/`
- Linux: `~/Arduino/libraries/SMEAIoT/`

> **Updating from the old name:** delete the old `SMEIoT` folder from your libraries
> directory first. With both folders present the Arduino IDE may pick the old one.
> Old sketches with `#include <SMEIoT.h>` keep working; new sketches use
> `#include <SMEAIoT.h>`.

Dependencies (Library Manager): **PubSubClient**, **ArduinoJson** (**v7**; v6 will not compile).
Restart the IDE after copying.

## Quick start

```cpp
#include <SMEAIoT.h>

SME_LISTEN(TP0) {                 // dashboard writes TP0
  SME.led(data.toInt());          // status LED, same call on NuttyFi 2.0 and NuttyFi32
}

void sendData() {
  SME.publish(TP1, SME.analogReadMilliVolts());   // 0..3300 mV on both boards
}

void setup() {
  Serial.begin(115200);
  SME.begin("PROJ-XXXXXXXX", "SME-XXXX-XXXX-XXXX", "1.0.0", "ssid", "pass");
  SME.clock.every(1000, sendData);
}

void loop() {
  SME.run();                      // non-blocking, keep it at the top
}
```

## Next steps

- 📘 **[Examples](https://www.nuttyengineer.com/docs/examples/)**: project templates for every board: the code, the parts, the wiring and the app widgets.
- 🧩 **[Project Builder](https://www.nuttyengineer.com/project-builder/)**: pick a NuttyFi board and parts, and get a complete SME AIoT program with the pins already set.
- ⬇️ **[SDK page](https://www.nuttyengineer.com/sdk/)**: both SDKs, what's new, checksums and older versions.

## Why this SDK

- **One batched sync.** Write one pin or a hundred; only the changed pins go out,
  and they travel together in a single payload. Values can be integers, floats,
  digital states or short strings.
- **Both directions.** `publish()` sends device to cloud; `SME_LISTEN(TPx)` runs
  when the dashboard writes a pin.
- **MQTT first, HTTP fallback.** Real-time control over a persistent MQTT link
  when the backend offers it (commands at QoS 1, telemetry at QoS 0), with HTTPS
  taking over automatically whenever MQTT is not available.
- **Verified TLS.** The server certificate is checked against a pinned root, so
  the device will not talk to an imposter.
- **Bounded by design.** Outbound traffic is rate limited and every buffer is a
  fixed size, so a fast loop or a flood of commands cannot crash the firmware.

## Supported boards

| Board | In Tools > Board | Chip |
|---|---|---|
| NuttyFi 2.0 | ESP8266 > NodeMCU 1.0 (ESP-12E Module) | ESP8266 |
| NuttyFi32 | esp32 > ESP32 Dev Module | ESP32 |

Linux boards (Raspberry Pi, Jetson, Coral and others) use the same calls through the
[Python SDK](https://pypi.org/project/sme-aiot/): `pip install sme-aiot`.

<details>
<summary><b>How a device connects</b></summary>

1. **Power on**: `SME.begin()` prints the logo and starts joining WiFi.
2. **WiFi**: the router lets the board in (usually 2–8 s). If it has not joined after
   20 s the board tries again; after a drop it rejoins by itself.
3. **Time**: needed to check the server's certificate. The board asks NTP and, at the
   same time, reads the time from the SME AIoT server over plain HTTP (port 80).
   Whichever answers first sets the clock.
4. **Handshake (HTTPS)**: the board sends its Dashboard ID, token, board type, firmware
   version, MAC and IP; the server replies with the Device ID and the MQTT details.
   Retried every 5 s if it fails.
5. **MQTT**: started straight away (no data goes over HTTPS first). The board subscribes
   to its commands, then says `{"status":"online"}` and leaves a Last-Will (offline).
6. **Latest values from the cloud**: the backend answers "online" with the stored value
   of every pin; the `SME_LISTEN` handlers apply them. The board holds its own data for
   `SME_ONLINE_HOLD` (1 s) so this happens first.
7. **Working**: the board's data goes out over MQTT (values published within 200 ms
   travel together in one message) and commands arrive instantly. HTTPS is silent.

If MQTT drops, the broker marks the board offline after about 15 s and the board
carries on over HTTPS (data, commands every 0.4 s, a heartbeat every 30 s) until MQTT is
back, then steps 5–7 repeat. If WiFi drops, the board waits and continues from step 5.

</details>

## Examples

In Arduino IDE: File › Examples › SME AIoT. Each sketch works unchanged on NuttyFi 2.0
and NuttyFi32 (pick the board in Tools › Board). No extra libraries or wiring needed.

| Example | What it does | App widget |
|---|---|---|
| **InbuiltLED** | Switch the board's LED on and off from the app | Switch on TP0 |
| **SendValues** | Send seconds since start and a moving 0–100 value every second | Value Display / Graph on TP1, Gauge / Graph on TP2 |
| **SliderToSerial** | Print a Slider's value in the Serial Monitor | Slider on TP3 |
| **ButtonToLEDWidget** | The board's BOOT / FLASH button (GPIO0) toggles an LED widget in the app (and the board's LED) | LED on TP4 |
| **Messenger** | Chat between the Serial Monitor and the app, both ways | Messenger on TP15 |
| **GraphSimulated** | Four moving made-up values (temperature-like, humidity-like, sine, random walk) every second | Graph on TP0–TP3 |
| **GraphSyncTest** | Four test values published together every second, to check they share one timestamp | one Graph with TP0–TP3 |

Each sketch has five values to fill in at the top: Dashboard ID, device token, firmware
version, WiFi name and password.

More project templates, with the parts and the wiring: the [Examples page](https://www.nuttyengineer.com/docs/examples/).

## One pin map for both boards

Write sketches with these names and the SDK picks the GPIO for the board selected in
Tools › Board (NuttyFi 2.0: ESP8266 › *NodeMCU 1.0*; NuttyFi32: esp32 › *ESP32 Dev
Module*). All values are in `src/SMEBoard.h`.

| Name | NuttyFi 2.0 | NuttyFi32 |
|---|---|---|
| `SME_LED` (use `SME.led()`) | GPIO2 (D4), on = LOW | GPIO13, on = HIGH |
| `SME_BUTTON` (BOOT / FLASH button) | GPIO0, pressed = LOW | GPIO0, pressed = LOW |
| `SME_ONEWIRE` / `SME_PORT_A1` | GPIO4 (D2) | GPIO4 (PORT-A1) |
| `SME_PORT_A2` … `SME_PORT_A5` | — | GPIO5, 25, 18, 14 |
| `SME_SDA`, `SME_SCL` | GPIO4 (D2), GPIO5 (D1) | GPIO21, GPIO22 (PORT-D) |
| `SME_SDA1`, `SME_SCL1` | — | GPIO26, GPIO27: onboard ADS1115 bus, keep free |
| `SME_GPIO_FREE1` … `4` | GPIO14, 12, 13, 15 (D5–D8) | GPIO16, 17, 19, 23 |
| analog channel 0 | A0 | PORT-B1 (ADS1115 #1) |
| analog channels 1–7 | — | PORT-B2 … B8 |

On NuttyFi 2.0, GPIO4 is both the single-wire port and I2C SDA: use one or the other.
Board flags for your own `#if`: `SME_BOARD_NUTTYFI2`, `SME_BOARD_NUTTYFI32`,
`SME_HAS_I2C1`, `SME_ANALOG_CHANNELS` (1 / 8).

```cpp
SME.led(true);                  // status LED on (polarity handled), SME.ledState()
SME.analogReadMilliVolts();     // channel 0: 0..~3300 mV on both boards
SME.analogReadMilliVolts(5);    // NuttyFi32 PORT-B6
SME.analogRead(ch);             // raw, 0..SME_ADC_MAX (1023 / 32767)
SME.analogAvailable(ch);        // false if that channel or ADS1115 isn't there
// the analog calls return -1 when the channel can't be read
```

## After a reboot or power cut: the cloud decides

The board does not push old values from flash when it comes back. When it comes
online, the backend sends the latest stored value of every pin and your
`SME_LISTEN` handlers apply it. Until then, outputs stay as your `setup()` leaves
them, so start them in a safe state:

```cpp
void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, RELAY_OFF);   // safe until the cloud answers
  SME.begin(...);
}
```

Example: a bulb is ON at night, the power fails, and you switch it OFF in the app
while the board is off. When the power comes back the bulb stays OFF and the app
shows OFF. (Set `SME_STATE_PERSIST 1` in `src/SMEConfig.h` for the old behaviour.)

## Firmware version and the start-up logo

Send your sketch's own version with `begin()` (five values), or leave it out (four
values) and `SME_FIRMWARE_VERSION` ("0.0.1") is sent:

```cpp
const char* FW_VERSION = "1.0.3";
SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FW_VERSION, WIFI_SSID, WIFI_PASSWORD);
SME.begin(DASHBOARD_ID, DEVICE_TOKEN, WIFI_SSID, WIFI_PASSWORD);   // sends 0.0.1
```

## Serial Monitor: SME_PRINT

Like Blynk's `BLYNK_PRINT`. Put this line **before** `#include <SMEAIoT.h>`:

```cpp
#define SME_PRINT Serial     // comment out: the SDK prints nothing
#include <SMEAIoT.h>
```

and call `Serial.begin(115200)` before `SME.begin()`. The Serial Monitor then shows:

```
  _____ __  __ ______            _____   _______
 / ____|  \/  |  ____|     /\   |_   _| |__   __|
| (___ | \  / | |__       /  \    | |  ___ | |
 \___ \| |\/| |  __|     / /\ \   | | / _ \| |
 ____) | |  | | |____   / ____ \ _| || (_) | |
|_____/|_|  |_|______| /_/    \_\_____\___/|_|

v1.0.0 on NuttyFi2.0
Firmware: 1.0.0

[SME] Connecting to WiFi "Your_WiFi"...
[SME] WiFi connected, IP 192.168.1.50
[SME] Connecting to SME AIoT cloud...
[SME] Time synced (from server)
[SME] Verifying device with the cloud...
[SME] Device verified & registered with the cloud
[SME] Device ID: dev-1a2b3c
[SME] Server offered a real-time channel (MQTT) - connecting...
[SME] MQTT connected - live updates on; unplugged board shows offline in ~15s
[SME] Getting the latest values from the cloud...
[SME] First data sent - check the app graph
```

If neither NTP nor the server has given the time yet it says `[SME] Waiting for time...`,
and after 30 s once: `Still no time. Is NTP (UDP 123) blocked? ...`. If MQTT fails:
`MQTT connect FAILED (state N) - staying on HTTP, will retry`; if it drops:
`MQTT link lost - reconnecting...` (each said once, not on every retry).

Plain status only: WiFi, time, the handshake, the MQTT link and messenger warnings. Never
the token, passwords, MQTT login, dashboard id, server addresses or memory. `SME.banner(false);`
before `SME.begin()` keeps the status lines but hides the logo. The Messenger's chat
lines (`[APP -> DEVICE]`, `[DEVICE -> APP]`) always show, with or without `SME_PRINT`.

<details>
<summary><b>Latency</b></summary>

Values published within 200 ms of each other are collected and leave together in one
message (`SME_FLUSH_INTERVAL`), so graph lines share one timestamp. Right after MQTT
connects the board's own data waits `SME_ONLINE_HOLD` (1 s) for the cloud's stored
values. Otherwise:

| Delay | Comes from |
|---|---|
| when you publish | your own timing, e.g. `SME.clock.every(1000, ...)` |
| MQTT: almost none; HTTPS: one request (about 0.2-1 s on ESP8266) | how it is sent |
| app -> device over HTTPS (no MQTT): up to 0.4 s | polling, `SME_COMMAND_POLL_INTERVAL` |
| more than 8 sends at once, then 5 a second | the rate limit that protects the server (`SME_RATE_BURST`, `SME_RATE_PER_SEC`); the latest value always goes out |

</details>

## Timers (SME.clock)

Run your own functions on a timer, so `loop()` needs no `millis()` code. `SME.clock`
is built in and `SME.run()` runs it:

```cpp
void sendData() { SME.publish(TP1, readSensor()); }

void setup() {
  SME.begin("PROJ-XXXXXXXX", "SME-XXXX-XXXX-XXXX", "ssid", "pass");
  int id = SME.clock.every(1000, sendData);   // every second
  SME.clock.after(5000, hello);               // once, after 5 s (once() is the same)
}

void loop() {
  SME.run();
}
```

`SME.clock.stop(id)` stops a timer for good, `pause(id)` holds it with the time it has
left, `resume(id)` carries on from there. Up to 16 timers (`SME_CLOCK_MAX`). Timers run
with or without WiFi. Your own `SMEClock timer;` also works (call `timer.run()` in
`loop()`); name it anything but `clock`, which the C library already uses.

`begin()` also works without a firmware version; `SME_FIRMWARE_VERSION` ("0.0.1") is
sent then.

## Messenger

Chat with the Messenger widget in the app (here on TP15):

```cpp
SME.messenger(TP15);                    // Serial Monitor <-> Messenger widget
SME.sendMessage(TP15, "Door opened");   // send one message from code
SME_LISTEN(TP15) { ... }                // act on messages from the app
```

With `SME.messenger()`, a line typed in the Serial Monitor + Enter goes to the app, and
messages from the app are printed as `[APP -> DEVICE] ...`. Each message is sent once:
never resent after a reconnect or a reboot, and never saved to flash. Up to 256
characters (`SME_MSG_MAX`). Put a letter in it: the app treats a plain number as a
value, not chat.

## Reading what the app sends

In `SME_LISTEN` the value is there as `data`, `payload` and `param` (the same value):

| Call | "42" | "23.75" | "hello" | "" |
|---|---|---|---|---|
| `toInt()`, `asInt()`, `toLong()` | 42 | 23 | 0 | 0 |
| `toUInt()` (negative gives 0) | 42 | 23 | 0 | 0 |
| `toByte()` (0..255) | 42 | 23 | 0 | 0 |
| `toFloat()`, `toDouble()` | 42 | 23.75 | 0 | 0 |
| `toBool()` | true | true | false | false |
| `toChar()` (first character) | '4' | '2' | 'h' | '\0' |
| `toString()`, `asString()` | "42" | "23.75" | "hello" | "" |
| `isInt()` | yes | no | no | no |
| `isFloat()` (any number) | yes | yes | no | no |
| `isBool()` (0, 1, true, false) | no | no | no | no |
| `isEmpty()` | no | no | no | yes |

JSON from the app: `auto json = payload.toJSON(); int temp = json["temp"];`. Text that is
not JSON gives an empty result (`json["temp"]` is 0).

## Dashboard ID and token

This SDK gives the developer the identity directly — there is no on-device
pairing screen. Create a device on the SME app, copy its **Dashboard ID** and
**token**, and pass them to `begin()`.

<details>
<summary><b>Tuning</b></summary>

Settings live in `src/SMEConfig.h`; change them there. (A `#define` in the sketch
only reaches the sketch itself, not the SDK's own files.) Common ones:

| Define | Default | Meaning |
|---|---|---|
| `SME_SYNC_SLOTS` | 48 | distinct pins tracked at once |
| `SME_FLUSH_INTERVAL` | 200 | ms window: values published within it leave together in one message |
| `SME_ONLINE_HOLD` | 1000 | ms the board's own data waits after MQTT connects, so the cloud's stored values are applied first (0 = no wait) |
| `SME_MQTT_KEEPALIVE` | 10 | seconds; an unplugged board shows offline after about 1.5 × this |
| `SME_HTTP_TIME_FALLBACK` | 1 | also read the time from the server over HTTP (port 80) when NTP is slow or blocked |
| `SME_HTTP_HEARTBEAT` | 1 | "I'm alive" ping over HTTPS, only while MQTT is down |
| `SME_MSG_RETRY_GAP` | 250 | ms before a failed message is tried again |
| `SME_WIFI_RETRY_INTERVAL` | 20000 | ms before `WiFi.begin()` is called again while not connected (drops are rejoined by the board itself) |
| `SME_FULL_RESYNC_INTERVAL` | 0 | ms between extra full-state resyncs; 0 = only on (re)connect |
| `SME_STATE_PERSIST` | 0 | 1 = save values to flash and push them up again after a reboot (off: the cloud decides, see above) |
| `SME_TIME_SLOW_WARN` | 30000 | ms without NTP time before the "is NTP blocked?" hint |
| `SME_RATE_PER_SEC` | 5 | outbound messages per second |
| `SME_JSON_CAPACITY` | 2048 | bytes per batched payload |
| `SME_TLS_VERIFY` | 1 | verify the API certificate |
| `SME_MQTT_TLS_VERIFY` | follows `SME_TLS_VERIFY` | verify the broker certificate |

</details>

---

<p align="center">
  Made by <a href="https://www.nuttyengineer.com/">Nutty Engineer</a> · SME AIoT · MIT license
</p>
