#pragma once

#include "../SMEConfig.h"
#include "../internal/SMELog.h"
#include "../SMEPlatform.h"   // Wi-Fi headers and the per-board setup

// Keeps the station connected without blocking the sketch. begin() kicks off the
// join; loop() nudges a reconnect on a timer if the link drops.
class SMEWiFi {
public:
  void begin(const char* ssid, const char* pass) {
    _ssid = ssid;
    _pass = pass;
    // Disable WiFi modem-sleep. By default the radio light-sleeps between DTIM beacons and can delay
    // inbound/outbound packets by 100s of ms — enough that an MQTT keepalive PING/PINGRESP arrives
    // late and the broker drops the client ("has exceeded timeout, disconnecting"), making the device
    // flap online/offline even though power + WiFi are fine. Keeping the radio awake is the standard
    // fix for a stable always-connected MQTT link (small, constant extra current — fine on mains).
    // sme_wifi_setup() (SMEPlatform.h) also sets station mode and auto reconnect where the board has them.
    sme_wifi_setup();
    connect();
  }

  void loop() {
    unsigned long now = millis();
    if (WiFi.status() == WL_CONNECTED) {
      _lastTry = now;   // after a drop, give auto reconnect a full interval first
      _up = true;
      return;
    }
#if !SME_WIFI_AUTO_RECONNECT
    if (_up) {          // just dropped, and this board does not rejoin by itself
      _up = false;
      _lastTry = now - (SME_WIFI_RETRY_INTERVAL - SME_WIFI_REJOIN_DELAY);
    }
#endif

    if (now - _lastTry < SME_WIFI_RETRY_INTERVAL) return;
    _lastTry = now;
    connect();
  }

  bool isConnected() const { return WiFi.status() == WL_CONNECTED; }

private:
  void connect() {
    if (!_ssid || strlen(_ssid) == 0) return;
    SME_TAG(F("WiFi connecting"));
    sme_wifi_join(_ssid, _pass);   // never blocks the sketch, on every board
    _lastTry = millis();
  }

  const char*   _ssid = nullptr;
  const char*   _pass = nullptr;
  unsigned long _lastTry = 0;
  bool          _up = false;
};
