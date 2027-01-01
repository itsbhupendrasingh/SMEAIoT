/*
 * SME AIoT - Graph Sync Test        (NuttyFi 2.0, NuttyFi32, Pico W, Nano RP2040 Connect ...)
 * Guide & more examples: https://www.nuttyengineer.com/docs/examples/sdk-examples/
 *
 * Proves on one graph that pins published together arrive together. Four
 * values are published in the same function once a second, so they leave in
 * ONE message and share ONE timestamp: no line is blank at another's time.
 *
 * App widget: one Graph with four lines
 *   TP0 : counter, 0..100 then repeats      TP1 : sine, -50..+50
 *   TP2 : cosine, -50..+50                  TP3 : random walk around 50
 *
 * What a pass looks like:
 *   - all four lines have a point at every second, none blank
 *   - unplug the board: the app shows it offline in about 15 s
 *
 * Board: Tools > Board >
 *   NuttyFi 2.0 : ESP8266 > "NodeMCU 1.0 (ESP-12E Module)"
 *   NuttyFi32   : esp32   > "ESP32 Dev Module"
 *   Pico W / Pico 2 W : Raspberry Pi Pico/RP2040/RP2350 > "Raspberry Pi Pico W" / "Raspberry Pi Pico 2W"
 *   Nano RP2040 Connect: Arduino Mbed OS Nano Boards > "Arduino Nano RP2040 Connect"
 *                        (also install the WiFiNINA library)
 * Serial Monitor: 115200 baud.
 *
 * Fill in the five values below from your device in the SME AIoT app.
 */

// Shows the SME AIoT logo and status lines in the Serial Monitor.
#define SME_PRINT Serial

#define DASHBOARD_ID     "PROJ-XXXXXXXX"
#define DEVICE_TOKEN     "SME-XXXX-XXXX-XXXX"
#define FIRMWARE_VERSION "0.0.1"          // your sketch's version, sent to the app

#define WIFI_SSID        "Your_WiFi"
#define WIFI_PASSWORD    "Your_Password"

#include <SMEAIoT.h>

long tick = 0;                      // seconds counter for the waves
long walk = 50;                     // TP3 state

void sendTestValues()
{
  long  counter = tick % 101;
  float sine    = 50.0 * sin(tick * 0.2);
  float cosine  = 50.0 * cos(tick * 0.2);
  walk = constrain(walk + random(-3, 4), 0L, 100L);

  SME.publish(TP0, counter);        // all four in one go = one message
  SME.publish(TP1, sine);
  SME.publish(TP2, cosine);
  SME.publish(TP3, walk);

  // print() rather than printf(): the same on every board (the Nano RP2040 Connect has no Serial.printf)
  Serial.print("TP0="); Serial.print(counter);
  Serial.print("  TP1="); Serial.print(sine, 1);
  Serial.print("  TP2="); Serial.print(cosine, 1);
  Serial.print("  TP3="); Serial.println(walk);
  tick++;
}

void setup()
{
  Serial.begin(115200);
  randomSeed(micros());
  SME.begin(DASHBOARD_ID, DEVICE_TOKEN, FIRMWARE_VERSION, WIFI_SSID, WIFI_PASSWORD);
  SME.clock.every(1000, sendTestValues);  // once a second
}

void loop()
{
  SME.run();
}
