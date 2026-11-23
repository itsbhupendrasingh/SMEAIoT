// Example InbuiltLED, run as is: the Switch on TP0 turns the board LED (SME_LED) on and off.
#define SME_PRINT Serial
#include "test_support.h"
static PubSubClient& mqtt() { return SME._mqtt._mqtt; }
#include "../examples/InbuiltLED/InbuiltLED.ino"

static void run_ms(int ms) { for (int i = 0; i < ms / 10; i++) { loop(); fake::now_ms += 10; } }

TEST("InbuiltLED: TP0 = 1 / 0 switches the board LED, on both boards") {
  backend::install();
  fresh_sme();
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  setup();
  CHECK_EQ(fake::gpio[SME_LED], SME_LED_OFF);              // starts off
  backend::command_batches.push_back("[{\"id\":\"c1\",\"command\":\"tp0\",\"value\":\"1\"}]");
  run_ms(2000);
  CHECK_EQ(fake::gpio[SME_LED], SME_LED_ON);
  CHECK(Serial.out.find("LED: ON") != std::string::npos);
  backend::command_batches.push_back("[{\"id\":\"c2\",\"command\":\"tp0\",\"value\":\"0\"}]");
  run_ms(2000);
  CHECK_EQ(fake::gpio[SME_LED], SME_LED_OFF);
  CHECK(Serial.out.find("LED: OFF") != std::string::npos);
}

TEST("InbuiltLED: the stored Switch value from the cloud (over MQTT) sets the LED after start-up") {
  backend::install();
  fresh_sme();
  backend::mqtt_host = "mqtt.example.test";
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  setup();
  run_ms(3000);
  CHECK(mqtt().connected());
  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"command\":\"tp0\",\"value\":\"1\"}");
  run_ms(100);
  CHECK_EQ(fake::gpio[SME_LED], SME_LED_ON);
}

int main() { return sme_run_all("example InbuiltLED"); }
