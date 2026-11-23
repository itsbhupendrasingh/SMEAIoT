// Example Messenger, run as is: Serial Monitor <-> Messenger widget on TP15.
#define SME_PRINT Serial
#include "test_support.h"
static PubSubClient& mqtt() { return SME._mqtt._mqtt; }
#include "../examples/Messenger/Messenger.ino"

static void run_ms(int ms) { for (int i = 0; i < ms / 10; i++) { loop(); fake::now_ms += 10; } }

TEST("Messenger: hello at start, typed lines go to the app, app messages are printed") {
  backend::install();
  fresh_sme();
  backend::mqtt_host = "mqtt.example.test";
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  setup();
  run_ms(3000);
  auto sent = [](const std::string& text) {
    for (const auto& p : mqtt().published)
      if (p.topic == "smeiot/devices/dev-123/data" && p.payload == "{\"tpPins\":{\"15\":\"" + text + "\"}}") return true;
    return false;
  };
  CHECK(sent("Hello from the board"));

  Serial.type("pump on please\n");                    // typed in the Serial Monitor
  run_ms(500);
  CHECK(sent("pump on please"));
  CHECK(Serial.out.find("[DEVICE -> APP] pump on please") != std::string::npos);

  mqtt().deliver("smeiot/devices/dev-123/commands", "{\"command\":\"tp15\",\"value\":\"hi board\"}");
  run_ms(100);
  CHECK(Serial.out.find("[APP -> DEVICE] hi board") != std::string::npos);
}

int main() { return sme_run_all("example Messenger"); }
