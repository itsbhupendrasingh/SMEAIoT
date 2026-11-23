// Tests of the board helpers: SME.led() and SME.analogRead...(), the same calls
// on NuttyFi 2.0 and NuttyFi32, and the pin map in SMEBoard.h.

#include "test_support.h"
#include "fakes/Wire.h"

TEST("pin map: the right GPIOs for the board") {
#if defined(ESP32)
  CHECK_EQ(SME_LED, 13);
  CHECK_EQ(SME_LED_ON, HIGH);
  CHECK_EQ(SME_ONEWIRE, 4);
  CHECK_EQ(SME_PORT_A4, 18);
  CHECK_EQ(SME_SDA, 21);
  CHECK_EQ(SME_SDA1, 26);
  CHECK_EQ(SME_SCL1, 27);
  CHECK_EQ(SME_ANALOG_CHANNELS, 8);
  CHECK(SME_GPIO_FREE1 != SME_SDA1 && SME_GPIO_FREE1 != SME_SCL1);
#else
  CHECK_EQ(SME_LED, 2);
  CHECK_EQ(SME_LED_ON, LOW);
  CHECK_EQ(SME_ONEWIRE, 4);
  CHECK_EQ(SME_ANALOG_CHANNELS, 1);
#endif
}

TEST("pin map: the BOOT/FLASH button is GPIO0 on both boards, and no spare pin is the LED") {
  CHECK_EQ(SME_BUTTON, 0);
  CHECK_EQ(SME_BUTTON_PRESSED, LOW);
  CHECK(SME_GPIO_FREE1 != SME_LED && SME_GPIO_FREE2 != SME_LED);
  CHECK(SME_GPIO_FREE3 != SME_LED && SME_GPIO_FREE4 != SME_LED);
}

TEST("led: true is ON and false is OFF on both boards (polarity handled)") {
  SME.led(true);
  CHECK_EQ(fake::gpio[SME_LED], SME_LED_ON);
  CHECK(SME.ledState());
  SME.led(false);
  CHECK_EQ(fake::gpio[SME_LED], SME_LED_OFF);
  CHECK(!SME.ledState());
}

#if defined(ESP8266)

TEST("analog (NuttyFi 2.0): channel 0 is A0, in millivolts") {
  fake::analog_value = 1023;
  CHECK_EQ(SME.analogReadMilliVolts(), 3300);
  fake::analog_value = 512;
  CHECK_EQ(SME.analogReadMilliVolts(0), 1651);
  CHECK_EQ(SME.analogRead(0), 512);
  CHECK(SME.analogAvailable(0));
}

TEST("analog (NuttyFi 2.0): channels 1..7 don't exist and give -1") {
  CHECK_EQ(SME.analogReadMilliVolts(1), -1);
  CHECK_EQ(SME.analogRead(7), -1);
  CHECK(!SME.analogAvailable(1));
}

#else  // NuttyFi32

TEST("analog (NuttyFi32): PORT-B1..B4 read from ADS1115 #1, in millivolts") {
  fake::ads.clear();
  fake::ads[0x48] = fake::Ads();              // only ADS1115 #1 fitted
  fake::ads[0x48].counts[0] = 16000;          // 2000 mV
  fake::ads[0x48].counts[2] = 26400;          // 3300 mV
  CHECK_EQ(SME.analogReadMilliVolts(), 2000);
  CHECK_EQ(SME.analogRead(0), 16000);
  CHECK_EQ(SME.analogReadMilliVolts(2), 3300);
  CHECK_EQ(fake::wire1_begins, 1);            // bus 1 started once, on first use
  // single-shot, AIN2 vs GND, +/-4.096 V range
  CHECK_EQ((fake::ads[0x48].config >> 12) & 0x07, 0x06);
  CHECK_EQ((fake::ads[0x48].config >> 9) & 0x07, 0x01);
}

TEST("analog (NuttyFi32): a missing ADS1115 gives -1, not a crash or a hang") {
  CHECK(SME.analogAvailable(0));
  CHECK(!SME.analogAvailable(4));             // #2 not fitted
  CHECK_EQ(SME.analogReadMilliVolts(4), -1);
  CHECK_EQ(SME.analogReadMilliVolts(7), -1);
  CHECK_EQ(SME.analogReadMilliVolts(8), -1);  // out of range
}

TEST("analog (NuttyFi32): a stuck conversion times out with -1") {
  fake::ads_freeze = 1;
  unsigned long t0 = fake::now_ms;
  CHECK_EQ(SME.analogReadMilliVolts(0), -1);
  CHECK(fake::now_ms - t0 <= 20);             // gave up quickly
  fake::ads_freeze = 0;
  CHECK_EQ(SME.analogReadMilliVolts(0), 2000);
}

TEST("analog (NuttyFi32): small negative readings clamp to 0") {
  fake::ads[0x48].counts[1] = -3;
  CHECK_EQ(SME.analogReadMilliVolts(1), 0);
}

#endif

int main() { return sme_run_all("board"); }
