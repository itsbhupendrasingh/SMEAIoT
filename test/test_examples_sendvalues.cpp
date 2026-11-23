// Example SendValues, run as is: TP1 (seconds) and TP2 (0..100 wave) every second.
#define SME_PRINT Serial
#include "test_support.h"
static PubSubClient& mqtt() { return SME._mqtt._mqtt; }
#include "../examples/SendValues/SendValues.ino"

TEST("SendValues: TP1 and TP2 go out together about every second, TP2 stays 0..100") {
  backend::install();
  fresh_sme();
  backend::mqtt_host = "mqtt.example.test";
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  setup();
  for (int i = 0; i < 1100; i++) { loop(); fake::now_ms += 10; }   // 11 s
  int both = 0;
  for (const auto& p : mqtt().published) {
    if (p.topic != "smeiot/devices/dev-123/data") continue;
    JsonDocument d;
    CHECK(!deserializeJson(d, p.payload));
    if (d["tpPins"]["1"].is<long>() && !d["tpPins"]["2"].isNull()) {
      both++;
      float w = d["tpPins"]["2"].as<float>();
      CHECK(w >= 0.0f && w <= 100.0f);
    }
  }
  CHECK(both >= 8);
  CHECK(Serial.out.find("TP1 = ") != std::string::npos);
}

int main() { return sme_run_all("example SendValues"); }
