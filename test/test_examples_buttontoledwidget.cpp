// Example ButtonToLEDWidget, run as is: the BOOT/FLASH button (GPIO0) toggles TP4.
#define SME_PRINT Serial
#include "test_support.h"
static PubSubClient& mqtt() { return SME._mqtt._mqtt; }
#include "../examples/ButtonToLEDWidget/ButtonToLEDWidget.ino"

static void run_ms(int ms) { for (int i = 0; i < ms / 10; i++) { loop(); fake::now_ms += 10; } }
static int tp4_last() {
  int v = -1;
  for (const auto& p : mqtt().published) {
    if (p.topic != "smeiot/devices/dev-123/data") continue;
    JsonDocument d;
    deserializeJson(d, p.payload);
    if (!d["tpPins"]["4"].isNull()) v = d["tpPins"]["4"].as<int>();
  }
  return v;
}

TEST("ButtonToLEDWidget: each press toggles the LED widget and the board LED; bounce is ignored") {
  backend::install();
  fresh_sme();
  backend::mqtt_host = "mqtt.example.test";
  fake::now_ms = 100000;
  fake::epoch = 1800000000;
  fake::gpio[SME_BUTTON] = HIGH;                      // not pressed
  setup();
  run_ms(3000);
  CHECK_EQ(tp4_last(), 0);                            // starts off

  fake::gpio[SME_BUTTON] = LOW;  run_ms(10);          // press, with bounce:
  fake::gpio[SME_BUTTON] = HIGH; run_ms(10);
  fake::gpio[SME_BUTTON] = LOW;  run_ms(200);
  fake::gpio[SME_BUTTON] = HIGH; run_ms(200);         // release
  CHECK_EQ(tp4_last(), 1);
  CHECK_EQ(fake::gpio[SME_LED], SME_LED_ON);

  fake::gpio[SME_BUTTON] = LOW;  run_ms(200);         // second press
  fake::gpio[SME_BUTTON] = HIGH; run_ms(200);
  CHECK_EQ(tp4_last(), 0);
  CHECK_EQ(fake::gpio[SME_LED], SME_LED_OFF);
  CHECK(Serial.out.find("Button: LED widget ON") != std::string::npos);
}

int main() { return sme_run_all("example ButtonToLEDWidget"); }
