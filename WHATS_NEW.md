# SME AIoT SDK — What changed and what's next

## 1.1.0 (2026-11-24): more Wi-Fi boards

The SDK now runs on the Raspberry Pi Pico W family (Pico W, Pico 2 W, Pimoroni Pico Plus
2W, Galactic / Stellar Unicorn, Badger 2350) and the Arduino Nano RP2040 Connect, with
the same sketch and calls as on NuttyFi. See "Boards" in README.md for the board
package to install and the board to pick. Details in CHANGELOG.md.

---

## 1.0.0 build notes (2026-11-20)

All features (clock, LED/board helpers, messenger, banner, payload helpers) are kept.
Examples are now only the seven listed at the end.

## Final connection flow

1. Power on, 2. WiFi, 3. time (NTP, or from our server over HTTP), 4. handshake over
HTTPS (Device ID + MQTT details), 5. MQTT: subscribe, then "online", 6. the backend
sends the stored pin values and the device applies them (it holds its own data for
1 s), 7. the device works: data over MQTT, commands instantly. HTTPS only for the
handshake and as the fallback when MQTT is down.

Backend tip: show a device "online" when its MQTT `{"status":"online"}` arrives, not at
the handshake; then "online" and the first graph point appear together.

---

## Robustness status — what is in, what is not

| Feature | In SMEAIoT? | Note / Proposal (purpose) |
|---|---|---|
| HTTP-Date time (NTP hang fix) | In | Reads time from our backend's HTTP Date header when NTP is blocked/slow, so the board connects instead of hanging on "Waiting for time". Its 3 s timeout is now correct on NuttyFi32 core 2.x too. |
| Stored values before own data | In | After MQTT connects the device holds its own data for 1 s (`SME_ONLINE_HOLD`), so the backend's stored values are applied first and the first data is the real state. Then the first snapshot goes out at once (no 200 ms wait). |
| 200 ms collecting window | In | Pins published within 200 ms leave in one message (one graph timestamp). Only changed pins are sent, so deadband / min-interval work. |
| First data over HTTPS before MQTT | Removed | It sent the start-up state before the cloud's real state and delayed MQTT by 2 s. |
| X1 root only (ESP8266 RAM) | Already in | One pinned root leaves the ESP8266 MQTTS handshake enough RAM. |
| TLS handshake timeout fix | Already in | ESP32 core 2.x once counted the timeout in seconds (~4 h freeze); fixed. |
| WiFi 20 s join retry (basic) | Already in | Waits a full 20 s before retrying a join, so it does not restart too early. |
| WiFi full state machine | Not added | **Proposal:** never abort an in-progress join + print connect diagnostics (SSID not found / wrong password). Stronger than the 20 s retry. |
| MQTT heap-priority hold | Not added | **Proposal:** on ESP8266, hold the HTTP fallback while MQTT connects, so HTTP does not eat the RAM the MQTT TLS handshake needs. |
| Long-uptime fragmentation fix | Not added | **Proposal:** build the auth header once instead of per request, so heap does not fragment over weeks/months of uptime. |

"In" = in this build. "Already in" = was present before. "Not added" = to do.

---

## Bigger items to add later (with purpose)

| # | Add | Purpose | Priority |
|---|---|---|---|
| 1 | OTA firmware update | Update a device in the field without touching it — fix bugs and rotate the root certificate before it expires (2035). The real answer for a multi-year device. | High |
| 2 | Watchdog feed | If the loop ever stalls, the board resets itself instead of hanging. | High |
| 3 | config_refresh apply | The server can push a pin's min/max/settings; today the device acknowledges it but does not apply it. | Medium |
| 4 | Diagnostics pin | Report Wi-Fi signal / free memory / uptime on one TP pin for easy field debugging. | Low |

Suggested order: the three "Not added" proposals above (quick, finish the robustness
set), then OTA and Watchdog (field safety), then config_refresh and diagnostics.

---

## Examples (the only ones in this build)

`File > Examples > SMEAIoT`: InbuiltLED (Switch TP0), SendValues (TP1, TP2),
SliderToSerial (Slider TP3), ButtonToLEDWidget (BOOT/FLASH button → LED widget TP4),
Messenger (TP15), GraphSimulated (TP0–TP3), GraphSyncTest (TP0–TP3). Each works on
NuttyFi 2.0 and NuttyFi32.
