#pragma once

// =====================================================
// SME PLATFORM — which Wi-Fi stack the SDK is built on
// =====================================================
//   SME_PLATFORM_ESP8266  NuttyFi 2.0, NodeMCU, Wemos D1 mini   (esp8266 core)
//   SME_PLATFORM_ESP32    NuttyFi32, Fusion X, every ESP32       (esp32 core)
//   SME_PLATFORM_RP2      Raspberry Pi Pico W, Pico 2 W, Pimoroni Pico Plus 2W,
//                         Galactic / Stellar Unicorn, Badger 2350
//                         (Raspberry Pi Pico/RP2040/RP2350 core by Earle Philhower,
//                          CYW43 Wi-Fi on the board)
//   SME_PLATFORM_NINA     Arduino Nano RP2040 Connect
//                         (Arduino Mbed OS Nano Boards core + the WiFiNINA library:
//                          Wi-Fi lives on the u-blox NINA-W102 chip)
//
// Everything that differs between them is in this file, so the rest of the SDK
// stays the same on every board.
// =====================================================

#include <Arduino.h>
#include <time.h>
#include <sys/time.h>

#if defined(ESP8266)
  #define SME_PLATFORM_ESP8266 1
  #include <ESP8266WiFi.h>
  #include <WiFiClientSecure.h>
#elif defined(ESP32)
  #define SME_PLATFORM_ESP32 1
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
#elif defined(ARDUINO_ARCH_RP2040) && !defined(ARDUINO_ARCH_MBED)
  #if !defined(PICO_CYW43_SUPPORTED)
    #error "SME AIoT needs Wi-Fi: pick the W board in Tools > Board (Raspberry Pi Pico W, Pico 2W or Pimoroni PicoPlus2W). For the Arduino Nano RP2040 Connect install 'Arduino Mbed OS Nano Boards' and pick it there."
  #endif
  #define SME_PLATFORM_RP2 1
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
#elif defined(ARDUINO_ARCH_MBED) && (defined(ARDUINO_NANO_RP2040_CONNECT) || defined(ARDUINO_ARCH_RP2040))
  #define SME_PLATFORM_NINA 1
  #include <WiFiNINA.h>
  #include <mbed.h>
#else
  #error "SME AIoT: pick a Wi-Fi board in Tools > Board: NuttyFi 2.0 (ESP8266 > NodeMCU 1.0), NuttyFi32 (esp32 > ESP32 Dev Module), another ESP32 / ESP8266, Raspberry Pi Pico W / Pico 2W, or Arduino Nano RP2040 Connect."
#endif

// ESP boards rejoin a dropped network by themselves (WiFi.setAutoReconnect); the
// Pico W and NINA stacks do not, so the SDK rejoins for them (SMEWiFi.h).
#if defined(SME_PLATFORM_ESP8266) || defined(SME_PLATFORM_ESP32)
  #define SME_WIFI_AUTO_RECONNECT 1
#else
  #define SME_WIFI_AUTO_RECONNECT 0
#endif

// BearSSL (the ESP8266 and Pico W TLS library) takes a trust-anchor list, a
// session cache and buffer sizes; the ESP32 takes a PEM string.
#if defined(SME_PLATFORM_ESP8266) || defined(SME_PLATFORM_RP2)
  #define SME_TLS_BEARSSL 1
#endif

// The secure socket type. The NINA chip does TLS itself, with its own root
// certificates (ISRG Root X1 included), so the sketch side is WiFiSSLClient.
#if defined(SME_PLATFORM_NINA)
  typedef WiFiSSLClient SMESecureClient;
#else
  typedef WiFiClientSecure SMESecureClient;
#endif

// Free heap for the low-memory guard and the log. 0 = not known (NINA / Mbed):
// the guard is off there (SME_MIN_TLS_HEAP is 0 on those boards).
inline uint32_t sme_free_heap() {
#if defined(SME_PLATFORM_ESP8266) || defined(SME_PLATFORM_ESP32)
  return (uint32_t)ESP.getFreeHeap();
#elif defined(SME_PLATFORM_RP2)
  return (uint32_t)rp2040.getFreeHeap();
#else
  return 0;
#endif
}

// Station mode, radio kept awake (modem sleep delays MQTT keepalives enough for
// the broker to drop the client, see SMEWiFi.h), and the join started WITHOUT
// blocking the sketch.
inline void sme_wifi_setup() {
#if defined(SME_PLATFORM_ESP8266)
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);
#elif defined(SME_PLATFORM_ESP32)
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
#elif defined(SME_PLATFORM_RP2)
  WiFi.mode(WIFI_STA);
  WiFi.noLowPowerMode();
#elif defined(SME_PLATFORM_NINA)
  WiFi.setTimeout(0);       // begin() returns at once; status() is polled instead
  WiFi.noLowPowerMode();
#endif
}

inline void sme_wifi_join(const char* ssid, const char* pass) {
#if defined(SME_PLATFORM_RP2)
  WiFi.beginNoBlock(ssid, pass);   // plain begin() waits up to 15 s here
#else
  WiFi.begin(ssid, pass);
#endif
}

// The board's Wi-Fi MAC, most significant byte first, on every board.
inline void sme_mac(uint8_t mac[6]) {
  WiFi.macAddress(mac);
#if defined(SME_PLATFORM_NINA)
  // WiFiNINA hands the bytes back last-first.
  for (int i = 0; i < 3; i++) { uint8_t t = mac[i]; mac[i] = mac[5 - i]; mac[5 - i] = t; }
#endif
}

// "AA:BB:CC:DD:EE:FF", the form the backend already gets from the ESP boards.
inline String sme_mac_string() {
#if defined(SME_PLATFORM_ESP8266) || defined(SME_PLATFORM_ESP32)
  return WiFi.macAddress();
#else
  uint8_t m[6];
  sme_mac(m);
  char s[18];
  snprintf(s, sizeof(s), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
  return String(s);
#endif
}

// Start (or re-kick) network time. Never blocks for long.
inline void sme_ntp_start() {
#if defined(SME_PLATFORM_ESP8266) || defined(SME_PLATFORM_ESP32)
  configTime(0, 0, "pool.ntp.org", "time.nist.gov", "time.google.com");
#elif defined(SME_PLATFORM_RP2)
  NTP.begin("pool.ntp.org", "time.nist.gov");
#else
  // NINA keeps its own network time: read it with sme_platform_epoch().
#endif
}

// Network time the Wi-Fi chip already has (NINA), 0 if none or not yet.
inline uint32_t sme_platform_epoch() {
#if defined(SME_PLATFORM_NINA)
  return (uint32_t)WiFi.getTime();
#else
  return 0;
#endif
}

// Set the system clock (time(nullptr) reads it afterwards).
inline void sme_set_system_time(uint32_t epoch) {
#if defined(SME_PLATFORM_NINA)
  set_time((time_t)epoch);          // Mbed OS RTC
#else
  struct timeval tv;
  tv.tv_sec  = (time_t)epoch;
  tv.tv_usec = 0;
  settimeofday(&tv, nullptr);
#endif
}
