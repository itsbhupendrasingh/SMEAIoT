#pragma once

#include "../SMEConfig.h"
#include "../internal/SMELog.h"

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
#elif defined(ESP32)
  #include <WiFi.h>
#endif

// Keeps the station connected without blocking the sketch. begin() kicks off the
// join; loop() nudges a reconnect on a timer if the link drops.
class SMEWiFi {
public:
  void begin(const char* ssid, const char* pass) {
    _ssid = ssid;
    _pass = pass;
    WiFi.mode(WIFI_STA);
    WiFi.persistent(false);
    WiFi.setAutoReconnect(true);
    // Disable WiFi modem-sleep. By default the radio light-sleeps between DTIM beacons and can delay
    // inbound/outbound packets by 100s of ms — enough that an MQTT keepalive PING/PINGRESP arrives
    // late and the broker drops the client ("has exceeded timeout, disconnecting"), making the device
    // flap online/offline even though power + WiFi are fine. Keeping the radio awake is the standard
    // fix for a stable always-connected MQTT link (small, constant extra current — fine on mains).
#if defined(ESP8266)
    WiFi.setSleepMode(WIFI_NONE_SLEEP);
#elif defined(ESP32)
    WiFi.setSleep(false);
#endif
    connect();
  }

  void loop() {
    unsigned long now = millis();
    if (WiFi.status() == WL_CONNECTED) {
      _lastTry = now;   // after a drop, give auto reconnect a full interval first
      return;
    }

    if (now - _lastTry < SME_WIFI_RETRY_INTERVAL) return;
    _lastTry = now;
    connect();
  }

  bool isConnected() const { return WiFi.status() == WL_CONNECTED; }

private:
  void connect() {
    if (!_ssid || strlen(_ssid) == 0) return;
    SME_TAG(F("WiFi connecting"));
    WiFi.begin(_ssid, _pass);
    _lastTry = millis();
  }

  const char*   _ssid = nullptr;
  const char*   _pass = nullptr;
  unsigned long _lastTry = 0;
};
