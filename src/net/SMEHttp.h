#pragma once

#include "../SMEConfig.h"
#include "../internal/SMELog.h"
#include "SMETls.h"

#if defined(SME_PLATFORM_ESP8266)
  #include <ESP8266HTTPClient.h>
#elif defined(SME_PLATFORM_ESP32) || defined(SME_PLATFORM_RP2)
  #include <HTTPClient.h>
#elif defined(SME_PLATFORM_NINA)
  #include "SMEHttpLite.h"   // the Mbed core has no HTTPClient: a small one over the NINA TLS socket
  typedef SMEHttpLiteT<SMESecureClient> HTTPClient;
#endif

#include <ArduinoJson.h>

// HTTPS side of the SDK. It always runs registration (the one call that hands
// back the device id and MQTT broker details) and doubles as the fallback for
// telemetry and commands whenever MQTT is not available.
class SMEHttp {
public:
  void begin(const char* baseUrl, const char* token, const char* dashboardId, const char* fw);

  // One-time bootstrap. Fills deviceId and the MQTT fields from the response.
  bool registerDevice(char* deviceId, char* mqttHost, int& mqttPort, bool& mqttTls,
                      char* mqttUser, char* mqttPass);

  void setDeviceId(const char* id);

  // Fallback telemetry: POST an already-serialised {"tpPins":{...}} body.
  bool sendData(const char* payload);

  void sendHeartbeat();

  // Fallback commands: pull the queue, then walk it one entry at a time.
  bool fetchCommands();
  bool nextCommand(uint8_t& pin, String& value, String& cmdId);

  // Clear a command once the sketch has applied it (used on both transports).
  void markExecuted(const String& cmdId);

  // When MQTT is the live link, HTTP is only a bootstrap/ack path: closing the
  // socket after each call keeps it dormant and frees the TLS buffers. On the
  // HTTP fallback it stays open so repeated polls skip the handshake.
  void setKeepAlive(bool keep) { _keepAlive = keep; }

  // Tear down the secure socket now (frees the BearSSL context on ESP8266). Used
  // before the MQTT TLS link comes up so only one secure context is resident.
  void closeTls() { _client.stop(); }

  // Room for this request: an HTTPS connection that is already open (kept
  // alive) needs no new memory; only opening a new one needs the free heap
  // that sme_tls_heap_ok() checks.
  bool tlsRoom() { return _client.connected() || sme_tls_heap_ok(); }

private:
  // Close the HTTP request. On success the TLS connection is kept open so the
  // next call skips the handshake; on a connection error it is dropped so the
  // next call starts fresh.
  void finish(HTTPClient& http, bool connectionOk);

  SMESecureClient _client;
  bool _keepAlive = true;
#if defined(SME_TLS_BEARSSL)
  BearSSL::Session _session;   // caches the TLS session so re-handshakes are fast
#endif

  const char* _baseUrl = SME_BASE_URL;
  const char* _token   = nullptr;
  const char* _dashId  = nullptr;
  const char* _fw      = nullptr;
  char        _deviceId[40] = {0};
  String      _authHeader;   // built ONCE in begin(); avoids rebuilding String("Device ")+token on
                             // every HTTP call, which fragments the ESP8266 heap over long uptime

  JsonDocument _cmdDoc;
  size_t _cmdIndex = 0;
  size_t _cmdCount = 0;
};
