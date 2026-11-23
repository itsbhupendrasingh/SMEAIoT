#include "SMEHttp.h"

#if defined(ESP8266)
  #include <ESP8266WiFi.h>
#elif defined(ESP32)
  #include <WiFi.h>
#endif

void SMEHttp::begin(const char* baseUrl, const char* token, const char* dashId, const char* fw) {
  _baseUrl = baseUrl;
  _token   = token;
  _dashId  = dashId;
  _fw      = fw;
  _authHeader = String("Device ") + (token ? token : "");  // built once, reused on every request
  sme_tls_setup(_client, SME_TLS_VERIFY);
#if defined(ESP8266)
  _client.setSession(&_session);   // resume the TLS session instead of a full handshake
#endif
  sme_set_timeout_ms(_client, 15000);   // ms on every board (was ~4 h on NuttyFi32 core 2.x)
}

void SMEHttp::finish(HTTPClient& http, bool connectionOk) {
  http.end();                 // with reuse set, this keeps the socket open
  if (!connectionOk || !_keepAlive) _client.stop();
}

void SMEHttp::setDeviceId(const char* id) {
  if (!id) return;
  strncpy(_deviceId, id, sizeof(_deviceId) - 1);
  _deviceId[sizeof(_deviceId) - 1] = '\0';
}

bool SMEHttp::registerDevice(char* deviceId, char* mqttHost, int& mqttPort, bool& mqttTls,
                             char* mqttUser, char* mqttPass) {
  if (!tlsRoom()) return false;

  HTTPClient http;
  char url[160];
  snprintf(url, sizeof(url), "%s/devices/register", _baseUrl);

  if (!http.begin(_client, url)) return false;
  http.setReuse(true);
  http.addHeader("Content-Type", "application/json");
  http.setTimeout(15000);

  JsonDocument body;
  body["dashboard_id"]     = _dashId;
  body["token"]            = _token;
  body["device_type"]      = SME_DEVICE_TYPE;
  body["firmware_version"] = _fw;
  body["mac_address"]      = WiFi.macAddress();
  body["ip_address"]       = WiFi.localIP().toString();

  char payload[320];
  size_t n = serializeJson(body, payload, sizeof(payload));

  int code = http.POST((uint8_t*)payload, n);
  SME_LOGF("[SME] register -> %d (heap %u)\n", code, (unsigned)ESP.getFreeHeap());

  bool ok = false;
  if (code == 200 || code == 201) {
    JsonDocument res;
    if (!deserializeJson(res, http.getStream()) && !res["data"].isNull()) {
      JsonObject d = res["data"];
      const char* id = d["device_id"];
      if (id) {
        strncpy(deviceId, id, 39); deviceId[39] = '\0';
        setDeviceId(id);

        const char* host = d["mqtt_broker"] | "";
        strncpy(mqttHost, host, 63); mqttHost[63] = '\0';
        mqttPort = d["mqtt_port"] | 1883;
        mqttTls  = d["mqtt_tls"]  | false;

        const char* u = d["mqtt_username"] | "";
        const char* p = d["mqtt_password"] | "";
        strncpy(mqttUser, u, 63); mqttUser[63] = '\0';
        strncpy(mqttPass, p, 63); mqttPass[63] = '\0';
        ok = true;
      }
    }
  }

  finish(http, code > 0);
  return ok;
}

bool SMEHttp::sendData(const char* payload) {
  if (strlen(_deviceId) == 0 || !payload) return false;
  if (!tlsRoom()) return false;

  HTTPClient http;
  char url[160];
  snprintf(url, sizeof(url), "%s/devices/%s/data", _baseUrl, _deviceId);

  if (!http.begin(_client, url)) return false;
  http.setReuse(true);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", _authHeader);
  http.setTimeout(8000);

  int code = http.POST((uint8_t*)payload, strlen(payload));
  finish(http, code > 0);
  return code == 200 || code == 201;
}

void SMEHttp::sendHeartbeat() {
  if (strlen(_deviceId) == 0) return;
  if (!tlsRoom()) return;

  HTTPClient http;
  char url[160];
  snprintf(url, sizeof(url), "%s/devices/%s/heartbeat", _baseUrl, _deviceId);

  if (!http.begin(_client, url)) return;
  http.setReuse(true);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", _authHeader);
  http.setTimeout(6000);

  JsonDocument doc;
  doc["status"]     = "online";
  doc["ip_address"] = WiFi.localIP().toString();

  char payload[128];
  size_t n = serializeJson(doc, payload, sizeof(payload));
  int code = http.POST((uint8_t*)payload, n);
  finish(http, code > 0);
}

bool SMEHttp::fetchCommands() {
  _cmdIndex = 0;
  _cmdCount = 0;
  if (strlen(_deviceId) == 0) return false;
  if (!tlsRoom()) return false;

  HTTPClient http;
  char url[160];
  snprintf(url, sizeof(url), "%s/devices/%s/commands", _baseUrl, _deviceId);

  if (!http.begin(_client, url)) return false;
  http.setReuse(true);
  http.addHeader("Authorization", _authHeader);
  http.setTimeout(6000);

  int code = http.GET();
  if (code == 200) {
    _cmdDoc.clear();
    if (!deserializeJson(_cmdDoc, http.getStream())) {
      JsonArray arr = _cmdDoc["data"];
      _cmdCount = arr.isNull() ? 0 : arr.size();
    }
  }

  finish(http, code > 0);
  return _cmdCount > 0;
}

bool SMEHttp::nextCommand(uint8_t& pin, String& value, String& cmdId) {
  JsonArray arr = _cmdDoc["data"];
  if (arr.isNull()) return false;

  while (_cmdIndex < _cmdCount) {
    JsonObject cmd = arr[_cmdIndex++];
    const char* command = cmd["command"];
    const char* id      = cmd["id"];
    if (!command) continue;

    cmdId = id ? id : "";
    if (cmd["value"].is<const char*>()) value = cmd["value"].as<const char*>();
    else serializeJson(cmd["value"], value);

    if (strncmp(command, "tp", 2) == 0) { pin = (uint8_t)atoi(command + 2); return true; }
    if (command[0] == 'v' && strlen(command) <= 4) { pin = (uint8_t)atoi(command + 1); return true; }
    pin = 255;   // non-pin (e.g. config_refresh): surfaced only so it gets acked and cleared
    return true;
  }
  return false;
}

void SMEHttp::markExecuted(const String& cmdId) {
  if (strlen(_deviceId) == 0 || cmdId.length() == 0) return;
  if (!tlsRoom()) return;

  HTTPClient http;
  char url[200];
  snprintf(url, sizeof(url), "%s/devices/%s/commands/%s/executed", _baseUrl, _deviceId, cmdId.c_str());

  if (!http.begin(_client, url)) return;
  http.setReuse(true);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Authorization", _authHeader);
  http.setTimeout(5000);
  int code = http.POST((uint8_t*)"{}", 2);
  finish(http, code > 0);
}
