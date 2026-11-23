#pragma once

#include "../SMEConfig.h"
#include "../internal/SMELog.h"
#include "SMETls.h"

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
#elif defined(ESP32)
  #include <WiFi.h>
#endif

#include <PubSubClient.h>

class SMEClass;

// Real-time path. Holds one persistent connection: telemetry goes up at QoS 0
// (the periodic full resync covers any loss), commands come down at QoS 1 on a
// non-clean session so the broker redelivers anything missed while offline, and
// a Last-Will plus birth message keep the dashboard's online state honest.
class SMEMqtt {
public:
  void setCore(SMEClass* core) { _core = core; }

  void configure(const char* host, uint16_t port, const char* deviceId,
                 const char* token, bool useTls, const char* user, const char* pass);

  bool connect();
  bool isConnected() { return _mqtt.connected(); }
  void loop()        { _mqtt.loop(); }
  int  state()       { return _mqtt.state(); }   // PubSubClient state; < 0 = failure reason

  // Publish an already-serialised {"tpPins":{...}} body to the data topic.
  bool publishData(const char* payload);

  // Presence beacon: re-publish the retained "online" so the backend keeps this device live even
  // when it sends no telemetry (an idle switch/bulb). Called on a timer from the main loop.
  bool publishPresence();

private:
  static void onMessage(char* topic, byte* payload, unsigned int len);
  void handle(byte* payload, unsigned int len);

  PubSubClient     _mqtt;
  WiFiClientSecure _tls;
  WiFiClient       _plain;

  SMEClass*   _core = nullptr;
  const char* _deviceId = nullptr;
  const char* _user = nullptr;
  const char* _pass = nullptr;
  bool        _useTls = false;

  char _topicData[80];
  char _topicCmd[80];
  char _topicStatus[80];
  char _clientId[48];

  static SMEMqtt* _self;
};
