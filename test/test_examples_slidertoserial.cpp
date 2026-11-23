// Example SliderToSerial, run as is: a Slider on TP3 prints its value.
#define SME_PRINT Serial
#include "test_support.h"
static PubSubClient& mqtt() { return SME._mqtt._mqtt; }
#include "../examples/SliderToSerial/SliderToSerial.ino"

TEST("SliderToSerial: TP3 values are printed in the Serial Monitor") {
  backend::install();
  fresh_sme();
  backend::mqtt_host = "mqtt.example.test";
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  setup();
  for (int i = 0; i < 300; i++) { loop(); fake::now_ms += 10; }
  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"command\":\"tp3\",\"value\":\"42\"}");
  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"command\":\"tp3\",\"value\":87}");
  for (int i = 0; i < 10; i++) { loop(); fake::now_ms += 10; }
  CHECK(Serial.out.find("Slider: 42") != std::string::npos);
  CHECK(Serial.out.find("Slider: 87") != std::string::npos);
}

int main() { return sme_run_all("example SliderToSerial"); }
