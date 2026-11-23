#pragma once

#include "../SMEConfig.h"
#include "SMECerts.h"

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
  #include <WiFiClientSecure.h>
#elif defined(ESP32)
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
#endif

// One place that decides how a secure socket is set up, shared by the HTTP and
// MQTT paths. When `verify` is true the server certificate is checked against
// the pinned root; the device clock must be set (NTP) first or the check fails.
// HTTPS and the MQTT broker can verify independently, since their certificates
// may come from different issuers.
inline void sme_tls_setup(WiFiClientSecure& client, bool verify) {
  if (verify) {
  #if defined(ESP8266)
    static BearSSL::X509List trust(SME_ROOT_CA_PEM);
    client.setTrustAnchors(&trust);
    client.setBufferSizes(4096, 1024);
  #elif defined(ESP32)
    client.setCACert(SME_ROOT_CA_PEM);
  #endif
  } else {
    client.setInsecure();
  #if defined(ESP8266)
    client.setBufferSizes(4096, 1024);
  #endif
  }
}

// Socket timeout in MILLISECONDS on every board.
// NuttyFi32 with Arduino-ESP32 core 2.x: WiFiClientSecure::setTimeout() takes
// SECONDS, so setTimeout(15000) there meant 15000 s (over 4 hours) and a stalled
// connection could freeze the board. Core 3.x and NuttyFi 2.0 take milliseconds.
#if defined(ESP32)
  #if defined(__has_include)
    #if __has_include(<esp_arduino_version.h>)
      #include <esp_arduino_version.h>
    #endif
  #endif
#endif
template <typename TClient>
inline void sme_set_timeout_ms(TClient& client, unsigned long ms) {
#if defined(ESP32) && (!defined(ESP_ARDUINO_VERSION_MAJOR) || ESP_ARDUINO_VERSION_MAJOR < 3)
  unsigned long s = (ms + 999) / 1000;
  client.setTimeout(s == 0 ? 1 : s);
#else
  client.setTimeout(ms);
#endif
}

// Guard a TLS handshake against low memory. A BearSSL handshake on ESP8266 needs
// a sizeable transient buffer; attempting it when the heap is already low is what
// turns into an out-of-memory exception reset. The caller skips the attempt and
// retries later instead. ESP32 has ample heap, so this is a no-op there
// (SME_MIN_TLS_HEAP = 0).
inline bool sme_tls_heap_ok() {
#if defined(ESP8266) || defined(ESP32)
  return ESP.getFreeHeap() >= SME_MIN_TLS_HEAP;
#else
  return true;
#endif
}
