// ESP8266 memory guard. A secure connection uses about 20 KB of the
// ESP8266's heap, and the SDK skips opening a new one when free heap is
// below SME_MIN_TLS_HEAP (24 KB). Field report (0.0.5): "Connected to SME
// cloud", then nothing at all: no values, no commands, no messages. The guard
// also ran when the HTTPS connection was already open (kept alive), where the
// free heap is always low, so every request was skipped. Written before the fix.

#define SME_PRINT Serial
#include "test_support.h"

static PubSubClient& mqtt() { return SME._mqtt._mqtt; }

#if defined(ESP8266)

// Heap like a NuttyFi2.0 with this SDK: about 36 KB free, 20 KB per secure connection.
static void realHeap() {
  ESP.free_heap = 36000;
  fake::tls_cost = 20000;
}

TEST("ESP8266: HTTPS only (no MQTT): values, commands and heartbeats still go out") {
  start();
  realHeap();
  backend::command_batches.push_back("[{\"id\":\"c1\",\"command\":\"tp9\",\"value\":\"1\"}]");
  SME.publish(TP1, 5);
  run_for(3000);
  CHECK(SME.connected());
  CHECK(!backend::requests("/devices/dev-123/data").empty());
  CHECK(backend::requests("/devices/dev-123/commands").size() >= 3);
  CHECK_EQ(backend::requests("/commands/c1/executed").size(), (size_t)1);
  CHECK(!backend::requests("/heartbeat").empty());
  size_t before = backend::requests("/data").size();
  SME.publish(TP1, 6);
  run_for(500);
  CHECK(backend::requests("/data").size() > before);
}

TEST("ESP8266: MQTT down: HTTPS still carries values and messages") {
  start();
  realHeap();
  backend::mqtt_host = "mqtt.example.test";
  mqtt().accept_connect = false;
  SME.publish(TP1, 5);
  SME.sendMessage(TP15, "hello");
  run_for(5000);
  bool value = false, message = false;
  for (const auto& r : backend::requests("/data")) {
    if (r.body.find("\"1\":5") != std::string::npos) value = true;
    if (r.body.find("hello") != std::string::npos) message = true;
  }
  CHECK(value);
  CHECK(message);
  CHECK(Serial.out.find("Message not sent") == std::string::npos);
}

TEST("ESP8266: MQTT comes up (the HTTPS connection is closed first)") {
  start();
  realHeap();
  backend::mqtt_host = "mqtt.example.test";
  run_for(5000);
  CHECK(mqtt().connected());
  CHECK_EQ(fake::tls_open, 1);   // only the MQTT one
}

TEST("ESP8266: a new connection is still refused when memory really is low") {
  start();
  ESP.free_heap = 20000;         // under SME_MIN_TLS_HEAP with nothing open
  fake::tls_cost = 20000;
  run_for(6000);
  CHECK(backend::requests("/devices/register").empty());
  CHECK(!SME.connected());
}

#endif

TEST("memory guard tests run on the ESP8266 build") { CHECK(true); }

int main() { return sme_run_all("memory"); }
