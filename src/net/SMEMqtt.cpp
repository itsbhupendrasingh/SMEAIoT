#include "SMEMqtt.h"
#include "../SMEAIoT.h"
#include <ArduinoJson.h>

SMEMqtt* SMEMqtt::_self = nullptr;

void SMEMqtt::configure(const char* host, uint16_t port, const char* deviceId,
                        const char* token, bool useTls, const char* user, const char* pass) {
  _self     = this;
  _deviceId = deviceId;
  _useTls   = useTls;
  _user     = (user && strlen(user) > 0) ? user : token;   // device creds, else the token
  _pass     = (pass && strlen(pass) > 0) ? pass : "";

  snprintf(_topicData,   sizeof(_topicData),   "smeiot/devices/%s/data",     deviceId);
  snprintf(_topicCmd,    sizeof(_topicCmd),    "smeiot/devices/%s/commands", deviceId);
  snprintf(_topicStatus, sizeof(_topicStatus), "smeiot/devices/%s/status",   deviceId);

  // Stable, HARDWARE-anchored client id (MAC). The broker must always see the SAME client id across
  // reconnects, otherwise it treats every reconnect as a brand-new client: the non-clean session is
  // never resumed, queued QoS 1 commands are lost, and old sessions pile up as zombies that each fire
  // a stale Last-Will "offline" -> the dashboard flaps online/offline every ~keepalive. The MAC never
  // changes and is available from boot (even before the device UUID exists), which is why it is the
  // industry-standard MQTT client id. This matches the units that stay rock-solid in the broker log
  // (smeiot-<MAC>), vs the churning ones that used a changing id.
  uint8_t _mac[6];
  sme_mac(_mac);   // most significant byte first on every board
  snprintf(_clientId, sizeof(_clientId), "smeiot-%02X%02X%02X%02X%02X%02X",
           _mac[0], _mac[1], _mac[2], _mac[3], _mac[4], _mac[5]);

  if (_useTls) {
    // Full default cipher list (same as the HTTP path, which connects fine). Do NOT call
    // setCiphersLessSecure() here: it drops the ECDHE-ECDSA suites, and the broker's cert is
    // an ECDSA (Let's Encrypt) cert — restricting ciphers leaves no common suite → TLS -2.
    sme_tls_setup(_tls, SME_MQTT_TLS_VERIFY);
    _mqtt.setClient(_tls);
  } else {
    _mqtt.setClient(_plain);
  }

  _mqtt.setServer(host, port);
  _mqtt.setCallback(onMessage);
  _mqtt.setBufferSize(512);   // right-sized for small telemetry/commands; frees ~1.6 KB heap for the
                              // MQTTS handshake on the RAM-tight ESP8266 (was SME_JSON_CAPACITY+128)
  _mqtt.setKeepAlive(SME_MQTT_KEEPALIVE);   // lower = broker sees a dead board sooner (faster offline)
  _mqtt.setSocketTimeout(15);
}

bool SMEMqtt::connect() {
  if (_mqtt.connected()) return true;

  // LWT: the broker publishes this the instant the link drops, so the backend
  // sees the device go offline without waiting for a timeout.
  const char* willMsg = "{\"status\":\"offline\"}";
  bool ok = _mqtt.connect(_clientId, _user, _pass,
                          _topicStatus, 1 /*willQos*/, true /*willRetain*/, willMsg,
                          false /*cleanSession*/);
  if (!ok) {
    SME_LOGF("[SME] mqtt connect failed, state %d\n", _mqtt.state());
    return false;
  }

  // Subscribe FIRST, then say "online". The backend answers "online" by sending
  // the stored pin values at once; the broker handles this client's packets in
  // order, so the subscription now always exists before that answer arrives.
  // (Saying "online" first lost those values whenever the broker had no saved
  // session for this device: first connection, or a broker restart.)
  _mqtt.subscribe(_topicCmd, 1);                                   // commands at QoS 1
  _mqtt.publish(_topicStatus, "{\"status\":\"online\"}", true);   // birth, retained
  SME_TAG(F("mqtt connected"));
  return true;
}

bool SMEMqtt::publishData(const char* payload) {
  if (!_mqtt.connected() || !payload) return false;
  return _mqtt.publish(_topicData, payload);
}

bool SMEMqtt::publishPresence() {
  if (!_mqtt.connected()) return false;
  // Retained, so the broker's retained status stays "online" while the device is live.
  return _mqtt.publish(_topicStatus, "{\"status\":\"online\"}", true);
}

void SMEMqtt::onMessage(char* topic, byte* payload, unsigned int len) {
  (void)topic;
  if (_self) _self->handle(payload, len);
}

void SMEMqtt::handle(byte* payload, unsigned int len) {
  if (len == 0 || len > SME_JSON_CAPACITY) return;

  JsonDocument doc;
  if (deserializeJson(doc, payload, len)) return;

  const char* command = doc["command"];
  if (!command || !_core) return;

  // No HTTP ack for MQTT-delivered commands. On ESP8266 a second (HTTPS) TLS
  // context does not fit in RAM while the MQTT TLS link is up, so acking here
  // would livelock. Reliability is already covered by QoS 1 delivery plus the
  // backend's reconcile-on-reconnect; commands are idempotent (set pin = value).

  String value;
  if (doc["value"].is<const char*>()) value = doc["value"].as<const char*>();
  else serializeJson(doc["value"], value);

  uint8_t pin;
  if (strncmp(command, "tp", 2) == 0) {
    pin = (uint8_t)atoi(command + 2);
  } else if (command[0] == 'v' && strlen(command) <= 4) {
    pin = (uint8_t)atoi(command + 1);
  } else {
    return;   // non-pin command (e.g. config_refresh): applied implicitly, nothing to ack
  }

  _core->_handleIncoming(pin, value);
}
