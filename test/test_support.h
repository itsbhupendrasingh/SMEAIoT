#pragma once
// Shared helpers for the tests that run the whole SDK: a pretend backend, a
// fresh SME for every test, and a way to let time pass.

#include <functional>
#include <map>
#include <new>
#include <string>
#include <vector>
#include <Arduino.h>
#include <ArduinoJson.h>
#include "fakes/fake_net.h"
#include "fakes/PubSubClient.h"
#include "fakes/LittleFS.h"
#include "sme_test.h"

// The tests look inside SME (its MQTT client) to check what it did. Only the
// SDK's own headers are read with this on.
#define private public
#include "../src/SMEAIoT.h"
#undef private

namespace backend {

// What the pretend backend answers.
inline std::string mqtt_host;            // "" = no MQTT offered
inline int register_code = 200;
inline std::vector<std::string> command_batches;   // one JSON array per GET /commands

inline const char* kDeviceId = "dev-123";
inline const char* kDash = "PROJ-TEST0001";
inline const char* kToken = "SME-TEST-TOKEN-0001";
inline const char* kBase = SME_BASE_URL;   // the SDK's default server

inline bool ends_with(const std::string& s, const std::string& end) {
  return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

inline void install() {
  mqtt_host.clear();
  register_code = 200;
  command_batches.clear();
  fake::http_answer = [](const fake::HttpRequest& r) -> fake::HttpReply {
    if (ends_with(r.url, "/devices/register")) {
      if (register_code != 200) return {register_code, "{\"message\":\"no\"}"};
      std::string d = std::string("{\"data\":{\"device_id\":\"") + kDeviceId + "\"";
      if (!mqtt_host.empty()) {
        d += ",\"mqtt_broker\":\"" + mqtt_host +
             "\",\"mqtt_port\":8883,\"mqtt_tls\":true,\"mqtt_username\":\"mq-user\",\"mqtt_password\":\"mq-pass\"";
      }
      return {200, d + "}}"};
    }
    if (ends_with(r.url, "/commands") && r.method == "GET") {
      if (command_batches.empty()) return {200, "{\"data\":[]}"};
      std::string b = command_batches.front();
      command_batches.erase(command_batches.begin());
      return {200, "{\"data\":" + b + "}"};
    }
    return {200, "{}"};
  };
}

// Requests whose URL ends with [end] (e.g. "/data").
inline std::vector<fake::HttpRequest> requests(const std::string& end) {
  std::vector<fake::HttpRequest> out;
  for (const fake::HttpRequest& r : fake::http_log)
    if (ends_with(r.url, end)) out.push_back(r);
  return out;
}

}  // namespace backend

// A fresh SME (as after a reboot). Handlers registered with SME_LISTEN stay,
// as they do on a board.
inline void fresh_sme() {
  SME.~SMEClass();
  new (&SME) SMEClass();
  WiFi = FakeWiFi();
  ESP.free_heap = 40000;
  Serial.out.clear();
  Serial.in.clear();
  Serial.in_pos = 0;
}

// Lets [ms] pass, calling SME.run() every [step] ms.
inline void run_for(unsigned long ms, unsigned long step = 10) {
  for (unsigned long t = 0; t < ms; t += step) {
    SME.run();
    fake::now_ms += step;
  }
}

// begin() with the test identity and a real clock, run until registered.
inline void start(bool clock = true) {
  backend::install();
  fresh_sme();
  fake::now_ms = 100000;
  if (clock) fake::epoch = 1800000000;
  SME.begin(backend::kDash, backend::kToken, "0.0.1", "my-wifi", "wifi-pass");
}
